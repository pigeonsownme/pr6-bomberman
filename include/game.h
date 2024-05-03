#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#define NB_PLAYERS 4
#define MAX_BOMBS 10
#define GRID_WIDTH 20
#define GRID_HEIGHT 20
#define BOMB_TIMER 3000
#define BOMB_DEFAULT_RANGE 5
typedef struct Game {
    Tile grid[GRID_HEIGHT][GRID_WIDTH];
    Player players[NB_PLAYERS];
    Bomb bombs[MAX_BOMBS];
    int num_players_alive;  
    bool is_2v2;
} Game;
typedef struct {
    int x, y;   
    bool alive;    
} Player;
typedef enum Action {
    MOVE_N,
    MOVE_E,
    MOVE_S,
    MOVE_W,
    PLACE_BOMB,
    NONE
} Action;
typedef struct Bomb{
    bool active;
    int x, y;     
    int countdown;
} Bomb;
typedef enum {
    TILE_EMPTY,
    TILE_INDESTRUCTIBLE,
    TILE_DESTRUCTIBLE,
    TILE_BOMB,
    TILE_PLAYER
} TileType;
typedef struct {
    TileType type;      
} Tile;
Game game_create(bool is_2v2);
void game_free(Game *g);
void game_execute_action(Game *g, int p_id, Action action);
void game_update(Game *g, double deltaT);

#endif
