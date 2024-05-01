#include "../include/game.h"
#include <stdlib.h>
#include <time.h>
#include <stdbool.h>
Game *game_create(bool is_2v2) {
    Game *game = malloc(sizeof(Game));
    if (game != NULL) {
        game->is_2v2=is_2v2;
        game_initialize(game);
    }
    return game;
}

void setup_grid(Tile grid[GRID_HEIGHT][GRID_WIDTH]) {
    srand(time(NULL)); 

    for (int y = 0; y < GRID_HEIGHT; y++) {
        for (int x = 0; x < GRID_WIDTH; x++) {
            grid[y][x].type = TILE_EMPTY;
        }
    }

    for (int y = 1; y < GRID_HEIGHT; y += 2) {
        for (int x = 1; x < GRID_WIDTH; x += 2) {
            grid[y][x].type = TILE_INDESTRUCTIBLE;
        }
    }
    
    for (int y = 0; y < GRID_HEIGHT; y++) {
        for (int x = 0; x < GRID_WIDTH; x++) {
            if (grid[y][x].type == TILE_EMPTY && rand() % 5 == 0) { 
                grid[y][x].type = TILE_DESTRUCTIBLE;
            }
        }
    }
    ensure_clear_starting_positions(grid);
}

void ensure_clear_starting_positions(Tile grid[GRID_HEIGHT][GRID_WIDTH]) {
    int starting_positions[4][2] = {
        {0, 0},  // Player 1 (Team 1 if 2v2)
        {0, GRID_WIDTH - 1},  // Player 2 (Team 2 if 2v2)
        {GRID_HEIGHT - 1, GRID_WIDTH - 1},  // Player 3 (Team 1 if 2v2)
        {GRID_HEIGHT - 1, 0}  // Player 4 (Team 2 if 2v2)
    };

    for (int i = 0; i < 4; i++) {
        int y = starting_positions[i][0];
        int x = starting_positions[i][1];
        grid[y][x].type = TILE_EMPTY;  // Ensure the corner itself is clear

        // Clear adjacent tiles to ensure at least one path is open
        if (x > 0) grid[y][x - 1].type = TILE_EMPTY; 
        if (x < GRID_WIDTH - 1) grid[y][x + 1].type = TILE_EMPTY; 
        if (y > 0) grid[y - 1][x].type = TILE_EMPTY; 
        if (y < GRID_HEIGHT - 1) grid[y + 1][x].type = TILE_EMPTY;  
    }
}

void game_initialize(Game *game) {
    setup_grid(game->grid);
    game->num_players_alive = NB_PLAYERS;
    int starting_positions[4][2] = {
        {0,0}, {0, GRID_WIDTH - 1}, {GRID_HEIGHT - 1, 0}, {GRID_HEIGHT - 1, GRID_WIDTH - 1}
    };

    for (int i = 0; i < NB_PLAYERS; i++) {
        game->players[i].x = starting_positions[i][0];
        game->players[i].y = starting_positions[i][1];
        game->players[i].alive = true;
    }
    for (int i = 0; i < MAX_BOMBS; i++) {
        game->bombs[i].active = false;
    }
}
void place_bomb(Game *game, Player *player) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!game->bombs[i].active) {
            game->bombs[i] = (Bomb){true, player->x, player->y, BOMB_TIMER,BOMB_DEFAULT_RANGE};
            break;
        }
    }
}
void move_player(Game *game, Player *player, int dx, int dy) {
    int new_x = player->x + dx;
    int new_y = player->y + dy;

    if (new_x < 0 || new_x >= GRID_WIDTH || new_y < 0 || new_y >= GRID_HEIGHT) {
        return; // Move is out of bounds, so do nothing
    }

    TileType tileType = game->grid[new_y][new_x].type;
    if (tileType == TILE_INDESTRUCTIBLE || tileType == TILE_BOMB) {
        return; // Cannot move into indestructible walls or bombs
    }

    player->x = new_x;
    player->y = new_y;

}
void explode_bomb(Game *game, Bomb *bomb) {
    int x = bomb->x;
    int y = bomb->y;
    game->grid[y][x].type = TILE_EMPTY;  // Clear the bomb from the grid

    int directions[4][2] = { {0, 1}, {1, 0}, {0, -1}, {-1, 0} };  // Represents four directions: N, E, S, W

    for (int i = 0; i < 4; i++) {
        for (int step = 1; step <= BOMB_DEFAULT_RANGE ; step++) {
            int nx = x + directions[i][0] * step;
            int ny = y + directions[i][1] * step;

            // Check grid boundaries
            if (nx < 0 || nx >= GRID_WIDTH || ny < 0 || ny >= GRID_HEIGHT) {
                break;
            }

            // Stop the explosion if it hits an indestructible wall
            if (game->grid[ny][nx].type == TILE_INDESTRUCTIBLE) {
                break;
            }

            // Trigger another bomb if it is hit by the explosion
            if (game->grid[ny][nx].type == TILE_BOMB) {
                Bomb* other_bomb = find_bomb_at_position(game, nx, ny);
                if (other_bomb != NULL) {
                    explode_bomb(game, other_bomb);  // Recursive call to explode the next bomb
                }
            }

            // Destroy destructible walls
            if (game->grid[ny][nx].type == TILE_DESTRUCTIBLE) {
                game->grid[ny][nx].type = TILE_EMPTY;
            }

            // Affect players
            for (int j = 0; j < NB_PLAYERS; j++) {
                if (game->players[j].x == nx && game->players[j].y == ny && game->players[j].alive) {
                    game->players[j].alive = false;  // Player is knocked out
                    game->num_players_alive--;
                }
            }

            // Once an explosion affects an object, it might not propagate further
            if (game->grid[ny][nx].type == TILE_EMPTY) {
                continue;  // Continue the explosion through empty tiles
            } else {
                break;  // Stop the explosion if it has affected something
            }
        }
    }
}

Bomb* find_bomb_at_position(Game *game, int x, int y) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (game->bombs[i].active && game->bombs[i].x == x && game->bombs[i].y == y) {
            return &game->bombs[i];
        }
    }
    return NULL;
}

void execute_action(Game *game, int player_id, Action action) {
    Player *player = &game->players[player_id];
    if (!player->alive) return;  // Ignore actions from players who are no longer alive

    switch (action) {
        case MOVE_N:
            move_player(game, player, 0, -1);
            break;
        case MOVE_S:
            move_player(game, player, 0, 1);
            break;
        case MOVE_E:
            move_player(game, player, 1, 0);
            break;
        case MOVE_W:
            move_player(game, player, -1, 0);
            break;
        case PLACE_BOMB:
            place_bomb(game, player);
            break;
        default:
            break;
    }
}
void update_game_state(Game *game, float delta_time) {
    update_bombs(game, delta_time);
}

void update_bombs(Game *game, float delta_time) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        Bomb *bomb = &game->bombs[i];
        if (bomb->active) {
            bomb->countdown -= delta_time; 
            if (bomb->countdown <= 0) {
                explode_bomb(game, bomb);
                bomb->active = false;
                game->players[bomb->owner_id].bomb_count++;
            }
        }
    }
}
