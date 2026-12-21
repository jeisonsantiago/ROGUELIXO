#ifndef GAME_STATE_H
#define GAME_STATE_H

#include "game/level.h"

typedef struct {
    EntityPool entities;
    int     player_id;
    int     score;
    Vector2 cam, cam_prev;
    Level level;

    float scale;

    float dead_timer;   /* > 0 while the death screen shows */

    int keys;

    Map map_start;   /* map as loaded, before any doors opened */

    int   level_index;   /* 1 = level1.map */
    bool  exit_reached;  /* set during update, handled next tick */
    int   score_start;   /* score when this level began, restored on death */

    bool debug;

    int element; // current selected element
    bool element_enabled[4];

    uint16_t flow_dist[MAP_MAX_H][MAP_MAX_W];   /* tile steps to player; 0xFFFF = blocked */
    Vector2  flow_dir[MAP_MAX_H][MAP_MAX_W];    /* unit direction toward player */
    int      flow_px, flow_py;                  /* last player tile used to build it */

} GameState;


#endif // GAME_STATE_H
