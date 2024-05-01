#ifndef SERVER_H
#define SERVER_H

#include <stdbool.h>

#define N_LOBBIES 10

typedef struct Player {
    int tcp_sock;
} Player;

int add_player(Player p, bool duos);

#endif
