#include "../include/client.h"

#include "../include/io.h"
#include "../include/network.h"
#include <arpa/inet.h>
#include <complex.h>
#include <net/if.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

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

int receive_full_grid(int udp_sock, int *d_width, int *d_height, uint8_t **d_data) {
    int ret;

    uint16_t m[3];
    ret = multicast_receive(udp_sock, m, sizeof(uint16_t) * 3);
    if (ret == -1) {
        return -1;
    }
    if (ntohs(m[0]) >> 3 != 11) {
        return -1;
    }
    int w = ntohs(((uint8_t *)m)[5] << 8);
    int h = ntohs(((uint8_t *)m)[4] << 8);
    *d_width = w;
    *d_height = h;
    *d_data = malloc(sizeof(uint8_t) * w * h);
    if (*d_data == NULL) {
        perror("malloc");
        return -1;
    }
    ret = multicast_receive(udp_sock, *d_data, sizeof(uint8_t) * w * h);
    if (ret == -1) {
        free(*d_data);
        return -1;
    }
    for (int i = 0; i < sizeof(uint8_t) * w * h; ++i) {
        (*d_data)[i] = ntohs((*d_data)[i] << 8);
    }

    return 0;
}

int receive_diff(int udp_sock, int *d_nb, uint8_t **d_data) {
    int ret;

    uint8_t m[5];
    ret = multicast_receive(udp_sock, m, sizeof(uint8_t) * 5);
    if (ret == -1) {
        return -1;
    }
    if (ntohs(((uint16_t *)m)[0]) >> 3 != 12) {
        return -1;
    }
    int nb = ntohs(m[4] << 8);
    *d_nb = nb;
    *d_data = malloc(sizeof(uint8_t) * nb * 3);
    if (*d_data == NULL) {
        perror("malloc");
        return -1;
    }
    ret = multicast_receive(udp_sock, *d_data, sizeof(uint8_t) * nb * 3);
    if (ret == -1) {
        free(*d_data);
        return -1;
    }
    for (int i = 0; i < sizeof(uint8_t) * nb * 3; ++i) {
        uint8_t test = ntohs((*d_data)[i] << 8);
        (*d_data)[i] = test;
    }

    return 0;
}

void grid_apply_diff(int width, int height, uint8_t *grid, int nb, uint8_t *data) {
    int x, y;
    uint8_t v;
    for (int i = 0; i < nb; ++i) {
        y = data[i * 3];
        x = data[i * 3 + 1];
        v = data[i * 3 + 2];
        grid[width * y + x] = v;
    }
}

int send_action(bool duos, int p_id, int team, int udp_sock, char *addr, int udp_port, int n_input, Input input) {
    Action a;
    switch (input) {
        case INPUT_NONE:
            return 0;

        case INPUT_MOVE_N:
            a = ACTION_MOVE_N;
        case INPUT_MOVE_E:
            a = ACTION_MOVE_E;
        case INPUT_MOVE_S:
            a = ACTION_MOVE_S;
        case INPUT_MOVE_W:
            a = ACTION_MOVE_W;

        case INPUT_BOMB:
            a = ACTION_PLACE_BOMB;

        default:
            return 0;
    }

    uint16_t message[2];
    message[0] = htons(team + (p_id << 1) + ((duos ? 6 : 5) << 3));
    message[1] = htons((n_input << 3) + ((int)a));

    return udp_send(udp_sock, addr, udp_port, message, sizeof(uint16_t) * 2);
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
    if (mc_sock == -1) {
        exit(EXIT_FAILURE);
    }

    send_client_ready_message(tcp_sock, duos, p_id, team);

    int width, height;
    uint8_t *data;
    ret = receive_full_grid(mc_sock, &width, &height, &data);
    if (ret == -1) {
        exit(EXIT_FAILURE);
    }

    view_init();
    view_draw_game(width, height, data);

    int nb;
    uint8_t *diff;
    int n_input = 0;
    while (true) {
        ret = receive_diff(mc_sock, &nb, &diff);
        if (ret == -1) {
            exit(EXIT_FAILURE);
        }
        grid_apply_diff(width, height, data, nb, diff);
        free(diff);
        view_draw_game(width, height, data);
        Input input = input_get_key();
        while (input != INPUT_NONE) {
            ret = send_action(duos, p_id, team, udp_sock, addr, udp_port, n_input, input);
            if (ret == -1) {
                exit(EXIT_FAILURE);
            }
            n_input = (n_input + 1) | 0b1111111111111;
            input = input_get_key();
        }
    }
    free(data);
    view_close();

    exit(EXIT_SUCCESS);
}
