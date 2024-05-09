#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stdint.h>

#define NB_PLAYERS 4
#define MAX_BOMBS 30
#define GRID_WIDTH 15
#define GRID_HEIGHT 15
#define BOMB_TIMER 3000
#define BOMB_RANGE 2

typedef struct Position {
    int x, y;
} Position;

typedef struct {
    Position pos;
    bool alive;
} Player;

typedef enum Action {
    ACTION_MOVE_N,
    ACTION_MOVE_E,
    ACTION_MOVE_S,
    ACTION_MOVE_W,
    ACTION_PLACE_BOMB,
    ACTION_NONE
} Action;

typedef struct Bomb {
    bool active;
    Position pos;
    int countdown;
} Bomb;

typedef enum {
    TILE_EMPTY,
    TILE_INDESTRUCTIBLE,
    TILE_DESTRUCTIBLE,
    TILE_BOMB
} Tile;

typedef struct PositionList {
    Position pos;
    struct PositionList *next;
} PositionList;

typedef struct Game {
    Tile grid[GRID_WIDTH][GRID_HEIGHT];
    Player players[NB_PLAYERS];
    Bomb bombs[MAX_BOMBS];
    PositionList *diff;
    bool is_2v2;
    int full_broadcast_number;
    int diff_broadcast_number;
} Game;

typedef struct SerializedGameGrid {
    uint16_t num;
    int len;
    uint8_t data[GRID_WIDTH * GRID_HEIGHT];
} SerializedGameGrid;

typedef struct SerializedGameDiff {
    uint16_t num;
    uint8_t nb;
    int len;
    uint8_t *data;
} SerializedGameDiff;

void game_init(Game *g, bool is_2v2);
/* If there is no winner yet, returns `-1`. Otherwise, returns the id of the winning player if the game was
 * free-for-all, or the id of the winning team if the game was 2v2. */
int game_get_winner(Game g);
void game_execute_action(Game *g, int p_id, Action action);
void game_update(Game *g, double deltaT);
void game_serialise_grid(Game *g, SerializedGameGrid *dest);
/* Serialises the game diff into `dest`. Returns `0` on success, `-1` on failure (this requires a `malloc` call). */
int game_serialise_diff(Game *g, SerializedGameDiff *dest);

#endif
