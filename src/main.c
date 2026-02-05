/**
 * @file main.c
 * @brief HTTP server entry point.
 *
 * Listens on port 4221, serves GET /, GET /echo/<text>, GET /user-agent,
 * GET/POST /files/<filename> (with --directory), and returns 404 for unknown routes.
 */

#include "args.h"
#include "config.h"
#include "server/client_pool.h"
#include "server/socket.h"
#include "types.h"
#include <stdio.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);

	program_args_t args = args_parse(argc, argv);

	int server_fd = server_socket_create();
	if (server_fd == -1)
		return 1;

	server_client_pool_run(server_fd, &args);

	puts("Shutting down server...");
	close(server_fd);
	return 0;
}
