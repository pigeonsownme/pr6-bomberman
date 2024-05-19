#include "../include/network.h"

#include <net/if.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int tcp_send(int sock, void *start, size_t len) {
    int offset = 0;
    int written = 0;
    while (offset < len) {
        written = write(sock, ((char *)start) + offset, len - offset);
        switch (written) {
            case 0:
                return -2;
            case -1:
                perror("write");
                return -1;
            default:
                offset += written;
        }
    }
    return 0;
}

int tcp_receive(int sock, void *dest, size_t len) {
    int offset = 0;
    int r;
    while (offset < len) {
        r = read(sock, ((char *)dest) + offset, len - offset);
        switch (r) {
            case -1:
                perror("read");
                return -1;
            case 0:
                return -2;
            default:
                offset += r;
        }
    }
    return 0;
}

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
    int yes = 1;
    setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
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
    ret = inet_pton(AF_INET6, ip, &addr.sin6_addr);
    if (ret != 1) {
        fprintf(stderr, "Address invalid\n");
        close(sock_fd);
        return -1;
    }
    addr.sin6_scope_id = 2;
    if (addr.sin6_scope_id == 0) {
        perror("if_nametoindex");
        close(sock_fd);
        return -1;
    }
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
    int yes = 1;
    setsockopt(sock_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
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

int create_multicast_receiver_socket(struct in6_addr mc_addr, int mc_port) {
    int ret;

    int sock = create_udp_socket();
    if (sock == -1) {
        return -1;
    }

    struct sockaddr_in6 bind_addr = {0};
    bind_addr.sin6_family = AF_INET6;
    bind_addr.sin6_addr = in6addr_any;
    bind_addr.sin6_port = htons(mc_port);

    ret = bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr));
    if (ret == -1) {
        perror("bind");
        close(sock);
        return -1;
    }

    struct ipv6_mreq mreq = {0};
    mreq.ipv6mr_multiaddr = mc_addr;
    mreq.ipv6mr_interface = 0;

    ret = setsockopt(sock, IPPROTO_IPV6, IPV6_JOIN_GROUP, &mreq, sizeof(mreq));
    if (ret == -1) {
        perror("setsockopt");
        close(sock);
        return -1;
    }

    return sock;
}

int multicast_receive(int sock, void *dest, size_t len) {
    int r = read(sock, dest, len);
    if (r == -1) {
        perror("read");
        return -1;
    }
    return r;
}

int multicast_send(int sock, struct sockaddr_in6 addr, void *start, size_t len) {
    int ret = sendto(sock, start, len, 0, (struct sockaddr *)&addr, sizeof(addr));
    if (ret == -1) {
        perror("sendto");
        return -1;
    }
    return ret;
}

int udp_send(int sock, char *addr, int port, void *start, size_t len) {
    int ret;

    if (strcmp("localhost", addr) == 0) {
        addr = "::1";
    }

    struct sockaddr_in6 a = {0};
    a.sin6_family = AF_INET6;
    ret = inet_pton(AF_INET6, addr, &a.sin6_addr);
    if (ret != 1) { // inet_pton returns 1 on success (why?)
        return -1;
    }
    a.sin6_port = htons(port);

    ret = sendto(sock, start, len, 0, (struct sockaddr *)&a, sizeof(a));
    if (ret == -1) {
        perror("sendto");
        return -1;
    }
    return ret;
}

int udp_receive(int sock, void *dest, size_t len) {
    int r;
    r = read(sock, dest, len);
    switch (r) {
        case -1:
            perror("read");
            return -1;
        case 0:
            return -2;
        default:
            return r;
    }
}
