#ifndef LEVEL_H
#define LEVEL_H

#include "entity.h"
#include "map.h"

// #define MAX_SPAWNS 64

// typedef struct {
//     EntityType type;
//     Vector2    pos;      /* world pixels */
// } Spawn;

typedef struct {
    Map     map;                 /* walls, floor, doors */
    // Spawn   spawns[MAX_SPAWNS];  /* from the level file: P, g, G, generators */
    // int     spawn_count;
    Vector2 player_start;
} Level;


// int level_load(Level *self, const char *filename);
// bool level_load(Level *self, const char *map_path, const char *ascii_path);
bool level_load(Level *self, const char *map_path);

Vector2 level_get_player_start_position(Level *self);


#endif // LEVEL_H
