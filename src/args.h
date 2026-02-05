/**
 * @file args.h
 * @brief Command-line argument parsing.
 */

#ifndef HTTP_SERVER_ARGS_H
#define HTTP_SERVER_ARGS_H

#include "types.h"

/**
 * Parses argv for supported flags (e.g. --directory <path>).
 *
 * @param argc Argument count (from main).
 * @param argv Argument vector (from main).
 * @return Parsed program arguments (dir_path set if --directory was given).
 */
program_args_t args_parse(int argc, char *argv[]);

#endif /* HTTP_SERVER_ARGS_H */
