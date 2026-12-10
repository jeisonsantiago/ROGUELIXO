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
    [ENT_SPAWNER] = { .size = 16.0f, .hp = 10 },   /* use your real field names */
    [ENT_FOOD] = { .size = 10.0f },      /* doesn't move, no hp */
    [ENT_KEY]      = { .size = 10.0f },
    [ENT_TREASURE] = { .size = 10.0f },
};

// #define CHARGE_MAX     3.0f    /* seconds to reach full power */
// #define SHOT_MIN_DIST  5.0f   /* quick tap */
// #define SHOT_MAX_DIST  200.0f  /* full charge */
// #define SHOT_SPAWN_OFFSET 8.0f

#define CHARGE_MAX   2.0f   /* seconds to full power */
#define DMG_MIN      1      /* quick tap */
#define DMG_MAX      5      /* full charge */
#define FOOD_HEAL 25
#define TREASURE_SCORE 100

// #define RANGE_MIN   16.0f   /* px, tap shot */
// #define RANGE_MAX  160.0f   /* px, full charge */
#define SPAWN_OFF    8.0f   /* arrow starts this far from the player */


// #define ARC_RATIO 0.02f   /* peak height = 20% of distance */


#endif // GAME_DEFINITIONS_H
