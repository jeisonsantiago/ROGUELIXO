#ifndef GAME_DEFINITIONS_H
#define GAME_DEFINITIONS_H

#include "entity.h"

/* per-type defaults: one table instead of classes */
typedef struct {
    float size, speed, accel, friction;
    int   hp;
} EntityDef;


static const EntityDef defs[ENT_TYPE_COUNT] = {
    [ENT_PLAYER] = { 12, 0.8f, 0.25f, 0.05f, 100 },
    [ENT_GRUNT]  = { 12, 0.5f, 0.05f, 0.05f, 3   },
    [ENT_GHOST]  = { 12, 0.3f, 0.30f, 0.30f, 1   },
    [ENT_PROJECTILE] = { .speed = 2.0f, .size = 10.0f,/* sprite: pick an arrow/axe tile */ },
};

// #define CHARGE_MAX     3.0f    /* seconds to reach full power */
// #define SHOT_MIN_DIST  5.0f   /* quick tap */
// #define SHOT_MAX_DIST  200.0f  /* full charge */
// #define SHOT_SPAWN_OFFSET 8.0f


#endif // GAME_DEFINITIONS_H
