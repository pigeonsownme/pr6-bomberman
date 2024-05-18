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

Input input_get() {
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

        case 't':
            return INPUT_CHAT;
        case 'T':
            return INPUT_ALL_CHAT;

        default:
            return INPUT_NONE;
    }
}

int input_get_key() {
    return getch();
}

void view_chat_mode(bool b) {
    if (b) {
        echo();
        move(LINES - 1, 0);
        curs_set(1);
    } else {
        noecho();
        curs_set(0);
        for (int i = 0; i < COLS; ++i) {
            mvaddch(LINES - 1, i, ' ');
        }
    }
}

void view_close() {
    echo();
    curs_set(1);
    keypad(stdscr, FALSE);
    nodelay(stdscr, FALSE);
    endwin();
    free(chat.data);
}

void view_draw_game(int width, int height, uint8_t *data) {
    int start_x = getcurx(stdscr);
    int start_y = getcury(stdscr);

    game_height = height;

    int fg_color;
    int bg_color;
    char char1;
    char char2;
    for (int x = 0; x < width; ++x) {
        for (int y = 0; y < height; ++y) {
            Tile t = data[width * y + x];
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
    set_colors(COLOR_WHITE, COLOR_BLACK);
    move(start_y, start_x);
    refresh();
}

void view_draw_chat() {
    int start_x = getcurx(stdscr);
    int start_y = getcury(stdscr);

    int colors[NB_PLAYERS] = {COLOR_BLUE, COLOR_GREEN, COLOR_CYAN, COLOR_MAGENTA};

    for (int i = 0; i < CHATLOG_DEPTH; ++i) {
        if (chat.senders[i] == -1) {
            break;
        }

        set_colors(colors[chat.senders[i]], COLOR_BLACK);
        for (int x = 0; x < COLS; ++x) {
            mvaddch(game_height + i, x, ' ');
        }
        mvprintw(game_height + i, 0, "%s", chat.data + i * chat.max_length);
    }
    move(start_y, start_x);
    set_colors(COLOR_WHITE, COLOR_BLACK);
    refresh();
}

void view_add_chat_message(int sender_id, char *msg) {
    memmove(chat.data + chat.max_length, chat.data, chat.max_length * sizeof(char) * (CHATLOG_DEPTH - 1));
    strncpy(chat.data, msg, chat.max_length);
    memmove(chat.senders + 1, chat.senders, sizeof(int) * (CHATLOG_DEPTH - 1));
    chat.senders[0] = sender_id;
}
