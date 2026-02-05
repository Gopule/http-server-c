/**
 * @file client_pool.c
 * @brief Select-based client handling and request processing.
 */

#include "../config.h"
#include "../handlers/handlers.h"
#include "../http/request.h"
#include "../types.h"
#include "server/client_pool.h"
#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

int server_client_pool_run(int server_fd, const program_args_t *args)
{
	struct sockaddr_in client_addr;
	socklen_t client_addr_len = sizeof(client_addr);

	fd_set readfds;
	client_connection_t client_connections[MAX_CLIENTS] = {0};

	puts("Waiting for client connections...");

	for (;;)
	{
		FD_ZERO(&readfds);
		FD_SET(server_fd, &readfds);
		int max_sd = server_fd;

		for (int i = 0; i < MAX_CLIENTS; i++)
		{
			int sd = client_connections[i].fd;
			if (sd > 0)
				FD_SET(sd, &readfds);
			if (sd > max_sd)
				max_sd = sd;
		}

		int activity = select(max_sd + 1, &readfds, NULL, NULL, NULL);

		if (activity < 0)
		{
			if (errno == EINTR)
				continue;

			fprintf(stderr, "Select error: %s\n", strerror(errno));
			continue;
		}

		/* Accept new connections */
		if (FD_ISSET(server_fd, &readfds))
		{
			int sd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);
			if (sd < 0)
			{
				fprintf(stderr, "Accept failed: %s\n", strerror(errno));
				continue;
			}

			puts("Client connected");

			bool slot_found = false;
			for (int i = 0; i < MAX_CLIENTS; i++)
			{
				if (client_connections[i].fd == 0)
				{
					client_connections[i].fd = sd;
					client_connections[i].last_active = time(NULL);
					slot_found = true;
					break;
				}
			}
			if (!slot_found)
			{
				fprintf(stderr, "Max clients reached, closing connection\n");
				close(sd);
			}
		}

		/* Close timed-out clients */
		time_t now = time(NULL);
		for (int i = 0; i < MAX_CLIENTS; i++)
		{
			int sd = client_connections[i].fd;
			if (sd > 0 && difftime(now, client_connections[i].last_active) > CLIENT_TIMEOUT)
			{
				fprintf(stderr, "Client connection timed out (fd=%d)\n", sd);
				close(sd);
				client_connections[i].fd = 0;
			}
		}

		/* Process readable client sockets */
		for (int i = 0; i < MAX_CLIENTS; i++)
		{
			int sd = client_connections[i].fd;
			if (sd <= 0 || !FD_ISSET(sd, &readfds))
				continue;

			char *request = (char *)malloc(BUFFER_SIZE);
			if (request == NULL)
			{
				fprintf(stderr, "Failed to allocate request buffer\n");
				close(sd);
				client_connections[i].fd = 0;
				continue;
			}

			ssize_t bytes_received = read(sd, request, BUFFER_SIZE - 1);
			if (bytes_received <= 0)
			{
				if (bytes_received < 0)
					fprintf(stderr, "Read error: %s\n", strerror(errno));

				close(sd);
				client_connections[i].fd = 0;
				free(request);
				continue;
			}

			request[bytes_received] = '\0';
			printf("Received request:\n%s\n", request);

			handlers_handle_request(request, (size_t)bytes_received, args, sd);
			client_connections[i].last_active = time(NULL);

			if (request_has_header_value(request, "Connection", "close"))
			{
				close(sd);
				client_connections[i].fd = 0;
			}
			free(request);
		}
	}

	return 0;
}
