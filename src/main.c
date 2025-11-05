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

int main() {
	// Disable output buffering
	setbuf(stdout, NULL);
 	setbuf(stderr, NULL);

	printf("Logs from your program will appear here!\n");

	int server_fd, client_addr_len;
	struct sockaddr_in client_addr;
	
	server_fd = socket(AF_INET, SOCK_STREAM, 0);
	if (server_fd == -1) {
		printf("Socket creation failed: %s...\n", strerror(errno));
		return 1;
	}
	
	// Since the tester restarts the program quite often, setting SO_REUSEADDR
	// ensures that we don't run into 'Address already in use' errors
	int reuse = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) < 0) {
		printf("SO_REUSEADDR failed: %s \n", strerror(errno));
		return 1;
	}
	
	struct sockaddr_in serv_addr = { .sin_family = AF_INET ,
									 .sin_port = htons(4221),
									 .sin_addr = { htonl(INADDR_ANY) },
									};
	
	if (bind(server_fd, (struct sockaddr *) &serv_addr, sizeof(serv_addr)) != 0) {
		printf("Bind failed: %s \n", strerror(errno));
		return 1;
	}
	
	int connection_backlog = 5;
	if (listen(server_fd, connection_backlog) != 0) {
		printf("Listen failed: %s \n", strerror(errno));
		return 1;
	}
	
	printf("Waiting for a client to connect...\n");
	client_addr_len = sizeof(client_addr);
	
	int new_socketfd = accept(server_fd, (struct sockaddr *) &client_addr, (socklen_t *)&client_addr_len);
	printf("Client connected\n");
	
	char read_buffer[BUFFER_SIZE];
	char* write_buffer = "HTTP/1.1 200 OK\r\n\r\n";
	ssize_t bytes_received = read(new_socketfd, read_buffer, BUFFER_SIZE - 1);

	if (bytes_received < 0) {
		printf("Failed to read request: %s \n", strerror(errno));
		return 1;
	}

	if (bytes_received > 0) {
		char route_buffer[BUFFER_SIZE];
		int route_idx = 0;
		bool route_start = false;
		for (int i = 0; i < bytes_received; i++) {
			if (read_buffer[i] == ' ' && route_start) {
				break;
			}
			if (read_buffer[i] == '/' && !route_start) {
				route_start = true;
			}
			if (route_start) {
				route_buffer[route_idx++] = read_buffer[i];
			}
		}
		route_buffer[route_idx] = '\0';
		if (strcmp(route_buffer, "/") != 0) {
			write_buffer = "HTTP/1.1 404 Not Found\r\n\r\n";
		}
	}

	send(new_socketfd, write_buffer, strlen(write_buffer), 0);
	close(server_fd);
	return 0;
}
