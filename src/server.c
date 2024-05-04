#include "../include/server.h"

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

typedef struct Player {
    bool joined;
    int tcp_sock;
    struct timeval since_joined;
    bool ready;
} Player;

typedef struct Lobby {
    bool in_use;
    Player players[4];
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

/* Returns `true` if lobby `l_index` is full and all of its players are ready to play. */
bool lobby_ready_to_play(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    for (int i = 0; i < 4; ++i) {
        if (!lobbies[l_index].players[i].joined || !lobbies[l_index].players[i].ready) {
            pthread_mutex_unlock(&locks[l_index]);
            return false;
        }
    }

    pthread_mutex_unlock(&locks[l_index]);
    return true;
}

/* Kicks player `p_id` from lobby `l_index`. */
void lobby_player_kick(int l_index, int p_id) {
    pthread_mutex_lock(&locks[l_index]);

    close(lobbies[l_index].players[p_id].tcp_sock);
    lobbies[l_index].players[p_id].ready = false;
    lobbies[l_index].players[p_id].joined = false;
    lobbies[l_index].players[p_id].since_joined.tv_sec = 0;
    lobbies[l_index].players[p_id].since_joined.tv_usec = 0;

    pthread_mutex_unlock(&locks[l_index]);
}

int receive_player_ready_message(int l_index, int p_id) {
    pthread_mutex_lock(&locks[l_index]);

    int ret;
    uint16_t message;
    char buf[2];
    // ret = tcp_receive(lobbies[l_index].players[p_id].tcp_sock, &message, sizeof(message));
    ret = tcp_receive(lobbies[l_index].players[p_id].tcp_sock, buf, 1);
    ret = tcp_receive(lobbies[l_index].players[p_id].tcp_sock, buf + 1, 1);
    if (ret == -1) {
        pthread_mutex_unlock(&locks[l_index]);
        return -1;
    }
    message = *((uint16_t *)&buf);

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
        lobby_player_kick(l_index, i);
    }
    close(lobbies[l_index].udp_sock);
    close(lobbies[l_index].mc_sock);
    lobbies[l_index].in_use = false;

    pthread_mutex_unlock(&locks[l_index]);
}

void *manage_lobby(void *args) {
    int l_index = (long)args;
    int ret;

    fd_set set;
    while (true) {
        pthread_mutex_lock(&locks[l_index]);

        /* -------------TEST----------------------------------------------------------------*/
        char test[100] = "This is a test.";
        char len = strlen(test);
        ret = multicast_send(lobbies[l_index].mc_sock, lobbies[l_index].mc_addr, &len, 1);
        ret = multicast_send(lobbies[l_index].mc_sock, lobbies[l_index].mc_addr, test, len);
        /* -------------TEST----------------------------------------------------------------*/

        if (lobby_ready_to_play(l_index)) {
            pthread_mutex_unlock(&locks[l_index]);
            break;
        }

        FD_ZERO(&set);
        int max = -1;
        for (int i = 0; i < 4; ++i) {
            if (lobbies[l_index].players[i].joined) {
                int sock = lobbies[l_index].players[i].tcp_sock;
                FD_SET(sock, &set);
                max = max > sock ? max : sock;
            }
        }
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = 250000;

        struct timeval time_before;
        gettimeofday(&time_before, NULL);

        ret = select(max + 1, &set, NULL, NULL, &timeout);
        if (ret == -1) {
            perror("select");
            exit(EXIT_FAILURE);
        }

        struct timeval time_after;
        gettimeofday(&time_after, NULL);

        struct timeval delta;
        timersub(&time_after, &time_before, &delta);

        for (int i = 0; i < 4; ++i) {
            if (lobbies[l_index].players[i].joined) {
                timeradd(&delta, &lobbies[l_index].players[i].since_joined, &lobbies[l_index].players[i].since_joined);

                if (FD_ISSET(lobbies[l_index].players[i].tcp_sock, &set)) {
                    if (!lobbies[l_index].players[i].ready) {
                        ret = receive_player_ready_message(l_index, i);
                        if (ret == 0) {
                            lobbies[l_index].players[i].ready = true;
                        } else {
                            lobby_player_kick(l_index, i);
                        }
                    }
                } else if (lobbies[l_index].players[i].since_joined.tv_sec > PLAYER_TIMEOUT) {
                    lobby_player_kick(l_index, i);
                }
            }
        }
        pthread_mutex_unlock(&locks[l_index]);
    }

    // TODO now start the game itself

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
        lobbies[l_index].players[i].joined = false;
        lobbies[l_index].players[i].tcp_sock = -1;
        lobbies[l_index].players[i].since_joined.tv_sec = 0;
        lobbies[l_index].players[i].since_joined.tv_usec = 0;
        lobbies[l_index].players[i].ready = false;
    }

    pthread_mutex_unlock(&locks[l_index]);

    pthread_create(&threads[l_index], NULL, &manage_lobby, (void *)(intptr_t)l_index);
    return 0;
}

/* Returns `true` if lobby `l_index` has 4 connected players. */
bool lobby_is_full(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    for (int i = 0; i < 4; ++i) {
        if (!lobbies[l_index].players[i].joined) {
            pthread_mutex_unlock(&locks[l_index]);
            return false;
        }
    }

    pthread_mutex_unlock(&locks[l_index]);
    return true;
}

int lobby_number_of_players(int l_index) {
    pthread_mutex_lock(&locks[l_index]);
    int n = 0;
    for (int i = 0; i < 4; ++i) {
        if (lobbies[l_index].players[i].joined) {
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

    tcp_send(l.players[p_id].tcp_sock, buf, 2 * 11);

    return 0;
}

int receive_client_join_message(int client_sock, uint16_t *dest) {
    return tcp_receive(client_sock, dest, sizeof(uint16_t));
}

void *add_player(void *arg) {
    int ret;

    int client_sock = (long)arg;

    fd_set set;
    FD_ZERO(&set);
    FD_SET(client_sock, &set);
    select(client_sock + 1, &set, NULL, NULL, NULL);
    uint16_t message;
    ret = receive_client_join_message(client_sock, &message);
    if (ret == -1) {
        close(client_sock);
        pthread_exit(NULL);
    }

    bool duos = (2 == ntohs(message << 3));

    int l_index = 0;
    // look for a lobby awaiting players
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
        if (!lobbies[l_index].players[i].joined) {
            p_id = i;
            break;
        }
    }
    if (p_id == -1) {
        pthread_mutex_unlock(&locks[l_index]);
        close(client_sock);
        pthread_exit(NULL);
    }

    lobbies[l_index].players[p_id].tcp_sock = client_sock;

    ret = send_lobby_join_message(lobbies[l_index], p_id);
    if (ret == -1) {
        pthread_mutex_unlock(&locks[l_index]);
        close(client_sock);
        pthread_exit(NULL);
    }

    lobbies[l_index].players[p_id].joined = true;
    pthread_mutex_unlock(&locks[l_index]);
    printf("Added player %d to lobby %d\n", p_id, l_index);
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
        pthread_create(&t, NULL, &add_player, (void *)(long)client_sock);
    }
}
