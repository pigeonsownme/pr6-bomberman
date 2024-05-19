#include "../include/server.h"

#include "../include/game.h"
#include "../include/network.h"
#include <arpa/inet.h>
#include <assert.h>
#include <bits/pthreadtypes.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define MC_ADDR "ff0e::abcd"
#define PLAYER_TIMEOUT 10
#define FREQ 50
#define BUF_SIZE 4096
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct Client {
    bool joined;
    int tcp_sock;
    struct timeval since_joined;
    bool ready;
} Client;

typedef struct Lobby {
    bool in_use;
    Client clients[4];
    bool duos;
    int udp_sock;
    int mc_sock;
    int udp_port;
    int mc_port;
    struct sockaddr_in6 mc_addr;
} Lobby;

int lobby_ports_start;
Lobby lobbies[N_LOBBIES] = {0};
/* One for each lobby. */
pthread_t threads[N_LOBBIES] = {0};
/* One for each lobby. */
pthread_mutex_t locks[N_LOBBIES] = {0};

int server_init(int _lobby_ports_start) {
    srand(time(NULL));

    lobby_ports_start = _lobby_ports_start;

    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    for (int i = 0; i < N_LOBBIES; ++i) {
        pthread_mutex_init(locks + i, &attr);
    }
    pthread_mutexattr_destroy(&attr);

    return 0;
}

/* Returns `true` if lobby `l_index` is full and all of its clients are ready to play. */
bool lobby_ready_to_play(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    for (int i = 0; i < 4; ++i) {
        if (!lobbies[l_index].clients[i].joined || !lobbies[l_index].clients[i].ready) {
            pthread_mutex_unlock(&locks[l_index]);
            return false;
        }
    }

    pthread_mutex_unlock(&locks[l_index]);
    return true;
}

/* Kicks client `p_id` from lobby `l_index`. */
void lobby_client_kick(int l_index, int p_id) {
    pthread_mutex_lock(&locks[l_index]);

    close(lobbies[l_index].clients[p_id].tcp_sock);
    lobbies[l_index].clients[p_id].ready = false;
    lobbies[l_index].clients[p_id].joined = false;
    lobbies[l_index].clients[p_id].since_joined.tv_sec = 0;
    lobbies[l_index].clients[p_id].since_joined.tv_usec = 0;

    pthread_mutex_unlock(&locks[l_index]);
}

/* Returns `0` if the message is received correctly, and `-1` if the message isn't received properly, or is wrong. */
int receive_client_ready_message(int l_index, int p_id) {
    pthread_mutex_lock(&locks[l_index]);

    int ret;
    uint16_t message;
    ret = tcp_receive(lobbies[l_index].clients[p_id].tcp_sock, &message, sizeof(message));
    if (ret < 0) {
        pthread_mutex_unlock(&locks[l_index]);
        return -1;
    }

    int r_p_id = (ntohs(message) >> 1) % 4;
    if (p_id != r_p_id) {
        pthread_mutex_unlock(&locks[l_index]);
        return 1;
    }

    int codereq = ntohs(message) >> 3;
    if (codereq == 4) { // 4 = en equipes
        if (!lobbies[l_index].duos) {
            pthread_mutex_unlock(&locks[l_index]);
            return 1;
        }

        int team = ntohs(message) % 2;
        if (team != p_id % 2) {
            pthread_mutex_unlock(&locks[l_index]);
            return 1;
        }
    } else if (codereq != 3) {
        pthread_mutex_unlock(&locks[l_index]);
        return 1;
    }
    pthread_mutex_unlock(&locks[l_index]);
    return 0;
}

void close_lobby(int l_index) {
    pthread_mutex_lock(&locks[l_index]);

    for (int i = 0; i < 4; ++i) {
        lobby_client_kick(l_index, i);
    }
    close(lobbies[l_index].udp_sock);
    close(lobbies[l_index].mc_sock);
    lobbies[l_index].in_use = false;

    pthread_mutex_unlock(&locks[l_index]);
}

int send_full_grid(int l_index, Game *g) {
    int ret;

    SerialisedGameGrid s;
    ret = game_serialise_grid(g, &s);
    if (ret == -1) {
        return -1;
    }

    uint8_t buf[GRID_WIDTH * GRID_HEIGHT + 6];
    ((uint16_t *)buf)[0] = htons(11 << 3);
    ((uint16_t *)buf)[1] = s.num;
    buf[4] = s.height;
    buf[5] = s.width;
    memcpy(buf + 6, s.data, s.len);

    ret = multicast_send(lobbies[l_index].mc_sock, lobbies[l_index].mc_addr, buf, s.len + 6);
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int send_diff(int l_index, Game *g) {
    int ret;

    SerialisedGameDiff s;
    ret = game_serialise_diff(g, &s);
    if (ret == -1) {
        return -1;
    }

    uint8_t buf[BUF_SIZE];
    ((uint16_t *)buf)[0] = htons(12 << 3);
    ((uint16_t *)buf)[1] = s.num;
    buf[4] = s.nb;
    memcpy(buf + 5, s.data, s.len);

    ret = multicast_send(lobbies[l_index].mc_sock, lobbies[l_index].mc_addr, buf, s.len + 5);
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int receive_player_action(int l_index, int *d_p_id, int *d_num, Action *d_action) {
    uint8_t buf[BUF_SIZE];
    int ret = udp_receive(lobbies[l_index].udp_sock, buf, BUF_SIZE);
    if (ret < 0) {
        return -1;
    }
    int codereq = (ntohs(((uint16_t *)buf)[0])) >> 3;
    if ((lobbies[l_index].duos && codereq != 6) || (!lobbies[l_index].duos && codereq != 5)) {
        return -1;
    }
    *d_p_id = (ntohs(((uint16_t *)buf)[0]) & 0x0006) >> 1;
    *d_num = (ntohs(((uint16_t *)buf)[1]) & 0xfff8) >> 3;
    *d_action = (Action)(ntohs(((uint16_t *)buf)[1]) & 0x0007);

    return 0;
}

int receive_and_process_player_actions(int l_index, Game *g) {
    int ret;

    bool place_bomb[4] = {0};
    Action move[4] = {ACTION_NONE, ACTION_NONE, ACTION_NONE, ACTION_NONE};
    int nums[4] = {-1, -1, -1, -1};

    struct timeval no_wait = {0};

    int p_id;
    Action action;
    int num;
    fd_set set;
    while (true) {
        FD_ZERO(&set);
        FD_SET(lobbies[l_index].udp_sock, &set);
        select(lobbies[l_index].udp_sock + 1, &set, NULL, NULL, &no_wait);
        if (!FD_ISSET(lobbies[l_index].udp_sock, &set)) {
            break;
        }

        ret = receive_player_action(l_index, &p_id, &num, &action);
        if (ret == -1) {
            break;
        }

        if (action != ACTION_PLACE_BOMB) {
            if (nums[p_id] > 0b1111111110000 && nums[p_id] > num && nums[p_id] - num >= 32) {
                continue;
            } else if (nums[p_id] >= num) {
                continue;
            }
        }

        switch (action) {
            case ACTION_MOVE_N:
            case ACTION_MOVE_E:
            case ACTION_MOVE_S:
            case ACTION_MOVE_W:
                move[p_id] = action;
                break;

            case ACTION_PLACE_BOMB:
                place_bomb[p_id] = true;
                break;

            case ACTION_NONE:
                move[p_id] = ACTION_NONE;
                break;
        }
    }

    for (int i = 0; i < NB_PLAYERS; ++i) {
        game_execute_action(g, i, move[i]);
        if (place_bomb[i]) {
            game_execute_action(g, i, ACTION_PLACE_BOMB);
        }
    }

    return 0;
}

int send_game_victory_message(int l_index, int winner) {
    uint16_t message;
    if (lobbies[l_index].duos) {
        message = htons((16 << 3) + winner);
    } else {
        message = htons((15 << 3) + (winner << 1));
    }

    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (lobbies[l_index].clients[i].joined) {
            tcp_send(lobbies[l_index].clients[i].tcp_sock, &message, sizeof(uint16_t));
        }
    }

    return 0; // doesn't matter cos it's the end of the game
}

int receive_and_distribute_chat_messages(int l_index) {
    int ret;

    fd_set set;
    FD_ZERO(&set);
    int max_fd = 0;
    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (lobbies[l_index].clients[i].joined) {
            FD_SET(lobbies[l_index].clients[i].tcp_sock, &set);
            max_fd = MAX(lobbies[l_index].clients[i].tcp_sock, max_fd);
        }
    }
    struct timeval no_timeout = {0};
    ret = select(max_fd + 1, &set, NULL, NULL, &no_timeout);
    if (ret == -1) {
        return -1;
    }
    if (ret == 0) {
        return 0;
    }

    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (!FD_ISSET(lobbies[l_index].clients[i].tcp_sock, &set)) {
            continue;
        }

        uint8_t header[3];
        ret = tcp_receive(lobbies[l_index].clients[i].tcp_sock, header, 3);
        if (ret < 0) {
            return -1;
        }
        int codereq = ntohs(((uint16_t *)header)[0]) >> 3;
        if (codereq != 13 && codereq != 14) {
            return -1;
        }
        int len = ntohs(header[2] << 8);
        if (len == 0) {
            continue;
        }
        char message[BUF_SIZE];
        ret = tcp_receive(lobbies[l_index].clients[i].tcp_sock, message, len);
        if (ret < 0) {
            return -1;
        }
        message[len] = '\0';
        if (codereq == 13) {
            for (int j = 0; j < NB_PLAYERS; ++j) {
                if (lobbies[l_index].clients[j].joined && i != j) {
                    ret = tcp_send(lobbies[l_index].clients[j].tcp_sock, header, 3);
                    if (ret < 0) {
                        return -1;
                    }
                    ret = tcp_send(lobbies[l_index].clients[j].tcp_sock, message, len);
                    if (ret < 0) {
                        return -1;
                    }
                }
            }
        } else {
            if (!lobbies[l_index].duos) {
                continue;
            }
            for (int j = 0; j < NB_PLAYERS; ++j) {
                if (lobbies[l_index].clients[j].joined && i != j && i % 2 == j % 2) {
                    ret = tcp_send(lobbies[l_index].clients[j].tcp_sock, header, 3);
                    if (ret < 0) {
                        return -1;
                    }
                    ret = tcp_send(lobbies[l_index].clients[j].tcp_sock, message, len);
                    if (ret < 0) {
                        return -1;
                    }
                }
            }
        }
    }

    return 0;
}

void *manage_lobby(void *args) {
    int l_index = (long)args;
    int ret;

    fd_set set;
    while (true) {
        pthread_mutex_lock(&locks[l_index]);

        if (lobby_ready_to_play(l_index)) {
            pthread_mutex_unlock(&locks[l_index]);
            break;
        }

        FD_ZERO(&set);
        int max = -1;
        for (int i = 0; i < 4; ++i) {
            if (lobbies[l_index].clients[i].joined) {
                int sock = lobbies[l_index].clients[i].tcp_sock;
                FD_SET(sock, &set);
                max = max > sock ? max : sock;
            }
        }

        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 100000;

        struct timeval time_before;
        gettimeofday(&time_before, NULL);

        pthread_mutex_unlock(&locks[l_index]);

        ret = select(max + 1, &set, NULL, NULL, &timeout);
        if (ret == -1) {
            perror("select");
            exit(EXIT_FAILURE);
        }

        pthread_mutex_lock(&locks[l_index]);

        struct timeval time_after;
        gettimeofday(&time_after, NULL);

        struct timeval delta;
        timersub(&time_after, &time_before, &delta);

        for (int i = 0; i < 4; ++i) {
            if (lobbies[l_index].clients[i].joined) {
                if (!lobbies[l_index].clients[i].ready) {
                    timeradd(&delta, &lobbies[l_index].clients[i].since_joined,
                             &lobbies[l_index].clients[i].since_joined);
                }

                if (FD_ISSET(lobbies[l_index].clients[i].tcp_sock, &set)) {
                    if (!lobbies[l_index].clients[i].ready) {
                        ret = receive_client_ready_message(l_index, i);
                        if (ret == 0) {
                            lobbies[l_index].clients[i].ready = true;
                        } else {
                            lobby_client_kick(l_index, i);
                        }
                    }
                } else if (lobbies[l_index].clients[i].since_joined.tv_sec > PLAYER_TIMEOUT) {
                    lobby_client_kick(l_index, i);
                }
            }
        }
        pthread_mutex_unlock(&locks[l_index]);
    }

    Game g;
    ret = game_init(&g, GRID_WIDTH, GRID_HEIGHT, lobbies[l_index].duos);
    if (ret == -1) {
        close_lobby(l_index);
        return NULL;
    }

    ret = send_full_grid(l_index, &g);
    if (ret == -1) {
        game_close(&g);
        close_lobby(l_index);
        return NULL;
    }

    int t = 0;
    while (!game_is_over(g)) {
        ret = receive_and_process_player_actions(l_index, &g);
        ret = receive_and_distribute_chat_messages(l_index);
        if (ret == -1) {
            game_close(&g);
            close_lobby(l_index);
            return NULL;
        }

        game_update(&g, FREQ);

        if (t >= 1000) {
            send_full_grid(l_index, &g);
            t = 0;
        } else {
            send_diff(l_index, &g);
        }

        usleep(FREQ * 1000);
        t += FREQ;
    }

    int winner = game_get_winner(g);
    if (winner == -1) {
        fprintf(stderr, "Lobby %d: Attempted to send game winner, but no winner could be determined.\n", l_index);
    }

    game_close(&g);

    ret = send_game_victory_message(l_index, winner);

    close_lobby(l_index);

    return NULL;
}

int initialise_lobby(int l_index, bool duos) {
    pthread_mutex_lock(&locks[l_index]);

    lobbies[l_index].udp_port = lobby_ports_start + (l_index * 2);
    lobbies[l_index].mc_port = lobby_ports_start + (l_index * 2) + 1;
    lobbies[l_index].udp_sock = create_server_udp_socket(lobbies[l_index].udp_port);
    if (lobbies[l_index].udp_sock == -1) {
        pthread_mutex_unlock(&locks[l_index]);
        return -1;
    }

    lobbies[l_index].mc_sock = create_udp_socket();
    if (lobbies[l_index].mc_sock == -1) {
        close(lobbies[l_index].udp_sock);
        pthread_mutex_unlock(&locks[l_index]);
        return -1;
    }

    memset(&lobbies[l_index].mc_addr, 0, sizeof(struct sockaddr_in6));
    lobbies[l_index].mc_addr.sin6_family = AF_INET6;
    inet_pton(AF_INET6, MC_ADDR, &lobbies[l_index].mc_addr.sin6_addr);
    lobbies[l_index].mc_addr.sin6_port = htons(lobbies[l_index].mc_port);
    lobbies[l_index].mc_addr.sin6_scope_id = 0;

    lobbies[l_index].in_use = true;
    for (int i = 0; i < 4; ++i) {
        lobbies[l_index].clients[i].joined = false;
        lobbies[l_index].clients[i].tcp_sock = -1;
        lobbies[l_index].clients[i].since_joined.tv_sec = 0;
        lobbies[l_index].clients[i].since_joined.tv_usec = 0;
        lobbies[l_index].clients[i].ready = false;
    }

    lobbies[l_index].duos = duos;
    pthread_mutex_unlock(&locks[l_index]);

    pthread_create(&threads[l_index], NULL, &manage_lobby, (void *)(intptr_t)l_index);
    return 0;
}

/* Returns `true` if lobby `l_index` has 4 connected clients. */
bool lobby_is_full(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    for (int i = 0; i < 4; ++i) {
        if (!lobbies[l_index].clients[i].joined) {
            pthread_mutex_unlock(&locks[l_index]);
            return false;
        }
    }

    pthread_mutex_unlock(&locks[l_index]);
    return true;
}

int lobby_number_of_clients(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        if (lobbies[l_index].clients[i].joined) {
            ++n;
        }
    }
    return n;
}

int send_lobby_join_message(Lobby l, int p_id) {
    assert(p_id >= 0 && p_id < 4);

    uint16_t buf[11] = {0};
    buf[0] = htons((l.duos ? 10 : 9) << 3) + htons(p_id << 1) + htons(p_id % 2);
    buf[1] = htons(l.udp_port);
    buf[2] = htons(l.mc_port);
    inet_pton(AF_INET6, MC_ADDR, buf + 3);

    return tcp_send(l.clients[p_id].tcp_sock, buf, 2 * 11);
}

int receive_client_join_message(int client_sock, uint16_t *dest) {
    return tcp_receive(client_sock, dest, sizeof(uint16_t));
}

void *add_client(void *arg) {
    int ret;

    int client_sock = (long)arg;

    fd_set set;
    FD_ZERO(&set);
    FD_SET(client_sock, &set);
    select(client_sock + 1, &set, NULL, NULL, NULL);
    uint16_t message;
    ret = receive_client_join_message(client_sock, &message);
    if (ret < 0) {
        close(client_sock);
        pthread_exit(NULL);
    }

    bool duos = (2 == ntohs(message) >> 3);

    int l_index = 0;
    // look for a lobby awaiting clients
    while (l_index < N_LOBBIES) {
        pthread_mutex_lock(&locks[l_index]);
        if (!lobbies[l_index].in_use) {
            pthread_mutex_unlock(&locks[l_index]);
            l_index++;
            continue;
        } else if (duos == lobbies[l_index].duos && !lobby_is_full(l_index)) {
            break;
        } else {
            pthread_mutex_unlock(&locks[l_index]);
            l_index++;
            continue;
        }
    }

    // if no matches were found, look for a lobby that's not in_use
    if (l_index == N_LOBBIES) {
        l_index = 0;
        while (l_index < N_LOBBIES) {
            pthread_mutex_lock(&locks[l_index]);
            if (!lobbies[l_index].in_use) {
                break;
            }
            pthread_mutex_unlock(&locks[l_index]);
            l_index++;
        }

        // if no in_use matches, failure
        if (l_index == N_LOBBIES) {
            close(client_sock);
            pthread_exit(NULL);
        }

        ret = initialise_lobby(l_index, duos);
        if (ret == -1) {
            pthread_mutex_unlock(&locks[l_index]);
            close(client_sock);
            pthread_exit(NULL);
        }
    }

    int p_id = -1;
    for (int i = 0; i < 4; ++i) {
        if (!lobbies[l_index].clients[i].joined) {
            p_id = i;
            break;
        }
    }
    if (p_id == -1) {
        pthread_mutex_unlock(&locks[l_index]);
        close(client_sock);
        pthread_exit(NULL);
    }

    lobbies[l_index].clients[p_id].tcp_sock = client_sock;

    ret = send_lobby_join_message(lobbies[l_index], p_id);
    if (ret < 0) {
        pthread_mutex_unlock(&locks[l_index]);
        close(client_sock);
        pthread_exit(NULL);
    }

    lobbies[l_index].clients[p_id].joined = true;
    pthread_mutex_unlock(&locks[l_index]);
    printf("Added client %d to lobby %d\n", p_id, l_index);
    return NULL;
}

void bomberman_server(int port) {
    int ret;

    ret = server_init(port + 1);
    if (ret == -1) {
        exit(EXIT_FAILURE);
    }

    int server_sock = create_server_tcp_socket(port);
    if (server_sock == -1) {
        exit(EXIT_FAILURE);
    }

    while (true) {
        int client_sock = accept(server_sock, NULL, NULL);
        printf("A client has connected\n");

        int flags = fcntl(client_sock, F_GETFL, 0);
        fcntl(client_sock, F_SETFL, flags | O_NONBLOCK);

        pthread_t t;
        pthread_create(&t, NULL, &add_client, (void *)(long)client_sock);
    }
}
