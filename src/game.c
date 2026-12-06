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

#define CAM_FOLLOW 0.12f

#define WORLD_W 100
#define WORLD_H 100

#define FIRE_COOLDOWN   0.50f   /* 5 shots per second */
#define PROJ_LIFETIME   5.00f   /* seconds */

static GameState g;
static Camera2D cam = {0};

// Camera2D cam = {0};

static bool overlap(const Entity *a, const Entity *b)
{
    float r = (a->size + b->size) * 0.5f;
    return fabsf(a->m.pos.x - b->m.pos.x) < r &&
            fabsf(a->m.pos.y - b->m.pos.y) < r;
}

/* returns true if the shot hit something (and was used up) */
static bool projectile_hit(Entity *shot)
{
    for (int j = 0; j < MAX_ENTITIES; j++) {
        Entity *t = &g.entities.items[j];
        if (!t->active) continue;
        if (t->type != ENT_GRUNT && t->type != ENT_GHOST) continue;
        if (!overlap(shot, t)) continue;

        t->hp -= 1;
        if (t->hp <= 0) entity_kill(&g.entities, j);
        return true;
    }
    return false;
}

static Vector2 tile_center(int tx, int ty)
{
    return (Vector2){ tx * TILE_SIZE + TILE_SIZE * 0.5f,
                ty * TILE_SIZE + TILE_SIZE * 0.5f };
}

static void clamp_mover(Map *map, Mover *m, float half)
{
    float world_w = map->w * TILE_SIZE;
    float world_h = map->h * TILE_SIZE;

    if (m->pos.x < half)           { m->pos.x = half;           m->vel.x = 0; }
    if (m->pos.x > world_w - half) { m->pos.x = world_w - half; m->vel.x = 0; }
    if (m->pos.y < half)           { m->pos.y = half;           m->vel.y = 0; }
    if (m->pos.y > world_h - half) { m->pos.y = world_h - half; m->vel.y = 0; }
}

static void set_sprite(int id, int sheet, int tile)
{
    Entity *e = entity_get(&g.entities, id);
    if (!e) return;
    e->sprite.asset_texture_index = sheet;
    e->sprite.texture_index       = tile;
    e->sprite.texture_index_base  = tile;
}

/* create entities from the map's spawn list */
static void spawn_from_map(const Map *m)
{
    for (int i = 0; i < m->spawn_count; i++) {
        const Spawn *s = &m->spawns[i];
        Vector2 p = tile_center(s->x, s->y);
        switch (s->type) {
        case SPAWN_PLAYER:{
            g.player_id = entity_spawn(&g.entities, ENT_PLAYER, p);
            set_sprite(g.player_id,2,72);

            break;
        }
        case SPAWN_GRUNT:{
            int grunt_id = entity_spawn(&g.entities, ENT_GRUNT, p);
            set_sprite(grunt_id,2,5);
            break;
        }
        case SPAWN_GHOST:
            entity_spawn(&g.entities, ENT_GHOST, p);
            break;
        default:
            break;
        }
    }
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

    //
    spawn_from_map(&g.level.map);

    // player setup -----
    // g.player_id = entity_spawn(&g.entities, ENT_PLAYER, (Vector2){ g.level.player_start.x, g.level.player_start.y});
    // Entity *e = entity_get(&g.entities,0);
    // e->sprite.asset_texture_index = 2;
    // e->sprite.texture_index = 0;
    // e->sprite.texture_index_base = 0;
    // ------------------

    // entity_spawn(&g.entities, ENT_GRUNT, (Vector2){ 120, 120 });
    // entity_spawn(&g.entities, ENT_GRUNT, (Vector2){ 320, 260 });
    // entity_spawn(&g.entities, ENT_GHOST, (Vector2){ 300, 120 });

    g.cam = g.cam_prev = entity_get(&g.entities, g.player_id)->m.pos;

    asset_manager_init(&context()->assets);
    asset_manager_load_all(&context()->assets);
}

/* spawn a shot just in front of the shooter, moving along its facing */
static void fire_projectile(const Entity *shooter)
{
    Vector2 f = shooter->facing;
    Vector2 p = { shooter->m.pos.x + f.x * 8.0f,
                  shooter->m.pos.y + f.y * 8.0f };

    int id = entity_spawn(&g.entities, ENT_PROJECTILE, p);
    if (id < 0) return;                       /* pool full */

    float angle = atan2f(shooter->facing.y, shooter->facing.x) * 180 / PI;
    if(angle < 0){
        angle += 360.0f;
    }

    Entity *b = entity_get(&g.entities, id);
    b->sprite.asset_texture_index = 5;
    b->sprite.texture_index = 58;
    b->sprite.angle = angle + 45;

    b->sprite.origin = (Vector2){b->size/2,b->size/2};
    // b->size = defs[ENT_PROJECTILE].size;

    float speed = defs[ENT_PROJECTILE].speed;
    b->m.vel  = (Vector2){ f.x * speed, f.y * speed };
    b->life = PROJ_LIFETIME;
    /* set its sprite here, like set_sprite(id, sheet, tile) */
}

/* move a mover by a fixed offset, with wall collision */
static void nudge(const Map *map, Mover *m, float size, Vector2 offset)
{
    Vector2 saved = m->vel;
    m->vel = Vector2Scale(offset, 0.005f / FIXED_DT);   /* so vel * dt == offset */
    map_move(map, m, size);
    m->vel = saved;
}

/* push overlapping enemies apart a little each step */
static void separate_enemies(void)
{
    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *a = &g.entities.items[i];
        if (!a->active || (a->type != ENT_GRUNT && a->type != ENT_GHOST)) continue;

        for (int j = i + 1; j < MAX_ENTITIES; j++) {
            Entity *b = &g.entities.items[j];
            if (!b->active || (b->type != ENT_GRUNT && b->type != ENT_GHOST)) continue;
            if (!overlap(a, b)) continue;

            Vector2 d = Vector2Subtract(b->m.pos, a->m.pos);
            float len = Vector2Length(d);
            Vector2 n = len > 0.01f ? Vector2Scale(d, 1.0f / len) : (Vector2){1, 0};
            Vector2 push = Vector2Scale(n, 0.5f);          /* half a pixel each per step */

            nudge(&g.level.map, &a->m, a->size,Vector2Negate(push)); /* go through collision so  */
            nudge(&g.level.map, &b->m, a->size,push);                /* nobody gets pushed into a wall */
        }
    }
}

static void update_player(Entity *e, float dt, Camera2D *camera)
{
    mover_steer(&e->m, input_move_dir());

    Vector2 mouse = input_mouse_world(*camera);          /* your game Camera2D */
    Vector2 dir = Vector2Subtract(mouse, e->m.pos);
    if (Vector2Length(dir) > 1.0f) e->facing = Vector2Normalize(dir);

    // Vector2 dir = input_move_dir();          /* or whatever your update already calls */
    // if (dir.x != 0 || dir.y != 0) e->facing = dir; /* dir is your normalized input */

    if (e->cooldown > 0) e->cooldown -= FIXED_DT;

    if (IsKeyDown(KEY_SPACE) && e->cooldown <= 0) {   /* or your input action, e.g. input_down(ACTION_FIRE) */
        fire_projectile(e);
        e->cooldown = FIRE_COOLDOWN;
    }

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
        case ENT_PLAYER: update_player(e, dt,&cam); break;
        case ENT_GRUNT:
        case ENT_GHOST:  {
            if (player) update_chaser(e, player);
            separate_enemies();
            break;
        }
        case ENT_PROJECTILE:{
            e->m.prev = e->m.pos;
            e->m.pos.x += e->m.vel.x * FIXED_DT;
            e->m.pos.y += e->m.vel.y * FIXED_DT;

            e->life -= FIXED_DT;
            if (
                    e->life <= 0 ||
                    map_solid_at(&g.level.map, e->m.pos.x, e->m.pos.y) ||
                    projectile_hit(e)){

                entity_kill(&g.entities, i);       /* your despawn function, i = slot index */
            }
            break;
        }
        default: break;
        }

        if (e->type == ENT_GHOST || e->type == ENT_PROJECTILE)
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

    // Camera2D cam = {0};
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

/* clear every entity and respawn from the map's spawn list */
void game_restart_level()
{
    entity_pool_clear(&g.entities);   /* use your real clear/init function */
    g.player_id = -1;
    spawn_from_map(&g.level.map);
    if (g.player_id < 0)
        TraceLog(LOG_WARNING, "map has no P spawn");
}
