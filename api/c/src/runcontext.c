// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: (c) 2024 HSE AG, <opensource@hseag.com>

#include "runcontext.h"
#include "cmdsave.h"
#include "cJSON.h"
#include "dict.h"
#include "helpers.h"
#include "json.h"
#include "measurement.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DICT_CONTEXT_NROFBLANKS "nrOfBlanks"
#define DICT_CONTEXT_DATA_FILE  "dataFile"
#define DICT_CONTEXT_COUNT      "count"
#define DICT_CONTEXT_LOG        "log"
#define DICT_CONTEXT_LOG_TIME   "time"
#define DICT_CONTEXT_LOG_TEXT   "text"

static void runContextSetNumber(cJSON * context, const char * key, double value)
{
    cJSON * item = cJSON_GetObjectItem(context, key);
    if(item == NULL)
    {
        cJSON_AddItemToObject(context, key, cJSON_CreateNumber(value));
    }
    else
    {
        cJSON_SetNumberValue(item, value);
    }
}

static double runContextGetNumber(cJSON * context, const char * key)
{
    cJSON * item = cJSON_GetObjectItem(context, key);
    return item == NULL ? 0.0 : cJSON_GetNumberValue(item);
}

void runContextSave(cJSON * context, const char * filename)
{
    FILE * fout = fopen(filename, "w");
    char * buffer = cJSON_Print(context);

    if(buffer != NULL)
    {
        fwrite(buffer, strlen(buffer), 1, fout);
        free(buffer);
    }
    fclose(fout);
}

void runContextAddLog(cJSON * context, const char * text, ...)
{
    char * timestamp = malloc_timeStamp(TimeStampTypeISO8601);
    va_list args;
    va_start(args, text);
    char * message = malloc_vprintf(text, args);
    va_end(args);

    cJSON * item = cJSON_CreateObject();
    cJSON_AddItemToObject(item, DICT_CONTEXT_LOG_TIME, cJSON_CreateString(timestamp));
    cJSON_AddItemToObject(item, DICT_CONTEXT_LOG_TEXT, cJSON_CreateString(message));

    cJSON * log = cJSON_GetObjectItem(context, DICT_CONTEXT_LOG);
    if(log == NULL)
    {
        log = cJSON_CreateArray();
        cJSON_AddItemToObject(context, DICT_CONTEXT_LOG, log);
    }
    cJSON_AddItemToArray(log, item);
    free(message);
    free(timestamp);
}

void runContextSetCount(cJSON * context, int count)
{
    runContextSetNumber(context, DICT_CONTEXT_COUNT, count);
}

int runContextGetCount(cJSON * context)
{
    return (int)runContextGetNumber(context, DICT_CONTEXT_COUNT);
}

int runContextGetNrOfBlanks(cJSON * context)
{
    return (int)runContextGetNumber(context, DICT_CONTEXT_NROFBLANKS);
}

const char * runContextGetDataFile(cJSON * context)
{
    cJSON * item = cJSON_GetObjectItem(context, DICT_CONTEXT_DATA_FILE);
    return item == NULL ? "" : cJSON_GetStringValue(item);
}

char * runContextCreateComment(cJSON * context)
{
    const int count = runContextGetCount(context);
    const int nrOfBlanks = runContextGetNrOfBlanks(context);
    return count < nrOfBlanks
        ? malloc_printf("Blank #%d", count + 1)
        : malloc_printf("Sample #%d", count - nrOfBlanks + 1);
}

void runContextAddMeasurement(Evi_t * self, cJSON * context, const SingleMeasurement_t * baseline,
    const SingleMeasurement_t * air, const SingleMeasurement_t * sample, const char * comment, bool append)
{
    const char * file = runContextGetDataFile(context);
    cJSON * data = dataLoadJson(self, file, append);
    cJSON * measurements = cJSON_GetObjectItem(data, DICT_MEASUREMENTS);
    cJSON * item = cJSON_CreateObject();
    cJSON_AddItemToObject(item, DICT_BASELINE, singleMeasurement_toJson(baseline));
    cJSON_AddItemToObject(item, DICT_AIR, singleMeasurement_toJson(air));
    cJSON_AddItemToObject(item, DICT_SAMPLE, singleMeasurement_toJson(sample));

    char * timestamp = malloc_timeStamp(TimeStampTypeISO8601);
    cJSON_AddItemToObject(item, DICT_DATE_TIME, cJSON_CreateString(timestamp));
    free(timestamp);

    cJSON * log = cJSON_CreateArray();
    char line[EVI_MAX_LINE_LENGTH];
    Error_t ret = ERROR_EVI_OK;
    while(ret == ERROR_EVI_OK)
    {
        ret = eviLogging(self, line, sizeof(line));
        if(ret == ERROR_EVI_OK)
        {
            cJSON_AddItemToArray(log, cJSON_CreateString(line));
        }
    }
    cJSON_AddItemToObject(item, DICT_LOGGING, log);

    if(comment != NULL)
    {
        cJSON_AddItemToObject(item, DICT_COMMENT, cJSON_CreateString(comment));
    }
    cJSON_AddItemToArray(measurements, item);
    json_saveToFile(file, data);
    cJSON_Delete(data);
}

void runContextRecalculate(cJSON * context)
{
    const char * file = runContextGetDataFile(context);
    cJSON * json = json_loadFromFile(file);
    if(json != NULL)
    {
        cJSON * measurements = cJSON_GetObjectItem(json, DICT_MEASUREMENTS);
        Parameters_t parameters = parametersCreate();
        parametersApplyAdjustmentsFromJson(json, &parameters);
        parameters.blanksStart = runContextGetNrOfBlanks(context);
        parameters.blanksEnd = 0;
        if(measurement_calculate(measurements, &parameters))
        {
            json_saveToFile(file, json);
        }
        cJSON_Delete(json);
    }
}
