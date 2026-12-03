// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: (c) 2024 HSE AG, <opensource@hseag.com>

#include "cmdautomeasure.h"
#include "commonindex.h"
#include "cJSON.h"
#include "dict.h"
#include "helpers.h"
#include "json.h"
#include "printerror.h"
#include "runcontext.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN64) || defined(_WIN32)
#else
#include <unistd.h>
#endif

static const char * autoMeasureProgressName(AutoMeasurementProgress_t progress)
{
    switch(progress)
    {
        case AUTO_MEASUREMENT_PROGRESS_OFF: return "off";
        case AUTO_MEASUREMENT_PROGRESS_ON: return "on";
        case AUTO_MEASUREMENT_PROGRESS_CUVETTE_INSERTION_DETECTED: return "cuvette_insertion_detected";
        case AUTO_MEASUREMENT_PROGRESS_START_MEASURING: return "start_measuring";
        case AUTO_MEASUREMENT_PROGRESS_DONE_MEASURING: return "done_measuring";
        default: return "undefined";
    }
}

static const char * autoMeasureResultName(AutoMeasurementResult_t result)
{
    switch(result)
    {
        case AUTO_MEASUREMENT_RESULT_UNDEFINED: return "undefined";
        case AUTO_MEASUREMENT_RESULT_IN_PROGRESS: return "in_progress";
        case AUTO_MEASUREMENT_RESULT_SUCCESS: return "success";
        case AUTO_MEASUREMENT_RESULT_TIMEOUT_OVERALL: return "timeout_overall";
        case AUTO_MEASUREMENT_RESULT_REMOVED_WHILE_WAITING: return "removed_while_waiting";
        case AUTO_MEASUREMENT_RESULT_STOPPED: return "stopped";
        case AUTO_MEASUREMENT_RESULT_SIGNAL_LEVEL_MISMATCH: return "signal_level_mismatch";
        case AUTO_MEASUREMENT_RESULT_CUVETTE_GUIDE_IS_NOT_EMPTY: return "cuvette_guide_is_not_empty";
        default: return "undefined";
    }
}

static void autoMeasurePrintStatus(const AutoMeasurementStatus_t * status)
{
    cJSON * json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "progress", autoMeasureProgressName(status->progress));
    cJSON_AddNumberToObject(json, "progress_code", status->progress);
    cJSON_AddStringToObject(json, "result", autoMeasureResultName(status->result));
    cJSON_AddNumberToObject(json, "result_code", status->result);
    char * output = cJSON_Print(json);
    fprintf(stdout, "%s\n", output);
    free(output);
    cJSON_Delete(json);
}

static void autoMeasurePrintResults(cJSON * context)
{
    cJSON * data = json_loadFromFile(runContextGetDataFile(context));
    cJSON * results = cJSON_CreateArray();
    if(data != NULL)
    {
        cJSON * measurements = cJSON_GetObjectItem(data, DICT_MEASUREMENTS);
        cJSON * measurement = NULL;
        cJSON_ArrayForEach(measurement, measurements)
        {
            cJSON * result = cJSON_GetObjectItem(measurement, DICT_RESULTS);
            if(result != NULL)
            {
                cJSON_AddItemToArray(results, cJSON_Duplicate(result, true));
            }
        }
        cJSON_Delete(data);
    }
    char * output = cJSON_Print(results);
    fprintf(stdout, "%s\n", output);
    free(output);
    cJSON_Delete(results);
}

static Error_t autoMeasureAddResult(Evi_t * self, cJSON * context)
{
    SingleMeasurement_t sample = {};
    SingleMeasurement_t air = {};
    SingleMeasurement_t baseline = {};
    Error_t ret = eviDenseLastMeasurements(self, 0, &sample);
    if(ret != ERROR_EVI_OK) return ret;
    ret = eviDenseLastMeasurements(self, 1, &air);
    if(ret != ERROR_EVI_OK) return ret;
    ret = eviDenseLastMeasurements(self, 2, &baseline);
    if(ret != ERROR_EVI_OK) return ret;

    char * comment = runContextCreateComment(context);
    runContextAddMeasurement(self, context, &baseline, &air, &sample, comment, true);
    free(comment);
    runContextSetCount(context, runContextGetCount(context) + 1);
    runContextAddLog(context, "automeasure result ret:%i", ret);
    runContextRecalculate(context);
    return ERROR_EVI_OK;
}

static bool autoMeasureParseUnsigned(const char * value, uint32_t * parsed)
{
    char * end = NULL;
    unsigned long number = strtoul(value, &end, 10);
    if(value[0] == '\0' || *end != '\0' || number > UINT32_MAX) return false;
    *parsed = (uint32_t)number;
    return true;
}

Error_t cmdAutoMeasure(Evi_t * self, int argcCmd, char ** argvCmd)
{
    char * filenameState = NULL;
    uint32_t timeoutMs = 60000U;
    const char * operation = NULL;
    Error_t ret = ERROR_EVI_OK;
    cJSON * context = NULL;
    int i = 1;

    while(i < argcCmd && argvCmd[i][0] == '-')
    {
        const char * value = NULL;
        enum { OptionWorkingDirectory, OptionFile, OptionTimeout } option;
        if(strcmp(argvCmd[i], "--working-dir") == 0 || strcmp(argvCmd[i], "--file") == 0 || strcmp(argvCmd[i], "--timeout-ms") == 0)
        {
            if(i + 1 >= argcCmd) { ret = printError(ERROR_EVI_INVALID_PARAMETER, "Missing value for %s\n", argvCmd[i]); goto exit; }
            value = argvCmd[++i];
            option = strcmp(argvCmd[i - 1], "--working-dir") == 0 ? OptionWorkingDirectory
                : strcmp(argvCmd[i - 1], "--file") == 0 ? OptionFile : OptionTimeout;
        }
        else if(strncmp(argvCmd[i], "--working-dir=", 14) == 0) { value = argvCmd[i] + 14; option = OptionWorkingDirectory; }
        else if(strncmp(argvCmd[i], "--file=", 7) == 0) { value = argvCmd[i] + 7; option = OptionFile; }
        else if(strncmp(argvCmd[i], "--timeout-ms=", 13) == 0) { value = argvCmd[i] + 13; option = OptionTimeout; }
        else { ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_OPTION, "Unknown option: %s\n", argvCmd[i]); goto exit; }

        if(option == OptionWorkingDirectory)
        {
            if(chdir(value) != 0) { ret = printError(ERROR_EVI_FILE_IO_ERROR, "Cannot access working directory: %s\n", value); goto exit; }
        }
        else if(option == OptionTimeout && !autoMeasureParseUnsigned(value, &timeoutMs))
        {
            ret = printError(ERROR_EVI_INVALID_NUMBER, "Invalid timeout: %s\n", value);
            goto exit;
        }
        i++;
    }

    if(i != argcCmd - 1) { ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, NULL); goto exit; }
    operation = argvCmd[i];
    char serialNumber[EVI_MAX_LINE_LENGTH] = {};
    filenameState = eviGet(self, INDEX_SERIALNUMBER, serialNumber, sizeof(serialNumber)) == ERROR_EVI_OK
        ? malloc_printf("evidense-SN%s-state.json", serialNumber) : strdup("state.json");
    context = json_loadFromFile(filenameState);
    if(context == NULL || runContextGetDataFile(context)[0] == '\0')
    {
        ret = printError(ERROR_EVI_FILE_NOT_FOUND, "Run state not initialized. Run 'run init' first.\n");
        goto exit;
    }

    AutoMeasurementStatus_t status = {};
    if(strcmp(operation, "baseline") == 0)
    {
        SingleMeasurement_t baseline = {};
        ret = eviDenseBaseline(self, &baseline);
        if(ret == ERROR_EVI_OK) ret = eviDenseAutoMeasureStatus(self, &status);
    }
    else if(strcmp(operation, "start") == 0) ret = eviDenseAutoMeasureStart(self, &status);
    else if(strcmp(operation, "stop") == 0) ret = eviDenseAutoMeasureStop(self, &status);
    else if(strcmp(operation, "status") == 0) ret = eviDenseAutoMeasureStatus(self, &status);
    else if(strcmp(operation, "wait") == 0)
    {
        ret = eviDenseAutoMeasureWaitForCompletion(self, timeoutMs, &status);
        if(ret == ERROR_EVI_OK || ret == ERROR_EVI_TIMEOUT)
        {
            autoMeasurePrintStatus(&status);
            runContextAddLog(context, "automeasure wait ret:%i", ret);
            runContextSave(context, filenameState);
            ret = status.result == AUTO_MEASUREMENT_RESULT_SUCCESS ? ERROR_EVI_OK : ERROR_EVI_UNKNOWN_COMMAND;
            goto exit;
        }
    }
    else if(strcmp(operation, "result") == 0)
    {
        ret = autoMeasureAddResult(self, context);
        if(ret == ERROR_EVI_OK)
        {
            runContextSave(context, filenameState);
            autoMeasurePrintResults(context);
            goto exit;
        }
    }
    else { ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, "Unknown automeasure operation: %s\n", operation); goto exit; }

    if(ret == ERROR_EVI_OK)
    {
        autoMeasurePrintStatus(&status);
        runContextAddLog(context, "automeasure %s ret:%i", operation, ret);
        runContextSave(context, filenameState);
    }
    else printError(ret, NULL);

exit:
    cJSON_Delete(context);
    free(filenameState);
    return ret;
}
