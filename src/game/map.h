#ifndef MAP_H
#define MAP_H

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "raylib.h"
#include "move.h"

#define TILE_SIZE 16
#define MAP_MAX_W 128
#define MAP_MAX_H 128

enum { LAYER_GROUND, LAYER_WALLS, LAYER_COUNT };

enum {                 /* per-cell rule bits */
    TF_SOLID = 1 << 0,
    TF_DOOR  = 1 << 1,
    TF_EXIT  = 1 << 2,
};

typedef struct {
    int w, h;
    uint16_t tiles[LAYER_COUNT][MAP_MAX_H][MAP_MAX_W]; /* tileset id, 0 = empty */
    uint8_t  flags[MAP_MAX_H][MAP_MAX_W];
} Map;

bool map_load(Map *m, const char *path);
bool map_in_bounds(const Map *m, int tx, int ty);
bool map_has(const Map *m, int tx, int ty, uint8_t flag);
void map_set(Map *m, int tx, int ty, uint8_t flag);
void map_clear(Map *m, int tx, int ty, uint8_t flag);
bool map_is_solid(const Map *m, int tx, int ty);
void map_draw(const Map *m, Texture2D tileset, Rectangle view);
Vector2 map_player_start(const Map *m);
void map_move(const Map *map, Mover *m, float size);

#endif // MAP_H
