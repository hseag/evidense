# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: (c) 2026 HSE AG, <opensource@hseag.com>

"""Command line client for an eviDense Agent instance."""

import json
import os
import sys
import time
import traceback

from hse.evidense import cli
from hse.evidense.rest_client import RestClient


_STATE_FILENAME = ".evidense-ctl-state.json"
_DEFAULT_DEVICE_KEY = "__default__"


def build_parser():
    """Build the direct CLI parser with the agent connection option added."""
    parser = cli.build_parser()
    parser.prog = "evidense-ctl"
    parser.description = (
        "Command line client for eviDense Agent.\n"
        "The command syntax matches evidense, but operations are sent to the Agent."
    )
    parser.epilog = (
        "Examples:\n"
        "  evidense-ctl --device SN0010 info\n"
        "  evidense-ctl --device SN0010 selftest --json\n"
        "  evidense-ctl --device SN0010 run init 3\n"
        "  evidense-ctl run measure \"sample A\"\n"
        "  evidense-ctl --agent-url http://agent:8000 run export"
    )
    parser.epilog = (
        "Examples:\n"
        "  evidense-ctl --device SN0010 info\n"
        "  evidense-ctl --device SN0010 selftest --json\n"
        "  evidense-ctl --device SN0010 run init 3\n"
        "  evidense-ctl run measure \"sample A\"\n"
        "  evidense-ctl --agent-url http://agent:8000 run export"
    )
    parser.add_argument(
        "--agent-url",
        default="http://127.0.0.1:8000",
        help="eviDense Agent base URL (default: http://127.0.0.1:8000)",
    )
    return parser


def _state_path(working_dir):
    return os.path.join(os.path.abspath(working_dir), _STATE_FILENAME)


def _state_key(args):
    device = args.device if args.device else _DEFAULT_DEVICE_KEY
    return f"{args.agent_url.rstrip('/')}|{device}"


def _load_state(working_dir):
    try:
        with open(_state_path(working_dir), encoding="utf-8") as handle:
            state = json.load(handle)
    except FileNotFoundError:
        return {"runs": {}}

    if not isinstance(state, dict) or not isinstance(state.get("runs"), dict):
        raise ValueError(f"Invalid eviDense CTL state file: {_state_path(working_dir)}")
    return state


def _save_state(working_dir, state):
    os.makedirs(os.path.abspath(working_dir), exist_ok=True)
    with open(_state_path(working_dir), "w", encoding="utf-8") as handle:
        json.dump(state, handle, indent=2)
        handle.write("\n")


def _active_run_id(args, working_dir):
    run_id = _load_state(working_dir)["runs"].get(_state_key(args))
    if run_id is None:
        raise RuntimeError("No active Agent run found. Run 'evidense-ctl run init ...' first.")
    return run_id


def _active_agent_run_id(args):
    active_runs = [run for run in _client(args).run_list()["runs"] if run["active"]]
    if args.device:
        active_runs = [run for run in active_runs if run["device"] == args.device]

    if len(active_runs) == 1:
        return active_runs[0]["run_id"]
    if not active_runs:
        device = f" for device '{args.device}'" if args.device else ""
        raise RuntimeError(f"No active Agent run found{device}.")
    raise RuntimeError("Multiple active Agent runs found. Select one with --device.")


def _resolve_path(working_dir, filename):
    if os.path.isabs(filename):
        return filename
    return os.path.join(os.path.abspath(working_dir), filename)


def _csv_path(working_dir, filename, run_id):
    if filename:
        data_path = _resolve_path(working_dir, filename)
        return os.path.splitext(data_path)[0] + ".csv"
    return os.path.join(os.path.abspath(working_dir), f"{run_id}.csv")


def _write_json(filename, payload):
    parent = os.path.dirname(os.path.abspath(filename))
    os.makedirs(parent, exist_ok=True)
    with open(filename, "w", encoding="utf-8") as handle:
        json.dump(payload, handle, indent=2)
        handle.write("\n")


def _client(args):
    return RestClient(args.agent_url, args.device)


def cmd_info(args):
    result = _client(args).info()
    if args.json:
        print(json.dumps(result, indent=2))
    else:
        print("serialnumber: {}".format(result["serialnumber"]))
        print("firmwareVersion: {}".format(result["firmwareVersion"]))
    return 0


def cmd_selftest(args):
    payload = _client(args).selftest()
    has_problems = payload.pop("hasProblems")
    if args.json:
        output = json.dumps(payload, indent=2)
    else:
        output = "\n".join([
            "selftest: {}".format("FAILED" if has_problems else "OK"),
            "result: {}".format(payload["result"]),
        ])
    cli._write_output(output, args.file)
    return 1 if has_problems else 0


def cmd_checkempty(args):
    if _client(args).checkempty()["empty"]:
        print("Empty")
        return 0
    print("Not empty")
    return 1


def cmd_run(args):
    client = _client(args)
    if args.run_command == "init":
        snapshot = client.run_init(
            args.nr_of_blanks,
            no_purity_ratio_260_280_correction=args.no_purity_ratio_260_280_correction,
        )
        state = _load_state(args.working_dir)
        state["runs"][_state_key(args)] = snapshot["run_id"]
        _save_state(args.working_dir, state)
        return 0

    run_id = _active_run_id(args, args.working_dir)
    if args.run_command == "measure":
        client.run_measure(run_id, args.comment)
        return 0

    if args.run_command == "import-blank-correction-profile":
        with open(args.profile_file, encoding="utf-8") as handle:
            profile = json.load(handle)
        client.run_import_blank_correction_profile(run_id, profile)
        return 0

    csv = client.run_export_csv(run_id)
    output_file = _csv_path(args.working_dir, args.file, run_id)
    os.makedirs(os.path.dirname(output_file), exist_ok=True)
    with open(output_file, "w", encoding="utf-8", newline="") as handle:
        handle.write(csv)
    return 0


def cmd_blank_correction_profile(args):
    if args.profile_command != "create":
        return 1

    if args.file2 is None:
        run_id = _active_run_id(args, args.working_dir)
        data = _client(args).run_data(run_id)
        profile_file = _resolve_path(args.working_dir, args.file1)
    else:
        with open(_resolve_path(args.working_dir, args.file1), encoding="utf-8") as handle:
            data = json.load(handle)
        profile_file = _resolve_path(args.working_dir, args.file2)

    profile = _client(args).blank_correction_profile_create(data, args.comment)
    _write_json(profile_file, profile)
    return 0


def cmd_automeasure(args):
    run_id = _active_agent_run_id(args)
    operations = {
        "baseline": _client(args).auto_measure_baseline,
        "start": _client(args).auto_measure_start,
        "stop": _client(args).auto_measure_stop,
        "status": _client(args).auto_measure_status,
    }
    if args.operation == "result":
        snapshot = _client(args).auto_measurement_result(run_id)
        print(json.dumps(snapshot["results"], indent=2))
        return 0

    if args.operation == "wait":
        deadline = time.monotonic() + args.timeout_ms / 1000.0
        while True:
            snapshot = _client(args).auto_measure_status(run_id)
            if snapshot["auto_measurement"]["state"] == "off" or time.monotonic() >= deadline:
                break
            time.sleep(0.05)
        print(json.dumps(snapshot["auto_measurement"], indent=2))
        return 0 if snapshot["auto_measurement"]["result"] == "success" else 1

    snapshot = operations[args.operation](run_id)
    print(json.dumps(snapshot["auto_measurement"], indent=2))
    return 0


def main(argv=None):
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        if args.command == "info":
            return cmd_info(args)
        if args.command == "selftest":
            return cmd_selftest(args)
        if args.command == "checkempty":
            return cmd_checkempty(args)
        if args.command == "blank-correction-profile":
            return cmd_blank_correction_profile(args)
        if args.command == "automeasure":
            return cmd_automeasure(args)
        return cmd_run(args)
    except Exception as exc:
        print("Error: {}".format(exc), file=sys.stderr)
        if args.debug:
            traceback.print_exc()
        return 1


if __name__ == "__main__":
    raise SystemExit(main())


if __name__ == "__main__":
    raise SystemExit(main())
