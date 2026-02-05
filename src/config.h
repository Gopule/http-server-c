/**
 * @file config.h
 * @brief Server and HTTP configuration constants.
 */

#ifndef HTTP_SERVER_CONFIG_H
#define HTTP_SERVER_CONFIG_H

/** Size of I/O and path buffers. */
#define BUFFER_SIZE 1024

/** Idle timeout in seconds before closing a client connection. */
#define CLIENT_TIMEOUT 15

/** Maximum pending connections in the listen queue. */
#define CONNECTION_BACKLOG 5

/** Maximum concurrent client connections. */
#define MAX_CLIENTS 100

/** Default TCP port. */
#define PORT 4221

/** Path prefix and length for the echo endpoint (e.g. /echo/foo). */
#define ECHO_PATH_PREFIX "/echo"
#define ECHO_PREFIX_LEN 5

/** Path prefix and length for the files endpoint (e.g. /files/bar.txt). */
#define FILES_PATH_PREFIX "/files"
#define FILES_PREFIX_LEN 6

/** Path prefix and length for the user-agent endpoint. */
#define USER_AGENT_PATH_PREFIX "/user-agent"
#define USER_AGENT_PREFIX_LEN 11

#endif /* HTTP_SERVER_CONFIG_H */
