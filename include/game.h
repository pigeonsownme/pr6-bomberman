#ifndef GAME_H
#define GAME_H
#include <stdbool.h>
#define NB_PLAYERS 4
#define MAX_BOMBS 10
#define GRID_WIDTH 20
#define GRID_HEIGHT 20
#define BOMB_TIMER 3000
#define BOMB_DEFAULT_RANGE 5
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
    int range;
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
typedef struct Game {
    Tile grid[GRID_HEIGHT][GRID_WIDTH];
    Player players[NB_PLAYERS];
    Bomb bombs[MAX_BOMBS];
    int num_players_alive;  
    bool is_2v2;
    int current_msg_number;
} Game;
#pragma pack(push, 1)  // Ensures no padding is added between the struct fields
typedef struct {
    uint8_t  codereq;
    uint8_t  id;
    uint8_t  eq;
    uint16_t num;
    uint16_t hauteur;
    uint16_t largeur;
    uint8_t  grid[GRID_HEIGHT][GRID_WIDTH];  
} GameState;
#pragma pack(pop)

Game* game_create(bool is_2v2);
void game_free(Game *g);
void game_execute_action(Game *g, int p_id, Action action);
void game_update(Game *g, double deltaT);
void setup_grid(Tile grid[GRID_HEIGHT][GRID_WIDTH]);
void ensure_clear_starting_positions(Tile grid[GRID_HEIGHT][GRID_WIDTH]);
void game_initialize(Game *game);
void place_bomb(Game *game, Player *player);
void move_player(Game *game, Player *player, int dx, int dy);
void explode_bomb(Game *game, Bomb *bomb);
Bomb* find_bomb_at_position(Game *game, int x, int y);
void execute_action(Game *game, int player_id, Action action);
void update_bombs(Game *game, float delta_time);
void update_game_state(Game *game, float delta_time);

#endif
