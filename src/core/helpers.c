#include "helpers.h"

#include "game/game_definitions.h"
#include "game/map.h"
#include "context.h"
#include "input.h"
#include "time.h"

float hurt_size(const Entity *e)
{
    float h = defs[e->type].hurt;
    return h > 0 ? h : e->size;
}

bool point_in_hurt(Vector2 p, const Entity *t)
{
    float r = hurt_size(t) * 0.5f;
    return fabsf(p.x - t->m.pos.x) < r && fabsf(p.y - t->m.pos.y) < r;
}

void add_fx(Vector2 a, Vector2 b, float radius, Color c)
{
    for (int i = 0; i < MAX_FX; i++) {
        if (fx[i].t > 0) continue;
        fx[i] = (Fx){ a, b, radius, FX_TIME, c };
        return;
    }
}

void draw_fx(void)
{
    for (int i = 0; i < MAX_FX; i++) {
        if (fx[i].t <= 0) continue;
        if (fx[i].radius > 0) DrawCircleLinesV(fx[i].a, fx[i].radius, fx[i].color);
        else                  DrawLineEx(fx[i].a, fx[i].b, 1.0f, fx[i].color);
    }
}

bool is_enemy(int type)
{
    return type == ENT_GRUNT || type == ENT_GHOST || type == ENT_SPAWNER;
}

int charge_damage(float charge)
{
    float t = charge / CHARGE_MAX;                 /* 0..1 */
    if (t > 1.0f) t = 1.0f;
    return DMG_MIN + (int)roundf((DMG_MAX - DMG_MIN) * t);
}

bool overlap(const Entity *a, const Entity *b)
{
    float r = (a->size + b->size) * 0.5f;
    return fabsf(a->m.pos.x - b->m.pos.x) < r &&
            fabsf(a->m.pos.y - b->m.pos.y) < r;
}

/* element side effects on the target, after damage */
void apply_element(Entity *t, int element)
{
    switch (element) {
    case ELEM_COLD:{
        t->slow_timer = COLD_TIME;     /* refresh, don't stack */
        break;
    }
    case ELEM_HEAT:{
        t->burn_timer = HEAT_TIME;                    /* refresh duration */
        if (t->burn_tick <= 0) t->burn_tick = HEAT_TICK; /* don't reset a running tick */
        break;
    }
    default:
        break;                         /* heat, shock, toxin come next */
    }
}


float elem_mul(int type, int element)
{
    if (element < 0) return 1.0f;
    return RESIST_MUL[resist[type][element]];
}

/* every damage source goes through here */
void hurt_enemy(int j, int dmg, int element)
{
    GameState *g = &context()->game_state;

    Entity *t = &g->entities.items[j];
    float mul = elem_mul(t->type, element);
    if (mul <= 0.0f) {                              /* immune: grey ping, no damage */
        add_fx(t->m.pos, t->m.pos, t->size / 2, GRAY);
        return;
    }
    int d = (int)roundf(dmg * mul);
    if (d < 1) d = 1;                               /* resist never rounds to 0 */
    t->hp -= d;
    t->hurt_timer = 0.15f;
    if (t->hp <= 0) entity_kill(&g->entities, j);
}

void shock_chain(int from, Vector2 at, int dmg, bool frozen)
{
    GameState *g = &context()->game_state;

    int   jumps  = frozen ? SHOCK_JUMPS + 1 : SHOCK_JUMPS;
    float radius = frozen ? SHOCK_RADIUS * 1.5f : SHOCK_RADIUS;
    int   cdmg   = dmg / 2 > 0 ? dmg / 2 : 1;
    if (frozen) cdmg *= 2;
    int hit[SHOCK_JUMPS + 2];
    int nh = 0;
    hit[nh++] = from;
    for (int k = 0; k < jumps; k++) {
        int best = -1;
        float bestd = radius * radius;
        for (int i = 0; i < MAX_ENTITIES; i++) {
            Entity *t = &g->entities.items[i];
            if (!t->active || !is_enemy(t->type)) continue;
            bool done = false;
            for (int h = 0; h < nh; h++) if (hit[h] == i) done = true;
            if (done) continue;
            float d = Vector2DistanceSqr(at, t->m.pos);
            if (d < bestd) { bestd = d; best = i; }
        }
        if (best < 0) return;                       /* nobody in range */
        Vector2 next = g->entities.items[best].m.pos;
        add_fx(at, next, 0, elems[ELEM_SHOCK].color);
        hit[nh++] = best;
        hurt_enemy(best, cdmg, ELEM_SHOCK);
        at = next;
    }
}

void explode(Vector2 p)
{
    GameState *g = &context()->game_state;

    for (int j = 0; j < MAX_ENTITIES; j++) {
        Entity *t = &g->entities.items[j];
        if (!t->active || !is_enemy(t->type)) continue;
        if (Vector2DistanceSqr(p, t->m.pos) < EXPLODE_R * EXPLODE_R) hurt_enemy(j, EXPLODE_DMG, ELEM_HEAT);
    }
    add_fx(p, p, EXPLODE_R, elems[ELEM_HEAT].color);
}

/* heat/cold shots vs puddles; true = the shot is used up */
bool projectile_vs_puddles(Entity *shot)
{
    GameState *g = &context()->game_state;

    for (int j = 0; j < MAX_ENTITIES; j++) {
        Entity *p = &g->entities.items[j];
        if (!p->active || p->type != ENT_PUDDLE || !overlap(shot, p)) continue;
        if (shot->element == ELEM_HEAT) {           /* gas ignites */
            Vector2 at = p->m.pos;
            entity_kill(&g->entities, j);
            explode(at);
            return true;
        }
        if (shot->element == ELEM_COLD) {           /* frozen solid, gone */
            add_fx(p->m.pos, p->m.pos, p->size / 2, elems[ELEM_COLD].color);
            entity_kill(&g->entities, j);            /* shot keeps flying */
        }
    }
    return false;
}



/* returns true if the shot hit something (and was used up) */
bool projectile_hit(Entity *shot)
{
    GameState *g = &context()->game_state;

    /* tip of the arrow: a few px ahead of its center */
    Vector2 dir = Vector2Normalize(shot->m.vel);
    Vector2 tip = Vector2Add(shot->m.pos, Vector2Scale(dir, 4.0f));

    for (int j = 0; j < MAX_ENTITIES; j++) {

        Entity *t = &g->entities.items[j];
        if (!t->active || !is_enemy(t->type)) continue;
        if (!point_in_hurt(tip, t)) continue;
        bool frozen = t->slow_timer > 0;     /* read BEFORE cold/heat change it */
        Vector2 at  = t->m.pos;              /* chain starts here even if t dies */
        apply_element(t, shot->element);     /* cold/heat + reactions */
        hurt_enemy(j, shot->damage, shot->element);
        if (shot->element == ELEM_SHOCK) shock_chain(j, at, shot->damage, frozen);
        return true;

    }
    return false;
}

Vector2 tile_center(int tx, int ty)
{
    return (Vector2){ tx * TILE_SIZE + TILE_SIZE * 0.5f,
                ty * TILE_SIZE + TILE_SIZE * 0.5f };
}

void clamp_mover(Map *map, Mover *m, float half)
{
    float world_w = map->w * TILE_SIZE;
    float world_h = map->h * TILE_SIZE;

    if (m->pos.x < half)           { m->pos.x = half;           m->vel.x = 0; }
    if (m->pos.x > world_w - half) { m->pos.x = world_w - half; m->vel.x = 0; }
    if (m->pos.y < half)           { m->pos.y = half;           m->vel.y = 0; }
    if (m->pos.y > world_h - half) { m->pos.y = world_h - half; m->vel.y = 0; }
}

void set_sprite(int id, int sheet, int tile)
{
    GameState *g = &context()->game_state;

    Entity *e = entity_get(&g->entities, id);
    if (!e) return;
    e->sprite.asset_texture_index = sheet;
    e->sprite.texture_index       = tile;
    e->sprite.texture_index_base  = tile;
}

void spawn_puddle(Vector2 p)
{
    GameState *g = &context()->game_state;

    int id = entity_spawn(&g->entities, ENT_PUDDLE, p);
    if (id < 0) return;
    Entity *e = entity_get(&g->entities, id);
    set_sprite(id,0,220);

    e->life     = TOXIN_TIME;
    e->cooldown = TOXIN_TICK;
}


/* create entities from the map's spawn list */
void spawn_from_map(const Map *m)
{
    GameState *g = &context()->game_state;
    int npc_n = 0;

    for (int i = 0; i < m->spawn_count; i++) {
        const Spawn *s = &m->spawns[i];
        Vector2 p = tile_center(s->x, s->y);
        switch (s->type) {
        case SPAWN_PLAYER:{
            g->player_id = entity_spawn(&g->entities, ENT_PLAYER, p);

            Entity *e = entity_get(&g->entities,g->player_id);
            // player_init(e);
            set_sprite(g->player_id,2,40);
            break;
        }
        case SPAWN_GRUNT:{
            int grunt_id = entity_spawn(&g->entities, ENT_GRUNT, p);
            set_sprite(grunt_id,2,5);
            break;
        }
        case SPAWN_GHOST:
            entity_spawn(&g->entities, ENT_GHOST, p);
            break;
        case SPAWN_SPAWNER: {
            int id = entity_spawn(&g->entities, ENT_SPAWNER, p);
            set_sprite(id, 1, 0);      /* pick a cage / bones tile from your sheets */
            break;
        }
        case SPAWN_FOOD: {
            int id = entity_spawn(&g->entities, ENT_FOOD, p);
            set_sprite(id, 1, 0);          /* pick a food/meat tile */
            break;
        }
        case SPAWN_KEY:
            set_sprite(entity_spawn(&g->entities, ENT_KEY, p), 1, 0);
            break;
        case SPAWN_TREASURE:
            set_sprite(entity_spawn(&g->entities, ENT_TREASURE, p), 1, 0);
            break;
        case SPAWN_NPC: {
            int id = entity_spawn(&g->entities, ENT_NPC, p);
            Entity *npc = entity_get(&g->entities, id);
            if (npc) npc->dialog_id = (int16_t)(npc_n % DIALOGUE_COUNT);
            npc_n++;
            set_sprite(id, 2, 5);
            break;
            }
        default:
            break;
        }
    }
}

int count_type(EntityType type)
{
    GameState *g = &context()->game_state;

    int n = 0;
    for (int i = 0; i < MAX_ENTITIES; i++)
        if (g->entities.items[i].active && g->entities.items[i].type == type) n++;
    return n;
}

/* spawn a grunt on a random free neighbor tile; false if all 8 are walls */
bool spawner_emit(const Entity *s)
{
    GameState *g = &context()->game_state;

    static const int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
    static const int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

    int tx = (int)floorf(s->m.pos.x / TILE_SIZE);
    int ty = (int)floorf(s->m.pos.y / TILE_SIZE);
    int start = GetRandomValue(0, 7);                  /* don't always pick the same side */

    for (int k = 0; k < 8; k++) {
        int d = (start + k) % 8;
        Vector2 p = tile_center(tx + DX[d], ty + DY[d]);
        if (map_solid_at(&g->level.map, p.x, p.y)) continue;

        int id = entity_spawn(&g->entities, ENT_GRUNT, p);
        if (id < 0) return false;                      /* pool full */
        set_sprite(id, 2, 5);
        return true;
    }
    return false;
}

float view_scale(void)
{
    return fminf(GetScreenWidth()  / (float)VIEW_W,
                 GetScreenHeight() / (float)VIEW_H);
}

static Vector2 flow_steer_dir(const Entity *e, const Entity *player)
{
    GameState *g = &context()->game_state;

    int tx = (int)floorf(e->m.pos.x / TILE_SIZE);
    int ty = (int)floorf(e->m.pos.y / TILE_SIZE);
    if (!map_in_bounds(&g->level.map, tx, ty)) return (Vector2){ 0, 0 };
    uint16_t dist = g->flow_dist[ty][tx];
    if (dist == FLOW_INF) return (Vector2){ 0, 0 };   /* unreachable (e.g. behind a closed door) */
    /* right next to the player: steer straight at them */
    if (dist <= 1)
        return Vector2Normalize(Vector2Subtract(player->m.pos, e->m.pos));
    Vector2 fd = g->flow_dir[ty][tx];
    if (fd.x == 0.0f && fd.y == 0.0f) return (Vector2){ 0, 0 };
    /* aim for the centre of the next tile so enemies glide cleanly through doorways */
    Vector2 target = {
        (tx + 0.5f + fd.x) * TILE_SIZE,
        (ty + 0.5f + fd.y) * TILE_SIZE,
    };
    return Vector2Normalize(Vector2Subtract(target, e->m.pos));
}

void update_chaser(Entity *e, Entity *target)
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
    // Vector2 dir = Vector2Length(d) > 1.0f ? Vector2Normalize(d) : (Vector2){0, 0};
    Vector2 dir = flow_steer_dir(e,target);

    float mul = e->slow_timer > 0 ? COLD_MUL : 1.0f;

    mover_steer(&e->m, Vector2Scale(dir, mul));

    // mover_steer(&e->m, dir);
}

void update_player(Entity *e, float dt, Camera2D *camera)
{
    GameState *g = &context()->game_state;

    mover_steer(&e->m, input_move_dir());

    Vector2 mouse = input_mouse_world(*camera);          /* your game Camera2D */
    Vector2 dir = Vector2Subtract(mouse, e->m.pos);
    if (Vector2Length(dir) > 1.0f) e->facing = Vector2Normalize(dir);

    e->sprite.face_right = (mouse.x < e->m.pos.x);

    if (e->cooldown > 0) e->cooldown -= FIXED_DT;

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

    if (g->keys > 0) {
        float r = e->size / 2 + 1.0f;
        int x0 = (int)floorf((e->m.pos.x - r) / TILE_SIZE), x1 = (int)floorf((e->m.pos.x + r) / TILE_SIZE);
        int y0 = (int)floorf((e->m.pos.y - r) / TILE_SIZE), y1 = (int)floorf((e->m.pos.y + r) / TILE_SIZE);

        for (int y = y0; y <= y1 && g->keys > 0; y++){
            for (int x = x0; x <= x1 && g->keys > 0; x++){
                if (map_in_bounds(&g->level.map, x, y) && (g->level.map.flags[y][x] & TF_DOOR)) {
                    open_door(&g->level.map, x, y);
                    g->keys--;
                }
            }
        }
    }

    // detect exit
    int tx = (int)floorf(e->m.pos.x / TILE_SIZE);
    int ty = (int)floorf(e->m.pos.y / TILE_SIZE);

    if (map_in_bounds(&g->level.map, tx, ty) && (g->level.map.flags[ty][tx] & TF_EXIT) != 0){
        g->exit_reached = true;
    }
}

/* clear every connected door tile starting at x,y */
void open_door(Map *m, int sx, int sy)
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

/* push overlapping enemies apart a little each step */
void separate_enemies(void)
{
    GameState *g = &context()->game_state;

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *a = &g->entities.items[i];
        if (!a->active || (a->type != ENT_GRUNT && a->type != ENT_GHOST)) continue;

        for (int j = i + 1; j < MAX_ENTITIES; j++) {
            Entity *b = &g->entities.items[j];
            if (!b->active || (b->type != ENT_GRUNT && b->type != ENT_GHOST)) continue;
            if (!overlap(a, b)) continue;

            Vector2 d = Vector2Subtract(b->m.pos, a->m.pos);
            float len = Vector2Length(d);
            Vector2 n = len > 0.01f ? Vector2Scale(d, 1.0f / len) : (Vector2){1, 0};
            Vector2 push = Vector2Scale(n, 0.5f);          /* half a pixel each per step */

            nudge(&g->level.map, &a->m, a->size,Vector2Negate(push)); /* go through collision so  */
            nudge(&g->level.map, &b->m, b->size,push);                /* nobody gets pushed into a wall */
        }
    }
}

/* move a mover by a fixed offset, with wall collision */
void nudge(const Map *map, Mover *m, float size, Vector2 offset)
{
    Vector2 saved = m->vel;
    m->vel = Vector2Scale(offset, 0.005f / FIXED_DT);   /* so vel * dt == offset */
    map_move(map, m, size);
    m->vel = saved;
}

/* spawn a shot just in front of the shooter, moving along its facing */
void fire_projectile(const Entity *shooter, int damage)
{
    GameState *g = &context()->game_state;

    Vector2 f = shooter->facing;
    Vector2 p = { shooter->m.pos.x + f.x * 8.0f,
                  shooter->m.pos.y + f.y * 8.0f };

    int id = entity_spawn(&g->entities, ENT_PROJECTILE, p);
    if (id < 0) return;                       /* pool full */

    float angle = atan2f(f.y, f.x) * RAD2DEG;

    Entity *b = entity_get(&g->entities, id);
    set_sprite(id,5,10);
    // b->sprite.asset_texture_index = 5;
    // b->sprite.texture_index       = 58;
    // b->sprite.texture_index_base  = 58;
    b->sprite.angle               = angle + 45;
    b->sprite.origin              = (Vector2){ b->size / 2, b->size / 2 };

    // float speed = defs[ENT_PROJECTILE].speed; /* px per tick */
    // speed *= (damage * 0.25f);
    float speed = elems[g->element].speed;     /* was defs[ENT_PROJECTILE].speed */
    b->m.vel   = (Vector2){ f.x * speed, f.y * speed };
    b->element = (uint8_t)g->element;

    b->m.vel  = (Vector2){ f.x * speed, f.y * speed };
    b->life   = PROJ_LIFETIME;
    b->damage = damage;                       /* set from the charge */


}