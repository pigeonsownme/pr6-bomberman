#ifndef CLIENT_H
#define CLIENT_H

#include <stdbool.h>
#include <stdint.h>

int send_server_join_message(int server_tcp_sock, bool duos);
int receive_lobby_join_message(int server_tcp_sock, uint16_t dest[11]);;
void bomberman_client(char *addr, int port, bool duos);

#endif
