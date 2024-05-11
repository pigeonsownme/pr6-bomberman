#include "../include/client.h"

#include "../include/network.h"
#include "../include/io.h"
#include <arpa/inet.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <pthread.h>
#include <net/if.h>

int send_server_join_message(int server_tcp_sock, bool duos) {
    uint16_t message = htons((duos ? 2 : 1) << 3);
    int ret = tcp_send(server_tcp_sock, &message, sizeof(uint16_t));
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int receive_lobby_join_message(int server_tcp_sock, uint16_t dest[11]) {
    int ret;
    ret = tcp_receive(server_tcp_sock, dest, sizeof(uint16_t) * 11);
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int send_client_ready_message(int tcp_sock, bool duos, int p_id, int team) {
    uint16_t message = htons((duos ? 4 : 3) << 3);
    message |= htons(p_id << 1);
    message |= htons(team);
    int ret = tcp_send(tcp_sock, &message, sizeof(uint16_t));
    if (ret == -1) {
        return -1;
    }

    return 0;
}

void bomberman_client(char *addr, int port, bool duos) {
    int tcp_sock = create_client_tcp_socket(addr, port);
    if (tcp_sock == -1) {
        exit(EXIT_FAILURE);
    }
    printf("Connected successfully\n");

    int ret = send_server_join_message(tcp_sock, false);
    if (ret == -1) {
        close(tcp_sock);
        exit(EXIT_FAILURE);
    }

    uint16_t message[11];
    ret = receive_lobby_join_message(tcp_sock, message);
    if (ret == -1) {
        close(tcp_sock);
        exit(EXIT_FAILURE);
    }

    int p_id = (ntohs(message[0]) % 8) >> 1;
    printf("ID: %d\n", p_id);
    bool team = ntohs(message[0]) % 2;
    printf("TEAM: %d\n", team);
    int udp_port = ntohs(message[1]);
    printf("UDP PORT: %d\n", udp_port);
    int mc_port = ntohs(message[2]);
    printf("MULTICAST PORT: %d\n", mc_port);
    struct in6_addr mc_addr = {0};
    memcpy(&mc_addr, message + 3, 16);
    char buf[100];
    const char *r = inet_ntop(AF_INET6, (void *)&mc_addr, buf, sizeof(buf));
    if (r == NULL) {
        perror("inet_ntop");
        exit(EXIT_FAILURE);
    }
    printf("MULTICAST ADDRESS: %s\n", buf);

    int udp_sock = create_udp_socket();
    if (udp_sock == -1) {
        exit(EXIT_FAILURE);
    }

    int mc_sock = create_multicast_receiver_socket(mc_addr, mc_port);
    send_client_ready_message(tcp_sock, duos, p_id, team);

    uint16_t m[3];
    ret = multicast_receive(mc_sock, m, sizeof(uint16_t) * 3);
    if (ntohs(m[0]) >> 3 != 11) {
        exit(EXIT_FAILURE);
    }
    int w = ntohs(((uint8_t *)m)[5] << 8);
    int h = ntohs(((uint8_t *)m)[4] << 8);
    uint8_t *data = malloc(sizeof(uint8_t) * w * h);
    if (data == NULL) {
        exit(EXIT_FAILURE);
    }
    fprintf(stderr, "Receiving %ld bytes from server.\n", sizeof(uint8_t) * w * h);
    ret = multicast_receive(mc_sock, data, sizeof(uint8_t) * w * h);
    fprintf(stderr, "%s\n", ret == -1 ? "Failure" : "Success");
    for (int i = 0; i < sizeof(uint8_t) * w * h; ++i) {
        data[i] = ntohs(data[i] << 8);
    }

    view_init();
    view_draw_game(w, h, data);
    sleep(10);
    view_close();

    exit(EXIT_SUCCESS);
}
