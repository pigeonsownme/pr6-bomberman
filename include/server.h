#ifndef SERVER_H
#define SERVER_H

#include <stdbool.h>

#define N_LOBBIES 10

/* TODO nom ambigu a changer plus tard (quand on aura plus de precision) */
int add_player(int player_tcp_sock, bool duos);

#endif
