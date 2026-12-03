// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: (c) 2024 HSE AG, <opensource@hseag.com>

#pragma once

#include "evidense.h"

/** Handles the top-level `automeasure` command for an active run. */
Error_t cmdAutoMeasure(Evi_t * self, int argcCmd, char ** argvCmd);
