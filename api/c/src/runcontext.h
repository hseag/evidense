// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: (c) 2024 HSE AG, <opensource@hseag.com>

#pragma once

#include "evidense.h"

typedef struct cJSON cJSON;

void runContextSave(cJSON * context, const char * filename);
void runContextAddLog(cJSON * context, const char * text, ...);
void runContextSetCount(cJSON * context, int count);
int runContextGetCount(cJSON * context);
int runContextGetNrOfBlanks(cJSON * context);
const char * runContextGetDataFile(cJSON * context);
char * runContextCreateComment(cJSON * context);
void runContextAddMeasurement(Evi_t * self, cJSON * context, const SingleMeasurement_t * baseline,
    const SingleMeasurement_t * air, const SingleMeasurement_t * sample, const char * comment, bool append);
void runContextRecalculate(cJSON * context);
