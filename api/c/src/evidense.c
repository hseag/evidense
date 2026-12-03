// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: © 2024 HSE AG, <opensource@hseag.com>

#include "evidense.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN64) || defined(_WIN32)
static uint64_t autoMeasureNowMs(void)
{
    return GetTickCount64();
}

static void autoMeasureSleepMs(uint32_t durationMs)
{
    Sleep(durationMs);
}
#else
#include <sys/select.h>
#include <sys/time.h>

static uint64_t autoMeasureNowMs(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return (uint64_t)now.tv_sec * 1000U + (uint64_t)now.tv_usec / 1000U;
}

static void autoMeasureSleepMs(uint32_t durationMs)
{
    struct timeval delay = {
        .tv_sec = durationMs / 1000U,
        .tv_usec = (durationMs % 1000U) * 1000U,
    };
    select(0, NULL, NULL, NULL, &delay);
}
#endif

#define AUTO_MEASUREMENT_POLL_INTERVAL_MS 50U

typedef struct
{
    SingleMeasurement_t * measurement;
} UserMeasurement;


typedef struct
{
    Levelling_t * levelling230;
    Levelling_t * levelling260;
    Levelling_t * levelling280;
    Levelling_t * levelling340;
} UserLevelling;

typedef struct
{
    AutoMeasurementStatus_t * status;
} UserAutoMeasurementStatus;

static Error_t eviDenseAutoMeasureStatus_(EvieResponse_t *response, void *user)
{
    UserAutoMeasurementStatus *u = (UserAutoMeasurementStatus *)user;
    if(response->argc != 3 || strcmp(response->argv[0], "U") != 0)
    {
        return ERROR_EVI_PROTOCOL_ERROR;
    }

    u->status->progress = (AutoMeasurementProgress_t)atoi(response->argv[1]);
    u->status->result = (AutoMeasurementResult_t)atoi(response->argv[2]);
    return ERROR_EVI_OK;
}

Error_t eviDenseMeasure_(EvieResponse_t *response, void *user)
{
    UserMeasurement *u = (UserMeasurement *)user;
    if (response->argc == 9)
    {
        u->measurement->channel230.sample    = atoi(response->argv[1]);
        u->measurement->channel230.reference = atoi(response->argv[2]);
        u->measurement->channel260.sample    = atoi(response->argv[3]);
        u->measurement->channel260.reference = atoi(response->argv[4]);
        u->measurement->channel280.sample    = atoi(response->argv[5]);
        u->measurement->channel280.reference = atoi(response->argv[6]);
        u->measurement->channel340.sample    = atoi(response->argv[7]);
        u->measurement->channel340.reference = atoi(response->argv[8]);
        return ERROR_EVI_OK;
    }
    else
    {
        return ERROR_EVI_PROTOCOL_ERROR;
    }
}

Error_t eviDenseMeasure(Evi_t * self, SingleMeasurement_t * measurement)
{
    UserMeasurement user = {.measurement = measurement};
    return eviExecute(self, "M", eviDenseMeasure_, &user);
}

Error_t eviDenseLastMeasurements(Evi_t * self, uint32_t last, SingleMeasurement_t * measurement)
{
    UserMeasurement user = {.measurement = measurement};
    char cmd[EVI_MAX_LINE_LENGTH];
    sprintf_s(cmd, sizeof(cmd), "M %i", last);
    return eviExecute(self, cmd, eviDenseMeasure_, &user);
}

Error_t eviDenseLevelling_(EvieResponse_t *response, void *user)
{
    UserLevelling *u = (UserLevelling *)user;
    if (response->argc == 17)
    {
        u->levelling230->result                 = atoi(response->argv[1]);
        u->levelling230->current                = atoi(response->argv[2]);
        u->levelling230->amplificationSample    = atoi(response->argv[3]);
        u->levelling230->amplificationReference = atoi(response->argv[4]);

        u->levelling260->result                 = atoi(response->argv[5]);
        u->levelling260->current                = atoi(response->argv[6]);
        u->levelling260->amplificationSample    = atoi(response->argv[7]);
        u->levelling260->amplificationReference = atoi(response->argv[8]);

        u->levelling280->result                 = atoi(response->argv[9]);
        u->levelling280->current                = atoi(response->argv[10]);
        u->levelling280->amplificationSample    = atoi(response->argv[11]);
        u->levelling280->amplificationReference = atoi(response->argv[12]);

        u->levelling340->result                 = atoi(response->argv[13]);
        u->levelling340->current                = atoi(response->argv[14]);
        u->levelling340->amplificationSample    = atoi(response->argv[15]);
        u->levelling340->amplificationReference = atoi(response->argv[16]);

        return ERROR_EVI_OK;
    }
    else
    {
        return ERROR_EVI_PROTOCOL_ERROR;
    }
}

Error_t eviDenseLevelling(Evi_t * self, Levelling_t * levelling230, Levelling_t * levelling260, Levelling_t * levelling280, Levelling_t * levelling340)
{
    UserLevelling user = {levelling230 = levelling230, levelling260 = levelling260, levelling280 = levelling280, levelling340 = levelling340};
    return eviExecute(self, "C", eviDenseLevelling_, &user);
}

Error_t eviDenseLastLevelling(Evi_t * self, Levelling_t * levelling230, Levelling_t * levelling260, Levelling_t * levelling280, Levelling_t * levelling340)
{
    UserLevelling user = {levelling230 = levelling230, levelling260 = levelling260, levelling280 = levelling280, levelling340 = levelling340};
    return eviExecute(self, "C 0", eviDenseLevelling_, &user);
}

Error_t eviDenseBaseline_(EvieResponse_t *response, void *user)
{
    UserMeasurement *u = (UserMeasurement *)user;
    if (response->argc == 9)
    {
        u->measurement->channel230.sample    = atoi(response->argv[1]);
        u->measurement->channel230.reference = atoi(response->argv[2]);
        u->measurement->channel260.sample    = atoi(response->argv[3]);
        u->measurement->channel260.reference = atoi(response->argv[4]);
        u->measurement->channel280.sample    = atoi(response->argv[5]);
        u->measurement->channel280.reference = atoi(response->argv[6]);
        u->measurement->channel340.sample    = atoi(response->argv[7]);
        u->measurement->channel340.reference = atoi(response->argv[8]);
        return ERROR_EVI_OK;
    }
    else
    {
        return ERROR_EVI_PROTOCOL_ERROR;
    }
}

Error_t eviDenseBaseline(Evi_t * self, SingleMeasurement_t * measurement)
{
    UserMeasurement user = {.measurement = measurement};
    return eviExecute(self, "G", eviDenseBaseline_, &user);
}

Error_t eviDenseAutoMeasureStart(Evi_t *self, AutoMeasurementStatus_t *status)
{
    return eviDenseAutoMeasureStartWithOptions(self, 2000U, 60000U, false, status);
}

Error_t eviDenseAutoMeasureStartWithOptions(
    Evi_t *self,
    uint32_t waitBeforeMeasurementMs,
    uint32_t autoOffTimeoutMs,
    bool eventsEnabled,
    AutoMeasurementStatus_t *status)
{
    char cmd[EVI_MAX_LINE_LENGTH];
    UserAutoMeasurementStatus user = {.status = status};
    sprintf_s(
        cmd,
        sizeof(cmd),
        "U 1 %u %u %u",
        waitBeforeMeasurementMs,
        autoOffTimeoutMs,
        eventsEnabled ? 1U : 0U);
    return eviExecute(self, cmd, eviDenseAutoMeasureStatus_, &user);
}

Error_t eviDenseAutoMeasureStop(Evi_t *self, AutoMeasurementStatus_t *status)
{
    UserAutoMeasurementStatus user = {.status = status};
    return eviExecute(self, "U 0", eviDenseAutoMeasureStatus_, &user);
}

Error_t eviDenseAutoMeasureStatus(Evi_t *self, AutoMeasurementStatus_t *status)
{
    UserAutoMeasurementStatus user = {.status = status};
    return eviExecute(self, "U", eviDenseAutoMeasureStatus_, &user);
}

Error_t eviDenseAutoMeasureWaitForCompletion(
    Evi_t *self,
    uint32_t timeoutMs,
    AutoMeasurementStatus_t *status)
{
    const uint64_t startMs = autoMeasureNowMs();

    for(;;)
    {
        Error_t ret = eviDenseAutoMeasureStatus(self, status);
        if(ret != ERROR_EVI_OK)
        {
            return ret;
        }

        if(status->progress == AUTO_MEASUREMENT_PROGRESS_OFF)
        {
            return ERROR_EVI_OK;
        }

        const uint64_t elapsedMs = autoMeasureNowMs() - startMs;
        if(elapsedMs >= timeoutMs)
        {
            return ERROR_EVI_TIMEOUT;
        }

        const uint64_t remainingMs = timeoutMs - elapsedMs;
        const uint32_t delayMs = remainingMs < AUTO_MEASUREMENT_POLL_INTERVAL_MS
            ? (uint32_t)remainingMs
            : AUTO_MEASUREMENT_POLL_INTERVAL_MS;
        autoMeasureSleepMs(delayMs);
    }
}

typedef struct
{
    bool * empty;
} UserEmpty;

Error_t eviDenseIsCuvetteHolderEmpty_(EvieResponse_t *response, void *user)
{
    UserEmpty *u = (UserEmpty *)user;
    if (response->argc >= 2)
    {
        (*u->empty) = atoi(response->argv[1]);
        return ERROR_EVI_OK;
    }
    else
    {
        return ERROR_EVI_PROTOCOL_ERROR;
    }
}

Error_t eviDenseIsCuvetteHolderEmpty(Evi_t * self, bool * empty)
{
    UserEmpty user = {empty = empty};
    return eviExecute(self, "X", eviDenseIsCuvetteHolderEmpty_, &user);
}
