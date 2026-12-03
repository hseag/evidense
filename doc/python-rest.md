# Python REST API

## 1. Scope

This chapter documents the Python-based REST API.
It complements the high-level API, the low-level API, and the Python command line interface.

## 2. Installation and Python Variants

Installation instructions and an overview of the available Python variants are provided in [Python Interfaces](./python.md).

## 2. Overview

The REST API provides HTTP access to the Python software stack of the eviDense UV Photometer.
It is intended for machine-to-machine integration and exposes a command model aligned with the Python CLI.

The agent implementation is documented in [`hse.evidense.agent`][agent-api], and the example client in [`hse.evidense.rest_client`][rest-client-api].

The current REST API covers:

- device information
- self-test
- empty-check of the cuvette guide
- run initialization
- persistent run listing and retrieval
- firmware-controlled automatic measurement and advanced step-wise manual measurement
- live run updates via Server-Sent Events (SSE)
- blank correction profile import into an active run
- CSV export of a run
- blank correction profile creation
- retrieval of generated JSON run data

## 3. Installation and Startup

To install the published wheel directly from the documentation site, use:

```bash
python -m pip install "hse-evidense[rest] @ https://hseag.github.io/evidense/pre-release/api/python/dist/hse_evidense-0.12.0-py3-none-any.whl"
```

Start the REST API with:

```bash
evidense-agent --host 127.0.0.1 --port 8000
```

or

```bash
python -m hse.evidense.agent --host 127.0.0.1 --port 8000
```

To set a server-wide working directory for generated run data and CSV files, use:

```bash
python -m hse.evidense.agent --host 127.0.0.1 --port 8000 --working-dir C:/data/evidense-agent
```

To enable debug mode and write diagnostics to stderr instead of the rotating log file, use:

```bash
python -m hse.evidense.agent --host 127.0.0.1 --port 8000 --debug
```

After startup, the interactive API documentation is available at:

- `http://127.0.0.1:8000/docs`
- `http://127.0.0.1:8000/redoc`

## 4. Addressing Modes

The REST API supports two addressing modes.

### 4.1 Single-Device Mode

If exactly one device is available, the convenience endpoints without an explicit device ID can be used.

Examples:

- `GET /api/v1/device/info`
- `POST /api/v1/device/selftest`
- `GET /api/v1/device/checkempty`

### 4.2 Multi-Device Mode

If multiple devices are available, the explicit device routes should be used.

Examples:

- `GET /api/v1/devices/{device_id}/info`
- `POST /api/v1/devices/{device_id}/selftest`
- `GET /api/v1/devices/{device_id}/checkempty`

## 5. Main Endpoints

All requests and responses use JSON unless a file-download endpoint or the Server-Sent Events endpoint is used.

The agent manages run-data and CSV file locations on the server side. By default, generated files are stored in the `evidense-agent-data` directory, or in the directory passed with `--working-dir`. Blank-correction profiles are supplied and returned as JSON payloads.

The REST server also configures backend logging:

- without `--debug`, backend logs are written to `evidense-agent.log` in the selected working directory
- the log file uses rotation with backups
- with `--debug`, backend logs are written to stderr instead of the log file

### 5.1 `GET /api/v1/health`

Purpose:

- checks whether the REST service is running

Request:

- no request body

Response:

```json
{
  "status": "ok"
}
```

### 5.2 `GET /api/v1/version`

Purpose:

- returns the REST API version and backend software version

Request:

- no request body

Response:

```json
{
  "apiVersion": "v1",
  "backendVersion": "1.2.3"
}
```

### 5.3 `GET /api/v1/events`

Purpose:

- opens a Server-Sent Events stream for live run updates

Request:

- no request body

The stream sends a `run.updated` event after creating a run, measuring a run,
importing a blank correction profile, and executing an automatic-measurement
operation. The data payload has this form:

```text
event: run.updated
data: {"event":"auto_measure.status","run_id":"...","snapshot":{"...":"..."}}
```

Payload fields:

- `event`: the operation that produced the update, for example `run.created`,
  `run.measured`, `auto_measure.baseline`, `auto_measure.started`, or
  `auto_measure.status`
- `run_id`: opaque ID of the affected run
- `snapshot`: the same run snapshot returned by the corresponding REST request

The server sends SSE comments as connection and keepalive messages. SSE events
are best-effort notifications and are not persisted. A client must use
`GET /api/v1/runs/{run_id}` or the corresponding operation response as the
authoritative state if it reconnects or misses an event.

When `POST /api/v1/runs/{run_id}/last-measurements` persists an automatic
measurement, the stream instead sends a `measurement.completed` event. It
contains all newly calculated results directly as well as the complete snapshot:

```text
event: measurement.completed
data: {"event":"measurement.completed","run_id":"...","results":[{"...":"..."}],"snapshot":{"...":"..."}}
```

`results` is an empty array when the run has no blank correction yet or no
stored entry required recalculation.

### 5.4 `GET /api/v1/devices`

Purpose:

- returns the currently available devices

Request:

- no request body

Response:

```json
{
  "devices": [
    {
      "device_id": "SN0045",
      "port": "COM14"
    }
  ]
}
```

Response fields:

- `devices`: list of discovered devices
- `device_id`: serial number used in explicit device routes
- `port`: host-side port or connection identifier

### 5.5 `GET /api/v1/device/info`

Purpose:

- returns device information in single-device mode

Request:

- no request body
- requires that exactly one device is available

Response:

```json
{
  "serialnumber": "SN0045",
  "firmwareVersion": "1.2.3"
}
```

### 5.6 `GET /api/v1/devices/{device_id}/info`

Purpose:

- returns device information for the explicitly selected device

Path parameters:

- `device_id`: device serial number

Request:

- no request body

Response:

```json
{
  "serialnumber": "SN0045",
  "firmwareVersion": "1.2.3"
}
```

### 5.7 `POST /api/v1/device/selftest`

Purpose:

- executes a self-test in single-device mode

Request:

- no request body
- requires that exactly one device is available

Response:

```json
{
  "result": 0,
  "hasProblems": false,
  "splitRatio230nm": 1234,
  "amplifierCurrent": 50000,
  "230": {
    "iled": 5000,
    "darkSample": 10,
    "darkReference": 10,
    "sample": 12345,
    "reference": 12345
  }
}
```

Response fields:

- `result`: numeric self-test result code
- `hasProblems`: convenience flag derived from `result`
- additional fields contain the detailed self-test payload returned by the backend

### 5.8 `POST /api/v1/devices/{device_id}/selftest`

Purpose:

- executes a self-test for the explicitly selected device

Path parameters:

- `device_id`: device serial number

Request:

- no request body

Response:

- same structure as `POST /api/v1/device/selftest`

### 5.9 `GET /api/v1/device/checkempty`

Purpose:

- checks whether the cuvette guide is empty in single-device mode

Request:

- no request body
- requires that exactly one device is available

Response:

```json
{
  "empty": true
}
```

### 5.10 `GET /api/v1/devices/{device_id}/checkempty`

Purpose:

- checks whether the cuvette guide is empty for the explicitly selected device

Path parameters:

- `device_id`: device serial number

Request:

- no request body

Response:

```json
{
  "empty": true
}
```

### 5.11 `GET /api/v1/device/status`

Purpose:

- returns the current REST-service-side status for the default device context

Request:

- no request body

Response:

```json
{
  "device_id": "SN0045",
  "status": "idle",
  "error": null
}
```

Response fields:

- `device_id`: resolved device identifier
- `status`: current service-side status with the values `idle`, `busy`, or `error`
- `error`: `null` during normal operation, otherwise a short status-resolution error description

Status meaning:

- `idle`: the REST server is currently not executing device commands and the device is present in the currently discovered device list
- `busy`: the REST server is currently executing device commands for that device
- `error`: the REST server is currently not busy, but the device is not present in the currently discovered device list

The status endpoint does not communicate with the device.
It is derived only from the REST server lock state and the currently discovered device list.
Therefore, the status endpoint can always be queried independently of a running device command.
Other device-related endpoints such as `info`, `selftest`, `checkempty`, and run-related measurement operations access the device directly and are therefore subject to the single-device execution model of the REST server.
The `error` state is not persistent.
Each status request evaluates the current state again.
If the device appears again in a later discovery pass, the endpoint returns `idle` again.

### 5.12 `GET /api/v1/devices/{device_id}/status`

Purpose:

- returns the current REST-service-side device status for the explicitly selected device

Path parameters:

- `device_id`: device serial number

Request:

- no request body

Response:

- same structure as `GET /api/v1/device/status`

### 5.13 `POST /api/v1/runs`

Purpose:

- initializes a new run

Request:

```json
{
  "device_id": "SN0045",
  "nr_of_blanks": 2,
  "no_purity_ratio_260_280_correction": false
}
```

Request fields:

- `device_id`: optional in single-device mode, required for explicit multi-device selection
- `nr_of_blanks`: number of blank measurements
- `no_purity_ratio_260_280_correction`: optional boolean flag

Response:

```json
{
  "run_id": "run_550e8400e29b41d4a716446655440000",
  "device": "SN0045",
  "nr_of_blanks": 2,
  "count": 0,
  "next_state": "baseline",
  "measurement_count": 0,
  "has_blank_correction": false,
  "state": {
    "nr_of_blanks": 2,
    "count": 0,
    "state": 0
  }
}
```

Response fields:

- `run_id`: persistent UUID-style identifier, for example
  `run_550e8400e29b41d4a716446655440000`, used in all run endpoints
- `active`: whether this run accepts measurement and auto-measurement commands
- `created_at`, `updated_at`: server-side timestamps for run creation and most
  recent modification
- `device`: selected device
- `nr_of_blanks`: configured number of blanks
- `count`: run progress counter; it advances for every manual `measure` step and every completed AutoMeasure result
- `next_state`: next expected state in the advanced manual run state machine
- `measurement_count`: number of completed stored measurements
- `has_blank_correction`: whether blank-derived or imported blank correction is available
- `state`: current serialized run state without internal server-side file paths

The server stores each run independently below `runs/{run_id}` in the selected
working directory. Creating a new run for a device makes the preceding active
run for that same device historical and read-only. Existing runs remain
available after a GUI or REST-server restart.

### 5.14 `GET /api/v1/runs`

Purpose:

- lists persisted runs, ordered by most recently updated first

Response:

```json
{
  "runs": [
    {
      "run_id": "run_550e8400e29b41d4a716446655440000",
      "device": "SN0045",
      "created_at": "2026-08-28T14:30:00.000000+02:00",
      "updated_at": "2026-08-28T14:35:00.000000+02:00",
      "active": false,
      "nr_of_blanks": 2
    }
  ]
}
```

Historical runs may be loaded, downloaded, and exported. Measurement,
`last-measurements`, auto-measurement, and blank-correction import endpoints
return `409` for historical runs.

### 5.15 `GET /api/v1/runs/{run_id}`

Purpose:

- returns the current run snapshot

Path parameters:

- `run_id`: run identifier returned by `POST /api/v1/runs`

Request:

- no request body

Response:

- same structure as the `POST /api/v1/runs` response
- may additionally contain `data` if a data file already exists

### 5.16 `POST /api/v1/runs/{run_id}/measure` (Advanced Manual Workflow)

Purpose:

- executes the next manual run step

Path parameters:

- `run_id`: run identifier

Request:

```json
{
  "comment": "sample 1"
}
```

Request fields:

- `comment`: optional comment applied to the completed measurement entry at the sample step

Response:

- same general structure as `GET /api/v1/runs/{run_id}`
- `results`: list of newly calculated concentration and absorbance values;
  empty until a blank correction is available or when no stored entry needed recalculation

Behavior:

- first call performs the baseline step
- second call performs the air step
- third call performs the sample step and appends a completed measurement

### 5.17 `POST /api/v1/runs/{run_id}/last-measurements`

Purpose:

- retrieves the three retained baseline, air, and sample values from the device and stores one completed measurement

Request:

```json
{
  "comment": "sample 1"
}
```

Response:

- same structure as `POST /api/v1/runs/{run_id}/measure`, including `results`

### 5.18 Default: AutoMeasure

- `POST /api/v1/runs/{run_id}/auto-measure/baseline` performs the baseline required for automatic measurement.
- `POST /api/v1/runs/{run_id}/auto-measure/start` enables automatic measurement and must be called after `baseline`.
- `POST /api/v1/runs/{run_id}/auto-measure/stop` stops automatic measurement.
- `GET /api/v1/runs/{run_id}/auto-measure/status` reads the current firmware state.

Each response is a run snapshot with an `auto_measurement` object:

```json
{
  "auto_measurement": {
    "progress": "cuvette_insertion_detected",
    "progress_code": 2,
    "result": "in_progress",
    "result_code": 1
  }
}
```

For every blank and sample, confirm that the cuvette guide is empty, call `baseline` and `start`, and then let the liquid handler insert the empty cuvette, dispense the liquid, wait for the configured settling delay, and remove the cuvette. Poll `status` until `progress` is `off`. Only if the terminal result is `success`, call `POST /api/v1/runs/{run_id}/last-measurements` to persist the completed measurement and receive its calculated result.

### 5.19 `POST /api/v1/runs/{run_id}/blank-correction-profile/import`

Purpose:

- imports a blank correction profile into the active run

Path parameters:

- `run_id`: run identifier

Request:

```json
{
  "blank_correction_profile": {
    "comment": "Batch A",
    "blank_correction": {
      "buffer_blank": {
        "230": 1.0,
        "260": 1.0,
        "280": 1.0,
        "340": 1.0
      }
    }
  }
}
```

Request fields:

- `blank_correction_profile`: full blank correction profile JSON content

Response:

```json
{
  "run_id": "run_550e8400e29b41d4a716446655440000",
  "blank_correction_profile": {
    "comment": "Batch A",
    "blank_correction": {
      "buffer_blank": {
        "230": 1.0,
        "260": 1.0,
        "280": 1.0,
        "340": 1.0
      }
    }
  },
  "has_blank_correction": true
}
```

### 5.20 `POST /api/v1/runs/{run_id}/export/csv`

Purpose:

- exports the current run data as CSV and returns the generated CSV file directly

Path parameters:

- `run_id`: run identifier

Request:

- no request body

Response:

- response body contains the generated CSV file content
- media type: `text/csv`

Behavior:

- the server writes or updates the CSV file on disk
- the same request returns the generated CSV content to the client

### 5.21 `GET /api/v1/runs/{run_id}/data`

Purpose:

- returns the generated JSON run data directly

Path parameters:

- `run_id`: run identifier

Request:

- no request body

Response:

- the full JSON measurement data file
- structure as documented in the user manual JSON data file format section

### 5.22 `GET /api/v1/runs/{run_id}/file/json`

Purpose:

- downloads the JSON run data file

Path parameters:

- `run_id`: run identifier

Request:

- no request body

Return:

- file download with media type `application/json`

### 5.23 `GET /api/v1/runs/{run_id}/file/csv`

Purpose:

- downloads the CSV export file

Path parameters:

- `run_id`: run identifier

Request:

- no request body

Return:

- file download with media type `text/csv`

### 5.24 `POST /api/v1/blank-correction-profiles`

Purpose:

- creates a blank correction profile from a JSON data file payload

Request:

```json
{
  "data": {
    "parameters_run": {
      "nr_of_blanks": 2,
      "blank_correction": {
        "buffer_blank": {
          "230": 1.0,
          "260": 1.0,
          "280": 1.0,
          "340": 1.0
        }
      }
    }
  },
  "comment": "Batch A"
}
```

Request fields:

- `data`: full JSON data file content
- `comment`: optional blank correction profile comment

Response:

```json
{
  "comment": "Batch A",
  "blank_correction": {
    "buffer_blank": {
      "230": 1.0,
      "260": 1.0,
      "280": 1.0,
      "340": 1.0
    }
  }
}
```

Behavior:

- the server derives the profile from the supplied JSON data file content
- the generated profile JSON is returned directly in the response

## 6. Relationship to the Python CLI

The REST API is aligned with the Python CLI and mirrors the same main workflow concepts:

- `info`
- `selftest`
- `checkempty`
- `run init`
- `automeasure`
- `run measure` (advanced manual workflow)
- `run import-blank-correction-profile`
- `run export`
- `blank-correction-profile create`

The difference is only the transport:

- the CLI is shell-based
- the REST API is HTTP- and JSON-based

## 7. Example Workflow

The following example demonstrates the same workflow as the high-level Python example, but through the REST API:

```python
import time

from hse.evidense.rest_client import RestClient


def main():
    client = RestClient()

    run = client.run_init(
        nr_of_blanks=2,
    )
    run_id = run["run_id"]

    samples = ["blank 1", "blank 2", "sample 1", "sample 2"]

    for sample in samples:
        if not client.checkempty()["empty"]:
            raise RuntimeError("Cuvette holder must be empty before AutoMeasure starts")

        client.auto_measure_baseline(run_id)
        client.auto_measure_start(run_id)

        # The liquid handler aspirates the current blank or sample, picks up an
        # empty cuvette, inserts it into the guide, dispenses the liquid, waits
        # for the configured settling delay, and removes the cuvette.
        while True:
            snapshot = client.auto_measure_status(run_id)
            status = snapshot["auto_measurement"]
            if status["progress"] == "off":
                break
            time.sleep(0.05)

        if status["result"] != "success":
            raise RuntimeError(f"AutoMeasure failed: {status['result']}")

        client.auto_measurement_result(run_id, comment=sample)

    csv_text = client.run_export_csv(run_id)
    print(csv_text)


if __name__ == "__main__":
    main()
```

This example uses the Python REST client in:

- [api/python/src/hse/evidense/rest_client.py](../api/python/src/hse/evidense/rest_client.py)

## 8. Error Handling

The REST API returns structured JSON errors for invalid requests, device problems, and run-state problems.

Typical categories are:

- invalid request parameters
- missing device
- multiple devices when a single-device route is used
- invalid run identifier
- backend execution errors from the device or run logic

## 9. Notes

- The REST API is implemented on top of the existing Python service layer.
- Device and run cleanup is handled even if a request fails.
- The REST API is intended for Windows-based integration scenarios.
- The `--working-dir` option controls both generated data files and the default log file location.
- The `--debug` option enables stderr logging for easier interactive troubleshooting.

[agent-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.agent.html
[rest-client-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.rest_client.html
