/**
 * @file handlers.h
 * @brief HTTP route handlers and router.
 */

#ifndef HTTP_SERVER_HANDLERS_HANDLERS_H
#define HTTP_SERVER_HANDLERS_HANDLERS_H

#include "../types.h"
#include <stdbool.h>
#include <stddef.h>

/** Called by router; handles GET /echo/<text>. */
bool handler_echo(const char *request, const char *path, size_t path_len, int fd);

/** Called by router; handles GET /user-agent. */
bool handler_user_agent(const char *request, const char *path, size_t path_len, int fd);

/** Called by router; handles GET/POST /files/<filename>. */
bool handler_files(const char *request, const char *path, size_t path_len, const char *method,
                   const program_args_t *args, int fd);

/**
 * Dispatches the request to the appropriate handler (echo, user-agent, files)
 * based on path and method. Sends the response on fd.
 *
 * @param request   Raw request buffer.
 * @param path      Parsed request path (e.g. "/echo/foo").
 * @param method    Parsed method (e.g. "GET").
 * @param args      Program arguments (e.g. directory for /files/).
 * @param fd        Client socket file descriptor.
 * @return true if a route matched and response was sent, false otherwise.
 */
bool handlers_dispatch(const char *request, const char *path, const char *method,
                       const program_args_t *args, int fd);

/**
 * Parses path and method from the request, routes to root, handlers, or 404.
 * Sends the appropriate response on fd.
 *
 * @param request    Raw request buffer (NUL-terminated).
 * @param request_len Length of request.
 * @param args       Program arguments.
 * @param fd         Client socket file descriptor.
 */
void handlers_handle_request(const char *request, size_t request_len,
                             const program_args_t *args, int fd);

#endif /* HTTP_SERVER_HANDLERS_HANDLERS_H */
