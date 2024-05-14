#ifndef NETWORK_H
#define NETWORK_H

#include <stdlib.h>
#include <netinet/in.h>

/* Send `len` bytes starting from `start` through TCP socket `sock`. All `len` bytes are guaranteed to be sent (this
 * loops on `send`). Returns `-1` on error, `0` on success, and `-2` if the connection has been closed. */
int tcp_send(int sock, void *start, size_t len);
/* Receive `len` bytes from TCP socket `sock` and place them at `dest`. All `len` bytes are guaranteed to be received
 * (this loops on `recv`). Returns `-1` on error, `0` on success, and `-2` if the connection has been closed. */
int tcp_receive(int sock, void *dest, size_t len);
int multicast_send(int sock, struct sockaddr_in6 addr, void *start, size_t len);
int multicast_receive(int sock, void *dest, size_t len);
int udp_send(int sock, char *addr, int port, void *start, size_t len);
int udp_receive(int sock, void *dest, size_t len);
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
int create_multicast_receiver_socket(struct in6_addr mc_addr, int mc_port);

#endif
