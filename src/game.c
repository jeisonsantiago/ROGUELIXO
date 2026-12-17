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
#include "game/entity.h"
#include "core/time.h"
#include "game/game_definitions.h"
#include "core/render_system.h"

#include "core/helpers.h"
#include "game/player.h"

// static GameState g;
static Camera2D cam = {0};
static GameState *g = NULL;

const char *game_level_path(int n)
{
    return TextFormat("%smaps/level%d.map", RESOURCES_PATH, n);
}

/* false if that level file doesn't exist */
bool game_load_level(int n)
{
    const char *path = game_level_path(n);
    if (!FileExists(path)) return false;

    level_load(&g->level, path);
    g->map_start   = g->level.map;
    g->level_index = n;
    g->score_start = g->score;
    game_restart_level(false);
    return true;
}

void game_init(void)
{
    g = &context()->game_state;
    entity_pool_init(&g->entities);

    // load map (level start)
    // map_load(&g->level.map,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    // Vector2 player_start = map_player_start(&g->level.map);
    // level_load(&g->level,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    //level_load(&g->level,TextFormat("%smaps/level1.map", RESOURCES_PATH));
    game_load_level(1);

    g->cam = g->cam_prev = entity_get(&g->entities, g->player_id)->m.pos;

    asset_manager_init(&context()->assets);
    asset_manager_load_all(&context()->assets);

    g->element = ELEM_HEAT;
    g->element_enabled[ELEM_HEAT] = true;
    // g->element_enabled[ELEM_COLD] = true;
}

// /* spawn a shot just in front of the shooter, moving along its facing */


void game_frame_input(void)
{
    float wheel = GetMouseWheelMove();

    Entity *e = entity_get(&g->entities,g->player_id);

    for (int k = 0; k < ELEM_COUNT; k++){
        if ((IsKeyPressed(KEY_ONE + k) && g->element_enabled[k])){
            g->element = k;   /* 1..4 */
        }
    }
}

void game_update(float dt)
{

    // enable game debug
    if(IsKeyPressed(KEY_F3)){
        g->debug = !g->debug;
    }

    // if next level
    if (g->exit_reached) {
        g->exit_reached = false;
        if (!game_load_level(g->level_index + 1)) {
            TraceLog(LOG_INFO, "no more levels, you win! score %d", g->score);
            game_load_level(1);                  /* for now: back to the start */
        }
        return;
    }

    if (g->dead_timer > 0) {
        g->dead_timer -= FIXED_DT;
        if (g->dead_timer <= 0) game_restart_level(false);
        return;                                  /* world freezes while dead */
    }

    Entity *player = entity_get(&g->entities, g->player_id);
    if (player && player->hp <= 0) {
        g->dead_timer = DEATH_TIME;
        return;
    }

    // Entity *player = entity_get(&g->entities, g->player_id);

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &g->entities.items[i];
        if (!e->active) continue;

        if (e->hurt_timer > 0) e->hurt_timer -= FIXED_DT;
        if (e->slow_timer > 0) e->slow_timer -= FIXED_DT;

        if (e->burn_timer > 0) {
            e->burn_timer -= FIXED_DT;
            e->burn_tick  -= FIXED_DT;
            if (e->burn_tick <= 0) {
                e->burn_tick += HEAT_TICK;
                e->hp        -= HEAT_DMG;
                e->hurt_timer = 0.15f;                /* small flash per tick */
                if (e->hp <= 0) {
                    entity_kill(&g->entities, i);
                    continue;                         /* burned to death */
                }
            }
            if (e->burn_timer <= 0) e->burn_tick = 0; /* fire's out */
        }

        switch (e->type) {
        case ENT_PLAYER: update_player(e, dt,&cam); break;
        case ENT_GRUNT:
        case ENT_GHOST:  {
            if (player) update_chaser(e, player);
            break;
        }
        case ENT_PROJECTILE:
            e->life -= FIXED_DT;
            if (projectile_vs_puddles(e)) { entity_kill(&g->entities, i); continue; }
            if (e->life <= 0 ||
                map_solid_at(&g->level.map, e->m.pos.x, e->m.pos.y) ||
                projectile_hit(e)) {
                if (e->element == ELEM_TOXIN)       /* one step back, out of the wall */
                    spawn_puddle(Vector2Subtract(e->m.pos, e->m.vel));
                entity_kill(&g->entities, i);
                continue;
            }
            break;
        case ENT_PUDDLE:
            e->life -= FIXED_DT;
            if (e->life <= 0) { entity_kill(&g->entities, i); continue; }
            e->cooldown -= FIXED_DT;
            if (e->cooldown <= 0) {
                e->cooldown += TOXIN_TICK;
                for (int j = 0; j < MAX_ENTITIES; j++) {
                    Entity *t = &g->entities.items[j];
                    if (t->active && is_enemy(t->type) && overlap(e, t)) hurt_enemy(j, TOXIN_DMG, ELEM_TOXIN);
                }
            }
            break;
        case ENT_SPAWNER:
            e->cooldown -= FIXED_DT;
            if (e->cooldown <= 0) {
                if (count_type(ENT_GRUNT) < MAX_GRUNTS) spawner_emit(e);
                e->cooldown = SPAWNER_INTERVAL;
            }
            break;
        case ENT_FOOD:
            if (player && overlap(e, player)) {
                int max = defs[ENT_PLAYER].hp;
                player->hp += FOOD_HEAL;
                if (player->hp > max) player->hp = max;
                entity_kill(&g->entities, i);
                continue;                    /* gone, skip the move below */
            }
        case ENT_KEY:
        case ENT_TREASURE:
            if (player && overlap(e, player)) {
                if (e->type == ENT_KEY) g->keys++;
                else                    g->score += TREASURE_SCORE;
                entity_kill(&g->entities, i);
                continue;
            }
            break;
            break;
        default: break;
        }

        if (e->type == ENT_GHOST || e->type == ENT_PROJECTILE)
            mover_move(&e->m);                    /* ghosts walk through walls, Gauntlet-style */
        else
            map_move(&g->level.map, &e->m, e->size);
        // mover_move(&e->m);

        clamp_mover(&g->level.map,&e->m, e->size / 2);
    }

    for (int i = 0; i < MAX_FX; i++) if (fx[i].t > 0) fx[i].t -= FIXED_DT;

    separate_enemies();

    /* test: K kills the newest enemy, so you can see slots get reused */
    if (IsKeyPressed(KEY_K)) {
        for (int i = MAX_ENTITIES - 1; i >= 0; i--) {
            Entity *e = &g->entities.items[i];
            if (e->active && e->type != ENT_PLAYER) { entity_kill(&g->entities, i); break; }
        }
    }
    /* test: N spawns a grunt near the player */
    if (IsKeyPressed(KEY_N) && player) {
        entity_spawn(&g->entities, ENT_GRUNT,
                     Vector2Add(player->m.pos, (Vector2){ 80, 0 }));
    }

    if (player) {
        g->cam_prev = g->cam;
        g->cam = Vector2Lerp(g->cam, player->m.pos, CAM_FOLLOW);
    }
}



void game_draw(float alpha)
{
    float scale = view_scale();

    g->scale = scale;

    Vector2 c = Vector2Lerp(g->cam_prev, g->cam, alpha);
    c.x = floorf(c.x * scale) / scale;
    c.y = floorf(c.y * scale) / scale;

    // Camera2D cam = {0};
    cam.target = c;
    cam.offset = (Vector2){ GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f };
    cam.zoom   = scale;

    BeginMode2D(cam);
    render_world(g,&cam,alpha);
    render_entities(g,&cam, alpha);
    draw_fx();
    EndMode2D();

    /* letterbox */
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    float vw = VIEW_W * scale, vh = VIEW_H * scale;
    float ox = (sw - vw) / 2, oy = (sh - vh) / 2;
    DrawRectangle(0, 0, (int)ox + 1, (int)sh, BLACK);
    DrawRectangle((int)(ox + vw), 0, (int)ox + 1, (int)sh, BLACK);
    DrawRectangle(0, 0, (int)sw, (int)oy + 1, BLACK);
    DrawRectangle(0, (int)(oy + vh), (int)sw, (int)oy + 1, BLACK);

    draw_hp_bar(g);
}



void game_draw_hud(void)
{
    if (g->dead_timer > 0) {
        const char *msg = "YOU DIED";
        int fs = 40;
        int w = MeasureText(msg, fs);
        DrawText(msg, (GetScreenWidth() - w) / 2, GetScreenHeight() / 2 - fs / 2, fs, RED);
    }

    DrawText(TextFormat("entities %d / %d   N spawn  K kill",
                        g->entities.active_count, MAX_ENTITIES),
             20, 40, 20, RAYWHITE);

    // DrawText(TextFormat("keys %d   score %d", g->keys, g->score), 20, 95, 20, GOLD);
    DrawText(TextFormat("level %d   keys %d   score %d", g->level_index, g->keys, g->score), 20, 95, 20, GOLD);

    // Entity *e = entity_get(&g->entities,g->player_id);

    DrawText(TextFormat("element %s  (wheel / 1-4)", elems[g->element].name),
             20, 120, 20, elems[g->element].color);
}

Level *game_level(void) { return &g->level; }

void game_shutdown(void) {}

/* clear every entity and respawn from the map's spawn list */
void game_restart_level(bool from_editor)
{
    g->dead_timer = 0;
    g->keys       = 0;
    g->score      = g->score_start;

    memset(fx, 0, sizeof fx); // reset fx

    entity_pool_clear(&g->entities);
    g->player_id = -1;

    if (!from_editor) g->level.map = g->map_start;

    spawn_from_map(&g->level.map);
    if (g->player_id < 0) {
        TraceLog(LOG_WARNING, "map has no P spawn");
        return;
    }

    /* snap camera to the NEW player so it doesn't slide across the map */
    Entity *p = entity_get(&g->entities, g->player_id);
    if (p) g->cam = g->cam_prev = p->m.pos;
}


/* number of the level currently loaded (1 = level1.map) */
int game_level_index(void)
{
    return g->level_index;
}
