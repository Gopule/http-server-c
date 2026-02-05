/**
 * @file request.c
 * @brief Implementation of HTTP request parsing.
 */

#include "http/request.h"
#include <errno.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

int request_extract_path(const char *request, size_t request_len, char *path_buffer, size_t path_buffer_size)
{
	int path_idx = 0;
	bool path_start = false;

	for (size_t i = 0; i < request_len && path_idx < (int)(path_buffer_size - 1); i++)
	{
		if (request[i] == ' ' && path_start)
			break;

		if (request[i] == '/' && !path_start)
			path_start = true;

		if (path_start)
			path_buffer[path_idx++] = request[i];
	}

	path_buffer[path_idx] = '\0';
	return path_idx;
}

int request_extract_method(const char *request, size_t request_len, char *method_buffer, size_t method_buffer_size)
{
	int method_idx = 0;

	for (size_t i = 0; i < request_len && method_idx < (int)(method_buffer_size - 1); i++)
	{
		method_buffer[method_idx++] = request[i];
		if (request[i] == ' ')
			break;
	}

	method_buffer[method_idx] = '\0';
	return method_idx;
}

char *request_extract_header_field(const char *request, const char *field_name)
{
	size_t field_name_len = strlen(field_name);
	const char *header_start = strstr(request, field_name);
	if (header_start == NULL)
		return NULL;

	header_start += field_name_len;

	while (*header_start == ' ' || *header_start == ':')
		header_start++;

	const char *header_end = strstr(header_start, "\r\n");
	if (!header_end)
		return NULL;

	size_t header_value_len = (size_t)(header_end - header_start);
	char *header_value = (char *)malloc(header_value_len + 1);
	if (!header_value)
		return NULL;

	memcpy(header_value, header_start, header_value_len);
	header_value[header_value_len] = '\0';

	return header_value;
}

char *request_extract_body(const char *request)
{
	char *str_content_len = request_extract_header_field(request, "Content-Length");
	if (str_content_len == NULL)
		return NULL;

	char *endptr;
	errno = 0;
	long content_len = strtol(str_content_len, &endptr, 10);
	bool invalid = (errno != 0 || content_len < 0 || endptr == str_content_len);
	free(str_content_len);
	if (invalid)
		return NULL;

	size_t request_len = strlen(request);
	if ((size_t)content_len > request_len)
		return NULL;

	const char *request_body_start = request + request_len - (size_t)content_len;
	char *request_body = (char *)malloc((size_t)content_len + 1);
	if (!request_body)
		return NULL;

	memcpy(request_body, request_body_start, (size_t)content_len);
	request_body[(size_t)content_len] = '\0';

	return request_body;
}

bool request_has_header_value(const char *request, const char *field, const char *value)
{
	char *header_field_value = request_extract_header_field(request, field);
	if (header_field_value == NULL)
		return false;

	bool found = (strstr(header_field_value, value) != NULL);
	free(header_field_value);

	return found;
}

bool request_path_matches(const char *path, size_t path_len, const char *prefix, size_t prefix_len)
{
	if (prefix_len > path_len)
		return false;

	return strncmp(path, prefix, prefix_len) == 0;
}
