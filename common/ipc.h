#pragma once

#include <cstdint>

struct cef_plane_info {
    uint64_t offset;
    uint64_t size;
    uint32_t stride;
};

struct cef_paint {
    uint32_t format;
    uint64_t modifier;
    uint32_t plane_count;
    cef_plane_info planes[4];
};

int create_socket(const char* socket_path);
int connect_socket(int socket, const char* socket_path);
bool write_fds(int sock, size_t fd_count, const int *fds, size_t data_len, void *data);
bool read_fds(int sock, size_t fd_count, int *fds, size_t data_len, void *data);
void close_socket(int sock);