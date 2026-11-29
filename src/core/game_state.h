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
} GameState;


#endif // GAME_STATE_H
