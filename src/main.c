#include <errno.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#define BUFFER_SIZE 1024
#define CONNECTION_BACKLOG 5
#define MAX_CLIENTS 100
#define PORT 4221

#define CLIENT_TIMEOUT 15
#define ECHO_PATH_PREFIX "/echo"
#define ECHO_PREFIX_LEN 5
#define FILES_PATH_PREFIX "/files"
#define FILES_PREFIX_LEN 6
#define USER_AGENT_PATH_PREFIX "/user-agent"
#define USER_AGENT_PREFIX_LEN 11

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

typedef struct
{
	int fd;
	time_t last_active;
} client_connection;

// Extract request path from the request line (e.g. "GET /echo/foo HTTP/1.1" -> "/echo/foo").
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
	if (str_content_len == NULL)
	{
		return NULL;
	}

	char *endptr;
	errno = 0;
	size_t content_len = (size_t)strtol(str_content_len, &endptr, 10);
	free(str_content_len);
	if (errno != 0 || content_len < 0 || endptr == str_content_len)
	{
		fprintf(stderr, "Invalid Content-Length header\n");
		return NULL;
	}

	size_t request_len = strlen(request);
	if (content_len > request_len)
	{
		fprintf(stderr, "Content-Length exceeds request size\n");
		return NULL;
	}
	char *request_body_start = request + request_len - content_len;

	char *request_body = (char *)malloc(content_len + 1);
	if (!request_body)
	{
		fprintf(stderr, "Failed to allocate memory for request body\n");
		return NULL;
	}
	memcpy(request_body, request_body_start, content_len);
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

static bool has_header_field_value(char *request, char *field, char *value)
{
	char *header_field_value = extract_header_field(request, field);
	if (header_field_value == NULL)
	{
		return false;
	}
	if (strstr(header_field_value, value) == NULL)
	{
		free(header_field_value);
		return false;
	}

	free(header_field_value);
	return true;
}

static bool gzipCompress(z_stream *zs, response_body *r_body)
{
	if (deflateInit2(zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 | 16, 8, Z_DEFAULT_STRATEGY) != Z_OK)
	{
		return false;
	}
	uLong body_len = (uLong)r_body->content_length;
	size_t compressed_max = (size_t)deflateBound(zs, body_len);
	Bytef *compressed_body = (Bytef *)malloc(compressed_max);
	if (!compressed_body)
	{
		deflateEnd(zs);
		return false;
	}

	zs->next_in = (Bytef *)r_body->content;
	zs->avail_in = (uInt)body_len;
	zs->next_out = compressed_body;
	zs->avail_out = (uInt)compressed_max;

	if (deflate(zs, Z_FINISH) != Z_STREAM_END)
	{
		free(compressed_body);
		deflateEnd(zs);
		return false;
	}
	deflateEnd(zs);

	free(r_body->content);
	r_body->content = (char *)compressed_body;
	r_body->content_length = (size_t)zs->total_out;
	return true;
}

// Send HTTP 200 with body; use gzip if Accept-Encoding: gzip and compression succeeds.
static bool generate_response_with_body(char *request, response_body r_body, int sd)
{
	char *header = (char *)malloc(BUFFER_SIZE);
	if (!header)
	{
		return false;
	}

	bool client_wants_close = has_header_field_value(request, "Connection", "close");
	bool gzip_encoding = has_header_field_value(request, "Accept-Encoding", "gzip");
	z_stream zs = {0};

	if (gzip_encoding && gzipCompress(&zs, &r_body))
	{
		snprintf(header, BUFFER_SIZE,
						 "HTTP/1.1 200 OK\r\n"
						 "Content-Type: %s\r\n"
						 "Content-Encoding: gzip\r\n"
						 "Content-Length: %lu\r\n"
						 "%s"
						 "\r\n",
						 r_body.content_type, (uLongf)r_body.content_length, client_wants_close ? "Connection: close\r\n" : "");

		send(sd, header, strlen(header), 0);
		send(sd, (unsigned char *)r_body.content, (uLongf)r_body.content_length, 0);
	}
	else
	{
		snprintf(header, BUFFER_SIZE,
						 "HTTP/1.1 200 OK\r\n"
						 "Content-Type: %s\r\n"
						 "Content-Length: %zu\r\n"
						 "%s"
						 "\r\n",
						 r_body.content_type, r_body.content_length, client_wants_close ? "Connection: close\r\n" : "");
		send(sd, header, strlen(header), 0);
		send(sd, r_body.content, r_body.content_length, 0);
	}

	free(header);

	if (r_body.content != NULL)
	{
		free(r_body.content);
	}

	return true;
}

// Create directory and any missing parent directories (like mkdir -p).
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

// Serve file from dir_path + filename as application/octet-stream (GET /files/...).
static bool get_file(char *request, char *filename, char *dir_path, int sd)
{
	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "rb");
	if (!file)
	{
		printf("Failed to open file for path: %s\n", file_path);
		return false;
	}

	fseek(file, 0, SEEK_END);
	long file_size = ftell(file);
	rewind(file);
	if (file_size < 0)
	{
		fclose(file);
		return false;
	}

	char *file_content = malloc((size_t)(file_size + 1));
	if (!file_content)
	{
		fclose(file);
		return false;
	}

	size_t read_size = fread(file_content, 1, (size_t)file_size, file);
	fclose(file);
	file_content[read_size] = '\0';

	response_body body = {
			.content_length = read_size,
			.content_type = "application/octet-stream",
			.content = file_content};

	return generate_response_with_body(request, body, sd);
}

// Write request body to dir_path + filename; create parent dirs if needed (POST /files/...).
static bool post_file(char *request, char *filename, char *dir_path, int sd)
{
	mkdir_p(dir_path, 0755);

	char file_path[BUFFER_SIZE];
	snprintf(file_path, sizeof(file_path), "%s%s", dir_path, filename);

	FILE *file = fopen(file_path, "ab");
	if (file == NULL)
	{
		printf("Failed to open file for path: %s\n", file_path);
		return false;
	}

	char *file_content = extract_request_body(request);
	if (file_content == NULL)
	{
		fprintf(stderr, "Failed to extract request body\n");
		fclose(file);
		return false;
	}
	fputs(file_content, file);
	fclose(file);
	free(file_content);

	char response[] = "HTTP/1.1 201 Created\r\n\r\n";
	send(sd, response, strlen(response), 0);
	return true;
}

// Handle GET /echo/<text>: echo the path segment as text/plain body.
// Returns true if the path matched and response was sent, false otherwise.
static bool echo_endpoint(char *request, char *path, size_t path_len, int sd)
{
	if (!check_match_endpoint(path, ECHO_PATH_PREFIX, path_len, (size_t)ECHO_PREFIX_LEN))
	{
		return false;
	}

	// Path segment after "/echo/" is the text to echo
	char *echo_text = path + ECHO_PREFIX_LEN + 1;
	size_t echo_text_len = path_len - ECHO_PREFIX_LEN - 1;

	char *echo_text_copy = (char *)malloc(echo_text_len + 1);
	if (!echo_text_copy)
	{
		return false;
	}
	strncpy(echo_text_copy, echo_text, echo_text_len);
	echo_text_copy[echo_text_len] = '\0';

	response_body body = {
			.content_length = echo_text_len,
			.content_type = "text/plain",
			.content = echo_text_copy};

	return generate_response_with_body(request, body, sd);
}

// Handle GET /user-agent: return the request's User-Agent header value as text/plain.
// Returns true if the path matched and response was sent, false otherwise.
static bool user_agent_endpoint(char *request, char *path, size_t path_len, int sd)
{
	if (!check_match_endpoint(path, USER_AGENT_PATH_PREFIX, path_len, (size_t)USER_AGENT_PREFIX_LEN))
	{
		return false;
	}

	char *user_agent = extract_header_field(request, "User-Agent");
	if (!user_agent)
	{
		return false;
	}

	response_body body = {
			.content_length = (size_t)strlen(user_agent),
			.content_type = "text/plain",
			.content = user_agent};

	return generate_response_with_body(request, body, sd);
}

// Handle GET/POST /files/<filename>: read or write file under the server directory.
// Returns true if the path matched and response was sent, false otherwise.
static bool files_endpoint(char *request, char *path, size_t path_len, char *method, program_args args, int sd)
{
	if (!args.dir_path)
	{
		return false;
	}
	if (!check_match_endpoint(path, FILES_PATH_PREFIX, path_len, (size_t)FILES_PREFIX_LEN))
	{
		return false;
	}

	// Path segment after "/files/" is the filename (path traversal rejected below)
	char *filename = path + FILES_PREFIX_LEN + 1;
	if (strstr(filename, "..") != NULL)
	{
		return false;
	}
	char *dir_path = args.dir_path;

	if (strncmp(method, "GET", 3) == 0)
	{
		return get_file(request, filename, dir_path, sd);
	}
	else if (strncmp(method, "POST", 4) == 0)
	{
		return post_file(request, filename, dir_path, sd);
	}

	return false;
}

static bool handle_endpoint(char *request, char *path, char *method, program_args args, int sd)
{
	bool successful_response = false;
	size_t path_len = strlen(path);
	if ((successful_response = echo_endpoint(request, path, path_len, sd)))
	{
		return successful_response;
	}
	if ((successful_response = user_agent_endpoint(request, path, path_len, sd)))
	{
		return successful_response;
	}
	if ((successful_response = files_endpoint(request, path, path_len, method, args, sd)))
	{
		return successful_response;
	}
	return false;
}

// Parse request (path, method), route to root, echo, user-agent, or files; send response or 404.
static void handle_request(char *request, size_t request_len, program_args args, int sd)
{
	char path_buffer[BUFFER_SIZE];
	char method_buffer[sizeof(char) * 5];

	int path_len = extract_path(request, request_len, path_buffer, sizeof(path_buffer));
	int method_len = extract_method(request, request_len, method_buffer, sizeof(method_buffer));

	if (path_len < 0 || method_len < 0)
	{
		return;
	}

	bool client_wants_close = has_header_field_value(request, "Connection", "close");

	// Handle root path
	if (strcmp(path_buffer, "/") == 0)
	{
		char *response = (char *)malloc(BUFFER_SIZE);
		snprintf(response, BUFFER_SIZE,
						 "HTTP/1.1 200 OK\r\n"
						 "%s"
						 "\r\n",
						 client_wants_close ? "Connection: close\r\n" : "");

		send(sd, response, strlen(response), 0);
		free(response);
		return;
	}

	// Try echo, user-agent, or files endpoints
	bool successful_response = handle_endpoint(request, path_buffer, method_buffer, args, sd);
	if (successful_response)
	{
		return;
	}

	// No matching route: send 404 Not Found
	char *response = (char *)malloc(BUFFER_SIZE);
	snprintf(response, BUFFER_SIZE,
					 "HTTP/1.1 404 Not Found\r\n"
					 "%s"
					 "\r\n",
					 client_wants_close ? "Connection: close\r\n" : "");

	send(sd, response, strlen(response), 0);
	free(response);
	return;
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

// Main loop: accept clients, multiplex I/O with select(), handle requests and timeouts.
// Does not return under normal operation (infinite loop).
static int process_clients(int server_fd, program_args args)
{
	printf("Waiting for client connections...\n");

	struct sockaddr_in client_addr;
	socklen_t client_addr_len = sizeof(client_addr);

	fd_set readfds;
	client_connection client_connections[MAX_CLIENTS] = {0};
	int i, sd, max_sd, activity;

	while (true)
	{
		FD_ZERO(&readfds);
		FD_SET(server_fd, &readfds);
		max_sd = server_fd;

		// Add active client sockets to the select set
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			sd = client_connections[i].fd;
			if (sd > 0)
			{
				FD_SET(sd, &readfds);
			}
			if (sd > max_sd)
			{
				max_sd = sd;
			}
		}

		// Wait for activity on the server socket or any client socket
		activity = select(max_sd + 1, &readfds, NULL, NULL, NULL);

		if (activity < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			fprintf(stderr, "Select error: %s\n", strerror(errno));
			continue;
		}

		// Accept new incoming connections
		if (FD_ISSET(server_fd, &readfds))
		{
			if ((sd = accept(server_fd, (struct sockaddr *)&client_addr, &client_addr_len)) < 0)
			{
				fprintf(stderr, "Accept failed: %s\n", strerror(errno));
				continue;
			}

			printf("Client connected\n");

			bool slot_found = false;
			for (i = 0; i < MAX_CLIENTS; i++)
			{
				if (client_connections[i].fd == 0)
				{
					client_connections[i] = (client_connection){.fd = sd, .last_active = time(NULL)};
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

		// Close clients that have exceeded CLIENT_TIMEOUT with no activity
		time_t now = time(NULL);
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			sd = client_connections[i].fd;
			if (sd > 0 && difftime(now, client_connections[i].last_active) > CLIENT_TIMEOUT)
			{
				fprintf(stderr, "Client connection timed out (fd=%d)\n", sd);
				close(sd);
				client_connections[i] = (client_connection){0};
			}
		}

		// Process readable client sockets: read request and send response
		for (i = 0; i < MAX_CLIENTS; i++)
		{
			client_connection c_conn = client_connections[i];
			sd = c_conn.fd;
			if (sd <= 0 || !FD_ISSET(sd, &readfds))
			{
				continue;
			}

			char *request = (char *)malloc(BUFFER_SIZE);
			if (request == NULL)
			{
				fprintf(stderr, "Failed to allocate memory for request buffer\n");
				close(sd);
				client_connections[i] = (client_connection){0};
				continue;
			}

			ssize_t bytes_received = read(sd, request, BUFFER_SIZE - 1);
			if (bytes_received <= 0)
			{
				if (bytes_received < 0)
				{
					fprintf(stderr, "Read error: %s\n", strerror(errno));
				}
				close(sd);
				client_connections[i] = (client_connection){0};
				free(request);
				continue;
			}

			request[bytes_received] = '\0';
			printf("Received request:\n%s\n", request);
			handle_request(request, (size_t)bytes_received, args, sd);
			time(&client_connections[i].last_active);

			if (has_header_field_value(request, "Connection", "close"))
			{
				close(sd);
				client_connections[i] = (client_connection){0};
			}
			free(request);
		}
	}

	return 0;
}

// Parse argv for --directory <path>; used as base for /files/ endpoint.
static program_args handle_argument_flags(int argc, char *argv[])
{
	program_args args = {.dir_path = NULL};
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

	puts("Shutting down server...");
	close(server_fd);

	return (result == 0) ? 0 : 1;
}
