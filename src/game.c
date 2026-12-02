#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "game.h"
#include "game/entity.h"
#include "game/move.h"
#include "core/input.h"
#include "game/level.h"
#include "core/game_state.h"
#include "core/render_system.h"
#include "core/context.h"
#include "editor/editor.h"

#define CAM_FOLLOW 0.12f

#define WORLD_W 100
#define WORLD_H 100

static GameState g;


static void clamp_mover(Map *map, Mover *m, float half)
{
    float world_w = map->w * 16;
    float world_h = map->h * 16;

    if (m->pos.x < half)           { m->pos.x = half;           m->vel.x = 0; }
    if (m->pos.x > world_w - half) { m->pos.x = world_w - half; m->vel.x = 0; }
    if (m->pos.y < half)           { m->pos.y = half;           m->vel.y = 0; }
    if (m->pos.y > world_h - half) { m->pos.y = world_h - half; m->vel.y = 0; }
}

void game_init(void)
{
    g = (GameState){0};
    entity_pool_init(&g.entities);

    // load map (level start)
    // map_load(&g.level.map,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    // Vector2 player_start = map_player_start(&g.level.map);
    // level_load(&g.level,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    level_load(&g.level,TextFormat("%smaps/level1.map", RESOURCES_PATH));

    // player setup -----
    g.player_id = entity_spawn(&g.entities, ENT_PLAYER, (Vector2){ g.level.player_start.x, g.level.player_start.y});
    Entity *e = entity_get(&g.entities,0);
    e->sprite.asset_texture_index = 2;
    e->sprite.texture_index = 0;
    e->sprite.texture_index_base = 0;
    // ------------------

    // entity_spawn(&g.entities, ENT_GRUNT, (Vector2){ 120, 120 });
    // entity_spawn(&g.entities, ENT_GRUNT, (Vector2){ 320, 260 });
    // entity_spawn(&g.entities, ENT_GHOST, (Vector2){ 300, 120 });

    g.cam = g.cam_prev = entity_get(&g.entities, g.player_id)->m.pos;

    asset_manager_init(&context()->assets);
    asset_manager_load_all(&context()->assets);
}

static void update_player(Entity *e, float dt)
{
    mover_steer(&e->m, input_move_dir());

    // if (e->flash > 0) e->flash -= dt;
    // if (input_pressed(ACTION_FIRE)) e->flash = 0.1f;
}

static void update_chaser(Entity *e, const Entity *target)
{
    Vector2 d = Vector2Subtract(target->m.pos, e->m.pos);
    Vector2 dir = Vector2Length(d) > 1.0f ? Vector2Normalize(d) : (Vector2){0, 0};
    mover_steer(&e->m, dir);
}

void game_update(float dt)
{
    Entity *player = entity_get(&g.entities, g.player_id);

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &g.entities.items[i];
        if (!e->active) continue;

        switch (e->type) {
        case ENT_PLAYER: update_player(e, dt); break;
        case ENT_GRUNT:
        case ENT_GHOST:  if (player) update_chaser(e, player); break;
        default: break;
        }

        if (e->type == ENT_GHOST)
            mover_move(&e->m);                    /* ghosts walk through walls, Gauntlet-style */
        else
            map_move(&g.level.map, &e->m, e->size);
        // mover_move(&e->m);

        clamp_mover(&g.level.map,&e->m, e->size / 2);
    }

    /* test: K kills the newest enemy, so you can see slots get reused */
    if (IsKeyPressed(KEY_K)) {
        for (int i = MAX_ENTITIES - 1; i >= 0; i--) {
            Entity *e = &g.entities.items[i];
            if (e->active && e->type != ENT_PLAYER) { entity_kill(&g.entities, i); break; }
        }
    }
    /* test: N spawns a grunt near the player */
    if (IsKeyPressed(KEY_N) && player) {
        entity_spawn(&g.entities, ENT_GRUNT,
                     Vector2Add(player->m.pos, (Vector2){ 80, 0 }));
    }

    if (player) {
        g.cam_prev = g.cam;
        g.cam = Vector2Lerp(g.cam, player->m.pos, CAM_FOLLOW);
    }
}

static float view_scale(void)
{
    return fminf(GetScreenWidth()  / (float)VIEW_W,
                 GetScreenHeight() / (float)VIEW_H);
}

static Color entity_color(const Entity *e)
{
    switch (e->type) {
    case ENT_PLAYER: return SKYBLUE;
    case ENT_GRUNT:  return MAROON;
    case ENT_GHOST:  return (Color){ 200, 200, 255, 180 };
    default:         return MAGENTA;
    }
}

void game_draw(float alpha)
{
    float scale = view_scale();

    g.scale = scale;

    Vector2 c = Vector2Lerp(g.cam_prev, g.cam, alpha);
    c.x = floorf(c.x * scale) / scale;
    c.y = floorf(c.y * scale) / scale;

    Camera2D cam = {0};
    cam.target = c;
    cam.offset = (Vector2){ GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f };
    cam.zoom   = scale;

    BeginMode2D(cam);

        render_world(&g,&cam,alpha);

        render_entities(&g,&cam, alpha);

    EndMode2D();

    /* letterbox */
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    float vw = VIEW_W * scale, vh = VIEW_H * scale;
    float ox = (sw - vw) / 2, oy = (sh - vh) / 2;
    DrawRectangle(0, 0, (int)ox + 1, (int)sh, BLACK);
    DrawRectangle((int)(ox + vw), 0, (int)ox + 1, (int)sh, BLACK);
    DrawRectangle(0, 0, (int)sw, (int)oy + 1, BLACK);
    DrawRectangle(0, (int)(oy + vh), (int)sw, (int)oy + 1, BLACK);
}

void game_draw_hud(void)
{
    DrawText(TextFormat("entities %d / %d   N spawn  K kill",
                        g.entities.active_count, MAX_ENTITIES),
             20, 40, 20, RAYWHITE);
}

Level *game_level(void) { return &g.level; }

void game_shutdown(void) {}