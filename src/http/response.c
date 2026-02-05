/**
 * @file response.c
 * @brief Implementation of HTTP response building and sending.
 */

#include "../config.h"
#include "compression/compression.h"
#include "http/request.h"
#include "http/response.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

bool response_send_200_with_body(const char *request, response_body_t body, int fd)
{
	char *header = (char *)malloc(BUFFER_SIZE);
	if (!header)
		return false;

	bool client_wants_close = request_has_header_value(request, "Connection", "close");
	bool gzip_encoding = request_has_header_value(request, "Accept-Encoding", "gzip");

	if (gzip_encoding && compression_gzip(&body))
	{
		snprintf(header, BUFFER_SIZE,
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: %s\r\n"
			"Content-Encoding: gzip\r\n"
			"Content-Length: %lu\r\n"
			"%s"
			"\r\n",
			body.content_type, (unsigned long)body.content_length,
			client_wants_close ? "Connection: close\r\n" : "");

		send(fd, header, strlen(header), 0);
		send(fd, body.content, body.content_length, 0);
	}
	else
	{
		snprintf(header, BUFFER_SIZE,
			"HTTP/1.1 200 OK\r\n"
			"Content-Type: %s\r\n"
			"Content-Length: %zu\r\n"
			"%s"
			"\r\n",
			body.content_type, body.content_length,
			client_wants_close ? "Connection: close\r\n" : "");

		send(fd, header, strlen(header), 0);
		send(fd, body.content, body.content_length, 0);
	}

	free(header);
	if (body.content != NULL)
		free(body.content);

	return true;
}
