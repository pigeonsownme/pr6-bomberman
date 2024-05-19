#include "../include/client.h"
#include "../include/server.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

char *get_name_of_executable(char *argv0) {
    char *out = argv0;

    char *c = argv0;
    while (*c != '\0') {
        if (*c == '/') {
            out = c + 1;
        }
        ++c;
    }

    return out;
}

int main(int argc, char *argv[]) {
    char *exec_name = get_name_of_executable(argv[0]);
    if (strcmp(exec_name, "bomberman_server") == 0) {
        int port = 0;
        for (int i = 1; i < argc; ++i) {
            port = atoi(argv[i]);
            if (port == 0) {
                fprintf(stderr, "Usage: %s <[--port ]port>\n", exec_name);
                exit(EXIT_FAILURE);
            }
        }
        bomberman_server(port);
    } else {
        bool duos = false;
        int port = 0;
        char *addr = NULL;
        struct sockaddr_in test;
        for (int i = 1; i < argc; ++i) {
            if (strcmp("--duos", argv[i]) == 0 || strcmp("-d", argv[i]) == 0) {
                duos = true;
            } else if (strcmp("--free-for-all", argv[i]) == 0 || strcmp("-ffa", argv[i]) == 0) {
                duos = false;
            } else if (strcmp("--port", argv[i]) == 0 || strcmp("-p", argv[i]) == 0) {
                ++i;
                if (i >= argc) {
                    fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n",
                            exec_name);
                    exit(EXIT_FAILURE);
                }
                port = atoi(argv[i]);
                if (port == 0) {
                    fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n",
                            exec_name);
                    exit(EXIT_FAILURE);
                }
            } else if (strcmp("--address", argv[i]) == 0 || strcmp("-a", argv[i]) == 0) {
                ++i;
                if (i >= argc) {
                    fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n",
                            exec_name);
                    exit(EXIT_FAILURE);
                }
                if (strcmp("localhost", argv[i]) == 0 || inet_pton(AF_INET6, argv[i], &test) == 1) {
                    addr = argv[i];
                } else {
                    fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n",
                            exec_name);
                    exit(EXIT_FAILURE);
                }
            } else if (strcmp("localhost", argv[i]) == 0 || inet_pton(AF_INET6, argv[i], &test) == 1) {
                addr = argv[i];
            } else if (addr != NULL && port == 0) {
                port = atoi(argv[i]);
                if (port == 0) {
                    fprintf(stderr, "Usage: %s [--duos] address port\n", exec_name);
                    exit(EXIT_FAILURE);
                }
            } else {
                fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n", exec_name);
                exit(EXIT_FAILURE);
            }
        }

        if (addr == NULL) {
            fprintf(stderr, "Usage: %s [--duos|--free-for-all] <[--address ]address> <[--port ]port>\n", exec_name);
            exit(EXIT_FAILURE);
        }
        bomberman_client(addr, port, duos);
    }
}
