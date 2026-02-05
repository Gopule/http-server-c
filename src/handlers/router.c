/**
 * @file router.c
 * @brief Request routing and top-level request handling.
 */

#include "../config.h"
#include "../http/request.h"
#include "handlers.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

bool handlers_dispatch(const char *request, const char *path, const char *method,
											 const program_args_t *args, int fd)
{
	size_t path_len = strlen(path);

	if (handler_echo(request, path, path_len, fd))
		return true;
	if (handler_user_agent(request, path, path_len, fd))
		return true;
	if (handler_files(request, path, path_len, method, args, fd))
		return true;

	return false;
}

void handlers_handle_request(const char *request, size_t request_len,
														 const program_args_t *args, int fd)
{
	char path_buffer[BUFFER_SIZE];
	char method_buffer[8];

	int path_len = request_extract_path(request, request_len, path_buffer, sizeof(path_buffer));
	int method_len = request_extract_method(request, request_len, method_buffer, sizeof(method_buffer));

	if (path_len <= 0 || method_len <= 0)
		return;

	bool client_wants_close = request_has_header_value(request, "Connection", "close");

	/* Root path */
	if (strcmp(path_buffer, "/") == 0)
	{
		char *response = (char *)malloc(BUFFER_SIZE);
		if (!response)
			return;

		snprintf(response, BUFFER_SIZE,
						 "HTTP/1.1 200 OK\r\n"
						 "%s"
						 "\r\n",
						 client_wants_close ? "Connection: close\r\n" : "");

		send(fd, response, strlen(response), 0);
		free(response);
		return;
	}

	/* Try registered handlers */
	if (handlers_dispatch(request, path_buffer, method_buffer, args, fd))
		return;

	/* 404 Not Found */
	char *response = (char *)malloc(BUFFER_SIZE);
	if (!response)
		return;

	snprintf(response, BUFFER_SIZE,
					 "HTTP/1.1 404 Not Found\r\n"
					 "%s"
					 "\r\n",
					 client_wants_close ? "Connection: close\r\n" : "");

	send(fd, response, strlen(response), 0);
	free(response);
}
