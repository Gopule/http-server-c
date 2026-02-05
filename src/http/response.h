/**
 * @file response.h
 * @brief HTTP response construction and sending.
 */

#ifndef HTTP_SERVER_HTTP_RESPONSE_H
#define HTTP_SERVER_HTTP_RESPONSE_H

#include "../types.h"
#include <stdbool.h>

/**
 * Sends HTTP 200 OK with the given body. If the request includes
 * Accept-Encoding: gzip and compression succeeds, the body is sent gzip-encoded.
 * Takes ownership of body.content (frees it after sending).
 *
 * @param request Raw request buffer (used to check Connection and Accept-Encoding).
 * @param body    Response body (content will be freed by this function).
 * @param fd      Client socket file descriptor.
 * @return true on success, false on allocation or send error.
 */
bool response_send_200_with_body(const char *request, response_body_t body, int fd);

#endif /* HTTP_SERVER_HTTP_RESPONSE_H */
