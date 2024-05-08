#ifndef SERVER_H
#define SERVER_H

#include <stdbool.h>
#include <stdint.h>

#define N_LOBBIES 10

int server_init(int port);
void bomberman_server(int port);

#endif
