/**
 * @file args.c
 * @brief Implementation of argument parsing.
 */

#include "args.h"
#include <string.h>

program_args_t args_parse(int argc, char *argv[])
{
	program_args_t args = {.dir_path = NULL};

	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--directory") == 0 && i + 1 < argc)
		{
			args.dir_path = argv[++i];
			break;
		}
	}
	return args;
}
