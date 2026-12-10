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

#define CAM_FOLLOW 0.12f

#define FIRE_COOLDOWN   0.50f   /* 5 shots per second */
#define PROJ_LIFETIME   5.00f   /* seconds */

#define DEATH_TIME 1.0f

#define SPAWNER_INTERVAL  3.0f   /* seconds between grunts */
#define MAX_GRUNTS        40     /* stop when this many are alive */

static GameState g;
static Camera2D cam = {0};

// Camera2D cam = {0};

static int charge_damage(float charge)
{
    float t = charge / CHARGE_MAX;                 /* 0..1 */
    if (t > 1.0f) t = 1.0f;
    return DMG_MIN + (int)roundf((DMG_MAX - DMG_MIN) * t);
}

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
        if (t->type != ENT_GRUNT && t->type != ENT_GHOST && t->type != ENT_SPAWNER) continue;
        if (!overlap(shot, t)) continue;

        t->hp -= shot->damage;
        t->hurt_timer = 0.15f;                 /* short flash for enemies */
        if (t->hp <= 0) entity_kill(&g.entities, j);

        // One thing to know: `enemy separation` only checks grunts and ghosts,
        // so grunts can still overlap a spawner. If that bugs you, add `ENT_SPAWNER`
        //to `separate_enemies` and skip nudging the spawner itself, so only the grunt moves.
        //After this, the plan moves on to pickups (food, keys, treasure), then doors and exits.

        // make sprite looks broken!
        // if (t->type == ENT_SPAWNER && t->hp > 0) {
        //     int max = defs[ENT_SPAWNER].hp;
        //     if (t->hp <= max / 3)          t->sprite.texture_index = t->sprite.texture_index_base + 2;
        //     else if (t->hp <= max * 2 / 3) t->sprite.texture_index = t->sprite.texture_index_base + 1;
        // }

        return true;

        // t->hp -= 1;
        // if (t->hp <= 0) entity_kill(&g.entities, j);
        // return true;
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
        case SPAWN_SPAWNER: {
            int id = entity_spawn(&g.entities, ENT_SPAWNER, p);
            set_sprite(id, 1, 0);      /* pick a cage / bones tile from your sheets */
            break;
        }
        case SPAWN_FOOD: {
            int id = entity_spawn(&g.entities, ENT_FOOD, p);
            set_sprite(id, 1, 0);          /* pick a food/meat tile */
            break;
        }
        case SPAWN_KEY:
            set_sprite(entity_spawn(&g.entities, ENT_KEY, p), 1, 0);
            break;
        case SPAWN_TREASURE:
            set_sprite(entity_spawn(&g.entities, ENT_TREASURE, p), 1, 0);
            break;
        default:
            break;
        }
    }
}

static int count_type(EntityType type)
{
    int n = 0;
    for (int i = 0; i < MAX_ENTITIES; i++)
        if (g.entities.items[i].active && g.entities.items[i].type == type) n++;
    return n;
}

/* spawn a grunt on a random free neighbor tile; false if all 8 are walls */
static bool spawner_emit(const Entity *s)
{
    static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

    int tx = (int)floorf(s->m.pos.x / TILE_SIZE);
    int ty = (int)floorf(s->m.pos.y / TILE_SIZE);
    int start = GetRandomValue(0, 7);                  /* don't always pick the same side */

    for (int k = 0; k < 8; k++) {
        int d = (start + k) % 8;
        Vector2 p = tile_center(tx + DX[d], ty + DY[d]);
        if (map_solid_at(&g.level.map, p.x, p.y)) continue;

        int id = entity_spawn(&g.entities, ENT_GRUNT, p);
        if (id < 0) return false;                      /* pool full */
        set_sprite(id, 2, 5);
        return true;
    }
    return false;
}

const char *game_level_path(int n)
{
    return TextFormat("%smaps/level%d.map", RESOURCES_PATH, n);
}

/* false if that level file doesn't exist */
bool game_load_level(int n)
{
    const char *path = game_level_path(n);
    if (!FileExists(path)) return false;

    level_load(&g.level, path);
    g.map_start   = g.level.map;
    g.level_index = n;
    g.score_start = g.score;
    game_restart_level(false);
    return true;
}

void game_init(void)
{
    g = (GameState){0};
    entity_pool_init(&g.entities);

    // load map (level start)
    // map_load(&g.level.map,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    // Vector2 player_start = map_player_start(&g.level.map);
    // level_load(&g.level,TextFormat("%s/maps/level1.txt",RESOURCES_PATH));
    //level_load(&g.level,TextFormat("%smaps/level1.map", RESOURCES_PATH));
    game_load_level(1);

    //
    // spawn_from_map(&g.level.map);

    // g.map_start = g.level.map;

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

/* spawn a shot just in front of the shooter, moving along its facing.
   range = how far (px from the shooter) the arrow flies before it stops */
// static void fire_projectile(const Entity *shooter, int damage, float range)
// static void fire_projectile(const Entity *shooter, int damage)
// {

//     Vector2 f = shooter->facing;
//     Vector2 p = { shooter->m.pos.x + f.x * SPAWN_OFF,
//                   shooter->m.pos.y + f.y * SPAWN_OFF };

//     int id = entity_spawn(&g.entities, ENT_PROJECTILE, p);
//     if (id < 0) return;                       /* pool full */

//     float angle = atan2f(f.y, f.x) * RAD2DEG;
//     if (angle < 0) angle += 360.0f;

//     Entity *b = entity_get(&g.entities, id);
//     b->sprite.asset_texture_index = 5;
//     b->sprite.texture_index       = 58;
//     b->sprite.texture_index_base  = 58;       /* keeps anim from snapping back */
//     b->sprite.angle               = angle + 45;
//     b->sprite.origin              = (Vector2){ b->size / 2, b->size / 2 };


//     float speed = defs[ENT_PROJECTILE].speed; /* px per tick */
//     b->m.vel  = (Vector2){ f.x * speed, f.y * speed };

//     /* distance left after the spawn offset -> ticks -> seconds */
//     // float dist = range - SPAWN_OFF;
//     // if (dist < 0.0f) dist = 0.0f;
//     // b->life   = (dist / speed) * FIXED_DT;
//     b->damage = damage;                       /* set from the charge */

//     // b->life_max = b->life;
//     // b->z        = 0.0f;
//     // b->z_peak   = (dist * ARC_RATIO) / dist ;

// }

// /* spawn a shot just in front of the shooter, moving along its facing */
/* spawn a shot just in front of the shooter, moving along its facing */
static void fire_projectile(const Entity *shooter, int damage)
{
    Vector2 f = shooter->facing;
    Vector2 p = { shooter->m.pos.x + f.x * 8.0f,
                  shooter->m.pos.y + f.y * 8.0f };

    int id = entity_spawn(&g.entities, ENT_PROJECTILE, p);
    if (id < 0) return;                       /* pool full */

    float angle = atan2f(f.y, f.x) * RAD2DEG;

    Entity *b = entity_get(&g.entities, id);
    b->sprite.asset_texture_index = 5;
    b->sprite.texture_index       = 58;
    b->sprite.texture_index_base  = 58;
    b->sprite.angle               = angle + 45;
    b->sprite.origin              = (Vector2){ b->size / 2, b->size / 2 };

    float speed = defs[ENT_PROJECTILE].speed; /* px per tick */
    b->m.vel  = (Vector2){ f.x * speed, f.y * speed };
    b->life   = PROJ_LIFETIME;
    b->damage = damage;                       /* set from the charge */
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
            nudge(&g.level.map, &b->m, b->size,push);                /* nobody gets pushed into a wall */
        }
    }
}

/* clear every connected door tile starting at x,y */
static void open_door(Map *m, int sx, int sy)
{
    static int stack[MAP_MAX_W * MAP_MAX_H][2];
    int n = 0;
    stack[n][0] = sx; stack[n][1] = sy; n++;

    while (n > 0) {
        n--;
        int x = stack[n][0], y = stack[n][1];
        if (!map_in_bounds(m, x, y) || !(m->flags[y][x] & TF_DOOR)) continue;

        m->flags[y][x] ^= TF_DOOR;
        m->flags[y][x] ^= TF_SOLID;
        m->tiles[LAYER_WALLS][y][x] = 0;

        stack[n][0] = x + 1; stack[n][1] = y; n++;
        stack[n][0] = x - 1; stack[n][1] = y; n++;
        stack[n][0] = x; stack[n][1] = y + 1; n++;
        stack[n][0] = x; stack[n][1] = y - 1; n++;
    }
}

static void update_player(Entity *e, float dt, Camera2D *camera)
{
    mover_steer(&e->m, input_move_dir());

    Vector2 mouse = input_mouse_world(*camera);          /* your game Camera2D */
    Vector2 dir = Vector2Subtract(mouse, e->m.pos);
    if (Vector2Length(dir) > 1.0f) e->facing = Vector2Normalize(dir);

    e->sprite.face_right = (mouse.x < e->m.pos.x);

    // Vector2 dir = input_move_dir();          /* or whatever your update already calls */
    // if (dir.x != 0 || dir.y != 0) e->facing = dir; /* dir is your normalized input */

    if (e->cooldown > 0) e->cooldown -= FIXED_DT;

    // if (e->hurt_timer > 0) e->hurt_timer -= FIXED_DT;

    // if (IsKeyDown(KEY_SPACE) && e->cooldown <= 0) {   /* or your input action, e.g. input_down(ACTION_FIRE) */
    //     fire_projectile(e);
    //     e->cooldown = FIRE_COOLDOWN;
    // }

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && e->cooldown <= 0) {
        e->charge += FIXED_DT;
        if (e->charge > CHARGE_MAX) e->charge = CHARGE_MAX;
    }

    if (e->charge > 0 && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        // fire_projectile(e, charge_damage(e->charge),charge_range(e->charge));
        fire_projectile(e, charge_damage(e->charge));
        e->charge   = 0;
        e->cooldown = FIRE_COOLDOWN;
    }

    if (g.keys > 0) {
        float r = e->size / 2 + 1.0f;
        int x0 = (int)floorf((e->m.pos.x - r) / TILE_SIZE), x1 = (int)floorf((e->m.pos.x + r) / TILE_SIZE);
        int y0 = (int)floorf((e->m.pos.y - r) / TILE_SIZE), y1 = (int)floorf((e->m.pos.y + r) / TILE_SIZE);

        for (int y = y0; y <= y1 && g.keys > 0; y++){
            for (int x = x0; x <= x1 && g.keys > 0; x++){
                if (map_in_bounds(&g.level.map, x, y) && (g.level.map.flags[y][x] & TF_DOOR)) {
                    open_door(&g.level.map, x, y);
                    g.keys--;
                }
            }
        }
    }

    // detect exit
    int tx = (int)floorf(e->m.pos.x / TILE_SIZE);
    int ty = (int)floorf(e->m.pos.y / TILE_SIZE);

    if (map_in_bounds(&g.level.map, tx, ty) && (g.level.map.flags[ty][tx] & TF_EXIT) != 0){
        g.exit_reached = true;
    }

    // TraceLog(LOG_INFO,"flag:%u (%i %i) (%u)",g.level.map.flags[ty][tx],tx,ty, 1 << 2);


    // if (e->flash > 0) e->flash -= dt;
    // if (input_pressed(ACTION_FIRE)) e->flash = 0.1f;
}

// static void update_chaser(Entity *e, const Entity *target)
// {
//     Vector2 d = Vector2Subtract(target->m.pos, e->m.pos);
//     Vector2 dir = Vector2Length(d) > 1.0f ? Vector2Normalize(d) : (Vector2){0, 0};
//     mover_steer(&e->m, dir);
// }

static void update_chaser(Entity *e, Entity *target)
{
    if (overlap(e, target)) {
        mover_steer(&e->m, (Vector2){0, 0});
        if (target->hurt_timer <= 0) {
            target->hp -= CONTACT_DAMAGE;
            target->hurt_timer = HURT_TIME;
        }
        return;
    }
    Vector2 d = Vector2Subtract(target->m.pos, e->m.pos);
    Vector2 dir = Vector2Length(d) > 1.0f ? Vector2Normalize(d) : (Vector2){0, 0};
    mover_steer(&e->m, dir);
}

void game_update(float dt)
{
    // if next level
    if (g.exit_reached) {
        g.exit_reached = false;
        if (!game_load_level(g.level_index + 1)) {
            TraceLog(LOG_INFO, "no more levels, you win! score %d", g.score);
            game_load_level(1);                  /* for now: back to the start */
        }
        return;
    }

    if (g.dead_timer > 0) {
        g.dead_timer -= FIXED_DT;
        if (g.dead_timer <= 0) game_restart_level(false);
        return;                                  /* world freezes while dead */
    }

    Entity *player = entity_get(&g.entities, g.player_id);
    if (player && player->hp <= 0) {
        g.dead_timer = DEATH_TIME;
        return;
    }

    // Entity *player = entity_get(&g.entities, g.player_id);

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &g.entities.items[i];
        if (!e->active) continue;



        if (e->hurt_timer > 0) e->hurt_timer -= FIXED_DT;

        switch (e->type) {
        case ENT_PLAYER: update_player(e, dt,&cam); break;
        case ENT_GRUNT:
        case ENT_GHOST:  {
            if (player) update_chaser(e, player);

            break;
        }
        case ENT_PROJECTILE:
            e->life -= FIXED_DT;
            if (e->life <= 0 ||
                map_solid_at(&g.level.map, e->m.pos.x, e->m.pos.y) ||
                projectile_hit(e)) {
                entity_kill(&g.entities, i);
                continue;                     /* dead, skip the move below */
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
                entity_kill(&g.entities, i);
                continue;                    /* gone, skip the move below */
            }
        case ENT_KEY:
        case ENT_TREASURE:
            if (player && overlap(e, player)) {
                if (e->type == ENT_KEY) g.keys++;
                else                    g.score += TREASURE_SCORE;
                entity_kill(&g.entities, i);
                continue;
            }
            break;
            break;
        default: break;
        }

        if (e->type == ENT_GHOST || e->type == ENT_PROJECTILE)
            mover_move(&e->m);                    /* ghosts walk through walls, Gauntlet-style */
        else
            map_move(&g.level.map, &e->m, e->size);
        // mover_move(&e->m);

        clamp_mover(&g.level.map,&e->m, e->size / 2);
    }

    separate_enemies();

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

    draw_hp_bar(&g);
}

void game_draw_hud(void)
{
    if (g.dead_timer > 0) {
        const char *msg = "YOU DIED";
        int fs = 40;
        int w = MeasureText(msg, fs);
        DrawText(msg, (GetScreenWidth() - w) / 2, GetScreenHeight() / 2 - fs / 2, fs, RED);
    }

    DrawText(TextFormat("entities %d / %d   N spawn  K kill",
                        g.entities.active_count, MAX_ENTITIES),
             20, 40, 20, RAYWHITE);

    // DrawText(TextFormat("keys %d   score %d", g.keys, g.score), 20, 95, 20, GOLD);
    DrawText(TextFormat("level %d   keys %d   score %d", g.level_index, g.keys, g.score), 20, 95, 20, GOLD);

    Entity *e = entity_get(&g.entities,g.player_id);
}

Level *game_level(void) { return &g.level; }

void game_shutdown(void) {}

/* clear every entity and respawn from the map's spawn list */
/* clear every entity and respawn from the map's spawn list */
void game_restart_level(bool from_editor)
{
    g.dead_timer = 0;
    g.keys       = 0;
    g.score      = g.score_start;

    entity_pool_clear(&g.entities);
    g.player_id = -1;

    if (!from_editor) g.level.map = g.map_start;

    spawn_from_map(&g.level.map);
    if (g.player_id < 0) {
        TraceLog(LOG_WARNING, "map has no P spawn");
        return;
    }

    /* snap camera to the NEW player so it doesn't slide across the map */
    Entity *p = entity_get(&g.entities, g.player_id);
    if (p) g.cam = g.cam_prev = p->m.pos;
}


/* number of the level currently loaded (1 = level1.map) */
int game_level_index(void)
{
    return g.level_index;
}
