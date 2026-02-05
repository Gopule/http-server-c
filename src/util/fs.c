/**
 * @file fs.c
 * @brief Implementation of filesystem helpers.
 */

#include "../config.h"
#include "util/fs.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

void fs_mkdir_p(const char *path, mode_t mode)
{
	char dir_path[BUFFER_SIZE];
	char *p = NULL;

	snprintf(dir_path, sizeof(dir_path), "%s", path);
	size_t len = strlen(dir_path);

	if (len > 0 && dir_path[len - 1] == '/')
		dir_path[--len] = '\0';

	for (p = dir_path + 1; *p; p++)
	{
		if (*p == '/')
		{
			*p = '\0';
			mkdir(dir_path, mode);
			*p = '/';
		}
	}
	mkdir(dir_path, mode);
}
