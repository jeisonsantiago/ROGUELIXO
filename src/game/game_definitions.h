#ifndef GAME_DEFINITIONS_H
#define GAME_DEFINITIONS_H

#include "entity.h"


#define VIEW_W 320
#define VIEW_H 180

#define TILE_SIZE 16
#define MAP_MAX_W 512
#define MAP_MAX_H 512
#define MAX_SPAWNS 128


#define PANEL_W   240

/* per-type defaults: one table instead of classes */
typedef struct {
    float size, speed, accel, friction;
    int   hp;
    float hurt;
} EntityDef;



static const EntityDef defs[ENT_TYPE_COUNT] = {
    [ENT_PLAYER] = { 12, 0.6f, 0.25f, 0.05f, 100 },
    // [ENT_GRUNT]  = { 12, 0.5f, 0.05f, 0.05f, 3   },
    // [ENT_GHOST]  = { 12, 0.3f, 0.30f, 0.30f, 1   },
    [ENT_GRUNT]   = {12, 0.5f, 0.05f, 0.05f, 3,  8},
    [ENT_GHOST]   = {12, 0.3f, 0.3f,  0.3f,  1,  8},
    [ENT_SPAWNER] = {.size = 16, .hp = 10, .hurt = 12},/* use your real field names */
    [ENT_PROJECTILE] = { .speed = 2.0f, .size = 6.0f, .hurt = 2,/* sprite: pick an arrow/axe tile */ },
    [ENT_FOOD] = { .size = 10.0f },      /* doesn't move, no hp */
    [ENT_KEY]      = { .size = 10.0f },
    [ENT_TREASURE] = { .size = 10.0f },
    [ENT_PUDDLE] = { .size = 8,.hurt = 8},
    [ENT_NPC] = { .size = 12, .hp = 1 },

};

typedef enum { ELEM_HEAT , ELEM_COLD, ELEM_SHOCK, ELEM_TOXIN, ELEM_COUNT } Element;
typedef struct {
    const char *name;
    float speed;      /* px per tick */
    Color color;      /* tint for the shot + HUD */
} ElementDef;

static const ElementDef elems[ELEM_COUNT] = {
    [ELEM_HEAT]  = { "HEAT",  3.5f* 0.5f, {255, 120,  40, 255} },
    [ELEM_COLD]  = { "COLD",  2.0f* 0.5f, {120, 200, 255, 255} },  /* slow, heavy */
    [ELEM_SHOCK] = { "SHOCK", 5.0f* 0.5f, {255, 240, 100, 255} },  /* fast */
    [ELEM_TOXIN] = { "TOXIN", 2.5f* 0.5f, {120, 220,  80, 255} },
};

// #define CHARGE_MAX     3.0f    /* seconds to reach full power */
// #define SHOT_MIN_DIST  5.0f   /* quick tap */
// #define SHOT_MAX_DIST  200.0f  /* full charge */
// #define SHOT_SPAWN_OFFSET 8.0f

#define CAM_FOLLOW 0.12f

#define FIRE_COOLDOWN   0.40f   /* 5 shots per second */
#define PROJ_LIFETIME   5.00f   /* seconds */

#define DEATH_TIME 1.0f

#define SPAWNER_INTERVAL  3.0f   /* seconds between grunts */
#define MAX_GRUNTS        40     /* stop when this many are alive */

#define CHARGE_MAX   2.0f   /* seconds to full power */
#define DMG_MIN      1      /* quick tap */
#define DMG_MAX      5      /* full charge */
#define FOOD_HEAL 25
#define TREASURE_SCORE 100

#define SPAWN_OFF    8.0f   /* arrow starts this far from the player */

// ELEMENTS
#define COLD_TIME  2.0f    /* seconds slowed */
#define COLD_MUL   0.4f    /* move at 40% speed */

#define HEAT_TIME  3.0f    /* seconds burning */
#define HEAT_TICK  0.5f    /* damage every half second */
#define HEAT_DMG   1       /* per tick -> 6 total */

#define SHOCK_JUMPS   2
#define SHOCK_RADIUS  40.0f

#define TOXIN_TIME   4.0f
#define TOXIN_TICK   0.5f
#define TOXIN_DMG    1
#define EXPLODE_R    32.0f
#define EXPLODE_DMG  4
// ELEMENTS END

#define FLOW_INF  0xFFFF

/* tiny effects: a line (radius 0) or a ring, fades out fast */
#define MAX_FX  32
#define FX_TIME 0.15f
typedef struct { Vector2 a, b; float radius; float t; Color color; } Fx;
static Fx fx[MAX_FX];

#define NPC_TALK_RANGE  26.0f   /* world pixels */

#define DLG_W   640
#define DLG_H   120
#define DLG_PAD 30

#define TALK_SPEED  35.0f   /* characters per second */

static const char *npc_lines[] = {
    "Watch out for ghosts - toxin goes right through them.",
    "Freeze a group first, then hit them with shock.",
    "Find a key to unlock the door ahead.",
};
#define NPC_LINE_COUNT  (int)(sizeof(npc_lines) / sizeof(npc_lines[0]))


// set weakeness and resistances

typedef enum { R_NORMAL = 0, R_WEAK, R_RESIST, R_IMMUNE } Resist;

static const float RESIST_MUL[] = {
    [R_NORMAL] = 1.0f,
    [R_WEAK]   = 2.0f,
    [R_RESIST] = 0.5f,
    [R_IMMUNE] = 0.0f,
};

#define ELEM_NONE -1   /* reactions, contact, anything not elemental */

/* [enemy type][element], only list what differs from normal */
static const uint8_t resist[ENT_TYPE_COUNT][ELEM_COUNT] = {
    [ENT_GRUNT]   = { [ELEM_HEAT]  = R_WEAK },
    [ENT_GHOST]   = { [ELEM_TOXIN] = R_IMMUNE, [ELEM_SHOCK] = R_WEAK, [ELEM_COLD] = R_RESIST },
    [ENT_SPAWNER] = { [ELEM_TOXIN] = R_IMMUNE, [ELEM_COLD]  = R_IMMUNE, [ELEM_HEAT] = R_WEAK },
};

#define DLG_MAX_LINES 8

typedef struct {
    const char *name;
    const char *lines[DLG_MAX_LINES];
    int count;
} Dialogue;

static const Dialogue dialogues[] = {
    [0] = {
        .name  = "Guide",
        .lines = {
            "Watch out for ghosts - toxin goes right through them.",
            "Freeze a group first, then hit them with shock.",
            "Find a key to unlock the door ahead.",
        },
        .count = 3,
    },
    [1] = {
        .name  = "Blacksmith",
        .lines = {
            "Fire melts grunts fast, but don't waste it on nothing.",
            "Bring me more treasure and I might have work for you.",
        },
        .count = 2,
    },
};
#define DIALOGUE_COUNT (int)(sizeof(dialogues) / sizeof(dialogues[0]))

/* NULL if id is unset (-1) or out of range */
static inline const Dialogue *dialogue_get(int id)
{
    if (id < 0 || id >= DIALOGUE_COUNT) return NULL;
    return &dialogues[id];
}

#endif // GAME_DEFINITIONS_H
