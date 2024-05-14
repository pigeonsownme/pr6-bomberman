#include "../include/game.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define GET_CELL_AT(g, x, y) ((g)->grid[(y) * (g)->width + (x)])
#define SET_CELL_AT(g, x, y, v) ((g)->grid[(y) * (g)->width + (x)] = (v))

void setup_grid(Game *g) {
    int width = g->width;
    int height = g->height;

    for (int x = 0; x < width; x++) {
        for (int y = 0; y < height; y++) {
            SET_CELL_AT(g, x, y, TILE_EMPTY);
        }
    }
    for (int x = 1; x < width - 1; x += 2) {
        for (int y = 1; y < height - 1; y += 2) {
            SET_CELL_AT(g, x, y, TILE_INDESTRUCTIBLE);
        }
    }
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < height; y++) {
            if (GET_CELL_AT(g, x, y) == TILE_EMPTY && rand() % 5 == 0) {
                SET_CELL_AT(g, x, y, TILE_DESTRUCTIBLE);
            }
        }
    }

    /* Make sure players have a clear path initially. */
    SET_CELL_AT(g, 0, 0, TILE_EMPTY);
    SET_CELL_AT(g, 1, 0, TILE_EMPTY);
    SET_CELL_AT(g, 0, 1, TILE_EMPTY);
    SET_CELL_AT(g, width - 1, 0, TILE_EMPTY);
    SET_CELL_AT(g, width - 1, 1, TILE_EMPTY);
    SET_CELL_AT(g, width - 2, 0, TILE_EMPTY);
    SET_CELL_AT(g, width - 1, height - 1, TILE_EMPTY);
    SET_CELL_AT(g, width - 1, height - 2, TILE_EMPTY);
    SET_CELL_AT(g, width - 2, height - 1, TILE_EMPTY);
    SET_CELL_AT(g, 0, height - 1, TILE_EMPTY);
    SET_CELL_AT(g, 0, height - 2, TILE_EMPTY);
    SET_CELL_AT(g, 1, height - 1, TILE_EMPTY);
}

int game_diff_add(Game *g, int x, int y) {
    /* if (x, y) is already in the diff, no need to add it */
    PositionList *tmp = g->diff;
    while (tmp != NULL) {
        if (tmp->pos.x == x && tmp->pos.y == y) {
            return 0;
        }
        tmp = tmp->next;
    }

    PositionList *n = malloc(sizeof(PositionList));
    if (n == NULL) {
        perror("malloc");
        return -1;
    }
    n->pos.x = x;
    n->pos.y = y;
    n->next = g->diff;
    g->diff = n;

    return 0;
}

void game_diff_clear(Game *g) {
    PositionList *n = g->diff;
    PositionList *tmp;
    while (n != NULL) {
        tmp = n->next;
        free(n);
        n = tmp;
    }
    g->diff = NULL;
}

int game_init(Game *game, int width, int height, bool is_2v2) {
    Tile *grid = malloc(sizeof(Tile) * width * height);
    if (grid == NULL) {
        perror("malloc");
        return -1;
    }
    game->width = width;
    game->height = height;

    game->grid = grid;
    setup_grid(game);

    game->full_broadcast_number = 0;
    game->diff_broadcast_number = 0;

    for (int i = 0; i < MAX_BOMBS; i++) {
        game->bombs[i].active = false;
    }

    int starting_positions[4][2] = {{0, 0}, {width - 1, 0}, {width - 1, height - 1}, {0, height - 1}};
    for (int i = 0; i < NB_PLAYERS; i++) {
        game->players[i].pos.x = starting_positions[i][0];
        game->players[i].pos.y = starting_positions[i][1];
        game->players[i].alive = true;
    }
    return 0;
}

void game_close(Game *g) {
    free(g->grid);
    memset(g, 0, sizeof(Game));
}

void place_bomb(Game *game, Player *player) {
    for (int i = 0; i < MAX_BOMBS; i++) {
        if (!game->bombs[i].active) {
            game->bombs[i] = (Bomb){true, player->pos, BOMB_TIMER};
            game_diff_add(game, player->pos.x, player->pos.y);
            break;
        }
    }
}

void move_player(Game *game, Player *player, int dx, int dy) {
    int new_x = player->pos.x + dx;
    int new_y = player->pos.y + dy;

    if (new_x < 0 || new_x >= game->width || new_y < 0 || new_y >= game->height) {
        return; // Move is out of bounds, so do nothing
    }

    if (GET_CELL_AT(game, new_x, new_y) != TILE_EMPTY) {
        return; // Cannot move into non-empty tiles
    }

    game_diff_add(game, player->pos.x, player->pos.y);
    game_diff_add(game, new_x, new_y);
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

int find_player_at_position(Game *game, int x, int y) {
    for (int i = 0; i < NB_PLAYERS; i++) {
        if (game->players[i].alive && game->players[i].pos.x == x && game->players[i].pos.y == y) {
            return i;
        }
    }
    return -1;
}

void explode_bomb(Game *game, Bomb *bomb) {
    bomb->active = false;

    int x = bomb->pos.x;
    int y = bomb->pos.y;

    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (game->players[i].pos.x == x && game->players[i].pos.y == y && game->players[i].alive) {
            game->players[i].alive = false; // Player is knocked out
        }
    }

    SET_CELL_AT(game, x, y, TILE_EXPLODING);
    game_diff_add(game, x, y);

    int directions[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}}; // Represents four directions: N, E, S, W

    for (int i = 0; i < 4; i++) {
        for (int step = 1; step <= BOMB_RANGE; step++) {
            int nx = x + directions[i][0] * step;
            int ny = y + directions[i][1] * step;

            // Check grid boundaries
            if (nx < 0 || nx >= game->width || ny < 0 || ny >= game->height) {
                break;
            }

            Tile t = GET_CELL_AT(game, nx, ny);

            // Stop the explosion if it hits an indestructible wall
            if (t == TILE_INDESTRUCTIBLE) {
                break;
            } else { // Explode tiles
                SET_CELL_AT(game, nx, ny, TILE_EXPLODING);
                game_diff_add(game, nx, ny);
            }

            // Trigger another bomb if it is hit by the explosion
            Bomb *other_bomb = find_bomb_at_position(game, nx, ny);
            if (other_bomb != NULL) {
                explode_bomb(game, other_bomb); // Recursive call to explode the next bomb
            }

            // Affect players
            for (int j = 0; j < NB_PLAYERS; j++) {
                if (game->players[j].pos.x == nx && game->players[j].pos.y == ny && game->players[j].alive) {
                    game->players[j].alive = false; // Player is knocked out
                }
            }

            // Once an explosion affects an object, it shall not propagate further
            if (t != TILE_EMPTY) {
                break;
            }
        }
    }
}

void game_execute_action(Game *game, int player_id, Action action) {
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

void game_update(Game *game, int delta_time) {
    for (int x = 0; x < game->width; ++x) {
        for (int y = 0; y < game->height; ++y) {
            if (GET_CELL_AT(game, x, y) == TILE_EXPLODING) {
                SET_CELL_AT(game, x, y, TILE_EMPTY);
                game_diff_add(game, x, y);
            }
        }
    }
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

int game_serialise_grid(Game *g, SerialisedGameGrid *dest) {
    dest->len = sizeof(uint8_t) * g->width * g->height;
    dest->data = malloc(dest->len);
    if (dest->data == NULL) {
        perror("malloc");
        return -1;
    }

    dest->height = htons(g->height) >> 8;
    dest->width = htons(g->width) >> 8;

    dest->num = htons(g->full_broadcast_number);
    ++g->full_broadcast_number;

    for (int x = 0; x < g->width; ++x) {
        for (int y = 0; y < g->height; ++y) {
            Tile t = GET_CELL_AT(g, x, y);
            uint8_t test = htons((int)t) >> 8;
            dest->data[g->width * y + x] = test;
        }
    }
    for (int i = 0; i < NB_PLAYERS; ++i) {
        if (g->players[i].alive) {
            dest->data[g->width * g->players[i].pos.y + g->players[i].pos.x] = htons(5 + i) >> 8;
        }
    }
    for (int i = 0; i < MAX_BOMBS; ++i) {
        if (g->bombs[i].active) {
            dest->data[g->width * g->bombs[i].pos.y + g->bombs[i].pos.x] = htons(TILE_BOMB) >> 8;
        }
    }

    game_diff_clear(g);
    return 0;
}

void serialised_game_grid_free(SerialisedGameGrid *s) {
    free(s->data);
}

int game_diff_size(Game *g) {
    int c = 0;
    PositionList *n = g->diff;
    while (n != NULL) {
        ++c;
        n = n->next;
    }
    return c;
}

// TODO test this
int game_serialise_diff(Game *g, SerialisedGameDiff *dest) {
    int size = game_diff_size(g);

    if (size == 0) {
        dest->num = htons(g->diff_broadcast_number);
        ++g->diff_broadcast_number;
        dest->nb = htons(size) >> 8;
        dest->len = 0;
        dest->data = NULL;
        return 0;
    }

    dest->len = sizeof(uint8_t) * 3 * size;
    dest->data = malloc(dest->len);
    if (dest->data == NULL) {
        perror("malloc");
        return -1;
    }

    dest->num = htons(g->diff_broadcast_number);
    ++g->diff_broadcast_number;

    dest->nb = htons(size) >> 8;

    int offset = 0;
    Bomb *b;
    int p;
    PositionList *n = g->diff;
    while (n != NULL) {
        dest->data[offset] = n->pos.y;
        ++offset;
        dest->data[offset] = n->pos.x;
        ++offset;
        dest->data[offset] = htons(GET_CELL_AT(g, n->pos.x, n->pos.y)) >> 8;
        p = find_player_at_position(g, n->pos.x, n->pos.y);
        if (p != -1) {
            dest->data[offset] = htons(5 + p) >> 8;
        }
        b = find_bomb_at_position(g, n->pos.x, n->pos.y);
        if (b != NULL) {
            dest->data[offset] = htons(TILE_BOMB) >> 8;
        }
        ++offset;
        n = n->next;
    }

    game_diff_clear(g);

    return 0;
}

void serialised_game_diff_free(SerialisedGameDiff *s) {
    free(s->data);
}
