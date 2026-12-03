# Python Command Line Interface

## 1. Scope

This chapter documents the Python command line interface.
It complements the low-level Python API documentation.

## 2. Installation and Python Variants

Installation instructions and an overview of the available Python variants are provided in [Python Interfaces](./python.md).

## 3. Overview

The Python CLI provides direct access to common device operations from the command line.
Its implementation is exposed in the generated API docs through the [`hse.evidense.cli`][cli-module-api] module.

Entry points:

```bash
evidense --help
python -m hse.evidense --help
```

## 4. Command Syntax

General syntax:

```bash
python -m hse.evidense [--device SERIAL] [--debug] COMMAND [OPTIONS]
```

Global options:

- `--device SN0010` selects a specific device
- `--debug` prints a full traceback on failure

The currently implemented top-level commands are parsed in [`main()`][cli-main-api]. The current top-level commands are:

- `info`
- `selftest`
- `checkempty`
- `run`
- `blank-correction-profile`
- `automeasure`

## 5. Main Commands

### 5.1 `info`

Reads basic device information and prints:

- serial number
- firmware version

Examples:

```bash
python -m hse.evidense info
python -m hse.evidense --device SN0010 info
python -m hse.evidense info --json
```

### 5.2 `selftest`

Runs the internal device self-test.

Behavior:

- plain text output by default
- JSON output with `--json`
- optional file output with `--file`
- process return code indicates success or failure of the self-test

Examples:

```bash
python -m hse.evidense selftest
python -m hse.evidense selftest --json
python -m hse.evidense selftest --file selftest.txt
```

### 5.3 `checkempty`

Checks whether the cuvette guide is empty.

Current behavior:

- prints `Empty` if empty
- prints `Not empty` otherwise
- exits with status `0` when empty and `1` otherwise

Example:

```bash
python -m hse.evidense checkempty
```

### 5.4 `run`

Manages persisted run state.

Subcommands:

- `init NR_OF_BLANKS`
- `measure [COMMENT]`
- `import-blank-correction-profile PROFILE_FILE`
- `export`

Key options:

- `--working-dir`
- `--file`
- `--no_purity_ratio_260_280_correction True|False` on `run init`

`run measure` is the advanced, manual state-machine operation. It advances from baseline to air to sample; use [`automeasure`](#56-automeasure) for the standard workflow.

`run` uses a saved state file so the workflow can continue across invocations.

To reuse blank correction from a previous run, initialize a run with `0` blank measurements and import a profile before measuring samples:

```bash
python -m hse.evidense run init 0
python -m hse.evidense run import-blank-correction-profile blank-correction-profile.json
```

### 5.5 `blank-correction-profile`

Creates blank-correction profile files.

Subcommand:

- `blank-correction-profile create FILE1 [FILE2]`

With one file argument, the command exports blank correction from the active run to `FILE1`. With two file arguments, it creates a profile from run data in `FILE1` and writes it to `FILE2`.

Examples:

```bash
python -m hse.evidense blank-correction-profile create blank-correction-profile.json
python -m hse.evidense blank-correction-profile create blank-correction-profile.json --comment "Batch A"
python -m hse.evidense blank-correction-profile create run-data.json blank-correction-profile.json
```

### 5.6 `automeasure`

Controls firmware-triggered automatic measurements for the active run. This is the standard measurement workflow; the run must be initialized first.

Operations:

- `baseline`: acquires the baseline required before automatic measurement
- `start`: enables automatic measurement
- `status`: reads the current automatic-measurement status
- `wait`: waits for completion; `--timeout-ms` defaults to `60000`
- `result`: stores the retained automatic measurement and prints newly calculated results
- `stop`: stops automatic measurement

For each blank and sample, confirm that the cuvette guide is empty, acquire a new baseline, and then start AutoMeasure. The liquid handler inserts the empty cuvette, dispenses the liquid, waits for the configured settling delay, and removes the cuvette. `wait` exits successfully only when the terminal result is `success`; call `result` only then.

Example for one blank or sample (repeat the cycle for each blank and sample):

```bash
python -m hse.evidense run --working-dir .\data init 2
# Confirm that the cuvette guide is empty before starting the cycle.
python -m hse.evidense checkempty
python -m hse.evidense automeasure --working-dir .\data baseline
python -m hse.evidense automeasure --working-dir .\data start
# The liquid handler aspirates the blank or sample, picks up and inserts an
# empty cuvette, dispenses the liquid, waits for settling, and removes it.
python -m hse.evidense automeasure --working-dir .\data --timeout-ms 60000 wait
python -m hse.evidense automeasure --working-dir .\data result
```

## 6. Output Formats

The Python CLI supports:

- plain text output to stdout
- JSON output for commands that offer `--json`
- file output for commands such as `selftest --file`
- persisted JSON and CSV files through the `run` workflow
- JSON status and result output from `automeasure`

Logging behavior:

- with `--debug`, errors are shown on stderr with traceback
- otherwise logs are written to `evidense.log` in the working directory

For `run`, `blank-correction-profile`, and `automeasure`, the working directory defaults to the current directory.

## 7. Typical Examples

Query device information:

```bash
python -m hse.evidense --device SN0010 info
```

Run a self-test and print JSON:

```bash
python -m hse.evidense --device SN0010 selftest --json
```

Check whether the cuvette guide is empty:

```bash
python -m hse.evidense --device SN0010 checkempty
```

Execute the standard AutoMeasure workflow via the CLI:

```bash
python -m hse.evidense run --working-dir .\data init 2
# Repeat this check/baseline/start/wait/result cycle for blank 1, blank 2,
# sample 1, and sample 2. The handler performs the physical liquid transfer
# and cuvette motion between start and wait.
python -m hse.evidense checkempty
python -m hse.evidense automeasure --working-dir .\data baseline
python -m hse.evidense automeasure --working-dir .\data start
python -m hse.evidense automeasure --working-dir .\data --timeout-ms 60000 wait
python -m hse.evidense automeasure --working-dir .\data result

# Repeat the preceding five commands for blank 2, sample 1, and sample 2.
python -m hse.evidense run --working-dir .\data export
```

## 8. Relationship to the Low-Level API

The CLI is useful for scripting and operational workflows.
For application integration and explicit measurement handling, use the low-level Python API described in [Python Low-Level API](./python-low-level.md).

[cli-module-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.cli.html
[cli-main-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.cli.html#hse.evidense.cli.main
[main-module-api]: https://hseag.github.io/evidense/pre-release/doc/api/python/hse.evidense.__main__.html
