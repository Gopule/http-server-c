/**
 * @file echo.c
 * @brief GET /echo/<text> handler.
 */

#include "../config.h"
#include "../http/request.h"
#include "../http/response.h"
#include "../types.h"
#include "handlers.h"
#include <stdlib.h>
#include <string.h>

bool handler_echo(const char *request, const char *path, size_t path_len, int fd)
{
	if (!request_path_matches(path, path_len, ECHO_PATH_PREFIX, (size_t)ECHO_PREFIX_LEN))
		return false;

	const char *echo_text = path + ECHO_PREFIX_LEN + 1;
	size_t echo_text_len = path_len - ECHO_PREFIX_LEN - 1;

	char *echo_text_copy = (char *)malloc(echo_text_len + 1);
	if (!echo_text_copy)
		return false;

	memcpy(echo_text_copy, echo_text, echo_text_len);
	echo_text_copy[echo_text_len] = '\0';

	response_body_t body = {
		.content_length = echo_text_len,
		.content_type = "text/plain",
		.content = echo_text_copy,
	};

	return response_send_200_with_body(request, body, fd);
}
