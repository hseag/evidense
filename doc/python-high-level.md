# Python High-Level API

## 1. Scope

This chapter describes the high-level Python API based on the [`Run`][run-api] class.
It is intended for applications that want a guided measurement workflow instead of manually controlling each low-level step.

## 2. Installation and Python Variants

Installation instructions and an overview of the available Python variants are provided in [Python Interfaces](./python.md).

## 3. Overview

[`Run`][run-api] wraps the repeated measurement sequence and manages:

- device access
- measurement state
- blank handling
- result recalculation
- persistence of measurement data
- persistence of run state
- blank-correction-profile import and export

Import path:

```python
from hse.evidense import AutoMeasurementResult
from hse.evidense.run import Run
```

[`Run`][run-api] is the recommended API when the application wants to execute a standard workflow with minimal boilerplate.
It is a context manager; prefer `with Run(...) as run:` to close a device created by `Run` automatically. A `Device` passed to the constructor remains caller-owned and is not closed by `Run`.

## 4. Typical High-Level Example

The following example demonstrates a complete high-level workflow:

```python
from hse.evidense.run import Run


def main():
    with Run(nr_of_blanks=2) as run:
        samples = ["blank 1", "blank 2", "sample 1", "sample 2"]

        for sample in samples:
            if not run.check_empty():
                raise RuntimeError("Cuvette holder must be empty before AutoMeasure starts")

            # Prepare and start one firmware-controlled measurement cycle.
            run.auto_measure_baseline()
            start = run.auto_measure_start()
            if start.result is not AutoMeasurementResult.IN_PROGRESS:
                raise RuntimeError(f"AutoMeasure did not start: {start.result}")

            # The liquid handler aspirates the current blank or sample, picks up a
            # cuvette, inserts it into the guide, dispenses the liquid, waits for
            # the configured settling delay, and removes the cuvette.
            status = run.auto_measurement_wait_for_completion(timeout_ms=60_000)
            if status.result is not AutoMeasurementResult.SUCCESS:
                raise RuntimeError(f"AutoMeasure failed: {status.result}")

            results = run.auto_measurement_result(comment=sample)

        run.export_as_csv()


if __name__ == "__main__":
    main()
```

## 5. When to Use `Run`

Use [`Run`][run-api] when:

- you want a guided measurement workflow
- you want firmware-controlled AutoMeasure as the standard measurement path
- you want automatic blank handling and recalculation
- you want automatic persistence after each step
- you want to resume a run later from saved state

Use the low-level API instead when:

- you need full control over each device command
- you want to manage baseline, air, and sample steps explicitly
- you need custom sequencing beyond the built-in state machine

See also:

- [Python Low-Level API](./python-low-level.md)
- [Python Command Line Interface](./python-cli.md)

## 6. Constructor

Create a new run with:

```python
with Run(
    nr_of_blanks=2,
    path="data",
    filename="run_data.json",
) as run:
    ...
```

Important constructor arguments:

- `nr_of_blanks`: number of blank measurements used to derive blank correction
- `path`: optional directory for the measurement file
- `filename`: optional measurement JSON file name
- `device`: optional serial number or an already created device object
- `no_purity_ratio_260_280_correction`: disables wavelength-based correction

Behavior:

- if no filename is given, a timestamped JSON filename is generated
- the [`Run`][run-api] instance creates a [`StorageMeasurement`][storage-api] internally
- device metadata and run parameters are added automatically by default
- when purity-ratio correction is enabled, device settings are read automatically
- if `nr_of_blanks` is `0`, blank correction is not derived from blank measurements and a blank-correction profile can be loaded later with [`run.import_blank_correction_profile(...)`][run-importblankcorrectionprofile-api]

## 7. Default: Automatic Measurement

Use AutoMeasure for every blank and sample in a standard liquid-handler workflow:

1. confirm that the cuvette guide is empty
2. call `auto_measure_baseline()` and `auto_measure_start()`
3. insert the empty cuvette, dispense the liquid, and keep the cuvette in the guide for the configured settling delay
4. remove the cuvette and wait for a terminal `success` result
5. call `auto_measurement_result()` to store the retained measurements and calculate results

The firmware performs the air and sample measurements. Do not call `auto_measurement_result()` unless the terminal result is `success`.

## 8. Manual Run State Model (Advanced)

[`Run`][run-api] also supports an explicit state machine for integrations that must control baseline, air, and sample acquisitions themselves:

1. [`BASELINE`][run-state-api]
2. [`AIR`][run-state-api]
3. [`SAMPLE`][run-state-api]

Each call to [`run.measure(...)`][run-measure-api] advances this manual workflow by one step. Its third call appends a completed [`Measurement`][measurement-api] to storage; after that, the state returns to `BASELINE`.

## 9. Blank Handling and Recalculation

[`Run`][run-api] derives blank correction automatically once enough blank measurements are available.

Behavior:

- until `nr_of_blanks` completed measurements exist, stored measurements may not yet contain calculated results
- once the configured number of blanks is available, blank correction is calculated
- all stored measurements are recalculated automatically

This makes `Run` suitable for workflows where the blank measurements are collected first and the sample results become available afterwards.

## 10. Persisted Files

[`Run`][run-api] manages two kinds of files:

- the measurement JSON file
- the run state JSON file

The measurement JSON file contains:

- device information
- run parameters
- optional device adjustments
- completed measurements
- calculated results

The run state file contains:

- current run state
- current count
- selected device
- partially collected baseline, air, or sample data
- blank correction, if available
- the measurement filename

## 11. Saving and Loading Run State

Use [`save_state()`][run-savestate-api] to persist the current run state:

```python
run.save_state()
```

Or save to an explicit file:

```python
run.save_state("my-state.json")
```

Resume later with [`Run.load_state(...)`][run-loadstate-api]:

```python
with Run.load_state("my-state.json") as run:
    ...
```

If no explicit state filename is provided, [`Run`][run-api] resolves a default state filename based on the selected device.

This allows workflows such as:

- initialize a run in one process
- continue the run in later CLI invocations or scripts
- recover after application restart

## 12. Checking the Cuvette Holder

Use [`run.check_empty()`][run-checkempty-api]:

```python
empty = run.check_empty()
```

This forwards to the underlying device and returns `True` when the cuvette holder is empty.

## 13. Exporting Data

Export the active measurement file as CSV with [`run.export_as_csv()`][run-exportascsv-api]:

```python
run.export_as_csv()
```

This uses the internally managed measurement filename.

## 14. Blank-Correction Profile Import and Export

Export a blank-correction profile from the run with [`run.export_as_blank_correction_profile(...)`][run-exportblankcorrectionprofile-api]:

```python
run.export_as_blank_correction_profile("blank-correction-profile.json", comment="Batch A")
```

Import a blank-correction profile into the run with [`run.import_blank_correction_profile(...)`][run-importblankcorrectionprofile-api]:

```python
run.import_blank_correction_profile("blank-correction-profile.json")
```

Typical use cases:

- reuse blank correction from a previous blank run
- separate blank preparation from sample processing
- prepare a blank-correction profile for later production workflows

[run-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run
[run-state-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.State
[storage-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.storage.html#hse.evidense.storage.StorageMeasurement
[measurement-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.measurement.html#hse.evidense.measurement.Measurement
[run-measure-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.measure
[run-savestate-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.save_state
[run-loadstate-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.load_state
[run-checkempty-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.check_empty
[run-exportascsv-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.export_as_csv
[run-exportblankcorrectionprofile-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.export_as_blank_correction_profile
[run-importblankcorrectionprofile-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.run.html#hse.evidense.run.Run.import_blank_correction_profile
