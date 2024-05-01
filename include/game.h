#ifndef GAME_H
#define GAME_H

typedef struct Game {
    /* le plateau */
    /* position des joueurs */
    /* les bombes */
    /* ... ? */
} Game;

typedef enum Action {
    MOVE_N,
    MOVE_E,
    MOVE_S,
    MOVE_W,
    PLACE_BOMB
} Action;

Game game_create(/*...*/);
void game_free(Game *g);
void game_execute_action(Game *g, int p_id, Action action);
void game_update(Game *g, double deltaT);

#endif
