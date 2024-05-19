#include "../include/client.h"

#include "../include/io.h"
#include "../include/network.h"
#include <arpa/inet.h>
#include <net/if.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define BUF_SIZE 4096
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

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

int decode_full_grid(uint8_t *buf, int *d_width, int *d_height, uint8_t **d_data) {
    if (ntohs(((uint16_t *)buf)[0]) >> 3 != 11) {
        return -1;
    }
    int w = ntohs(buf[5] << 8);
    int h = ntohs(buf[4] << 8);
    *d_width = w;
    *d_height = h;
    if (*d_data == NULL) {
        *d_data = malloc(sizeof(uint8_t) * w * h);
        if (*d_data == NULL) {
            perror("malloc");
            return -1;
        }
    }
    for (int i = 0; i < w * h; ++i) {
        (*d_data)[i] = ntohs(buf[i + 6] << 8);
    }

    return 0;
}

int receive_full_grid(int udp_sock, int *d_width, int *d_height, uint8_t **d_data) {
    int ret;

    uint8_t buf[BUF_SIZE];
    ret = multicast_receive(udp_sock, buf, BUF_SIZE);
    if (ret == -1) {
        return -1;
    }

    return decode_full_grid(buf, d_width, d_height, d_data);
}

int decode_diff(uint8_t *buf, int *d_nb, uint8_t **d_data) {
    if (ntohs(((uint16_t *)buf)[0]) >> 3 != 12) {
        return -1;
    }
    int nb = ntohs(buf[4] << 8);
    *d_nb = nb;
    *d_data = malloc(sizeof(uint8_t) * nb * 3);
    if (*d_data == NULL) {
        perror("malloc");
        return -1;
    }
    for (int i = 0; i < sizeof(uint8_t) * nb * 3; ++i) {
        (*d_data)[i] = ntohs(buf[i + 5] << 8);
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

int receive_and_process_game_state_update(int mc_sock, int width, int height, uint8_t **d_data) {
    int ret;

    uint8_t buf[BUF_SIZE];
    ret = multicast_receive(mc_sock, buf, BUF_SIZE);
    if (ret == -1) {
        return -1;
    }

    uint8_t *diff;
    int nb;
    if (decode_full_grid(buf, &width, &height, d_data) == 0) {
        return 0;
    } else if (decode_diff(buf, &nb, &diff) == 0) {
        grid_apply_diff(width, height, *d_data, nb, diff);
        free(diff);
        return 0;
    }
    return -1;
}

int send_action(bool duos, int p_id, int team, int udp_sock, char *addr, int udp_port, int n_input, Input input) {
    Action a;
    switch (input) {
        case INPUT_NONE:
            return 0;

        case INPUT_MOVE_N:
            a = ACTION_MOVE_N;
            break;
        case INPUT_MOVE_E:
            a = ACTION_MOVE_E;
            break;
        case INPUT_MOVE_S:
            a = ACTION_MOVE_S;
            break;
        case INPUT_MOVE_W:
            a = ACTION_MOVE_W;
            break;

        case INPUT_BOMB:
            a = ACTION_PLACE_BOMB;
            break;

        default:
            return 0;
    }

    uint16_t message[2];
    message[0] = htons(team + (p_id << 1) + ((duos ? 6 : 5) << 3));
    message[1] = htons((n_input << 3) + ((int)a));

    return udp_send(udp_sock, addr, udp_port, message, sizeof(uint16_t) * 2);
}

int send_chat_message(int tcp_sock, int p_id, int team, bool all_chat, char *message, int len) {
    int ret;

    int codereq = all_chat ? 13 : 14;
    uint8_t header[3];
    ((uint16_t *)header)[0] = htons((codereq << 3) + (p_id << 1) + team);
    header[2] = htons(len) >> 8;
    ret = tcp_send(tcp_sock, header, 3);
    if (ret < 0) {
        return -1;
    }
    ret = tcp_send(tcp_sock, message, len);
    return ret < 0 ? -1 : 0;
}

void bomberman_client(char *addr, int port, bool duos) {
    int tcp_sock = create_client_tcp_socket(addr, port);
    if (tcp_sock == -1) {
        exit(EXIT_FAILURE);
    }
    printf("Connected successfully\n");

    int ret = send_server_join_message(tcp_sock, duos);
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
    uint8_t *data = NULL;
    ret = receive_full_grid(mc_sock, &width, &height, &data);
    if (ret == -1) {
        exit(EXIT_FAILURE);
    }

    view_init();
    view_draw_game(width, height, data);

    int n_input = 0;
    fd_set set;
    char end_message[BUF_SIZE];
    bool chat_focused = false;
    char chat_buf[BUF_SIZE];
    int chat_off;
    bool all_chat;
    while (true) {
        FD_ZERO(&set);
        FD_SET(tcp_sock, &set);
        FD_SET(mc_sock, &set);
        ret = select(MAX(mc_sock, tcp_sock) + 1, &set, NULL, NULL, NULL);
        if (ret == -1) {
            perror("select");
            free(data);
            exit(EXIT_FAILURE);
        }

        /* INCOMING CHAT AND END OF GAME */
        if (FD_ISSET(tcp_sock, &set)) {
            uint16_t header;
            ret = tcp_receive(tcp_sock, &header, sizeof(header));
            if (ret < 0) {
                free(data);
                view_close();
                exit(EXIT_FAILURE);
            }
            int codereq = ntohs(header) >> 3;
            if (codereq == 13 || codereq == 14) {
                char buf[BUF_SIZE];
                uint8_t len;
                ret = tcp_receive(tcp_sock, &len, 1);
                if (ret < 0) {
                    free(data);
                    view_close();
                    exit(EXIT_FAILURE);
                }
                len = ntohs(len << 8);
                ret = tcp_receive(tcp_sock, buf, len);
                if (ret < 0) {
                    free(data);
                    view_close();
                    exit(EXIT_FAILURE);
                }
                buf[len] = '\0';
                view_add_chat_message((ntohs(header) >> 1) % 4, buf);
                view_draw_chat();
            } else if ((duos && codereq == 16) || (!duos && codereq == 15)) {
                if (duos) {
                    snprintf(end_message, BUF_SIZE, "Team %d won !\n", ntohs(header) % 2);
                } else {
                    snprintf(end_message, BUF_SIZE, "Player %d won !\n", (ntohs(header) >> 1) % 4);
                }
                break;
            }
        }
        /* GAME STATE UPDATES */
        if (FD_ISSET(mc_sock, &set)) {
            ret = receive_and_process_game_state_update(mc_sock, width, height, &data);
            if (ret == -1) {
                free(data);
                view_close();
                exit(EXIT_FAILURE);
            }
        }

        view_draw_game(width, height, data);

        /* PROCESS INPUT */
        if (chat_focused) { /* if chat is focused, input fills chat_buf */
            int input = input_get_key();
            while (input != -1 && chat_focused) {
                switch (input) {
                    case '\n':
                        if (chat_buf > 0) {
                            chat_buf[chat_off] = '\0';
                            ret = send_chat_message(tcp_sock, p_id, team, all_chat, chat_buf, chat_off);
                            if (ret != 0) {
                                free(data);
                                view_close();
                                exit(EXIT_FAILURE);
                            }
                            view_add_chat_message(p_id, chat_buf);
                        }
                        chat_focused = false;
                        view_chat_mode(false);
                        view_draw_chat();
                        break;

                    case KEY_BACKSPACE:
                        chat_off = MAX(0, chat_off - 1);
                        chat_buf[chat_off] = '\0';
                        break;

                    default:
                        if (chat_off > BUF_SIZE - 1) {
                            break;
                        }
                        if (input > 0 && input < 128) {
                            chat_buf[chat_off] = input;
                            ++chat_off;
                        }
                        break;
                }
                input = input_get_key();
            }
        } else { /* if game is focused, input controls game */
            Input input;
            while ((input = input_get()) != INPUT_NONE) {
                if (input == INPUT_CHAT || input == INPUT_ALL_CHAT) {
                    chat_focused = true;
                    view_chat_mode(true);
                    chat_off = 0;
                    all_chat = !duos || input == INPUT_ALL_CHAT;
                    break;
                }

                ret = send_action(duos, p_id, team, udp_sock, addr, udp_port, n_input, input);
                if (ret == -1) {
                    free(data);
                    view_close();
                    exit(EXIT_FAILURE);
                }
                n_input = (n_input + 1) & 0b1111111111111;
            }
        }
    }

    free(data);
    view_close();

    printf("%s", end_message);

    exit(EXIT_SUCCESS);
}
