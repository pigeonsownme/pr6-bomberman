#ifndef SERVER_H
#define SERVER_H

#include <stdbool.h>
#include <stdint.h>

#define N_LOBBIES 10

int server_init(int port);
/* TODO nom ambigu a changer plus tard (quand on aura plus de precision) */
int add_player(int player_tcp_sock, bool duos);
int receive_client_join_message(int client_sock, uint16_t *dest);
void bomberman_server(int port);

#endif
