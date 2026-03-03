#pragma once

#include <sys/socket.h>

int create_socket(const char* socket_path);
int connect_socket(int socket, const char* socket_path);
int write_fd(int sock, int fd, void *data, size_t data_len);
int read_fd(int sock, int *fd, void *data, size_t data_len);
void close_socket(int sock);