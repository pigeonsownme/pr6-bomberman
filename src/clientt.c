#include "../include/clientt.h"
#include <ncurses.h>
#include <unistd.h>
#include <sys/select.h>

#include <stdlib.h>
#include <string.h>
Action control(line* l) {
    int c;
    int prev_c = ERR;
    // We consume all similar consecutive key presses
    while ((c = getch()) != ERR) { // getch returns the first key press in the queue
        if (prev_c != ERR && prev_c != c) {
            ungetch(c); // put 'c' back in the queue
            break;
        }
        prev_c = c;
    }
    Action a = NONE;
    switch (prev_c) {
        case ERR: break;
        case KEY_LEFT:
            a = MOVE_E; break;
        case KEY_RIGHT:
            a = MOVE_W; break;
        case KEY_UP:
            a = MOVE_N; break;
        case KEY_DOWN:
            a = MOVE_S; break;
       /* case '~':
            a = QUIT; break;*/
        case KEY_BACKSPACE:
            a=PLACE_BOMB; break;
        default:
            break;
    }
    return a;
}
void init_ncurses() {
    initscr();              // Start curses mode
    cbreak();               // Line buffering disabled
    keypad(stdscr, TRUE);   // Enable function keys
    noecho();               // Don't echo while we do getch
    nodelay(stdscr, TRUE);  // Non-blocking getch
}
void game_loop(int udp_sock, int player_id) {
    int team_number = 0; // Example team number
    init_ncurses(); // Initialize ncurses for keyboard input

    while (1) {
        Action player_action = control(); // Get the action from player input
        if (player_action != NONE) { // Check if there is a valid action
            send_udp_action(udp_sock, player_id, team_number, player_action); // Send the action to the server
        }

        // Here, include logic to receive updates from the server and update game state
    }

    endwin(); // Close the ncurses window when the game loop ends
}
void update_game_state_from_server(int mc_sock) {
    char buffer[1024];  // Adjust size based on expected update size
    struct sockaddr_in6 src_addr;
    socklen_t addr_len = sizeof(src_addr);
    int nbytes;

    fd_set readfds;
    struct timeval tv;

    FD_ZERO(&readfds);
    FD_SET(mc_sock, &readfds);

    // Set timeout to 0 to make select non-blocking
    tv.tv_sec = 0;
    tv.tv_usec = 0;

    // Check if there are any updates available to read
    if (select(mc_sock + 1, &readfds, NULL, NULL, &tv) > 0) {
        if (FD_ISSET(mc_sock, &readfds)) {
            nbytes = recvfrom(mc_sock, buffer, sizeof(buffer), 0, (struct sockaddr *)&src_addr, &addr_len);
            if (nbytes < 0) {
                perror("recvfrom failed");
            } else {
                // Process the received update
                process_game_update(buffer, nbytes);
            }
        }
    }
}