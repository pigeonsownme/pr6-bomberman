#include "../include/server.h"

#include "../include/network.h"
#include <string.h>
#include <arpa/inet.h>
#include <assert.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#define RESERVED_PORT_START 22222
#define MC_ADDR "ff0e::abcd"

typedef struct Lobby {
    bool in_use;
    Player players[4];
    char n_players;
    bool duos;
    int udp_sock_fd;
    int mc_sock_fd;
    int udp_port;
    int mc_port;
    struct sockaddr_in6 mc_addr;
} Lobby;

Lobby lobbies[N_LOBBIES] = {0};

int initialise_match(int m_index, bool duos) {
    int ret;

    lobbies[m_index].udp_port = RESERVED_PORT_START + (m_index * 2);
    lobbies[m_index].mc_port = RESERVED_PORT_START + (2 * m_index) + 1;

    lobbies[m_index].udp_sock_fd = create_server_udp_socket(lobbies[m_index].udp_port);
    if (lobbies[m_index].udp_sock_fd == -1) {
        return -1;
    }

    lobbies[m_index].mc_sock_fd = create_udp_socket();
    if (lobbies[m_index].mc_sock_fd == -1) {
        close(lobbies[m_index].udp_sock_fd);
        return -1;
    }

    memset(&lobbies[m_index].mc_addr, 0, sizeof(struct sockaddr_in6));
    lobbies[m_index].mc_addr.sin6_family = AF_INET6;
    inet_pton(AF_INET6, MC_ADDR, &lobbies[m_index].mc_addr.sin6_addr);
    lobbies[m_index].mc_addr.sin6_port = htons(lobbies[m_index].mc_port);
    lobbies[m_index].mc_addr.sin6_scope_id = 0;

    return 0;
}

int send_lobby_join_message(Lobby l, int p_id) {
    assert(p_id >= 0 && p_id < 4);

    uint16_t buf[11] = {0};
    buf[0] = htons((l.duos ? 10 : 9) << 3) + htons(p_id << 1) + htons(p_id % 2);
    buf[1] = htons(l.udp_port);
    buf[2] = htons(l.mc_port);
    inet_pton(AF_INET6, MC_ADDR, buf + 3);

    int offset = 0;
    int written = 0;
    int len = sizeof(buf);
    while (offset < len) {
        written = write(l.players[p_id].tcp_sock, ((char *)buf) + offset, len - offset);
        if (written == -1) {
            perror("write");
            return -1;
        }
        offset += written;
    }

    return 0;
}

int add_player(Player p, bool duos) {
    int ret;

    int l_index = 0;
    // look for a lobby awaiting players
    while (l_index < N_LOBBIES) {
        if (!lobbies[l_index].in_use) {
            l_index++;
        } else if (duos == lobbies[l_index].duos && lobbies[l_index].n_players < 4) {
            break;
        } else {
            l_index++;
        }
    }

    // if no matches were found, look for a lobby that's not in_use
    if (l_index == N_LOBBIES) {
        l_index = 0;
        while (l_index < N_LOBBIES) {
            if (!lobbies[l_index].in_use) {
                break;
            }
            l_index++;
        }

        // if no in_use matches, failure
        if (l_index == N_LOBBIES) {
            return -1;
        }

        ret = initialise_match(l_index, duos);
        if (ret == -1) {
            return -1;
        }
    }

    Lobby l = lobbies[l_index];

    int p_id = l.n_players;

    l.players[l.n_players] = p;
    l.n_players++;

    ret = send_lobby_join_message(l, p_id);

    return l_index;
}
