#include "../include/network.h"

#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 12345

void bomberman_server() {
    int server_sock = create_server_tcp_socket(PORT);
    if (server_sock == -1) {
        exit(EXIT_FAILURE);
    }

    while (true) {
        int client_sock = accept(server_sock, NULL, NULL);
        printf("A client has connected\n");

        sleep(1);

        char *message = "Hello !!! UwU\nHow's it going ? OwO\n";
        int len = strlen(message);

        uint16_t header = htons(len);
        write(client_sock, &header, sizeof(header));
        printf("Sent header (%d)\n", len);

        sleep(1);

        int offset = 0;
        int written;
        while (offset < len) {
            written = write(client_sock, message, strlen(message));
            if (written == -1) {
                perror("write");
                close(client_sock);
                close(server_sock);
                exit(EXIT_FAILURE);
            }
            offset += written;
        }

        printf("Message sent successfully. Closing connection...\n");

        sleep(1);

        close(client_sock);
    }
}

void bomberman_client() {
    int sock = create_client_tcp_socket("localhost", PORT);
    if (sock == -1) {
        exit(EXIT_FAILURE);
    }
    printf("Connected successfully\n");

    sleep(1);

    char buf[1024];

    uint16_t len;
    read(sock, &len, sizeof(uint16_t));
    len = ntohs(len);
    printf("Received header (%d)\n", len);

    sleep(1);

    int offset = 0;
    int received = 0;
    while (offset < len) {
        received = read(sock, buf + offset, len - offset);
        if (received == -1) {
            perror("read");
            close(sock);
            exit(EXIT_FAILURE);
        }
        offset += received;
    }
    buf[offset] = '\0';
    printf("Received message :\n%s", buf);

    sleep(1);

    printf("Closing connection.\n");
    close(sock);
}

int main(int argc, char *argv[]) {
    if (argc >= 2 && strcmp(argv[1], "-s") == 0) {
        bomberman_server();
    } else {
        bomberman_client();
    }
}
