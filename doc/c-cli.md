# C Command Line Interface

## 1. Scope

This chapter documents the C command line tool only.
It does not describe a separate low-level C programming API.

## 2. Overview

The C interface is used through the command line executable.
This tool provides access to common device operations without embedding the library in application code.

General syntax:

```text
evidense-cli [OPTIONS] COMMAND [ARGUMENTS]
```

The command line tool is suitable for:

- interactive device inspection
- operational workflows
- scripting
- test and service tasks

The currently documented command set includes:

- `automeasure`
- `baseline`
- `command`
- `data`
- `empty`
- `export`
- `fwupdate`
- `get`
- `help`
- `measure`
- `run`
- `save`
- `selftest`
- `set`
- `version`

## 3. Compilation with CMake

The C command line tool is built with CMake.
The command line project is intended to be compilable on both Windows and Linux.
A compiled version is available in `/c/dist`.

A typical CMake workflow is:

```text
cmake -S <source-dir> -B <build-dir>
cmake --build <build-dir>
cmake --install <build-dir>
```

The exact generator, compiler, build type, install prefix, and dependency setup depend on the target platform and project environment.

## 4. Command Syntax

Global options:

- `--verbose` prints debug information
- `--help` or `-h` prints help
- `--device` selects a specific device
- `--use-checksum` enables protocol mode with checksum

Example:

```text
evidense-cli --device SN0010 selftest
```

## 5. Main Commands

### 5.1 `info`

There is no dedicated `info` command in the current C CLI help.
Equivalent information is usually obtained through:

- `get`
- `version`
- raw access via `command`

### 5.2 `selftest`

Runs the internal self-test.

```text
evidense-cli selftest
```

If the result is not OK, a common reason is a blocked optical path or a stuck cuvette.

### 5.3 `checkempty`

The current C CLI command is named `empty`.

```text
evidense-cli empty
```

It prints:

- `Empty` if the cuvette guide is empty
- `Not empty` otherwise

### 5.4 `run`

The C CLI workflow is used through the `run` command.

Syntax:

```text
evidense-cli run [--working-dir=DIR] [--file=FILE] init NR_OF_BLANKS [INIT_OPTIONS]
evidense-cli run [--working-dir=DIR] [--file=FILE] measure [COMMENT]
evidense-cli run [--working-dir=DIR] [--file=FILE] checkempty
evidense-cli run [--working-dir=DIR] [--file=FILE] export
```

`run init` creates the run-state file and the measurement JSON file. Its optional correction flags are:

- `--no_purity_ratio_260_280_correction`
  Disables writing the device-specific 280 nm center wavelength into the run data file.
  The 260/280 purity correction is skipped.
- `--purity_ratio_260_280_correction`
  Explicitly enables wavelength-based 260/280 correction.

The correction is enabled by default. Supplying both correction flags is an error.

`run measure` advances the manual state machine from baseline to air to sample. The optional comment is stored with the completed sample measurement. It is an advanced alternative; use [`automeasure`](#510-automeasure) for the standard workflow. `run checkempty` returns exit code `0` when the cuvette guide is empty; otherwise it returns a non-zero exit code. `run export` exports the active run JSON as a semicolon-delimited CSV file with the same basename.

### 5.5 `baseline`

```text
evidense-cli baseline
```

Behavior:

- expects an empty cuvette guide
- performs levelling if required
- clears the device's internal measurement storage
- prints the baseline measurement values

### 5.6 `measure`

```text
evidense-cli measure
```

Behavior:

- starts a measurement and prints the values

The printed values are:

- sample and reference values for 230 nm
- sample and reference values for 260 nm
- sample and reference values for 280 nm
- sample and reference values for 340 nm

### 5.7 `save`

```text
evidense-cli save [OPTIONS] FILE [COMMENT]
```

This stores levelling data and the last measurements in a JSON file.

Relevant options:

- `--append`
- `--create`
- `--mode-raw`
- `--mode-measurement`

`--append` and `--mode-measurement` are the defaults. In measurement mode, the device's retained baseline, air, and sample measurements are saved as one measurement when available.

### 5.8 `export`

```text
evidense-cli export [OPTIONS] JSON_FILE CSV_FILE
```

This exports JSON data to CSV.

Relevant options:

- `--delimiter-comma`
- `--delimiter-semicolon`
- `--delimiter-tab`
- `--mode-raw`
- `--mode-measurement`

### 5.9 `data`

Subcommands documented in the current help:

- `evidense-cli data print FILE`
- `evidense-cli data calculate [OPTIONS] FILE`

`data calculate` adds calculated concentration values to the JSON file.

### 5.10 `automeasure`

`automeasure` controls automatic measurements for a run that was initialized with `run init`. It is the standard measurement workflow.

```text
evidense-cli automeasure [OPTIONS] baseline
evidense-cli automeasure [OPTIONS] start
evidense-cli automeasure [OPTIONS] stop
evidense-cli automeasure [OPTIONS] status
evidense-cli automeasure [OPTIONS] wait
evidense-cli automeasure [OPTIONS] result
```

Relevant options:

- `--working-dir DIR` or `--working-dir=DIR`: directory containing the run-state file
- `--timeout-ms MS` or `--timeout-ms=MS`: maximum wait time, default `60000` ms

For every blank and sample, confirm that the cuvette guide is empty, run `baseline` and `start`, and then let the liquid handler insert the empty cuvette, dispense the liquid, wait for the configured settling delay, and remove the cuvette. Run `result` only after `wait` reports `success`.

Typical sequence for one blank or sample:

1. `evidense-cli run init 2` (once, before the first cycle)
2. `evidense-cli run checkempty`
3. `evidense-cli automeasure baseline`
4. `evidense-cli automeasure start`
5. Perform the physical liquid transfer and cuvette motion.
6. `evidense-cli automeasure wait`
7. After a `success` result, `evidense-cli automeasure result`

`baseline`, `start`, `stop`, `status`, and `wait` print a JSON status object. `wait` exits successfully only when the terminal result is `success`. `result` reads the three retained device measurements, appends the completed measurement to the active run, recalculates results, and prints the calculated results as JSON.

## 6. Output Formats

The C CLI uses:

- plain text output for ordinary measurement and status commands
- JSON files for persisted measurement data
- CSV files for exported measurement data

`automeasure` status operations use JSON output. The `baseline` and `measure` commands print eight integer values in this order: sample and reference values for 230, 260, 280, and 340 nm.

The `save` command produces JSON output files.
The `export` command produces CSV output files.

## 7. Files Produced by the Tool

Typical generated files:

- measurement JSON files created by `save`
- calculated JSON files updated by `data calculate`
- CSV files created by `export`

## 8. Typical Examples

Run a self-test:

```text
evidense-cli selftest
```

Check the cuvette guide state:

```text
evidense-cli empty
```

Query a device value:

```text
evidense-cli get 0
```

Perform the standard AutoMeasure sequence:

```text
evidense-cli run init 2
# Repeat this cycle for blank 1, blank 2, sample 1, and sample 2.
evidense-cli run checkempty
evidense-cli automeasure baseline
evidense-cli automeasure start
# The liquid handler aspirates the liquid, picks up and inserts an empty
# cuvette, dispenses the liquid, waits for settling, and removes the cuvette.
evidense-cli automeasure wait
evidense-cli automeasure result

# Repeat the preceding five commands for blank 2, sample 1, and sample 2.

evidense-cli run export
```

## 9. Limitations

This chapter is intentionally limited to the command line workflow for C.
