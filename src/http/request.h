/**
 * @file request.h
 * @brief HTTP request parsing utilities.
 */

#ifndef HTTP_SERVER_HTTP_REQUEST_H
#define HTTP_SERVER_HTTP_REQUEST_H

#include <stdbool.h>
#include <stddef.h>

/**
 * Extracts the request path from the request line (e.g. "GET /echo/foo HTTP/1.1" -> "/echo/foo").
 *
 * @param request     Raw request buffer.
 * @param request_len Length of request.
 * @param path_buffer Output buffer for the path.
 * @param path_buffer_size Size of path_buffer.
 * @return Number of characters written to path_buffer (excluding NUL), or 0 on failure.
 */
int request_extract_path(const char *request, size_t request_len, char *path_buffer, size_t path_buffer_size);

/**
 * Extracts the HTTP method from the request line (e.g. "GET " -> "GET").
 *
 * @param request        Raw request buffer.
 * @param request_len    Length of request.
 * @param method_buffer  Output buffer for the method.
 * @param method_buffer_size Size of method_buffer.
 * @return Number of characters written (excluding NUL), or 0 on failure.
 */
int request_extract_method(const char *request, size_t request_len, char *method_buffer, size_t method_buffer_size);

/**
 * Extracts the value of a named header field (e.g. "User-Agent: curl/1.0" for "User-Agent").
 *
 * @param request   Raw request buffer.
 * @param field_name Header name (case-sensitive, e.g. "User-Agent").
 * @return Allocated string (caller must free), or NULL if not found or on allocation failure.
 */
char *request_extract_header_field(const char *request, const char *field_name);

/**
 * Extracts the request body using the Content-Length header.
 *
 * @param request Raw request buffer (must include full body).
 * @return Allocated string (caller must free), or NULL if no Content-Length or on error.
 */
char *request_extract_body(const char *request);

/**
 * Returns true if the given header field contains the given value (substring match).
 *
 * @param request Raw request buffer.
 * @param field   Header name (e.g. "Connection").
 * @param value   Value to look for (e.g. "close").
 */
bool request_has_header_value(const char *request, const char *field, const char *value);

/**
 * Returns true if path starts with the given prefix (e.g. path "/echo/foo", prefix "/echo").
 */
bool request_path_matches(const char *path, size_t path_len, const char *prefix, size_t prefix_len);

#endif /* HTTP_SERVER_HTTP_REQUEST_H */
