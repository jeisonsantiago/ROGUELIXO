#ifndef MAP_H
#define MAP_H

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "raylib.h"
#include "move.h"
#include "game_definitions.h"

typedef enum {
    SPAWN_PLAYER,
    SPAWN_GRUNT,
    SPAWN_GHOST,
    SPAWN_SPAWNER,
    SPAWN_FOOD,
    SPAWN_KEY,
    SPAWN_TREASURE,
    SPAWN_PUDDLE,
    SPAWN_NPC,
    SPAWN_COUNT
} SpawnType;

typedef struct Spawn{
    uint8_t type;   /* SpawnType */
    int16_t x, y;   /* tile coords */
} Spawn;

enum { LAYER_GROUND, LAYER_WALLS, LAYER_DECORATION, LAYER_COUNT };

enum {                 /* per-cell rule bits */
    TF_SOLID    = 1 << 0,
    TF_DOOR     = 1 << 1,
    TF_EXIT     = 1 << 2,
    TF_ENTRANCE = 1 << 3,
};

typedef struct Map{
    int w, h;
    uint16_t tiles[LAYER_COUNT][MAP_MAX_H][MAP_MAX_W]; /* tileset id, 0 = empty */
    uint8_t  layer_solid[LAYER_COUNT];                 /* 0 = walkable, 1 = solid */
    uint8_t  flags[MAP_MAX_H][MAP_MAX_W];
    Spawn spawns[MAX_SPAWNS];
    int   spawn_count;
} Map;

bool map_load(Map *m, const char *path);
bool map_in_bounds(const Map *m, int tx, int ty);
bool map_has(const Map *m, int tx, int ty, uint8_t flag);
void map_set(Map *m, int tx, int ty, uint8_t flag);
void map_clear(Map *m, int tx, int ty, uint8_t flag);
void map_draw(const Map *m, Texture2D tileset, Rectangle view);
Vector2 map_player_start(const Map *m);
void map_move(const Map *map, Mover *m, float size);

bool map_save(const Map *m, const char *path);
bool map_load_file(Map *m, const char *path);   /* new format; map_load stays as ASCII import */

int map_find_spawn(const Map *m, int x, int y);
void map_remove_spawn(Map *m, int i);
bool map_add_spawn(Map *m, int type, int x, int y);

bool map_solid_at(const Map *m, float wx, float wy);
bool map_is_solid(const Map *m, int tx, int ty);

#endif // MAP_H
