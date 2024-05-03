#include "../include/client.h"
#include <ncurses.h>
#include <unistd.h>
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

void render