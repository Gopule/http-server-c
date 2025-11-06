#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>

#define BUFFER_SIZE 8192
#define PORT 4221
#define CONNECTION_BACKLOG 5
#define ECHO_PATH_PREFIX "/echo"

// Extract path from HTTP request line
static int extract_path(const char *request, size_t request_len, char *path_buffer, size_t path_buffer_size)
{
	size_t path_idx = 0;
	bool path_start = false;

	for (size_t i = 0; i < request_len && path_idx < path_buffer_size - 1; i++)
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
	return (int)path_idx;
}

// Handle /echo/<text> endpoint
// Returns allocated response buffer, or NULL on error
static char *handle_echo_endpoint(const char *path)
{
	const size_t echo_path_prefix_len = 5;
	const size_t path_len = strlen(path);
	if (path_len < echo_path_prefix_len + 1)
	{
		return NULL;
	}

	if (strncmp(path, ECHO_PATH_PREFIX, echo_path_prefix_len) != 0)
	{
		return NULL;
	}

	// Extract text after "/echo/"
	const char *echo_text = path + echo_path_prefix_len + 1;
	const size_t echo_text_len = path_len - echo_path_prefix_len - 1;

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
		echo_text_len, echo_text);

	if (content_length < 0 || (size_t)content_length >= BUFFER_SIZE)
	{
		free(response);
		return NULL;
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

	// Handle echo endpoint
	char *response = handle_echo_endpoint(path_buffer);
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

// Process a single client connection
// Returns 0 on success, -1 on error
static int process_client(int client_fd)
{
	char read_buffer[BUFFER_SIZE];
	const ssize_t bytes_received = read(client_fd, read_buffer, sizeof(read_buffer) - 1);

	if (bytes_received < 0)
	{
		fprintf(stderr, "Failed to read request: %s\n", strerror(errno));
		return -1;
	}

	if (bytes_received == 0)
	{
		return 0;
	}

	read_buffer[bytes_received] = '\0';

	char *response = handle_request(read_buffer, (size_t)bytes_received);
	if (!response)
	{
		fprintf(stderr, "Failed to generate response\n");
		return -1;
	}

	printf("Sending response:\n%s\n", response);
	const size_t response_len = strlen(response);
	const ssize_t bytes_sent = send(client_fd, response, response_len, 0);

	free(response);

	if (bytes_sent < 0 || (size_t)bytes_sent != response_len)
	{
		fprintf(stderr, "Failed to send response: %s\n", strerror(errno));
		return -1;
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

	printf("Waiting for a client to connect...\n");

	struct sockaddr_in client_addr;
	socklen_t client_addr_len = sizeof(client_addr);
	int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len);

	if (client_fd < 0)
	{
		fprintf(stderr, "Accept failed: %s\n", strerror(errno));
		close(server_fd);
		return 1;
	}

	printf("Client connected\n");

	const int result = process_client(client_fd);

	close(client_fd);
	close(server_fd);

	return (result == 0) ? 0 : 1;
}
