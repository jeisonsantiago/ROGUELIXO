#include "render_system.h"
#include "context.h"
// #define WORLD_W 2000
// #define WORLD_H 2000

void render_world(GameState *game_state, float alpha){

    int view_w =  320 * 16;
    int view_h =  180 * 16;



    map_draw(&game_state->level.map,context()->assets.world.texture,(Rectangle){0,0,view_w,view_h});

    // for (int y = 0; y < WORLD_H; y += 32)
    //     for (int x = 0; x < WORLD_W; x += 32)
    //         if (((x / 32) + (y / 32)) % 2 == 0)
    //             DrawRectangle(x, y, 32, 32, (Color){ 40, 40, 60, 255 });
    // DrawRectangleLines(0, 0, WORLD_W, WORLD_H, RED);
}