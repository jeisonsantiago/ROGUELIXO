#include "raylib.h"
#include "game.h"
#include "core/time.h"
#include "core/input.h"
#include "editor/editor.h"

#include "game/game_definitions.h"

static bool   editing = false;
static Editor editor;

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1280, 720, "gauntlet");
    SetTargetFPS(60);

    // QGuiSetStyle(DEFAULT, TEXT_SIZE, 16);


    game_init();

    while (!WindowShouldClose()) {
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
        float scale = sw / VIEW_W < sh / VIEW_H ? sw / VIEW_W : sh / VIEW_H;
        float ox = (sw - VIEW_W * scale) / 2, oy = (sh - VIEW_H * scale) / 2;

        Vector2 m  = GetMousePosition();
        Vector2 vm = { (m.x - ox) / scale, (m.y - oy) / scale };

        input_update(vm);
        time_begin_frame();

        /* in the loop, before the fixed-step update */
        // if (IsKeyPressed(KEY_F1)) {
        //     editing = !editing;
        //     if (editing) editor_init(&editor, &game_level()->map);
        // }

        if (IsKeyPressed(KEY_F1)) {
            editing = !editing;
            if (editing) editor_init(&editor, &game_level()->map);
            else         game_restart_level(true);   /* test-play the edited map */
        }

        if (editing) {
            editor_update(&editor,&game_level()->map);
        } else {
            /* your existing accumulator / game_update loop */
            while (time_step()) {
                game_update(FIXED_DT);
                input_end_step();
                game_frame_input();
            }
        }

        float alpha = time_alpha();

        BeginDrawing();
            ClearBackground(BLACK);

            if (editing) editor_draw(&editor, &game_level()->map);
            else       { game_draw(alpha); game_draw_hud(); }

            // game_draw(alpha);
            // game_draw_hud();
            // DrawFPS(10, 10);
        EndDrawing();
    }

    game_shutdown();
    CloseWindow();
    return 0;
}