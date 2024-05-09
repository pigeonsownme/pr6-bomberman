#include "../include/game.h"

#include <arpa/inet.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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

void setup_grid(Tile grid[GRID_HEIGHT][GRID_WIDTH]) {
    for (int x = 0; x < GRID_WIDTH; x++) {
        for (int y = 0; y < GRID_HEIGHT; y++) {
            grid[x][y] = TILE_EMPTY;
        }
    }
    for (int x = 1; x < GRID_WIDTH; x += 2) {
        for (int y = 1; y < GRID_HEIGHT; y += 2) {
            grid[x][y] = TILE_INDESTRUCTIBLE;
        }
    }
    for (int x = 0; x < GRID_WIDTH; x++) {
        for (int y = 0; y < GRID_HEIGHT; y++) {
            if (grid[x][y] == TILE_EMPTY && rand() % 5 == 0) {
                grid[x][y] = TILE_DESTRUCTIBLE;
            }
        }
    }

    /* Make sure players have a clear path initially. */
    grid[0][0] = TILE_EMPTY;
    grid[1][0] = TILE_EMPTY;
    grid[0][1] = TILE_EMPTY;
    grid[GRID_WIDTH - 1][0] = TILE_EMPTY;
    grid[GRID_WIDTH - 1][1] = TILE_EMPTY;
    grid[GRID_WIDTH - 2][0] = TILE_EMPTY;
    grid[GRID_WIDTH - 1][GRID_HEIGHT - 1] = TILE_EMPTY;
    grid[GRID_WIDTH - 1][GRID_HEIGHT - 2] = TILE_EMPTY;
    grid[GRID_WIDTH - 2][GRID_HEIGHT - 1] = TILE_EMPTY;
    grid[0][GRID_HEIGHT - 1] = TILE_EMPTY;
    grid[0][GRID_HEIGHT - 2] = TILE_EMPTY;
    grid[1][GRID_HEIGHT - 1] = TILE_EMPTY;
}

void game_init(Game *game, bool is_2v2) {
    srand(time(NULL));
    game->full_broadcast_number = 0;
    game->diff_broadcast_number = 0;
    setup_grid(game->grid);
    int starting_positions[4][2] = {
        {0, 0}, {0, GRID_WIDTH - 1}, {GRID_HEIGHT - 1, 0}, {GRID_HEIGHT - 1, GRID_WIDTH - 1}};
    for (int i = 0; i < NB_PLAYERS; i++) {
        game->players[i].pos.x = starting_positions[i][0];
        game->players[i].pos.y = starting_positions[i][1];
        game->players[i].alive = true;
    }
    for (int i = 0; i < MAX_BOMBS; i++) {
        game->bombs[i].active = false;
    }
}

void place_bomb(Game *game, Player *player) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!game->bombs[i].active) {
            game->bombs[i] = (Bomb){true, player->pos, BOMB_TIMER};
            break;
        }
    }
}

void move_player(Game *game, Player *player, int dx, int dy) {
    int new_x = player->pos.x + dx;
    int new_y = player->pos.y + dy;

    if (new_x < 0 || new_x >= GRID_WIDTH || new_y < 0 || new_y >= GRID_HEIGHT) {
        return; // Move is out of bounds, so do nothing
    }

    Tile tile = game->grid[new_x][new_y];
    if (tile != TILE_EMPTY) {
        return; // Cannot move into non-empty tiles
    }

    player->pos.x = new_x;
    player->pos.y = new_y;
}

Bomb *find_bomb_at_position(Game *game, int x, int y) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (game->bombs[i].active && game->bombs[i].pos.x == x && game->bombs[i].pos.y == y) {
            return &game->bombs[i];
        }
    }
    return NULL;
}

void explode_bomb(Game *game, Bomb *bomb) {
    bomb->active = false;

    int x = bomb->pos.x;
    int y = bomb->pos.y;
    game->grid[x][y] = TILE_EMPTY; // Clear the bomb from the grid

    int directions[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}}; // Represents four directions: N, E, S, W

    for (int i = 0; i < 4; i++) {
        for (int step = 1; step <= BOMB_RANGE; step++) {
            int nx = x + directions[i][0] * step;
            int ny = y + directions[i][1] * step;

            // Check grid boundaries
            if (nx < 0 || nx >= GRID_WIDTH || ny < 0 || ny >= GRID_HEIGHT) {
                break;
            }

            // Stop the explosion if it hits an indestructible wall
            if (game->grid[nx][ny] == TILE_INDESTRUCTIBLE) {
                break;
            }

            // Trigger another bomb if it is hit by the explosion
            if (game->grid[nx][ny] == TILE_BOMB) {
                Bomb *other_bomb = find_bomb_at_position(game, nx, ny);
                if (other_bomb != NULL) {
                    explode_bomb(game, other_bomb); // Recursive call to explode the next bomb
                }
            }

            // Destroy destructible walls
            if (game->grid[nx][ny] == TILE_DESTRUCTIBLE) {
                game->grid[nx][ny] = TILE_EMPTY;
            }

            // Affect players
            for (int j = 0; j < NB_PLAYERS; j++) {
                if (game->players[j].pos.x == nx && game->players[j].pos.y == ny && game->players[j].alive) {
                    game->players[j].alive = false; // Player is knocked out
                }
            }

            // Once an explosion affects an object, it shall not propagate further
            if (game->grid[ny][nx] == TILE_EMPTY) {
                continue; // Continue the explosion through empty tiles
            } else {
                break; // Stop the explosion if it has affected something
            }
        }
    }
}

void execute_action(Game *game, int player_id, Action action) {
    Player *player = &game->players[player_id];
    if (!player->alive) {
        return; // Ignore actions from players who are no longer alive
    }

    switch (action) {
        case ACTION_MOVE_N:
            move_player(game, player, 0, -1);
            break;
        case ACTION_MOVE_S:
            move_player(game, player, 0, 1);
            break;
        case ACTION_MOVE_E:
            move_player(game, player, 1, 0);
            break;
        case ACTION_MOVE_W:
            move_player(game, player, -1, 0);
            break;
        case ACTION_PLACE_BOMB:
            place_bomb(game, player);
            break;
        default:
            break;
    }
}

void update_bombs(Game *game, int delta_time) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        Bomb *bomb = &game->bombs[i];
        if (bomb->active) {
            bomb->countdown -= delta_time;
            if (bomb->countdown <= 0) {
                explode_bomb(game, bomb);
            }
        }
    }
}

void update_game_state(Game *game, int delta_time) {
    update_bombs(game, delta_time);
}

int count_living_players(Game g) {
    int c = 0;
    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (g.players[i].alive) {
            ++c;
        }
    }
    return c;
}

bool game_is_over(Game g) {
    if (g.is_2v2) {
        return (!g.players[0].alive && !g.players[2].alive) || (!g.players[1].alive && !g.players[3].alive);
    } else {
        return count_living_players(g) <= 1;
    }
}

int game_get_winner(Game g) {
    if (count_living_players(g) == 0 || !game_is_over(g)) {
        return -1;
    }

    if (g.is_2v2) {
        return (!g.players[0].alive && !g.players[2].alive) ? 1 : 0;
    } else {
        for (int i = 0; i < NB_PLAYERS; ++i) {
            if (g.players[i].alive) {
                return i;
            }
        }
        return -1;
    }
}
