#ifndef NETWORK_H
#define NETWORK_H

/* Creates and connects a TCP client socket to the address `address` (a string representation of an IPv6 address, such
 * as "::1", or the string `"localhost"`), and to the port `port` (in host endianness).
 *
 * Returns `-1` on error. */
int create_client_tcp_socket(char *address, int port);
/* Creates and binds a TCP server socket to port `port` (in host endianness), and sets it to listen.
 *
 * Returns -1 on error. */
int create_server_tcp_socket(int port);
int create_udp_socket();
int create_server_udp_socket(int port);

#endif
