#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

#define BUFFER_SIZE 1024
#define PORT 4221
#define CONNECTION_BACKLOG 5
#define MAX_CLIENTS 100

#define ECHO_PATH_PREFIX "/echo"
#define ECHO_PREFIX_LEN 5
#define USER_AGENT_PATH_PREFIX "/user-agent"
#define USER_AGENT_PREFIX_LEN 11

// Extract path from HTTP request line
static int extract_path(const char *request, size_t request_len, char *path_buffer, size_t path_buffer_size)
{
	int path_idx = 0;
	bool path_start = false;

	for (int i = 0; i < request_len && path_idx < path_buffer_size - 1; i++)
	{
		if (request[i] == ' ' && path_start)
		{
			break;
		}
		if (request[i] == '/' && !path_start)
		{
			path_start = true;
		}
		if (path_start)
		{
			path_buffer[path_idx++] = request[i];
		}
	}
	path_buffer[path_idx] = '\0';
	return path_idx;
}

static char *extract_header_field(const char *request, const char *field_name)
{
	const size_t field_name_len = strlen(field_name);
	const char *header_start = strstr(request, field_name);
	if (!header_start)
	{
		return NULL;
	}
	header_start += field_name_len;

	while (*header_start == ' ' || *header_start == ':')
	{
		header_start++;
	}

	const char *header_end = strstr(header_start, "\r\n");
	if (!header_end)
	{
		return NULL;
	}

	size_t header_value_len = header_end - header_start;
	char *header_value = (char *)malloc(header_value_len + 1);
	if (!header_value)
	{
		return NULL;
	}
	strncpy(header_value, header_start, header_value_len);
	header_value[header_value_len] = '\0';

	return header_value;
}

static bool check_match_endpoint(const char *path, const char *prefix, size_t path_len, size_t prefix_len)
{
	if (prefix_len > path_len)
	{
		return false;
	}

	return strncmp(path, prefix, prefix_len) == 0;
}

static char *generate_response_with_body(const char *body, size_t body_len)
{
	char *response = (char *)malloc(BUFFER_SIZE);
	if (!response)
	{
		return NULL;
	}

	const int content_length = snprintf(response, BUFFER_SIZE,
																			"HTTP/1.1 200 OK\r\n"
																			"Content-Type: text/plain\r\n"
																			"Content-Length: %zu\r\n"
																			"\r\n"
																			"%s",
																			body_len, body);

	if (content_length < 0 || (size_t)content_length >= BUFFER_SIZE)
	{
		free(response);
		return NULL;
	}

	return response;
}

// /echo/<text> endpoint
// Returns allocated response buffer, or NULL on error
static char *echo_endpoint(const char *path, const size_t path_len)
{
	if (!check_match_endpoint(path, ECHO_PATH_PREFIX, path_len, (size_t)ECHO_PREFIX_LEN))
	{
		return NULL;
	}

	// Extract text after "/echo/"
	const char *echo_text = path + ECHO_PREFIX_LEN + 1;
	const size_t echo_text_len = path_len - ECHO_PREFIX_LEN - 1;

	return generate_response_with_body(echo_text, echo_text_len);
}

// /user-agent endpoint
// User-Agent: <user-agent> header
// Returns allocated response buffer, or NULL on error
static char *user_agent_endpoint(const char *request, const char *path, const size_t path_len)
{
	if (!check_match_endpoint(path, USER_AGENT_PATH_PREFIX, path_len, (size_t)USER_AGENT_PREFIX_LEN))
	{
		return NULL;
	}

	const char *user_agent = extract_header_field(request, "User-Agent");
	if (!user_agent)
	{
		return NULL;
	}

	return generate_response_with_body(user_agent, strlen(user_agent));
}

static char *handle_endpoint(const char *request, const char *path)
{
	char *response = NULL;
	const size_t path_len = strlen(path);
	if ((response = echo_endpoint(path, path_len)))
	{
		return response;
	}
	if ((response = user_agent_endpoint(request, path, path_len)))
	{
		return response;
	}
	return response;
}

// Handle routing based on request path
// Returns allocated response buffer (caller must free), or NULL on error
static char *handle_request(const char *request, size_t request_len)
{
	char path_buffer[BUFFER_SIZE];
	const int path_len = extract_path(request, request_len, path_buffer, sizeof(path_buffer));

	if (path_len < 0)
	{
		return NULL;
	}

	// Handle root path
	if (strcmp(path_buffer, "/") == 0)
	{
		char *response = (char *)malloc(BUFFER_SIZE);
		if (!response)
		{
			return NULL;
		}
		strcpy(response, "HTTP/1.1 200 OK\r\n\r\n");
		return response;
	}

	// Handle endpoint
	char *response = handle_endpoint(request, path_buffer);
	if (response)
	{
		return response;
	}

	// Default to 404
	char *response_404 = (char *)malloc(BUFFER_SIZE);
	if (!response_404)
	{
		return NULL;
	}
	strcpy(response_404, "HTTP/1.1 404 Not Found\r\n\r\n");
	return response_404;
}

// Create and configure server socket
// Returns socket file descriptor, or -1 on error
static int create_server_socket(void)
{
	int server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1)
	{
		fprintf(stderr, "Socket creation failed: %s\n", strerror(errno));
		return -1;
	}

	// Set SO_REUSEADDR to avoid "Address already in use" errors
	int reuse = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0)
	{
		fprintf(stderr, "SO_REUSEADDR failed: %s\n", strerror(errno));
		close(server_fd);
		return -1;
	}

	struct sockaddr_in serv_addr = {
			.sin_family = AF_INET,
			.sin_port = htons(PORT),
			.sin_addr = {htonl(INADDR_ANY)},
	};

	if (bind(server_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) != 0)
	{
		fprintf(stderr, "Bind failed: %s\n", strerror(errno));
		close(server_fd);
		return -1;
	}

	if (listen(server_fd, CONNECTION_BACKLOG) != 0)
	{
		fprintf(stderr, "Listen failed: %s\n", strerror(errno));
		close(server_fd);
		return -1;
	}

	return server_fd;
}

// Process concurrent connections from multiple clients
// Returns 0 on success, -1 on error
static int process_clients(int server_fd)
{
	printf("Waiting for client connections...\n");

	struct sockaddr_in client_addr;
	socklen_t client_addr_len = sizeof(client_addr);

	fd_set readfds;
	int client_sockets[MAX_CLIENTS] = {0}, i, sd, max_sd, activity;
	char read_buffer[BUFFER_SIZE];

	while (true)
	{
		FD_ZERO(&readfds);
		FD_SET(server_fd, &readfds);
		max_sd = server_fd;

		// add client sockets to set
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			sd = client_sockets[i];
			if (sd > 0)
			{
				FD_SET(sd, &readfds);
			}
			if (sd > max_sd)
			{
				max_sd = sd;
			}
		}

		// wait for an activity on one of the sockets
		activity = select(max_sd + 1, &readfds, NULL, NULL, NULL);

		if (activity < 0 && errno != EINTR)
		{
			fprintf(stderr, "Select error: %s\n", strerror(errno));
		}

		// queue new incoming client connections
		if (FD_ISSET(server_fd, &readfds))
		{
			if ((sd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len)) < 0)
			{
				fprintf(stderr, "Accept failed: %s\n", strerror(errno));
				continue;
			}

			printf("Client connected\n");

			for (i = 0; i < MAX_CLIENTS; i++)
			{
				if (client_sockets[i] == 0)
				{
					// add new client socket to array of sockets
					client_sockets[i] = sd;
					break;
				}
			}
		}

		// check and process activity on queued client sockets
		for (int i = 0; i < MAX_CLIENTS; i++)
		{
			sd = client_sockets[i];
			if (sd > 0 && FD_ISSET(sd, &readfds))
			{
				const ssize_t bytes_received = read(sd, read_buffer, sizeof(read_buffer) - 1);
				if (bytes_received > 0)
				{
					read_buffer[bytes_received] = '\0';

					char *response = handle_request(read_buffer, (size_t)bytes_received);
					if (response)
					{
						printf("Sending response:\n%s\n", response);
						const size_t response_len = strlen(response);
						const ssize_t bytes_sent = send(sd, response, response_len, 0);

						free(response);

						if (bytes_sent < 0 || (size_t)bytes_sent != response_len)
						{
							fprintf(stderr, "Failed to send response: %s\n", strerror(errno));
						}
					}
					else
					{
						fprintf(stderr, "Failed to generate response\n");
					}
				}
				else
				{
					puts("Failed to read response\n");
				}

				// close client socket after processing request
				close(sd);
				client_sockets[i] = 0;
			}
		}
	}

	return 0;
}

int main(void)
{
	// Disable output buffering
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);

	printf("Logs from your program will appear here!\n");

	int server_fd = create_server_socket();
	if (server_fd == -1)
	{
		return 1;
	}

	const int result = process_clients(server_fd);

	printf("Shutting down server...\n");
	close(server_fd);

	return (result == 0) ? 0 : 1;
}
