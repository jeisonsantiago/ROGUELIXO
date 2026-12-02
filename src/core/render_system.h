#ifndef RENDER_SYSTEM_H
#define RENDER_SYSTEM_H


#include "game_state.h"

void render_world(GameState *game_state, Camera2D *camera, float alpha);
void render_entities(GameState *game_state, Camera2D *camera, float alpha);

#endif // RENDER_SYSTEM_H
