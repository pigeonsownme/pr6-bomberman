#include "../include/io.h"

#include "../include/game.h"
#include <curses.h>
#include <stdlib.h>
#include <string.h>

#define PAIR_ID(fg, bg) ((fg) * N_COLORS + (bg))
#define FG_OF_PAIR_ID(pair_id) ((pair_id) / N_COLORS)
#define BG_OF_PAIR_ID(pair_id) ((pair_id) % N_COLORS)

#define COLOR_BLACK 0
#define COLOR_RED 1
#define COLOR_GREEN 2
#define COLOR_YELLOW 3
#define COLOR_BLUE 4
#define COLOR_MAGENTA 5
#define COLOR_CYAN 6
#define COLOR_WHITE 7
#define N_COLORS 8

#define CHATLOG_DEPTH 6

typedef struct ChatLog {
    int max_length;
    char *data;
    int senders[CHATLOG_DEPTH];
} ChatLog;

int game_height = 0;
ChatLog chat = {0};

int view_init() {
    initscr();
    noecho();
    curs_set(0);
    nodelay(stdscr, TRUE);
    keypad(stdscr, TRUE);
    raw();
    start_color();
    for (int fg = 0; fg < N_COLORS; ++fg) {
        for (int bg = 0; bg < N_COLORS; ++bg) {
            init_pair(PAIR_ID(fg, bg), fg, bg);
        }
    }

    chat.max_length = COLS;
    chat.data = malloc(sizeof(char) * chat.max_length * CHATLOG_DEPTH);
    if (chat.data == NULL) {
        perror("malloc");
        return -1;
    }
    for (int i = 0; i < CHATLOG_DEPTH; ++i) {
        chat.senders[i] = -1;
    }

    return 0;
}

void set_colors(int fg, int bg) {
    color_set(PAIR_ID(fg, bg), NULL);
}

Input input_get_key() {
    switch (getch()) {
        case KEY_UP:
        case 'w':
        case 'W':
            return INPUT_MOVE_N;

        case KEY_RIGHT:
        case 'd':
        case 'D':
            return INPUT_MOVE_E;

        case KEY_DOWN:
        case 's':
        case 'S':
            return INPUT_MOVE_S;

        case KEY_LEFT:
        case 'a':
        case 'A':
            return INPUT_MOVE_W;

        case ' ':
            return INPUT_BOMB;

        case KEY_ENTER:
        case 't':
        case 'T':
            return INPUT_CHAT;

        default:
            return INPUT_NONE;
    }
}

void view_close() {
    echo();
    curs_set(1);
    keypad(stdscr, FALSE);
    nodelay(stdscr, FALSE);
    noraw();
    endwin();
    free(chat.data);
}

void view_draw_game(int width, int height, uint8_t *data) {
    game_height = height;

    int fg_color;
    int bg_color;
    char char1;
    char char2;
    for (int x = 0; x < width; ++x) {
        for (int y = 0; y < height; ++y) {
            int test = width * y + x;
            Tile t = data[test];
            switch (t) {
                case TILE_EMPTY:
                    char1 = ' ';
                    char2 = ' ';
                    fg_color = COLOR_BLACK;
                    bg_color = COLOR_BLACK;
                    break;
                case TILE_INDESTRUCTIBLE:
                    char1 = ' ';
                    char2 = ' ';
                    fg_color = COLOR_BLACK;
                    bg_color = COLOR_WHITE;
                    break;
                case TILE_DESTRUCTIBLE:
                    char1 = 'X';
                    char2 = 'X';
                    fg_color = COLOR_BLACK;
                    bg_color = COLOR_WHITE;
                    break;
                case TILE_EXPLODING:
                    char1 = ' ';
                    char2 = ' ';
                    fg_color = COLOR_BLACK;
                    bg_color = COLOR_YELLOW;
                    break;
                case TILE_BOMB:
                    char1 = '[';
                    char2 = ']';
                    fg_color = COLOR_BLACK;
                    bg_color = COLOR_RED;
                    break;
                case TILE_PLAYER0:
                    char1 = '\'';
                    char2 = '\'';
                    fg_color = COLOR_WHITE;
                    bg_color = COLOR_BLUE;
                    break;
                case TILE_PLAYER1:
                    char1 = '\'';
                    char2 = '\'';
                    fg_color = COLOR_WHITE;
                    bg_color = COLOR_GREEN;
                    break;
                case TILE_PLAYER2:
                    char1 = '\'';
                    char2 = '\'';
                    fg_color = COLOR_WHITE;
                    bg_color = COLOR_CYAN;
                    break;
                case TILE_PLAYER3:
                    char1 = '\'';
                    char2 = '\'';
                    fg_color = COLOR_WHITE;
                    bg_color = COLOR_MAGENTA;
                    break;
            }
            set_colors(fg_color, bg_color);
            mvaddch(y, x * 2, char1);
            mvaddch(y, x * 2 + 1, char2);
        }
    }
    refresh();
}

void view_draw_chat() {
    int colors[NB_PLAYERS] = {COLOR_BLUE, COLOR_GREEN, COLOR_CYAN, COLOR_MAGENTA};

    for (int i = 0; i < CHATLOG_DEPTH; ++i) {
        if (chat.senders[i] == -1) {
            break;
        }

        set_colors(colors[chat.senders[i]], COLOR_BLACK);
        mvprintw(game_height, 0, "%s", chat.data + i * chat.max_length);
    }
    refresh();
}

void view_add_chat_message(int sender_id, char *msg) {
    memmove(chat.data + chat.max_length, chat.data, chat.max_length * sizeof(char) * (CHATLOG_DEPTH - 1));
    strncpy(chat.data, msg, chat.max_length);
    memmove(chat.senders + 1, chat.senders, sizeof(int) * (CHATLOG_DEPTH - 1));
    chat.senders[0] = sender_id;
}

int input_get_chat_message(char *dest, int dsize) {
    echo();
    int r = mvgetnstr(LINES - 1, 0, dest, dsize);
    noecho();
    dest[dsize - 1] = '\0';
    return r;
}
