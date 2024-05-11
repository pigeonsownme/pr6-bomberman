#ifndef VIEW_H
#define VIEW_H

#include "../include/game.h"
#include <stdint.h>

typedef enum Input {
    INPUT_MOVE_N,
    INPUT_MOVE_E,
    INPUT_MOVE_S,
    INPUT_MOVE_W,
    INPUT_BOMB,
    INPUT_NONE,
    INPUT_CHAT
} Input;

int view_init();
void view_close();
void view_draw_game(int width, int height, uint8_t *grid);
void view_draw_chat();
Input input_get_key();
int input_get_chat_message(char *dest, int dsize);
void view_add_chat_message(int sender_id, char *msg);

#endif
