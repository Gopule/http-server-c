#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>

#define BUFFER_SIZE 1024
#define PORT 4221
#define CONNECTION_BACKLOG 5
#define MAX_CLIENTS 100

#define ECHO_PATH_PREFIX "/echo"
#define ECHO_PREFIX_LEN 5
#define USER_AGENT_PATH_PREFIX "/user-agent"
#define USER_AGENT_PREFIX_LEN 11
#define FILES_PATH_PREFIX "/files"
#define FILES_PREFIX_LEN 6

typedef struct
{
	size_t content_length;
	char *content_type;
	char *content;
} response_body;

typedef struct
{
	char *dir_path;
} program_args;

// Extract path from HTTP request
static int extract_path(char *request, size_t request_len, char *path_buffer, size_t path_buffer_size)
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

// Extract specific header field from HTTP request
// Returns allocated string (caller must free), or NULL if not found
static char *extract_header_field(char *request, char *field_name)
{
	size_t field_name_len = strlen(field_name);
	char *header_start = strstr(request, field_name);
	if (header_start == NULL)
	{
		return NULL;
	}
	header_start += field_name_len;

	while (*header_start == ' ' || *header_start == ':')
	{
		header_start++;
	}

	char *header_end = strstr(header_start, "\r\n");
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

// Extract method from HTTP request
static int extract_method(char *request, size_t request_len, char *method_buffer, size_t method_buffer_size)
{
	int method_idx = 0;

	for (int i = 0; i < request_len && method_idx < method_buffer_size - 1; i++)
	{
		method_buffer[method_idx++] = request[i];
		if (request[i] == ' ')
		{
			break;
		}
	}

	method_buffer[method_idx] = '\0';
	return method_idx;
}

// Extract request body from HTTP request
// Returns allocated string (caller must free), or NULL if not found
static char *extract_request_body(char *request)
{
	char *str_content_len = extract_header_field(request, "Content-Length");
	char *endptr;
	errno = 0;

	size_t content_len = (size_t)strtod(str_content_len, &endptr);
	free(str_content_len);
	if (errno != 0)
	{
		puts("Invalid Content-Length header\n");
		return NULL;
	}

	size_t request_len = strlen(request);
	char *request_body_start = request + request_len - content_len;
	char *request_body = (char *)malloc(request_len * sizeof(char));
	if (!request_body)
	{
		puts("Failed to allocate memory for request body\n");
		return NULL;
	}
	strncpy(request_body, request_body_start, request_len);
	request_body[content_len] = '\0';

	return request_body;
}

static bool check_match_endpoint(char *path, char *prefix, size_t path_len, size_t prefix_len)
{
	if (prefix_len > path_len)
	{
		return false;
	}

	return strncmp(path, prefix, prefix_len) == 0;
}

// Returns allocated string (caller must free), or NULL if not found
static char *generate_encoding_reponse_header(char *request)
{
	char *encoding_type = extract_header_field(request, "Accept-Encoding");
	char *encoding = (char *)malloc(BUFFER_SIZE);
	if (encoding_type == NULL || strstr(encoding_type, "gzip") == NULL)
	{
		encoding[0] = '\0';
	}
	else
	{
		snprintf(encoding, BUFFER_SIZE, "Content-Encoding: %s\r\n", "gzip");
	}
	return encoding;
}

static char *generate_response_with_body(char *request, response_body body)
{
	char *response = (char *)malloc(BUFFER_SIZE);
	if (!response)
	{
		return NULL;
	}

	char *encoding = generate_encoding_reponse_header(request);
	size_t content_length = (size_t)snprintf(response, BUFFER_SIZE,
																					 "HTTP/1.1 200 OK\r\n"
																					 "Content-Type: %s\r\n"
																					 "Content-Length: %zu\r\n"
																					 "%s"
																					 "\r\n"
																					 "%s",
																					 body.content_type, body.content_length, encoding, body.content);
	free(encoding);
	if (body.content != NULL)
	{
		free(body.content);
	}
	if (content_length < 0 || content_length >= BUFFER_SIZE)
	{
		free(response);
		return NULL;
	}

	return response;
}

static char *generate_created_response()
{
	char *response = (char *)malloc(BUFFER_SIZE);
	if (!response)
	{
		return NULL;
	}
	strcpy(response, "HTTP/1.1 201 Created\r\n\r\n");
	return response;
}

static void mkdir_p(const char *path, mode_t mode)
{
	char dir_path[BUFFER_SIZE];
	char *p = NULL;

	snprintf(dir_path, sizeof(dir_path), "%s", path);
	size_t len = strlen(dir_path);
	if (dir_path[len - 1] == '/')
	{
		dir_path[len - 1] = '\0';
	}
	for (p = dir_path + 1; *p; p++)
	{
		if (*p == '/')
		{
			*p = '\0';
			mkdir(dir_path, mode);
			*p = '/';
		}
	}
	mkdir(dir_path, mode);
}

static char *get_file(char *request, char *filename, char *dir_path)
{
	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "rb");
	if (!file)
	{
		printf("Failed to open file for path: %s\n", file_path);
		return NULL;
	}

	fseek(file, 0, SEEK_END);
	long file_size = ftell(file);
	rewind(file);
	if (file_size < 0)
	{
		fclose(file);
		return NULL;
	}

	char *file_content = malloc(file_size * sizeof(char));
	if (!file_content)
	{
		fclose(file);
		return NULL;
	}

	size_t read_size = fread(file_content, 1, file_size, file);
	fclose(file);
	file_content[read_size] = '\0';

	response_body body = {
			.content_length = read_size,
			.content_type = "application/octet-stream",
			.content = file_content};

	return generate_response_with_body(request, body);
}

static char *post_file(char *request, char *filename, char *dir_path)
{
	mkdir_p(dir_path, 0755);

	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "ab");
	if (file == NULL)
	{
		printf("Failed to open file for path: %s\n", file_path);
		return NULL;
	}

	char *file_content = extract_request_body(request);
	if (file_content == NULL)
	{
		puts("Failed to extract request body\n");
		fclose(file);
		return NULL;
	}
	fputs(file_content, file);
	fclose(file);
	free(file_content);

	return generate_created_response();
}

// /echo/<text> endpoint
// Returns allocated response buffer, or NULL on error
static char *echo_endpoint(char *request, char *path, size_t path_len)
{
	if (!check_match_endpoint(path, ECHO_PATH_PREFIX, path_len, (size_t)ECHO_PREFIX_LEN))
	{
		return NULL;
	}

	// Extract text after "/echo/"
	char *echo_text = path + ECHO_PREFIX_LEN + 1;
	size_t echo_text_len = path_len - ECHO_PREFIX_LEN - 1;

	char *echo_text_copy = (char *)malloc(echo_text_len + 1);
	if (!echo_text_copy)
	{
		return NULL;
	}
	strncpy(echo_text_copy, echo_text, echo_text_len);
	echo_text_copy[echo_text_len] = '\0';

	response_body body = {
			.content_length = echo_text_len,
			.content_type = "text/plain",
			.content = echo_text_copy};

	return generate_response_with_body(request, body);
}

// /user-agent endpoint
// User-Agent: <user-agent> header
// Returns allocated response buffer, or NULL on error
static char *user_agent_endpoint(char *request, char *path, size_t path_len)
{
	if (!check_match_endpoint(path, USER_AGENT_PATH_PREFIX, path_len, (size_t)USER_AGENT_PREFIX_LEN))
	{
		return NULL;
	}

	char *user_agent = extract_header_field(request, "User-Agent");
	if (!user_agent)
	{
		return NULL;
	}

	response_body body = {
			.content_length = (size_t)strlen(user_agent),
			.content_type = "text/plain",
			.content = user_agent};

	return generate_response_with_body(request, body);
}

// /files/<extended-path> endpoint
// Returns allocated response buffer, or NULL on error
static char *files_endpoint(char *request, char *path, size_t path_len, char *method, program_args args)
{
	if (!args.dir_path)
	{
		return NULL;
	}
	if (!check_match_endpoint(path, FILES_PATH_PREFIX, path_len, (size_t)FILES_PREFIX_LEN))
	{
		return NULL;
	}

	// Extract filename after "/files/"
	char *filename = path + FILES_PREFIX_LEN + 1;
	char *dir_path = args.dir_path;

	if (strncmp(method, "GET", 3) == 0)
	{
		return get_file(request, filename, dir_path);
	}
	else if (strncmp(method, "POST", 4) == 0)
	{
		return post_file(request, filename, dir_path);
	}

	return NULL;
}

static char *handle_endpoint(char *request, char *path, char *method, program_args args)
{
	char *response = NULL;
	size_t path_len = strlen(path);
	if ((response = echo_endpoint(request, path, path_len)))
	{
		return response;
	}
	if ((response = user_agent_endpoint(request, path, path_len)))
	{
		return response;
	}
	if ((response = files_endpoint(request, path, path_len, method, args)))
	{
		return response;
	}
	return response;
}

// Handle routing based on request path
// Returns allocated response buffer (caller must free), or NULL on error
static char *handle_request(char *request, size_t request_len, program_args args)
{
	char path_buffer[BUFFER_SIZE];
	char method_buffer[sizeof(char) * 5];

	int path_len = extract_path(request, request_len, path_buffer, sizeof(path_buffer));
	int method_len = extract_method(request, request_len, method_buffer, sizeof(method_buffer));

	if (path_len < 0 || method_len < 0)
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
	char *response = handle_endpoint(request, path_buffer, method_buffer, args);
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
static int process_clients(int server_fd, program_args args)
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
				ssize_t bytes_received = read(sd, read_buffer, sizeof(read_buffer) - 1);
				if (bytes_received > 0)
				{
					read_buffer[bytes_received] = '\0';

					char *response = handle_request(read_buffer, (size_t)bytes_received, args);
					if (response)
					{
						printf("Sending response:\n%s\n", response);
						size_t response_len = strlen(response);
						ssize_t bytes_sent = send(sd, response, response_len, 0);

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

static program_args handle_argument_flags(int argc, char *argv[])
{
	program_args args;
	for (int i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "--directory") == 0 && i + 1 < argc)
		{
			char *directory = argv[++i];
			args.dir_path = directory;
		}
	}
	return args;
}

int main(int argc, char *argv[])
{
	// Disable output buffering
	setbuf(stdout, NULL);
	setbuf(stderr, NULL);

	program_args args = handle_argument_flags(argc, argv);

	int server_fd = create_server_socket();
	if (server_fd == -1)
	{
		return 1;
	}

	int result = process_clients(server_fd, args);

	puts("Shutting down server...\n");
	close(server_fd);

	return (result == 0) ? 0 : 1;
}
