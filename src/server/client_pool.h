/**
 * @file client_pool.h
 * @brief Client connection pool and select() event loop.
 */

#ifndef HTTP_SERVER_SERVER_CLIENT_POOL_H
#define HTTP_SERVER_SERVER_CLIENT_POOL_H

#include "../types.h"

/**
 * Runs the main server loop: accept connections, multiplex I/O with select(),
 * handle requests and idle timeouts. Does not return under normal operation.
 *
 * @param server_fd Server socket file descriptor.
 * @param args      Program arguments (passed to request handlers).
 * @return 0 on abnormal exit (e.g. select error), never returns on success.
 */
int server_client_pool_run(int server_fd, const program_args_t *args);

#endif /* HTTP_SERVER_SERVER_CLIENT_POOL_H */
