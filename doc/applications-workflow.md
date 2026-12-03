# Workflow

The eviDense UV Photometer is designed to be integrated into automated liquid handling workflows. The liquid handler handles sample preparation and liquid transfer, while the eviDense UV Photometer performs the optical measurement.

## Typical AutoMeasure Sequence

1. Prepare a microtiter plate containing at least one blank and the samples to be measured.
2. Confirm that the cuvette guide is empty.
3. Acquire the host-side AutoMeasure baseline and start AutoMeasure while the cuvette guide is empty.
4. Aspirate at least 10 uL of blank or sample liquid with a pipette tip.
5. Pick up an eviEtte Micro cuvette from the cuvette rack by inserting the pipette tip far enough to create a secure fit.
6. Move the cuvette to the measurement position and insert it into the cuvette guide. The photometer detects the cuvette and records the air measurement automatically.
7. Dispense the liquid not faster than 8 µL/s into the cuvette and keep the cuvette in the guide for at least the configured settling delay. The photometer records the sample measurement automatically.
8. Remove the cuvette from the guide and discard the cuvette and, if applicable, the pipette tip.
9. Wait until AutoMeasure reports the terminal state `off` with result `success`.
10. Only after `success`, import the retained baseline, air, and sample measurements into the active run and calculate or persist the result. Do not import measurements after any other terminal result.

Repeat the sequence for every blank and sample. The blank is the sample buffer without the analyte. Keep the programmed sequence and the sample identifiers aligned with the physical plate order to ensure that the recorded results remain traceable.

For device timing, the maximum dispense rate, status values, and recovery actions, see the [AutoMeasure Reference](automeasure.md).
