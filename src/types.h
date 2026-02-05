/**
 * @file types.h
 * @brief Shared data types for the HTTP server.
 */

#ifndef HTTP_SERVER_TYPES_H
#define HTTP_SERVER_TYPES_H

#include <stddef.h>
#include <time.h>

/**
 * HTTP response body: content, length, and MIME type.
 * content is heap-allocated; caller or response builder is responsible for freeing.
 */
typedef struct response_body {
	size_t content_length;
	char *content_type;
	char *content;
} response_body_t;

/**
 * Parsed program arguments (e.g. from argv).
 */
typedef struct program_args {
	/** Base directory for /files/ endpoint; NULL if not set. */
	char *dir_path;
} program_args_t;

/**
 * A single client connection tracked in the server's select loop.
 */
typedef struct client_connection {
	int fd;
	time_t last_active;
} client_connection_t;

#endif /* HTTP_SERVER_TYPES_H */
