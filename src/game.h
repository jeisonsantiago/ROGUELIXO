#ifndef GAME_H
#define GAME_H

#include "game/level.h"

// #define GAME_WIDTH  1280
// #define GAME_HEIGHT 720


// /*1280*/, 720
// #define GAME_WIDTH  640
// #define GAME_HEIGHT 360

// #define GAME_WIDTH  320
// #define GAME_HEIGHT 180


// #define VIEW_W 320 /* world pixels visible, same on every monitor */
// #define VIEW_H 180

#define VIEW_W 320
#define VIEW_H 180

void game_init(void);
void game_update(float dt);
void game_draw(float alpha);
void game_draw_hud(void);
void game_shutdown(void);

Level *game_level(void);

/* clear every entity and respawn from the map's spawn list */
void game_restart_level(void);

#endif // GAME_H
