# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: © 2025 HSE AG, <opensource@hseag.com>

import argparse
import json
import math
import os
import re
import sys
import logging
from queue import Empty, Full, Queue
from threading import Lock
from logging.handlers import RotatingFileHandler
from pathlib import Path
from typing import Optional
from datetime import datetime
from uuid import uuid4

try:
    from fastapi import FastAPI, HTTPException
    from fastapi.responses import FileResponse, StreamingResponse
    from pydantic import BaseModel
except ImportError:
    FastAPI = None
    HTTPException = None
    FileResponse = None
    StreamingResponse = None
    BaseModel = object

from . import service
from .blank_correction_profile import BlankCorrectionProfile
from .version import VERSION


def _require_rest_dependencies() -> None:
    if FastAPI is None or HTTPException is None or FileResponse is None or StreamingResponse is None:
        raise RuntimeError(
            "REST dependencies are not installed. Install the package with the 'rest' extra, "
            "for example: pip install 'hse-evidense[rest]'."
        )

def _resolve_log_file(args):
    if hasattr(args, "working_dir") and args.working_dir is not None:
        log_dir = os.path.abspath(args.working_dir)
    else:
        log_dir = os.getcwd()
    os.makedirs(log_dir, exist_ok=True)
    return os.path.join(log_dir, "evidense-agent.log")

def _configure_logging(args):
    logger = logging.getLogger("hse.evidense")

    for handler in list(logger.handlers):
        logger.removeHandler(handler)
        handler.close()

    logger.setLevel(logging.DEBUG)

    if args.debug:
        handler = logging.StreamHandler(sys.stderr)
    else:
        handler = RotatingFileHandler(
            _resolve_log_file(args),
            maxBytes=5_000_000,
            backupCount=3,
            encoding="utf-8",
        )

    handler.setLevel(logging.DEBUG)
    handler.setFormatter(logging.Formatter("%(asctime)s %(levelname)s %(name)s: %(message)s"))
    logger.addHandler(handler)
    logger.propagate = False

_RUN_ID_PATTERN = re.compile(r"run_[0-9a-f]{32}")


def _run_paths(run_id: str, storage_dir: str) -> dict:
    if _RUN_ID_PATTERN.fullmatch(run_id) is None:
        raise HTTPException(status_code=400, detail="Invalid run_id")
    run_dir = Path(storage_dir, "runs", run_id)
    return {
        "run_dir": run_dir,
        "state_file": run_dir / "state.json",
        "data_file": run_dir / "measurements.json",
        "metadata_file": run_dir / "metadata.json",
    }


def _read_run_metadata(paths: dict) -> dict:
    metadata_file = paths["metadata_file"]
    if not metadata_file.is_file():
        raise HTTPException(status_code=404, detail="Run not found")
    with metadata_file.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def _write_run_metadata(paths: dict, metadata: dict) -> None:
    paths["run_dir"].mkdir(parents=True, exist_ok=True)
    with paths["metadata_file"].open("w", encoding="utf-8") as handle:
        json.dump(metadata, handle, indent=2)


def _run_timestamp() -> str:
    return datetime.now().astimezone().isoformat(timespec="microseconds")


def _run_summary(metadata: dict) -> dict:
    return {
        "run_id": metadata["run_id"],
        "device": metadata["device"],
        "created_at": metadata["created_at"],
        "updated_at": metadata["updated_at"],
        "active": metadata["active"],
        "nr_of_blanks": metadata["nr_of_blanks"],
    }


def _list_run_metadata(storage_dir: str) -> list[dict]:
    runs_dir = Path(storage_dir, "runs")
    if not runs_dir.is_dir():
        return []
    runs = []
    for metadata_file in runs_dir.glob("run_*/metadata.json"):
        try:
            with metadata_file.open("r", encoding="utf-8") as handle:
                runs.append(_run_summary(json.load(handle)))
        except (OSError, json.JSONDecodeError, KeyError):
            logging.getLogger("hse.evidense").warning("Ignoring invalid run metadata %s", metadata_file)
    return sorted(runs, key=lambda item: item["updated_at"], reverse=True)


def _csv_path_from_json(data_file: Optional[str]) -> Optional[str]:
    if not data_file:
        return None
    return os.path.splitext(data_file)[0] + ".csv"


def _with_run_id(snapshot: dict, metadata: dict) -> dict:
    payload = dict(snapshot)
    payload.update(_run_summary(metadata))
    payload.pop("state_file", None)
    payload.pop("data_file", None)
    state = payload.get("state")
    if isinstance(state, dict):
        state = dict(state)
        state.pop("filename", None)
        payload["state"] = state
    return payload


def _json_safe(value):
    if isinstance(value, float):
        if math.isnan(value) or math.isinf(value):
            return None
        return value
    if isinstance(value, dict):
        return {key: _json_safe(node) for key, node in value.items()}
    if isinstance(value, list):
        return [_json_safe(node) for node in value]
    if isinstance(value, tuple):
        return [_json_safe(node) for node in value]
    return value


def _available_devices() -> list[dict]:
    return service.list_devices()


def _resolve_single_device_id() -> Optional[str]:
    devices = _available_devices()
    if len(devices) == 0:
        raise HTTPException(status_code=404, detail="No device found")
    if len(devices) > 1:
        raise HTTPException(
            status_code=409,
            detail="Multiple devices available. Use the /devices/{device_id}/... routes.",
        )
    return devices[0]["device_id"]


def _resolve_existing_file(filename: Optional[str], detail: str) -> str:
    if filename is None or not os.path.isfile(filename):
        raise HTTPException(status_code=404, detail=detail)
    return filename


def _storage_dir(working_dir: Optional[str] = None) -> str:
    base = working_dir if working_dir is not None else "evidense-agent-data"
    path = os.path.abspath(base)
    os.makedirs(path, exist_ok=True)
    return path


def _default_blank_correction_profile_filename(device_id: Optional[str]) -> str:
    now = datetime.now().strftime("%Y_%m_%d_%H_%M_%S")
    suffix = device_id or "device"
    return f"evidense-{suffix}-blank-correction-profile-{now}.json"


class RunInitRequest(BaseModel):
    device_id: Optional[str] = None
    nr_of_blanks: int
    no_purity_ratio_260_280_correction: bool = False


class RunMeasureRequest(BaseModel):
    comment: Optional[str] = None


class RunImportBlankCorrectionProfileRequest(BaseModel):
    blank_correction_profile: dict


class BlankCorrectionProfileCreateRequest(BaseModel):
    data: dict
    comment: Optional[str] = None


class _EventBroker:
    """In-process fan-out for best-effort REST agent live updates."""

    def __init__(self) -> None:
        self._subscribers: set[Queue] = set()
        self._lock = Lock()

    def publish(self, event_name: str, payload: dict) -> None:
        with self._lock:
            subscribers = list(self._subscribers)
        for subscriber in subscribers:
            try:
                subscriber.put_nowait((event_name, payload))
            except Full:
                # Live notifications may be coalesced; REST state remains authoritative.
                try:
                    subscriber.get_nowait()
                except Empty:
                    pass
                try:
                    subscriber.put_nowait((event_name, payload))
                except Full:
                    pass

    def stream(self):
        subscriber = Queue(maxsize=100)
        with self._lock:
            self._subscribers.add(subscriber)
        try:
            yield ": connected\n\n"
            while True:
                try:
                    event_name, payload = subscriber.get(timeout=15)
                except Empty:
                    yield ": keepalive\n\n"
                    continue
                encoded_payload = json.dumps(payload, ensure_ascii=False, separators=(",", ":"))
                yield f"event: {event_name}\ndata: {encoded_payload}\n\n"
        finally:
            with self._lock:
                self._subscribers.discard(subscriber)


def create_app(working_dir: Optional[str] = None) -> FastAPI:
    _require_rest_dependencies()
    storage_dir = _storage_dir(working_dir)
    app = FastAPI(
        title="eviDense Agent API",
        version=VERSION,
        description="HTTP API exposed by the eviDense Agent for the eviDense UV Photometer.",
    )
    event_broker = _EventBroker()

    def resolve_run(run_id: str, require_active: bool = False) -> tuple[dict, dict]:
        paths = _run_paths(run_id, storage_dir)
        metadata = _read_run_metadata(paths)
        if not paths["state_file"].is_file():
            raise HTTPException(status_code=404, detail="Run state not found")
        if require_active and not metadata["active"]:
            raise HTTPException(status_code=409, detail="Run is historical and read-only")
        return paths, metadata

    def touch_run(paths: dict, metadata: dict) -> dict:
        metadata = dict(metadata)
        metadata["updated_at"] = _run_timestamp()
        _write_run_metadata(paths, metadata)
        return metadata

    def deactivate_active_runs(device_id: str) -> None:
        for summary in _list_run_metadata(storage_dir):
            if not summary["active"] or summary["device"] != device_id:
                continue
            paths = _run_paths(summary["run_id"], storage_dir)
            metadata = _read_run_metadata(paths)
            metadata["active"] = False
            metadata["updated_at"] = _run_timestamp()
            _write_run_metadata(paths, metadata)

    def publish_run_update(event: str, snapshot: dict, paths: dict, metadata: dict) -> dict:
        payload = _json_safe(_with_run_id(snapshot, touch_run(paths, metadata)))
        event_broker.publish(
            "run.updated",
            {"event": event, "run_id": payload["run_id"], "snapshot": payload},
        )
        return payload

    def publish_measurement_completed(snapshot: dict, paths: dict, metadata: dict) -> dict:
        payload = _json_safe(_with_run_id(snapshot, touch_run(paths, metadata)))
        event_broker.publish(
            "measurement.completed",
            {
                "event": "measurement.completed",
                "run_id": payload["run_id"],
                "results": payload.get("results", []),
                "snapshot": payload,
            },
        )
        return payload

    @app.get("/api/v1/health")
    def health():
        return {"status": "ok"}

    @app.get("/api/v1/events")
    def events():
        return StreamingResponse(
            event_broker.stream(),
            media_type="text/event-stream",
            headers={"Cache-Control": "no-cache", "X-Accel-Buffering": "no"},
        )

    @app.get("/api/v1/version")
    def version():
        return {"apiVersion": "v1", "backendVersion": VERSION}

    @app.get("/api/v1/devices")
    def list_devices():
        return {"devices": _available_devices()}

    @app.get("/api/v1/device/info")
    def device_info():
        device_id = _resolve_single_device_id()
        return _json_safe(service.get_device_info(device_id))

    @app.post("/api/v1/device/selftest")
    def device_selftest():
        device_id = _resolve_single_device_id()
        return _json_safe(service.run_selftest(device_id, include_details=True))

    @app.get("/api/v1/device/checkempty")
    def device_checkempty():
        device_id = _resolve_single_device_id()
        return _json_safe(service.check_empty(device_id))

    @app.get("/api/v1/device/status")
    def device_status():
        return _json_safe(service.get_device_status())

    @app.get("/api/v1/devices/{device_id}/info")
    def device_info_by_id(device_id: str):
        return _json_safe(service.get_device_info(device_id))

    @app.post("/api/v1/devices/{device_id}/selftest")
    def device_selftest_by_id(device_id: str):
        return _json_safe(service.run_selftest(device_id, include_details=True))

    @app.get("/api/v1/devices/{device_id}/checkempty")
    def device_checkempty_by_id(device_id: str):
        return _json_safe(service.check_empty(device_id))

    @app.get("/api/v1/devices/{device_id}/status")
    def device_status_by_id(device_id: str):
        return _json_safe(service.get_device_status(device_id))

    @app.get("/api/v1/runs")
    def runs_list():
        return {"runs": _list_run_metadata(storage_dir)}

    @app.post("/api/v1/runs")
    def run_init(request: RunInitRequest):
        device_id = request.device_id if request.device_id is not None else _resolve_single_device_id()
        run_id = f"run_{uuid4().hex}"
        paths = _run_paths(run_id, storage_dir)
        paths["run_dir"].mkdir(parents=True, exist_ok=False)
        snapshot = service.init_run(
            request.nr_of_blanks,
            working_dir=str(paths["run_dir"]),
            filename=str(paths["data_file"]),
            device=device_id,
            no_purity_ratio_260_280_correction=request.no_purity_ratio_260_280_correction,
            state_file=str(paths["state_file"]),
        )
        deactivate_active_runs(device_id)
        timestamp = _run_timestamp()
        metadata = {
            "run_id": run_id,
            "device": device_id,
            "created_at": timestamp,
            "updated_at": timestamp,
            "active": True,
            "nr_of_blanks": request.nr_of_blanks,
        }
        _write_run_metadata(paths, metadata)
        return publish_run_update("run.created", snapshot, paths, metadata)

    @app.get("/api/v1/runs/{run_id}")
    def run_get(run_id: str):
        paths, metadata = resolve_run(run_id)
        snapshot = service.load_run_state(str(paths["state_file"]))
        return _json_safe(_with_run_id(snapshot, metadata))

    @app.post("/api/v1/runs/{run_id}/measure")
    def run_measure(run_id: str, request: RunMeasureRequest):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.measure_run_state(str(paths["state_file"]), comment=request.comment)
        return publish_run_update("run.measured", snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/last-measurements")
    def run_last_measurements(run_id: str, request: RunMeasureRequest):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.last_measurements_run_state(
            str(paths["state_file"]),
            comment=request.comment,
        )
        return publish_measurement_completed(snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/auto-measure/baseline")
    def auto_measure_baseline(run_id: str):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.auto_measure_baseline_run_state(str(paths["state_file"]))
        return publish_run_update("auto_measure.baseline", snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/auto-measure/start")
    def auto_measure_start(run_id: str):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.auto_measure_start_run_state(str(paths["state_file"]))
        return publish_run_update("auto_measure.started", snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/auto-measure/stop")
    def auto_measure_stop(run_id: str):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.auto_measure_stop_run_state(str(paths["state_file"]))
        return publish_run_update("auto_measure.stopped", snapshot, paths, metadata)

    @app.get("/api/v1/runs/{run_id}/auto-measure/status")
    def auto_measure_status(run_id: str):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.auto_measure_status_run_state(str(paths["state_file"]))
        return publish_run_update("auto_measure.status", snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/blank-correction-profile/import")
    def run_import_blank_correction_profile(run_id: str, request: RunImportBlankCorrectionProfileRequest):
        paths, metadata = resolve_run(run_id, require_active=True)
        snapshot = service.add_blank_correction_profile_content_to_run_state(
            str(paths["state_file"]), request.blank_correction_profile
        )
        return publish_run_update("run.blank_correction_profile_imported", snapshot, paths, metadata)

    @app.post("/api/v1/runs/{run_id}/export/csv")
    def run_export(run_id: str):
        paths, _ = resolve_run(run_id)
        snapshot = service.export_run_state(str(paths["state_file"]))
        csv_file = _resolve_existing_file(_csv_path_from_json(snapshot.get("data_file")), "Run CSV file not found")
        return FileResponse(csv_file, media_type="text/csv", filename=Path(csv_file).name)

    @app.get("/api/v1/runs/{run_id}/data")
    def run_data(run_id: str):
        paths, _ = resolve_run(run_id)
        snapshot = service.load_run_state(str(paths["state_file"]))
        if snapshot["data"] is None:
            raise HTTPException(status_code=404, detail="Run data file not found")
        return _json_safe(snapshot["data"])

    @app.get("/api/v1/runs/{run_id}/file/json")
    def run_json_file(run_id: str):
        paths, _ = resolve_run(run_id)
        snapshot = service.load_run_state(str(paths["state_file"]))
        data_file = _resolve_existing_file(snapshot.get("data_file"), "Run data file not found")
        return FileResponse(data_file, media_type="application/json", filename=Path(data_file).name)

    @app.get("/api/v1/runs/{run_id}/file/csv")
    def run_csv_file(run_id: str):
        paths, _ = resolve_run(run_id)
        snapshot = service.load_run_state(str(paths["state_file"]))
        csv_file = _resolve_existing_file(_csv_path_from_json(snapshot.get("data_file")), "Run CSV file not found")
        return FileResponse(csv_file, media_type="text/csv", filename=Path(csv_file).name)

    @app.post("/api/v1/blank-correction-profiles")
    def create_blank_correction_profile(request: BlankCorrectionProfileCreateRequest):
        return _json_safe(BlankCorrectionProfile.from_run_json(request.data, request.comment).to_json())

    return app

def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="python -m hse.evidense.agent",
        description="Start the eviDense Agent.",
    )
    parser.add_argument("--debug", action="store_true", help="Print full traceback on errors")
    parser.add_argument("--host", default="127.0.0.1", help="Bind host (default: 127.0.0.1)")
    parser.add_argument("--port", type=int, default=8000, help="Bind port (default: 8000)")
    parser.add_argument(
        "--working-dir",
        default="evidense-agent-data",
        help="Working directory for agent-generated run, CSV, and blank correction profile files (default: evidense-agent-data)",
    )
    return parser


def main(argv=None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    _configure_logging(args)
    _require_rest_dependencies()

    import uvicorn

    uvicorn.run(create_app(args.working_dir), host=args.host, port=args.port, reload=False)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
