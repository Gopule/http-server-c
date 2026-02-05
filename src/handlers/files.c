/**
 * @file files.c
 * @brief GET/POST /files/<filename> handler.
 */

#include "../config.h"
#include "../http/request.h"
#include "../http/response.h"
#include "../types.h"
#include "../util/fs.h"
#include "handlers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static bool get_file(const char *request, const char *filename, const char *dir_path, int fd)
{
	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "rb");
	if (!file)
	{
		fprintf(stderr, "Failed to open file: %s\n", file_path);
		return false;
	}

	if (fseek(file, 0, SEEK_END) != 0)
	{
		fclose(file);
		return false;
	}
	long file_size = ftell(file);
	rewind(file);
	if (file_size < 0)
	{
		fclose(file);
		return false;
	}

	char *file_content = (char *)malloc((size_t)(file_size + 1));
	if (!file_content)
	{
		fclose(file);
		return false;
	}

	size_t read_size = fread(file_content, 1, (size_t)file_size, file);
	fclose(file);
	file_content[read_size] = '\0';

	response_body_t body = {
		.content_length = read_size,
		.content_type = "application/octet-stream",
		.content = file_content,
	};
	return response_send_200_with_body(request, body, fd);
}

static bool post_file(const char *request, const char *filename, const char *dir_path, int fd)
{
	fs_mkdir_p(dir_path, 0755);

	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "ab");
	if (file == NULL)
	{
		fprintf(stderr, "Failed to open file for write: %s\n", file_path);
		return false;
	}

	char *file_content = request_extract_body(request);
	if (file_content == NULL)
	{
		fclose(file);
		return false;
	}
	fputs(file_content, file);
	fclose(file);
	free(file_content);

	const char response[] = "HTTP/1.1 201 Created\r\n\r\n";
	send(fd, response, (size_t)sizeof(response) - 1, 0);
	return true;
}

bool handler_files(const char *request, const char *path, size_t path_len, const char *method,
                  const program_args_t *args, int fd)
{
	if (!args || !args->dir_path)
		return false;
	if (!request_path_matches(path, path_len, FILES_PATH_PREFIX, (size_t)FILES_PREFIX_LEN))
		return false;

	const char *filename = path + FILES_PREFIX_LEN + 1;
	if (strstr(filename, "..") != NULL)
		return false;

	const char *dir_path = args->dir_path;

	if (strncmp(method, "GET", 3) == 0)
		return get_file(request, filename, dir_path, fd);

	if (strncmp(method, "POST", 4) == 0)
		return post_file(request, filename, dir_path, fd);

	return false;
}
