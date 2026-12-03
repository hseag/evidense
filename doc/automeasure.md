# Automatic Measurement

Automatic measurement (AutoMeasure) is the firmware-controlled standard
measurement cycle. The liquid-handler workflow is documented in
[Workflow](applications-workflow.md); this page specifies device behaviour,
status values, and advanced firmware configuration.

## Device Sequence and Timing

When AutoMeasure is started, the firmware first checks that the cuvette guide
is empty. If it is not empty, the cycle remains off and returns
`cuvette_guide_is_not_empty`.

For an empty guide, the firmware clears its retained measurement history,
records the retained baseline, and observes the 340 nm detector signal. It
detects an inserted cuvette from a sustained signal change, records the air
measurement immediately, waits for the settling delay, and then records the
sample measurement. It subsequently verifies the optical signal and waits for
the cuvette to be removed.

> **Dispense rate:** Do not dispense faster than 8 µL/s; a faster dispense can
> cause the air measurement to fail.

The firmware retains three measurements for a successful cycle, in this order:
**baseline**, **air**, and **sample**.

| Timing | Default | Meaning |
| --- | ---: | --- |
| Settling delay | 2,000 ms | Delay from confirmed insertion to the automatic sample measurement. |
| Overall timeout | 60,000 ms | Maximum duration of the active cycle. |
| Detector sample period | 20 ms | Period at which the firmware observes the detector signal. |

## Events, Completion, and Recovery

The device reports a progress state and a result. APIs either expose this
status through polling, events, or both. Treat the state as a progress
indicator; a measurement is complete only after the state is `off`.

| State | Meaning | Integrator action |
| --- | --- | --- |
| `on` | The device is ready for, or waiting to detect, a cuvette. | Continue the programmed transfer. |
| `cuvette_insertion_detected` | Insertion was confirmed. | Dispense the liquid and maintain the post-delay. |
| `start_measuring` | The retained air measurement is starting. | Keep the cuvette in place. |
| `done_measuring` | The sample measurement finished; verification and cuvette removal may still be pending. | Remove the cuvette when the liquid-handling step is complete; do not import data yet. |
| `off` | The cycle has terminated. | Evaluate the result code. |

| Result | Meaning | Required action |
| --- | --- | --- |
| `success` | The sample measurement and verification succeeded, and the cuvette was removed. | Import the three retained measurements and calculate/store the result. |
| `timeout_overall` | The cycle did not complete before the overall timeout. | Do not import data; correct the workflow and start a new cycle. |
| `removed_while_waiting` | The cuvette was removed during the settling delay. | Increase or verify the dispense post-delay and start a new cycle. |
| `signal_level_mismatch` | The signal after the measurement differed too much from the pre-measurement signal. | Do not import data; check cuvette positioning and transfer stability. |
| `cuvette_guide_is_not_empty` | A cuvette was present when the cycle was started. | Remove the cuvette and start a new cycle. |
| `stopped` | The host explicitly stopped the cycle. | Start a new cycle when appropriate. |

`done_measuring` is not a successful completion. Wait for `off` with
`success` before importing the retained values.

## Advanced Firmware Configuration

The firmware uses the 340 nm detector signal relative to its current baseline.
Insertion and removal have separate thresholds, creating hysteresis so that
noise does not repeatedly toggle the detected state. A condition must also be
true for a configured number of consecutive samples.

These persistent object-dictionary values are intended for an installation
that understands its optical setup. Do not tune them as part of a normal
liquid-handler method. In particular, keep the insertion threshold below the
removal threshold.

| Index | Name | Default | Purpose |
| ---: | --- | ---: | --- |
| 60 | `AUTOMEASURE_BASELINE_SAMPLE_COUNT` | 12 | Detector samples used to establish the detection baseline. |
| 61 | `AUTOMEASURE_INSERT_THRESHOLD_PERMILLE` | 800 | A signal below this threshold indicates an inserted cuvette. |
| 62 | `AUTOMEASURE_REMOVE_THRESHOLD_PERMILLE` | 950 | A signal above this threshold indicates an empty guide. |
| 63 | `AUTOMEASURE_BASELINE_TRACK_MIN_PERMILLE` | 950 | Lower limit for slow baseline tracking. |
| 64 | `AUTOMEASURE_BASELINE_TRACK_MAX_PERMILLE` | 1050 | Upper limit for slow baseline tracking. |
| 65 | `AUTOMEASURE_SIGNAL_LEVEL_TOLERANCE_PERMILLE` | 50 | Allowed difference between pre- and post-measurement signal (±5%). |
| 66 | `AUTOMEASURE_PERSISTENCE_COUNT` | 2 | Consecutive samples required to confirm insertion or removal. |
| 67 | `AUTOMEASURE_SIGNAL_LEVEL_VERIFY_SAMPLE_COUNT` | 5 | Samples averaged for the post-measurement signal check. |
