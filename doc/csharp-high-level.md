# C# High-Level API

## 1. Scope

This chapter describes the high-level C# API based on the [`Run`][run-api] class.
It is intended for applications that want a guided measurement workflow instead of manually controlling each low-level step.

## 2. Overview

[`Run`][run-api] wraps the repeated measurement sequence and manages:

- device access
- measurement state
- blank handling
- result recalculation
- persistence of measurement data
- persistence of run state
- blank-correction-profile import and export

Import path:

```csharp
using Hse.EviDense;
```

[`Run`][run-api] is the recommended API when the application wants to execute a standard workflow with minimal boilerplate.

`Run` implements `IDisposable`; use `using` (or `using var`) so that a device created by `Run` is closed reliably. When an existing `Device` is passed through `device`, it remains owned by the caller and is not disposed by `Run`.

## 3. Typical High-Level Example

The following example demonstrates a complete high-level workflow:

```csharp
using System;
using System.Collections.Generic;
using Hse.EviDense;

internal class Program
{
    private static void Main()
    {
        using var run = new Run(nrOfBlanks: 2);

        string[] samples = [ "blank 1", "blank 2", "sample 1", "sample 2" ];

        foreach (string sample in samples)
        {
            if (!run.checkEmpty())
            {
                throw new InvalidOperationException("Cuvette holder must be empty before AutoMeasure starts");
            }

            // Prepare and start one firmware-controlled measurement cycle.
            run.AutoMeasureBaseline();
            AutoMeasurementStatus start = run.AutoMeasureStart();
            if (start.Result != AutoMeasurementResult.IN_PROGRESS)
            {
                throw new InvalidOperationException($"AutoMeasure did not start: {start.Result}");
            }

            // The liquid handler aspirates the current blank or sample, picks up a
            // cuvette, inserts it into the guide, dispenses the liquid, waits for
            // the configured settling delay, and removes the cuvette.
            AutoMeasurementStatus status = run.AutoMeasurementWaitForCompletion(60_000);
            if (status.Result != AutoMeasurementResult.SUCCESS)
            {
                throw new InvalidOperationException($"AutoMeasure failed: {status.Result}");
            }

            List<Results> results = run.AutoMeasurementResult(sample);
        }

        run.ExportAsCsv();
    }
}
```

## 4. When to Use `Run`

Use [`Run`][run-api] when:

- you want a guided measurement workflow
- you want firmware-controlled AutoMeasure as the standard measurement path
- you want automatic blank handling and recalculation
- you want measurement data to be persisted automatically after each step
- you want to resume a run later from saved state

Use the low-level API instead when:

- you need full control over each device command
- you want to manage baseline, air, and sample steps explicitly
- you need custom sequencing beyond the built-in state machine

See also:

- [C# Low-Level API](./csharp-low-level.md)

## 5. Constructor

Create a new run with:

```csharp
using var run = new Run(
    nrOfBlanks: 2);
```

Important constructor arguments:

- `nrOfBlanks`: number of blank measurements used to derive blank correction
- `path`: optional directory for the measurement file
- `filename`: optional measurement JSON file name
- `device`: optional serial number or an already created device object
- `noPurityRatio260280Correction`: set to `true` to disable wavelength-based correction (default: `true`)

Behavior:

- if no filename is given, a timestamped JSON filename is generated
- the [`Run`][run-api] instance creates a [`StorageMeasurement`][storage-measurement-api] internally
- device metadata and run parameters are added automatically by default
- when purity-ratio correction is enabled (`noPurityRatio260280Correction: false`), device settings are read automatically
- if `nrOfBlanks` is `0`, blank correction is not derived from blank measurements and a blank-correction profile can be loaded later with [`run.ImportBlankCorrectionProfile(...)`][run-importblankcorrectionprofile-api]

## 6. Default: Automatic Measurement

Use AutoMeasure for every blank and sample in a standard liquid-handler workflow:

1. confirm that the cuvette guide is empty
2. call `AutoMeasureBaseline()` and `AutoMeasureStart()`
3. insert the empty cuvette, dispense the liquid, and keep the cuvette in the guide for the configured settling delay
4. remove the cuvette and wait for a terminal `SUCCESS` result
5. call `AutoMeasurementResult()` to store the retained measurements and calculate results

The firmware performs the air and sample measurements. Do not call `AutoMeasurementResult()` unless the terminal result is `SUCCESS`.

## 7. Manual Run State Model (Advanced)

[`Run`][run-api] also supports an explicit state machine for integrations that must control baseline, air, and sample acquisitions themselves:

1. [`BASELINE`][run-state-api]
2. [`AIR`][run-state-api]
3. [`SAMPLE`][run-state-api]

Each call to [`run.measure(...)`][run-measure-api] advances this manual workflow by one step. Its third call appends a completed [`Measurement`][measurement-api] to storage; after that, the state returns to `BASELINE`.

## 8. Automatic Measurement API

`AutoMeasureBaseline()` only runs `Device.Baseline()`; it does not start automatic measurement. Call `AutoMeasureStart()` afterwards, before the cuvette enters the guide.

```csharp
run.AutoMeasureBaseline();
run.AutoMeasureStart();

AutoMeasurementStatus status = run.AutoMeasurementWaitForCompletion(60000);
if (status.Result == AutoMeasurementResult.SUCCESS)
{
    List<Results> results = run.AutoMeasurementResult();
}
```

`AutoMeasurementResult()` reads the retained baseline, air, and sample measurements, appends them to the run, calculates results, and persists the measurement file. Call it only after a successful completion. `AutoMeasureStop()` explicitly aborts a pending automatic measurement.

## 9. Blank Handling and Recalculation

[`Run`][run-api] derives blank correction automatically once enough blank measurements are available.

Behavior:

- until `nrOfBlanks` completed measurements exist, stored measurements may not yet contain calculated results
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

The measurement file is written after every successful [`AutoMeasurementResult()`][run-automeasurementresult-api] call. It is also written after each manual [`run.measure(...)`][run-measure-api] step. The run state file is written only when [`SaveState()`][run-savestate-api] is called.

## 11. Saving and Loading Run State

Use [`SaveState()`][run-savestate-api] to persist the current run state:

```csharp
run.SaveState();
```

Or save to an explicit file:

```csharp
run.SaveState("my-state.json");
```

Resume later with [`Run.LoadState(...)`][run-loadstate-api]:

```csharp
using var run = Run.LoadState("my-state.json");
```

If no explicit state filename is provided, [`Run`][run-api] resolves a default state filename based on the selected device.

## 12. Checking the Cuvette Holder

Use [`run.checkEmpty()`][run-checkempty-api]:

```csharp
bool empty = run.checkEmpty();
```

This forwards to the underlying device and returns `true` when the cuvette holder is empty.

## 13. Exporting Data

Export the active measurement file as CSV with [`run.ExportAsCsv()`][run-exportascsv-api]:

```csharp
run.ExportAsCsv();
```

This uses the internally managed measurement filename.

## 14. Blank-Correction Profile Import and Export

Export a blank-correction profile from the run with [`run.ExportAsBlankCorrectionProfile(...)`][run-exportblankcorrectionprofile-api]:

```csharp
run.ExportAsBlankCorrectionProfile("blank-correction-profile.json", "Batch A");
```

Import a blank-correction profile into the run with [`run.ImportBlankCorrectionProfile(...)`][run-importblankcorrectionprofile-api]:

```csharp
run.ImportBlankCorrectionProfile("blank-correction-profile.json");
```

Typical use cases:

- reuse blank correction from a previous blank run
- separate blank preparation from sample processing
- prepare a blank-correction profile for later production workflows

[run-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html
[run-state-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.RunState.html
[storage-measurement-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.StorageMeasurement.html
[measurement-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Measurement.html
[run-measure-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_measure_System_String_
[run-automeasurementresult-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_AutoMeasurementResult_System_String_
[run-savestate-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_SaveState_System_String_
[run-loadstate-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_LoadState_System_String_
[run-checkempty-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_checkEmpty
[run-exportascsv-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_ExportAsCsv
[run-exportblankcorrectionprofile-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_ExportAsBlankCorrectionProfile_System_String_System_String_
[run-importblankcorrectionprofile-api]: https://hseag.github.io/evidense/pre-release/doc/api/csharp/api/Hse.EviDense.Run.html#Hse_EviDense_Run_ImportBlankCorrectionProfile_System_String_
