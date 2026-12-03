// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: © 2024 HSE AG, <opensource@hseag.com>

#include "evibase.h"
#include "cmdget.h"
#include "cmdset.h"
#include "cmdmeasure.h"
#include "cmdbaseline.h"
#include "cmdselftest.h"
#include "cmdcommand.h"
#include "cmdfwupdate.h"
#include "cmdsave.h"
#include "cmddata.h"
#include "cmdexport.h"
#include "cmdempty.h"
#include "cmdautomeasure.h"
#include "cmdrun.h"
#include "printerror.h"
#include "version.h"
#include <stdio.h>
#include <string.h>

void help(int argcCmd, char **argvCmd)
{
	if(argvCmd == NULL)
	{
            fprintf_s(stdout, "Usage: evidense-cli [OPTIONS] COMMAND [ARGUMENTS]\n");
            fprintf_s(stdout, "Commands:\n");
            fprintf_s(stdout, "  baseline            : starts a baseline measurement and returns the values\n");
            fprintf_s(stdout, "  automeasure         : controls automatic measurements for the active run\n");
            fprintf_s(stdout, "  command COMMAND     : executes a command, e.g., evidense-cli command \"V 0\" returns the value at index 0\n");
            fprintf_s(stdout, "  data                : handles data in a data file\n");
            fprintf_s(stdout, "  empty               : checks if the cuvette guide is empty\n");
            fprintf_s(stdout, "  export              : exports JSON as CSV file\n");
            fprintf_s(stdout, "  fwupdate FILE       : loads new firmware\n");
            fprintf_s(stdout, "  get INDEX           : gets a value from the device\n");
            fprintf_s(stdout, "  help COMMAND        : prints detailed help information\n");
            fprintf_s(stdout, "  measure             : starts a measurement and returns the values\n");
            fprintf_s(stdout, "  run                 : performs a guided workflow\n");
            fprintf_s(stdout, "  save                : saves the last measurement(s)\n");            
            fprintf_s(stdout, "  selftest            : executes an internal selftest\n");
            fprintf_s(stdout, "  set INDEX VALUE     : sets a value in the device\n");
            fprintf_s(stdout, "  version             : returns the version\n");            
            fprintf_s(stdout, "Options:\n");
            fprintf_s(stdout, "  --verbose           : prints debug info\n");
            fprintf_s(stdout, "  --help -h           : shows this help and exits\n");
            fprintf_s(stdout, "  --device            : uses the given device; if omitted the CLI searches for a device\n");
            fprintf_s(stdout, "  --use-checksum      : uses the protocol with a checksum\n");
            fprintf_s(stdout, "\n");
            fprintf_s(stdout, "The command-line tool returns the following exit codes:\n");
            fprintf_s(stdout, "    0: No error.\n");
            fprintf_s(stdout, "    1: Unknown command\n");
            fprintf_s(stdout, "    2: Invalid parameter\n");
            fprintf_s(stdout, "    3: Timeout.\n");
            fprintf_s(stdout, "    4: SREC flash write error\n");
            fprintf_s(stdout, "    5: SREC unsupported type\n");
            fprintf_s(stdout, "    6: SREC invalid CRC\n");
            fprintf_s(stdout, "    7: SREC invalid string\n");
            fprintf_s(stdout, "    8: Levelling failed. Cuvette holder blocked?\n");
            fprintf_s(stdout, "   10: EviDense Module not found\n");
            fprintf_s(stdout, "   50: Unknown command line option\n");
            fprintf_s(stdout, "   51: Response error\n");
            fprintf_s(stdout, "   52: Protocol error\n");
            fprintf_s(stdout, "   53: Unknown command line argument\n");
            fprintf_s(stdout, "   55: Invalid number\n");
            fprintf_s(stdout, "   56: File not found\n");
	}
	else
	{
		if(argcCmd == 2)
		{
			if(strcmp(argvCmd[1], "get") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli get INDEX\n");
                fprintf_s(stdout, "  Gets a value from the device\n");
                fprintf_s(stdout, "INDEX:\n");
                fprintf_s(stdout, "   0: Firmware version\n");
                fprintf_s(stdout, "   1: Serial number\n");
                fprintf_s(stdout, "   3: Production number\n");
                fprintf_s(stdout, "  10: Number of internally stored last measurements\n");
                fprintf_s(stdout, "  23: Maximum current in [uA] for the 230nm LED\n");
                fprintf_s(stdout, "  33: Maximum current in [uA] for the 260nm LED\n");
                fprintf_s(stdout, "  43: Maximum current in [uA] for the 280nm LED\n");
                fprintf_s(stdout, "  53: Maximum current in [uA] for the 340nm LED\n");
			}
			else if(strcmp(argvCmd[1], "set") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli set INDEX VALUE\n");
                fprintf_s(stdout, "  Sets a value in the device\n");
                fprintf_s(stdout, "WARNING:\n");
                fprintf_s(stdout, "  Changing a value can damage the device or lead to incorrect results!\n");
                fprintf_s(stdout, "INDEX:\n");
                fprintf_s(stdout, "   -\n");
			}
			else if(strcmp(argvCmd[1], "save") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli save [OPTIONS] [FILE] [COMMENT]\n");
                fprintf_s(stdout, "  Saves the levelling data and the last measurements in the given file FILE as a JSON file.\n");
                fprintf_s(stdout, "  The optional string COMMENT is added as a comment to the measurement in the JSON file.\n");
                fprintf_s(stdout, "Options:\n");
                fprintf_s(stdout, "  --append      : appends the new data at the end of the file (default).\n");
                fprintf_s(stdout, "  --create      : creates the file and adds the data at the end of the file.\n");
                fprintf_s(stdout, "  --mode-raw         : appends all measurements as single measurements.\n");
                fprintf_s(stdout, "  --mode-measurement : appends all measurements as air-sample pairs (default).\n");
			}
            else if(strcmp(argvCmd[1], "export") == 0)
            {
                fprintf_s(stdout, "Usage: evidense-cli export [OPTIONS] [JSON FILE] [CSV FILE]\n");
                fprintf_s(stdout, "  Exports data from the JSON file to CSV format.\n");
                fprintf_s(stdout, "Options:\n");
                fprintf_s(stdout, "  --delimiter-comma     : uses commas as separators (default).\n");
                fprintf_s(stdout, "  --delimiter-semicolon : uses semicolons as separators.\n");
                fprintf_s(stdout, "  --delimiter-tab       : uses tabs as separators.\n");
                fprintf_s(stdout, "  --mode-raw            : exports single measurements.\n");
                fprintf_s(stdout, "  --mode-measurement    : exports air-sample pairs (default).\n");
            }
			else if(strcmp(argvCmd[1], "data") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli data print FILE\n");
                fprintf_s(stdout, "  Prints the calculated values from file FILE.\n");
                fprintf_s(stdout, "Output:\n");
                fprintf_s(stdout, "  dsDNA ssDNA ssRNA purity_ratio_260/230 purity_ratio_260/280 comment\n");
                fprintf_s(stdout, "\n");
                fprintf_s(stdout, "Usage: evidense-cli data calculate [OPTIONS] FILE\n");
                fprintf_s(stdout, "  Calculates the concentration in the given file and adds the values to the file.\n");
                fprintf_s(stdout, "  To calculate the values, at least the first value must be a blank.\n");
                fprintf_s(stdout, "Options:\n");
                fprintf_s(stdout, "  --blanksStart      : number of blanks from the beginning (default: 1)\n");
                fprintf_s(stdout, "  --blanksEnd        : number of blanks at the end (default: 0)\n");
                fprintf_s(stdout, "  --pathLength       : cuvette path length (default: 1.1)\n");                
			}
            else if(strcmp(argvCmd[1], "run") == 0)
            {
                fprintf_s(stdout, "Usage: evidense-cli run [OPTIONS] init NR_OF_BLANKS\n");
                fprintf_s(stdout, "  Initializes a run.\n");
                fprintf_s(stdout, "  Additional init options:\n");
                fprintf_s(stdout, "    --no_purity_ratio_260_280_correction\n");
                fprintf_s(stdout, "      Disable wavelength-based 260/280 correction.\n");
                fprintf_s(stdout, "    --purity_ratio_260_280_correction\n");
                fprintf_s(stdout, "      Explicitly enable wavelength-based 260/280 correction (default).\n");
                fprintf_s(stdout, "Usage: evidense-cli run [OPTIONS] measure [COMMENT]\n");
                fprintf_s(stdout, "  Executes a measurement.\n");
                fprintf_s(stdout, "Usage: evidense-cli run [OPTIONS] checkempty\n");
                fprintf_s(stdout, "  Checks if the cuvette guide is empty.\n");
                fprintf_s(stdout, "  Returns exit code 0 when the cuvette guide is empty; otherwise, the exit code is non-zero.\n");
                fprintf_s(stdout, "Usage: evidense-cli run [OPTIONS] export\n");
                fprintf_s(stdout, "  Exports the active run data JSON file as a CSV file with the same basename.\n");
                fprintf_s(stdout, "Options:\n");
                fprintf_s(stdout, "  --working-dir=DIR      : working directory (default: .)\n");
                fprintf_s(stdout, "  --file=FILE            : data file\n");
            }

            else if(strcmp(argvCmd[1], "automeasure") == 0)
            {
                fprintf_s(stdout, "Usage: evidense-cli automeasure [OPTIONS] OPERATION\n");
                fprintf_s(stdout, "  Controls automatic measurements for the active run.\n");
                fprintf_s(stdout, "Operations: baseline, start, stop, status, wait, result\n");
                fprintf_s(stdout, "Options:\n");
                fprintf_s(stdout, "  --working-dir DIR      : working directory (default: .)\n");
                fprintf_s(stdout, "  --file FILE            : data file of the active run\n");
                fprintf_s(stdout, "  --timeout-ms MS        : maximum time for wait (default: 60000)\n");
            }
			else if(strcmp(argvCmd[1], "measure") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli measure\n");
                fprintf_s(stdout, "  Measures with all LEDs and prints the values to stdout.\n");
                fprintf_s(stdout, "Usage: evidense-cli measure LAST\n");
                fprintf_s(stdout, "  Retrieves the measurement at index LAST and prints the values to stdout.\n");                
                fprintf_s(stdout, "  The last measurement is at index 0, the second last at index 1.\n");
                fprintf_s(stdout, "Output: all units in [uV]\n");
                fprintf_s(stdout, "  SAMPLE_230 REFERENCE_230 SAMPLE_260 REFERENCE_260 SAMPLE_280 REFERENCE_280 SAMPLE_340 REFERENCE_340\n");
			}
			else if(strcmp(argvCmd[1], "baseline") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli baseline\n");
                fprintf_s(stdout, "  If a levelling is needed, the command levelling is executed before a measurement is started. For this measurement, the cuvette holder must be empty.\n");
                fprintf_s(stdout, "  The firmware has an internal storage for up to ten measurements. The command baseline clears this storage.\n");
                fprintf_s(stdout, "Output: all units in [uV]\n");
                fprintf_s(stdout, "  SAMPLE_230 REFERENCE_230 SAMPLE_260 REFERENCE_260 SAMPLE_280 REFERENCE_280 SAMPLE_340 REFERENCE_340\n");
			}
			else if(strcmp(argvCmd[1], "version") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli version\n");
                fprintf_s(stdout, "  Prints the version of this tool to stdout.\n");
			}
			else if(strcmp(argvCmd[1], "selftest") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli selftest\n");
                fprintf_s(stdout, "  Executes a selftest and prints the result.\n");
                fprintf_s(stdout, "  If the result is not OK, the most common case is that the cuvette guide blocks the optical path.\n");
                fprintf_s(stdout, "  or a cuvette is stuck in the cuvette guide.\n");
			}
			else if(strcmp(argvCmd[1], "fwupdate") == 0)
			{
                fprintf_s(stdout, "Usage: evidense-cli fwupdate SREC_FILE\n");
                fprintf_s(stdout, "  Updates the firmware.\n");
			}
            else if(strcmp(argvCmd[1], "empty") == 0)
            {
                fprintf_s(stdout, "Usage: evidense-cli empty\n");
                fprintf_s(stdout, "  Checks if the cuvette guide is empty.\n");
                fprintf_s(stdout, "  Returns 'Empty' if the cuvette guide is empty; otherwise returns 'Not empty'.\n");
            }
			else if(strcmp(argvCmd[1], "command") == 0)
            {
                fprintf_s(stdout, "Usage: evidense-cli command COMMAND\n");
                fprintf_s(stdout, "  Executes any evidense command. Useful for testing.\n");
			}
            else
			{
                fprintf_s(stdout, "No help for command '%s'\n", argvCmd[1]);
			}
		}
		else
		{
			help(0, NULL);
		}
	}
}

int main(int argc, char *argv[])
{
    Error_t ret = ERROR_EVI_OK;
	int argcCmd = argc;
	char **argvCmd = argv;
	bool options = true;
	int i = 1;
    Evi_t eviDense = {0};

	while (i < argc && options)
	{
		if (strncmp(argv[i], "--", 2) == 0 || strncmp(argv[i], "-", 1) == 0)
		{
			if (strcmp(argv[i], "--verbose") == 0)
			{
                eviDense.verbose = true;
			}
			else if (strcmp(argv[i], "--use-checksum") == 0)
			{
                eviDense.useChecksum = true;
			}
			else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
			{
				help(0, NULL);
                return ERROR_EVI_OK;
			}
			else if ((strcmp(argv[i], "--device") == 0) && (i + 1 < argc))
			{
				i++;
                eviDense.portName = argv[i];
			}
			else
			{
                return printError(ERROR_EVI_UNKOWN_COMMAND_LINE_OPTION, "Unknown option: %s\n", argv[i]);
			}
			i++;
		}
		else
		{
			options = false;
		}
	}

	argcCmd = argc - i;
	argvCmd = argv + i;

	if (argcCmd > 0)
	{
		if (strcmp(argvCmd[0], "get") == 0 && argcCmd == 2)
		{
            return cmdGet(&eviDense, argvCmd[1]);
		}
		else if (strcmp(argvCmd[0], "set") == 0 && argcCmd == 3)
		{
            return cmdSet(&eviDense, argvCmd[1], argvCmd[2]);
		}
		else if (strcmp(argvCmd[0], "measure") == 0)
		{
            return cmdMeasure(&eviDense);
		}
		else if (strcmp(argvCmd[0], "baseline") == 0)
		{
            return cmdBaseline(&eviDense);
		}
		else if (strcmp(argvCmd[0], "version") == 0)
		{
            fprintf(stdout, "%s\n", VERSION_TOOL);
		}
		else if (strcmp(argvCmd[0], "selftest") == 0)
		{
            return cmdSelftest(&eviDense);
		}
		else if (strcmp(argvCmd[0], "fwupdate") == 0 && argcCmd == 2)
		{
            return cmdFwUpdate(&eviDense, argvCmd[1]);
		}
		else if (strcmp(argvCmd[0], "command") == 0 && argcCmd == 2)
		{
            return cmdCommand(&eviDense, argvCmd[1]);
		}
		else if (strcmp(argvCmd[0], "data") == 0)
		{
            return cmdData(&eviDense, argcCmd, argvCmd);
		}
		else if (strcmp(argvCmd[0], "save") == 0)
		{
            return cmdSave(&eviDense, argcCmd, argvCmd);
		}
        else if (strcmp(argvCmd[0], "export") == 0)
        {
            return cmdExport(&eviDense, argcCmd, argvCmd);
        }
        else if (strcmp(argvCmd[0], "empty") == 0)
        {
            return cmdEmpty(&eviDense);
        }
        else if (strcmp(argvCmd[0], "run") == 0)
        {
            return cmdRun(&eviDense, argcCmd, argvCmd);
        }
        else if (strcmp(argvCmd[0], "automeasure") == 0)
        {
            return cmdAutoMeasure(&eviDense, argcCmd, argvCmd);
        }
        else if (strcmp(argvCmd[0], "help") == 0)
		{
			help(argcCmd, argvCmd);
            return ERROR_EVI_OK;
		}
		else
		{
            return printError(ERROR_EVI_UNKOWN_COMMAND_LINE_ARGUMENT, "'%s' is not a evidense command. See 'evidense-cli --help'.", argvCmd[0]);
		}
	}
	else
	{
		help(0, NULL);
	}

	return ret;
}
