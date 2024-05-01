#include "../include/network.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int create_tcp_socket() {
    int ret;
    int sock_fd = socket(AF_INET6, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        perror("socket");
        return -1;
    }
    int no = 0;
    ret = setsockopt(sock_fd, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof(no));
    if (ret == -1) {
        perror("setsockopt");
        close(sock_fd);
        return -1;
    }

    return sock_fd;
}

int create_client_tcp_socket(char *ip, int port) {
    int ret;
    if (strcmp(ip, "localhost") == 0) {
        ip = "::1";
    }

    int sock_fd = create_tcp_socket();
    if (sock_fd == -1) {
        return -1;
    }

    struct sockaddr_in6 addr = {0};
    addr.sin6_family = AF_INET6;
    inet_pton(AF_INET6, ip, &addr.sin6_addr);
    addr.sin6_port = htons(port);

    ret = connect(sock_fd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret == -1) {
        perror("connect");
        close(sock_fd);
        return -1;
    }

    return sock_fd;
}

int create_server_tcp_socket(int port) {
    int ret;

    int sock_fd = create_tcp_socket();
    if (sock_fd == -1) {
        return -1;
    }

    struct sockaddr_in6 addr = {0};
    addr.sin6_family = AF_INET6;
    addr.sin6_addr = in6addr_any;
    addr.sin6_port = htons(port);

    ret = bind(sock_fd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret == -1) {
        perror("bind");
        return -1;
    }
    ret = listen(sock_fd, 0);
    if (ret == -1) {
        perror("listen");
        close(sock_fd);
        return -1;
    }

    return sock_fd;
}

int create_udp_socket() {
    int ret;
    int sock_fd = socket(AF_INET6, SOCK_DGRAM, 0);
    if (sock_fd == -1) {
        perror("socket");
        return -1;
    }
    int no = 0;
    ret = setsockopt(sock_fd, IPPROTO_IPV6, IPV6_V6ONLY, &no, sizeof(no));
    if (ret == -1) {
        perror("setsockopt");
        close(sock_fd);
        return -1;
    }

    return sock_fd;
}

int create_server_udp_socket(int port) {
    int ret;

    int sock_fd = create_udp_socket();
    if (sock_fd == -1) {
        return -1;
    }

    struct sockaddr_in6 addr = {0};
    addr.sin6_family = AF_INET6;
    addr.sin6_addr = in6addr_any;
    addr.sin6_port = htons(port);

    ret = bind(sock_fd, (struct sockaddr *)&addr, sizeof(addr));
    if (ret == -1) {
        perror("bind");
        return -1;
    }

    return sock_fd;
}
