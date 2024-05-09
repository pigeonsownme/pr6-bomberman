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

typedef enum Action {
    ACTION_MOVE_N,
    ACTION_MOVE_E,
    ACTION_MOVE_S,
    ACTION_MOVE_W,
    ACTION_PLACE_BOMB,
    ACTION_NONE
} Action;

typedef struct Game Game;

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
bool game_is_over(Game g);
/* If no winner can be determined, returns `-1`. Otherwise, returns the id of the winning player if the game was
 * free-for-all, or the id of the winning team if the game was 2v2. */
int game_get_winner(Game g);
void game_execute_action(Game *g, int p_id, Action action);
void game_update(Game *g, int deltaT);
void game_serialise_grid(Game *g, SerializedGameGrid *dest);
/* Serialises the game diff into `dest`. Returns `0` on success, `-1` on failure (this requires a `malloc` call). */
int game_serialise_diff(Game *g, SerializedGameDiff *dest);

#endif
