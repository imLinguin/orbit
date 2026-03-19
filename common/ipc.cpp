#include <sys/un.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#include "ipc.h"

#include <vector>

int create_socket(const char *socket_path) {
    int sock = socket(AF_UNIX, SOCK_DGRAM, 0);
    if (sock < 0) {
        return -1;
    }

    int flags = fcntl(sock, F_GETFL);
    if (flags >= 0) {
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    }

    sockaddr_un addr{};
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

    unlink(socket_path);
    if (bind(sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }

    return sock;
}

int connect_socket(int sock, const char *socket_path) {
    sockaddr_un addr{};
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

    if (connect(sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        close(sock);
        return -1;
    }

    return sock;
}

bool write_fds(int sock, size_t fd_count, const int *fds, size_t data_len, void *data) {
    msghdr msg{nullptr};
    char ancillary_buffer[256];

    iovec io = {.iov_base = data, .iov_len = data_len};
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = ancillary_buffer;
    msg.msg_controllen = sizeof(ancillary_buffer);

    cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
    cmsg->cmsg_level = SOL_SOCKET;
    cmsg->cmsg_type = SCM_RIGHTS;
    cmsg->cmsg_len = CMSG_LEN(fd_count * sizeof(int));

    memmove(CMSG_DATA(cmsg), fds, fd_count * sizeof(int));

    msg.msg_controllen = CMSG_SPACE(fd_count * sizeof(int));

    return sendmsg(sock, &msg, 0) >= 0;
}


bool read_fds(int sock, size_t fd_count, int *fds, size_t data_len, void *data) {
    msghdr msg{nullptr};

    iovec io = {.iov_base = data, .iov_len = data_len};
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;

    char c_buffer[256];
    msg.msg_control = c_buffer;
    msg.msg_controllen = sizeof(c_buffer);

    if (recvmsg(sock, &msg, 0) < 0) {
        return false;
    }

    cmsghdr *cmsg = CMSG_FIRSTHDR(&msg);
    memmove(fds, CMSG_DATA(cmsg), fd_count * sizeof(int));

    return true;
}

void close_socket(int sock) {
    if (sock >= 0) {
        close(sock);
    }
}
