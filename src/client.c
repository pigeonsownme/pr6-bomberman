#include "../include/client.h"

#include "../include/network.h"
#include <arpa/inet.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <pthread.h>
#include <net/if.h>

int send_server_join_message(int server_tcp_sock, bool duos) {
    uint16_t message = htons((duos ? 2 : 1) << 3);
    int ret = tcp_send(server_tcp_sock, &message, sizeof(uint16_t));
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int receive_lobby_join_message(int server_tcp_sock, uint16_t dest[11]) {
    int ret;
    ret = tcp_receive(server_tcp_sock, dest, sizeof(uint16_t) * 11);
    if (ret == -1) {
        return -1;
    }

    return 0;
}

int send_player_ready_message(int tcp_sock, bool duos, int p_id, int team) {
    uint16_t message = htons((duos ? 4 : 3) << 3);
    message |= htons(p_id << 1);
    message |= htons(team);
    int ret = tcp_send(tcp_sock, &message, sizeof(uint16_t));
    if (ret == -1) {
        return -1;
    }

    return 0;
}
void send_player_action(int udp_sock, struct sockaddr_in6 *serv_addr,int p_id int action) {
    uint16_t buffer[2];
    buffer[0] = htons(action);
    int ret = sendto(udp_sock, buffer, sizeof(buffer), 0, (struct sockaddr *)serv_addr, sizeof(*serv_addr));
    if (ret < 0) {
        perror("Failed to send action");
    }
}

void bomberman_client(char *addr, int port, bool duos) {
    int tcp_sock = create_client_tcp_socket(addr, port);
    if (tcp_sock == -1) {
        exit(EXIT_FAILURE);
    }
    printf("Connected successfully\n");

    int ret = send_server_join_message(tcp_sock, false);
    if (ret == -1) {
        close(tcp_sock);
        exit(EXIT_FAILURE);
    }

    uint16_t message[11];
    ret = receive_lobby_join_message(tcp_sock, message);
    if (ret == -1) {
        close(tcp_sock);
        exit(EXIT_FAILURE);
    }

    int p_id = (ntohs(message[0]) % 8) >> 1;
    printf("ID: %d\n", p_id);
    bool team = ntohs(message[0]) % 2;
    printf("TEAM: %d\n", team);
    int udp_port = ntohs(message[1]);
    printf("UDP PORT: %d\n", udp_port);
    int mc_port = ntohs(message[2]);
    printf("MULTICAST PORT: %d\n", mc_port);
    struct in6_addr mc_addr = {0};
    memcpy(&mc_addr, message + 3, 16);
    char buf[100];
    const char *r = inet_ntop(AF_INET6, (void *)&mc_addr, buf, sizeof(buf));
    if (r == NULL) {
        perror("inet_ntop");
        exit(EXIT_FAILURE);
    }
    printf("MULTICAST ADDRESS: %s\n", buf);

    int udp_sock = create_udp_socket();
    if (udp_sock == -1) {
        exit(EXIT_FAILURE);
    }

    int mc_sock = create_multicast_receiver_socket(mc_addr, mc_port);
    send_player_ready_message(tcp_sock, duos, p_id, team);
    game_loop(udp_sock, player_id);

    /*----------------------------TEST------------------------*/
    char test[100];
    char len;
    ret = multicast_receive(mc_sock, &len, 1);
    if (ret == -1) {
        exit(EXIT_FAILURE);
    }
    ret = multicast_receive(mc_sock, test, len);
    if (ret == -1) {
        exit(EXIT_FAILURE);
    }
    test[(int) len] = '\0';
    printf("Received test multicast message: %s\n", test);
    /*----------------------------TEST------------------------*/

    exit(EXIT_SUCCESS);
}
