// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: © 2024 HSE AG, <opensource@hseag.com>

#pragma once

#include "common/evibase.h"
#include "common/commonerror.h"
#include "singlemeasurement.h"

/**
 * @struct Levelling_t
 * @brief Represents the levelling data for fluorescence measurements.
 *
 * This structure stores levelling results, current levels, and amplification values
 * for both sample and reference channels.
 */
typedef struct
{
    uint32_t result; /**< The result of the levelling process. */
    uint32_t current; /**< The current level during levelling. */
    uint32_t amplificationSample; /**< Amplification value for the sample channel. */
    uint32_t amplificationReference; /**< Amplification value for the reference channel. */
} Levelling_t;

/**
 * @enum SetupResult_t
 * @brief Represents possible results from a setup process.
 */
typedef enum
{
    SETUPRESULT_OK = 0, /**< Setup completed successfully. */
    SETUPRESULT_AMPLIFICATION_NOT_FOUND = 1, /**< Amplification level could not be determined. */
    SETUPRESULT_REFERENCE_CHANNEL_TOOH_IGH = 2, /**< Reference channel value is too high. */
    SETUPRESULT_SAMPLE_CHANNEL_TOO_HIGH = 3 /**< Sample channel value is too high. */
} SetupResult_t;

/**
 * @enum ErrorEviDense_t
 * @brief Represents error codes related to Evi dense measurements.
 */
typedef enum
{
    ERROR_EVI_LEVELLING_FAILED = ERROR_EVI_USER /**< Levelling process failed. */
} ErrorEviDense_t;

/** @brief Progress markers reported by the automatic measurement controller. */
typedef enum
{
    AUTO_MEASUREMENT_PROGRESS_OFF = 0,
    AUTO_MEASUREMENT_PROGRESS_ON = 1,
    AUTO_MEASUREMENT_PROGRESS_CUVETTE_INSERTION_DETECTED = 2,
    AUTO_MEASUREMENT_PROGRESS_START_MEASURING = 3,
    AUTO_MEASUREMENT_PROGRESS_DONE_MEASURING = 4,
} AutoMeasurementProgress_t;

/** @brief Results reported by the automatic measurement controller. */
typedef enum
{
    AUTO_MEASUREMENT_RESULT_UNDEFINED = 0,
    AUTO_MEASUREMENT_RESULT_IN_PROGRESS = 1,
    AUTO_MEASUREMENT_RESULT_SUCCESS = 2,
    AUTO_MEASUREMENT_RESULT_TIMEOUT_OVERALL = 3,
    AUTO_MEASUREMENT_RESULT_REMOVED_WHILE_WAITING = 4,
    AUTO_MEASUREMENT_RESULT_STOPPED = 5,
    AUTO_MEASUREMENT_RESULT_SIGNAL_LEVEL_MISMATCH = 6,
    AUTO_MEASUREMENT_RESULT_CUVETTE_GUIDE_IS_NOT_EMPTY = 7,
} AutoMeasurementResult_t;

/** @brief Current progress marker and result of an automatic measurement. */
typedef struct
{
    AutoMeasurementProgress_t progress;
    AutoMeasurementResult_t result;
} AutoMeasurementStatus_t;

/** @name Self-Test Flags
 *  @brief Bit flags for the fluorescence self-test components.
 *  @{
 */
#define SELFTEST_ILED_230      0x00000001 /**< Self-test flag for ILED at 230 nm. */
#define SELFTEST_ILED_260      0x00000002 /**< Self-test flag for ILED at 260 nm. */
#define SELFTEST_ILED_280      0x00000004 /**< Self-test flag for ILED at 280 nm. */
#define SELFTEST_ILED_340      0x00000008 /**< Self-test flag for ILED at 340 nm. */
#define SELFTEST_SAMPLE_230    0x00000010 /**< Self-test flag for sample at 230 nm. */
#define SELFTEST_SAMPLE_260    0x00000020 /**< Self-test flag for sample at 260 nm. */
#define SELFTEST_SAMPLE_280    0x00000040 /**< Self-test flag for sample at 280 nm. */
#define SELFTEST_SAMPLE_340    0x00000080 /**< Self-test flag for sample at 340 nm. */
#define SELFTEST_REFERENCE_230 0x00000100 /**< Self-test flag for reference at 230 nm. */
#define SELFTEST_REFERENCE_260 0x00000200 /**< Self-test flag for reference at 260 nm. */
#define SELFTEST_REFERENCE_280 0x00000400 /**< Self-test flag for reference at 280 nm. */
#define SELFTEST_REFERENCE_340 0x00000800 /**< Self-test flag for reference at 340 nm. */
#define SELFTEST_REFERENCE     0x00001000 /**< Self-test flag for reference measurements. */
#define SELFTEST_SAMPLE        0x00002000 /**< Self-test flag for sample measurements. */
/** @} */

/**
 * @brief Performs a dense fluorescence measurement and stores the result.
 *
 * @param self Pointer to the Evi_t structure.
 * @param measurement Pointer to a SingleMeasurement_t structure to store the measurement result.
 * @return An error code indicating the result of the operation.
 */
DLLEXPORT Error_t eviDenseMeasure(Evi_t *self, SingleMeasurement_t * measurement);

/**
 * @brief Performs a baseline dense fluorescence measurement.
 *
 * @param self Pointer to the Evi_t structure.
 * @param measurement Pointer to a SingleMeasurement_t structure to store the baseline measurement.
 * @return An error code indicating the result of the operation.
 */
DLLEXPORT Error_t eviDenseBaseline(Evi_t *self, SingleMeasurement_t * measurement);

/**
 * @brief Starts automatic measurement with the standard timing values and events disabled.
 *
 * The C transport opens a connection for every command and therefore does not
 * dispatch asynchronous protocol events. Use
 * eviDenseAutoMeasureStartWithOptions() to enable events when the caller owns
 * an event-capable transport.
 *
 * @param self Pointer to the device instance.
 * @param status Receives the status returned by the firmware.
 * @return Error code describing the command outcome.
 */
DLLEXPORT Error_t eviDenseAutoMeasureStart(Evi_t *self, AutoMeasurementStatus_t *status);

/**
 * @brief Starts automatic measurement with explicit timing and event reporting.
 *
 * @param self Pointer to the device instance.
 * @param waitBeforeMeasurementMs Delay after insertion detection, in milliseconds.
 * @param autoOffTimeoutMs Maximum duration of the measurement cycle, in milliseconds.
 * @param eventsEnabled Whether the firmware emits asynchronous ``* U`` progress events.
 * @param status Receives the status returned by the firmware.
 * @return Error code describing the command outcome.
 */
DLLEXPORT Error_t eviDenseAutoMeasureStartWithOptions(
    Evi_t *self,
    uint32_t waitBeforeMeasurementMs,
    uint32_t autoOffTimeoutMs,
    bool eventsEnabled,
    AutoMeasurementStatus_t *status);

/**
 * @brief Stops automatic measurement.
 *
 * @param self Pointer to the device instance.
 * @param status Receives the status returned by the firmware.
 * @return Error code describing the command outcome.
 */
DLLEXPORT Error_t eviDenseAutoMeasureStop(Evi_t *self, AutoMeasurementStatus_t *status);

/**
 * @brief Reads the current automatic measurement status.
 *
 * @param self Pointer to the device instance.
 * @param status Receives the status returned by the firmware.
 * @return Error code describing the command outcome.
 */
DLLEXPORT Error_t eviDenseAutoMeasureStatus(Evi_t *self, AutoMeasurementStatus_t *status);

/**
 * @brief Polls automatic-measurement status until the controller is off.
 *
 * The function returns ERROR_EVI_TIMEOUT when @p timeoutMs elapses while the
 * automatic measurement is still running. In that case @p status contains the
 * most recently received status.
 *
 * @param self Pointer to the device instance.
 * @param timeoutMs Maximum time to wait, in milliseconds.
 * @param status Receives the final or most recently received status.
 * @return Error code describing the polling outcome.
 */
DLLEXPORT Error_t eviDenseAutoMeasureWaitForCompletion(
    Evi_t *self,
    uint32_t timeoutMs,
    AutoMeasurementStatus_t *status);

/**
 * @brief Performs the levelling process for dense fluorescence measurements.
 *
 * @param self Pointer to the Evi_t structure.
 * @param levelling230 Pointer to a Levelling_t structure for 230 nm levelling results.
 * @param levelling260 Pointer to a Levelling_t structure for 260 nm levelling results.
 * @param levelling280 Pointer to a Levelling_t structure for 280 nm levelling results.
 * @param levelling340 Pointer to a Levelling_t structure for 340 nm levelling results.
 * @return An error code indicating the result of the operation.
 */
DLLEXPORT Error_t eviDenseLevelling(Evi_t *self, Levelling_t *levelling230, Levelling_t *levelling260, Levelling_t *levelling280, Levelling_t *levelling340);

/**
 * @brief Retrieves the last recorded dense fluorescence measurements.
 *
 * @param self Pointer to the Evi_t structure.
 * @param last The number of previous measurements to retrieve.
 * @param measurement Pointer to a SingleMeasurement_t structure to store the measurement data.
 * @return An error code indicating the result of the operation.
 */
DLLEXPORT Error_t eviDenseLastMeasurements(Evi_t *self, uint32_t last, SingleMeasurement_t * measurement);

/**
 * @brief Retrieves the last levelling results for fluorescence measurements.
 *
 * @param self Pointer to the Evi_t structure.
 * @param levelling230 Pointer to a Levelling_t structure for the last levelling at 230 nm.
 * @param levelling260 Pointer to a Levelling_t structure for the last levelling at 260 nm.
 * @param levelling280 Pointer to a Levelling_t structure for the last levelling at 280 nm.
 * @param levelling340 Pointer to a Levelling_t structure for the last levelling at 340 nm.
 * @return An error code indicating the result of the operation.
 */
DLLEXPORT Error_t eviDenseLastLevelling(Evi_t *self, Levelling_t *levelling230, Levelling_t *levelling260, Levelling_t *levelling280, Levelling_t *levelling340);

/**
 * @brief Checks whether the cuvette holder is empty.
 *
 * @param self Pointer to the Evi_t structure.
 * @param empty Pointer to a boolean value that will be set to true if empty, false otherwise.
 * @return An error code indicating the result of the check.
 */
DLLEXPORT Error_t eviDenseIsCuvetteHolderEmpty(Evi_t * self, bool * empty);
