/**
 * @file socket.h
 * @brief Server socket creation and configuration.
 */

#ifndef HTTP_SERVER_SERVER_SOCKET_H
#define HTTP_SERVER_SERVER_SOCKET_H

/**
 * Creates and configures the server TCP socket (bind + listen on PORT).
 *
 * @return Socket file descriptor, or -1 on error.
 */
int server_socket_create(void);

#endif /* HTTP_SERVER_SERVER_SOCKET_H */
