// DX-License-Identifier: MIT
// SPDX-FileCopyrightText: © 2024 HSE AG, <opensource@hseag.com>

#include "cmdrun.h"
#include "cmdsave.h"
#include "commonindex.h"
#include "evidenseindex.h"
#include "cmdexport.h"
#include "cJSON.h"
#include "json.h"
#include "dict.h"
#include "printerror.h"
#include "runcontext.h"
#include "helpers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN64) || defined(_WIN32)
#else
#include <unistd.h>
#endif

typedef struct
{
    char * filename_state;
	char * filename_data;
} Options_t;

typedef enum
{
    StateBaseline    = 0,
    StateAir         = 1,
    StateSample      = 2,
} State_t;

#define DICT_CONTEXT_NROFBLANKS           "nrOfBlanks"
#define DICT_CONTEXT_STATE                "state"
#define DICT_CONTEXT_DATA_FILE            "dataFile"
#define DICT_CONTEXT_DATA                 "data"

#define DICT_CONTEXT_DATA_BASELINE        "baseline"
#define DICT_CONTEXT_DATA_AIR             "air"

static void loggingClear(Evi_t * self)
{
    char line[EVI_MAX_LINE_LENGTH];
    Error_t ret  = ERROR_EVI_OK;
    while(ret == ERROR_EVI_OK)
    {
        ret = eviLogging(self, line, sizeof(line));
    }
}

static cJSON * contextCreate(cJSON * context)
{
    cJSON_Delete(context);
    cJSON * json = cJSON_CreateObject();
    return json;
}

static cJSON * contextLoad(char * filename)
{
    cJSON* json = json_loadFromFile(filename);
    if(json)
    {
        //do nothing
    }
    else
    {
        json  = cJSON_CreateObject();
    }
    return json;
}

static void contextSetNumber(cJSON * context, const char * string, double number)
{
    cJSON * o = cJSON_GetObjectItem(context, string);
    if(o == NULL)
    {
        cJSON_AddItemToObject(context, string, cJSON_CreateNumber(number));
    }
    else
    {
        cJSON_SetNumberValue(o, number);
    }
}

static double contextGetNumber(cJSON * context, const char * string)
{
    cJSON * o = cJSON_GetObjectItem(context, string);
    if(o == NULL)
    {
        return 0.0;
    }
    else
    {
        return cJSON_GetNumberValue(o);
    }
}

static void contextSetString(cJSON * context, const char * string, const char * valueString)
{
    cJSON * o = cJSON_GetObjectItem(context, string);
    if(o == NULL)
    {
        cJSON_AddItemToObject(context, string, cJSON_CreateString(valueString));
    }
    else
    {
        cJSON_SetValuestring(o, valueString);
    }
}

static void contextSetNrOfBlanks(cJSON * context, int nrOfBlanks)
{
    contextSetNumber(context, DICT_CONTEXT_NROFBLANKS, nrOfBlanks);
}

static void contextSetState(cJSON * context, int state)
{
    contextSetNumber(context, DICT_CONTEXT_STATE, state);
}

static int contextGetState(cJSON * context)
{
    return contextGetNumber(context, DICT_CONTEXT_STATE);
}

static void contextSetDataFile(cJSON * context, const char * file)
{
    contextSetString(context, DICT_CONTEXT_DATA_FILE, file);
}

static void contextSetSingleMeasurement(cJSON * context, const char * string, const SingleMeasurement_t * singleMeasurement)
{
    cJSON * oData = cJSON_GetObjectItem(context, DICT_CONTEXT_DATA);
    if(oData == NULL)
    {
        oData = cJSON_CreateObject();
        cJSON_AddItemToObject(context, DICT_CONTEXT_DATA, oData);
    }

    cJSON * oSingleMeasurement = singleMeasurement_toJson(singleMeasurement);

    cJSON * o = cJSON_GetObjectItem(oData, string);
    if(o == NULL)
    {
        o = cJSON_CreateObject();
        cJSON_AddItemToObject(oData, string, o);
        cJSON_AddItemToObject(o, string, oSingleMeasurement);
    }
    else
    {
        cJSON_ReplaceItemInObject(o, string, oSingleMeasurement);
    }
}

static void contextGetSingleMeasurement(cJSON * context, const char * string, SingleMeasurement_t * singleMeasurement)
{
    cJSON * oData = cJSON_GetObjectItem(context, DICT_CONTEXT_DATA);
    if(oData == NULL)
    {
        return;
    }

    cJSON * o = cJSON_GetObjectItem(oData, string);
    if(o == NULL)
    {
        return;
    }

    cJSON * oSingleMeasurement = cJSON_GetObjectItem(o, string);
    singleMeasurement_fromJson(oSingleMeasurement, singleMeasurement);
}

static void dataSetNumber(cJSON * parent, const char * key, double value)
{
    cJSON * item = cJSON_GetObjectItem(parent, key);

    if(item == NULL)
    {
        cJSON_AddItemToObject(parent, key, cJSON_CreateNumber(value));
    }
    else
    {
        cJSON_SetNumberValue(item, value);
    }
}

static Error_t dataInitializeFile(Evi_t * self, const char * file)
{
    cJSON * json = dataLoadJson(self, file, false);

    if(json == NULL)
    {
        return ERROR_EVI_INVALID_PARAMETER;
    }

    json_saveToFile(file, json);
    cJSON_Delete(json);
    return ERROR_EVI_OK;
}

static Error_t dataWriteCenterWavelength280(Evi_t * self, const char * file)
{
    Error_t ret = ERROR_EVI_OK;
    char value[EVI_MAX_LINE_LENGTH] = {};
    cJSON * json = NULL;
    cJSON * adjustments = NULL;
    cJSON * centerWavelengths = NULL;

    ret = eviGet(self, INDEX_LED280NM_CENTER_WAVE_LENGTH, value, sizeof(value));
    if(ret != ERROR_EVI_OK)
    {
        return ret;
    }

    json = dataLoadJson(self, file, false);
    if(json == NULL)
    {
        return ERROR_EVI_INVALID_PARAMETER;
    }

    adjustments = cJSON_GetObjectItem(json, DICT_ADJUSTMENTS);
    if(adjustments == NULL)
    {
        adjustments = cJSON_CreateObject();
        cJSON_AddItemToObject(json, DICT_ADJUSTMENTS, adjustments);
    }

    centerWavelengths = cJSON_GetObjectItem(adjustments, DICT_CENTER_WAVELENGTHS);
    if(centerWavelengths == NULL)
    {
        centerWavelengths = cJSON_CreateObject();
        cJSON_AddItemToObject(adjustments, DICT_CENTER_WAVELENGTHS, centerWavelengths);
    }

    dataSetNumber(centerWavelengths, DICT_280, atof(value) / 1000.0);

    json_saveToFile(file, json);
    cJSON_Delete(json);

    return ERROR_EVI_OK;
}

static Error_t measure(Evi_t* self, cJSON * context, const char * comment)
{
    Error_t ret  = ERROR_EVI_OK;

    switch (contextGetState(context))
    {
        case StateBaseline:
        {
            SingleMeasurement_t baseline = {};
            ret = eviDenseBaseline(self, &baseline);
            if(ret == ERROR_EVI_OK)
            {
                contextSetSingleMeasurement(context, DICT_CONTEXT_DATA_BASELINE, &baseline);
                fprintf(stdout, "%i %i %i %i %i %i %i %i\n", baseline.channel230.sample, baseline.channel230.reference, baseline.channel260.sample, baseline.channel260.reference, baseline.channel280.sample, baseline.channel280.reference, baseline.channel340.sample, baseline.channel340.reference);
            }
            else
            {
                printError(ret, NULL);
            }
            runContextAddLog(context, "measure() baseline ret:%i", ret);
            contextSetState(context, StateAir);
        }
        break;

        case StateAir:
        {
            SingleMeasurement_t air;
            ret = eviDenseMeasure(self, &air);
            if(ret == ERROR_EVI_OK)
            {
                contextSetSingleMeasurement(context, DICT_CONTEXT_DATA_AIR, &air);
                fprintf(stdout, "%i %i %i %i %i %i %i %i\n", air.channel230.sample, air.channel230.reference, air.channel260.sample, air.channel260.reference, air.channel280.sample, air.channel280.reference, air.channel340.sample, air.channel340.reference);
            }
            else
            {
                printError(ret, NULL);
            }
            runContextAddLog(context, "measure() air ret:%i", ret);
            contextSetState(context, StateSample);
        }
        break;

        case StateSample:
        {
            SingleMeasurement_t baseline;
            SingleMeasurement_t air;
            SingleMeasurement_t sample;
            ret = eviDenseMeasure(self, &sample);

            contextGetSingleMeasurement(context, DICT_CONTEXT_DATA_BASELINE, &baseline);
            contextGetSingleMeasurement(context, DICT_CONTEXT_DATA_AIR, &air);
            if(ret == ERROR_EVI_OK)
            {
                char * _comment = NULL;
                if(comment == NULL)
                {
                    _comment = runContextCreateComment(context);
                }

                runContextAddMeasurement(self, context, &baseline, &air, &sample, comment ? comment : _comment, true);

                if(_comment != NULL)
                {
                    free(_comment);
                }

                fprintf(stdout, "%i %i %i %i %i %i %i %i\n", sample.channel230.sample, sample.channel230.reference, sample.channel260.sample, sample.channel260.reference, sample.channel280.sample, sample.channel280.reference, sample.channel340.sample, sample.channel340.reference);
            }
            else
            {
                printError(ret, NULL);
            }
            runContextAddLog(context, "measure() sample ret:%i", ret);
            contextSetState(context, StateBaseline);
            runContextSetCount(context, runContextGetCount(context) + 1);
        }
        break;

        default:
            runContextAddLog(context, "measure() wrong state:%i", contextGetState(context));
            break;
    }

    runContextRecalculate(context);

    return ret;
}
Error_t cmdRun(Evi_t* self, int argcCmd, char** argvCmd)
{
    Error_t ret  = ERROR_EVI_OK;

    Options_t options = { 0 };

    int argcCmdSave = argcCmd;
    char **argvCmdSave = argvCmd;
    bool parsingOptions = true;
    size_t i = 1;

    while (i < argcCmd && parsingOptions)
    {
        if (strncmp(argvCmd[i], "--", 2) == 0 || strncmp(argvCmd[i], "-", 1) == 0)
        {
            #define WORKING_DIR "--working-dir="
			#define FILE_NAME   "--file="
            if (strncmp(argvCmd[i], WORKING_DIR, strlen(WORKING_DIR)) == 0)
            {
                const char * dir = argvCmd[i] + strlen(WORKING_DIR);
                chdir(dir);
            }
			else if (strncmp(argvCmd[i], FILE_NAME, strlen(FILE_NAME)) == 0)
			{
				options.filename_data = strdup(argvCmd[i] + strlen(FILE_NAME));
			}
            else
            {
                ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_OPTION, "Unknown option: %s\n", argvCmd[i]);
                goto exit;
            }
            i++;
        }
        else
        {
            parsingOptions = false;
        }
    }

    if(options.filename_state == NULL)
    {
        Error_t ret = ERROR_EVI_OK;
        char    value[EVI_MAX_LINE_LENGTH];

        ret = eviGet(self, INDEX_SERIALNUMBER, value, sizeof(value));
        if (ret == ERROR_EVI_OK)
        {
            char * file = malloc_printf("evidense-SN%s-state.json", value);
            options.filename_state = file;
        }
        else
        {
            options.filename_state = strdup("state.json");
        }
    }

    argcCmdSave = argcCmd - i;
    argvCmdSave = argvCmd + i;

    {
        cJSON * context = contextLoad(options.filename_state);

        if(argcCmdSave >= 1)
        {
            if(strcmp(argvCmdSave[0], "init") == 0)
            {
                if(argcCmdSave >= 2)
                {
                    char sn[100] = {};
                    bool noPurityRatio260280Correction = false;
                    size_t j = 2;
                    bool purityFlagSeen = false;
                    bool noPurityFlagSeen = false;

                    while(j < argcCmdSave)
                    {
                        if(strcmp(argvCmdSave[j], "--no_purity_ratio_260_280_correction") == 0)
                        {
                            noPurityRatio260280Correction = true;
                            noPurityFlagSeen = true;
                            j++;
                        }
                        else if(strcmp(argvCmdSave[j], "--purity_ratio_260_280_correction") == 0)
                        {
                            noPurityRatio260280Correction = false;
                            purityFlagSeen = true;
                            j++;
                        }
                        else
                        {
                            ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_OPTION, "Unknown option: %s\n", argvCmdSave[j]);
                            goto exit;
                        }
                    }

                    if(purityFlagSeen && noPurityFlagSeen)
                    {
                        ret = printError(ERROR_EVI_INVALID_PARAMETER, "Conflicting options: --purity_ratio_260_280_correction and --no_purity_ratio_260_280_correction\n");
                        goto exit;
                    }

                    context = contextCreate(context);
                    contextSetNrOfBlanks(context, atoi(argvCmdSave[1]));
                    runContextSetCount(context, 0);
                    contextSetState(context, StateBaseline);

                    if(options.filename_data == NULL)
                    {
                        if(eviGet(self, INDEX_SERIALNUMBER, sn, sizeof(sn)) == ERROR_EVI_OK)
                        {
                            char * ts   = malloc_timeStamp(TimeStampTypeFile);
                            char * file = malloc_printf("evidense-SN%s-%s.json", sn, ts);
                            contextSetDataFile(context, file);
                            free(ts);
                            free(file);
                        }
                        else
                        {
                            char * ts   = malloc_timeStamp(TimeStampTypeFile);
                            char * file = malloc_printf("evidense-SN%s-%s.json", "0", ts);
                            contextSetDataFile(context, file);
                            free(ts);
                            free(file);
                        }
                    }
                    else
                    {
                        contextSetDataFile(context, options.filename_data);
                    }

                    ret = dataInitializeFile(self, runContextGetDataFile(context));
                    runContextAddLog(context, "Initialize data file ret:%i", ret);

                    if((ret == ERROR_EVI_OK) && (noPurityRatio260280Correction == false))
                    {
                        ret = dataWriteCenterWavelength280(self, runContextGetDataFile(context));
                        runContextAddLog(context, "Read center wavelength 280 ret:%i", ret);
                    }
                    else
                    {
                        runContextAddLog(context, "Skipped center wavelength 280 correction");
                    }

                    runContextAddLog(context, "Created");
                    loggingClear(self);
                    if(ret == ERROR_EVI_OK)
                    {
                        fprintf_s(stdout, "Run initialized with %i blanks.\n", runContextGetNrOfBlanks(context));
                        fprintf_s(stdout, "State stored in %s.\n", options.filename_state);
                        fprintf_s(stdout, "Data stored in %s.\n", runContextGetDataFile(context));
                    }
                    else
                    {
                        printError(ret, NULL);
                    }
                }
                else
                {
                    ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, NULL);
                }
            }
            else if(strcmp(argvCmdSave[0], "measure") == 0)
            {
                const char * comment = NULL;
                if(argcCmdSave >= 2)
                {
                    comment = argvCmdSave[1];
                }
                measure(self, context, comment);
            }
            else if(strcmp(argvCmdSave[0], "checkempty") == 0)
            {
                bool empty = 0;
                ret = eviDenseIsCuvetteHolderEmpty(self, &empty);
                runContextAddLog(context, "check empty ret:%i empty:%i", ret, empty);
                if(ret == ERROR_EVI_OK)
                {
                    if(empty == 0)
                    {
                        ret = ERROR_EVI_CUVETTE_GUIDE_NOT_EMPTY;
                    }
                }
            }
            else if(strcmp(argvCmdSave[0], "export") == 0)
            {
                ExportOptions_t options = {};
                options.delimiter = ';';
                options.mode      = MODE_MEASUREMENT;
                options.filenameJson = (char*)runContextGetDataFile(context);
                options.filenameCsv  =  malloc_replace_suffix(options.filenameJson, "csv");
                ret = exportData(&options);
                free(options.filenameCsv);
            }
            else
            {
                ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, NULL);
            }
        }
        else
        {
            ret = printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, NULL);
        }

        runContextSave(context, options.filename_state);
        cJSON_Delete(context);
    }

exit:
    free(options.filename_state);
    free(options.filename_data);

    return ret;
}
