#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#define NB_PLAYERS 4
#define MAX_BOMBS 30
#define GRID_WIDTH 16
#define GRID_HEIGHT 16
#define BOMB_TIMER 3000
#define BOMB_RANGE 2

typedef enum Action {
    ACTION_MOVE_N,
    ACTION_MOVE_E,
    ACTION_MOVE_S,
    ACTION_MOVE_W,
    ACTION_PLACE_BOMB,
    ACTION_NONE
} Action;

typedef struct Position {
    int x, y;
} Position;

typedef struct {
    Position pos;
    bool alive;
} Player;

typedef struct Bomb {
    bool active;
    Position pos;
    int countdown;
} Bomb;

typedef enum {
    TILE_EMPTY = 0,
    TILE_INDESTRUCTIBLE,
    TILE_DESTRUCTIBLE,
    TILE_BOMB,
    TILE_EXPLODING,
    TILE_PLAYER0,
    TILE_PLAYER1,
    TILE_PLAYER2,
    TILE_PLAYER3,
} Tile;

typedef struct PositionList {
    Position pos;
    struct PositionList *next;
} PositionList;

typedef struct Game {
    int width, height;
    Tile *grid; /* order is left to right, top to bottom */
    Player players[NB_PLAYERS];
    Bomb bombs[MAX_BOMBS];
    PositionList *diff;
    bool is_2v2;
    uint16_t full_broadcast_number;
    uint16_t diff_broadcast_number;
} Game;

typedef struct SerialisedGameGrid {
    uint16_t num;   /* big endian */
    uint8_t height; /* big endian */
    uint8_t width;  /* big endian */
    int len;        /* little endian, length of data */
    uint8_t *data;  /* ready for transmission */
} SerialisedGameGrid;

typedef struct SerialisedGameDiff {
    uint16_t num;  /* big endian */
    uint8_t nb;    /* big endian */
    int len;       /* little endian, length of data */
    uint8_t *data; /* ready for transmission */
} SerialisedGameDiff;

int game_init(Game *g, int width, int height, bool is_2v2);
void game_close(Game *g);
bool game_is_over(Game g);
/* If no winner can be determined, returns `-1`. Otherwise, returns the id of the winning player if the game was
 * free-for-all, or the id of the winning team if the game was 2v2. */
int game_get_winner(Game g);
void game_execute_action(Game *g, int p_id, Action action);
/* `deltaT` in milliseconds. */
void game_update(Game *g, int deltaT);
int game_serialise_grid(Game *g, SerialisedGameGrid *dest);
void serialised_game_grid_free(SerialisedGameGrid *s);
int game_serialise_diff(Game *g, SerialisedGameDiff *dest);
void serialised_game_diff_free(SerialisedGameDiff *s);

#endif
