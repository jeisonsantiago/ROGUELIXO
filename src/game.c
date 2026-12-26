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

static int talk_npc_id = -1;    /* -1 = dialogue closed */
static int talk_line   = 0;
static float talk_chars = 0.0f;

/* static queue so it doesn't sit on the stack */
static int16_t flow_qx[MAP_MAX_W * MAP_MAX_H];
static int16_t flow_qy[MAP_MAX_W * MAP_MAX_H];

// static GameState g;
static Camera2D cam = {0};
static GameState *g = NULL;

/* returns the closest active NPC within talk range, or -1 */
static int find_nearby_npc(const Entity *player)
{
    if (!player) return -1;
    int   best    = -1;
    float best_d2 = NPC_TALK_RANGE * NPC_TALK_RANGE;
    for (int i = 0; i < g->entities.active_count; i++) {
        const Entity *e = &g->entities.items[i];
        if (!e->active || e->type != ENT_NPC || e->dialog_id < 0) continue;
        float d2 = Vector2DistanceSqr(player->m.pos, e->m.pos);
        if (d2 <= best_d2) {
            best_d2 = d2;
            best = i;
        }
    }
    return best;
}

static void flow_rebuild(const Map *m, int px, int py)
{
    /* 1. Reset distances and directions */
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++) {
            g->flow_dist[y][x] = FLOW_INF;
            g->flow_dir[y][x]  = (Vector2){ 0, 0 };
        }
    }
    if (!map_in_bounds(m, px, py) || map_is_solid(m, px, py)) return;

    /* 2. 4-way BFS flood-fill from the player's tile */
    static const int DX4[4] = { 1, -1,  0,  0 };
    static const int DY4[4] = { 0,  0,  1, -1 };

    int head = 0, tail = 0;
    g->flow_dist[py][px] = 0;
    flow_qx[tail] = (int16_t)px;
    flow_qy[tail] = (int16_t)py;
    tail++;

    while (head < tail) {
        int x = flow_qx[head];
        int y = flow_qy[head];
        head++;
        uint16_t next_d = (uint16_t)(g->flow_dist[y][x] + 1);

        for (int i = 0; i < 4; i++) {
            int nx = x + DX4[i];
            int ny = y + DY4[i];
            if (!map_in_bounds(m, nx, ny) || map_is_solid(m, nx, ny)) continue;
            if (g->flow_dist[ny][nx] != FLOW_INF) continue;

            g->flow_dist[ny][nx] = next_d;
            flow_qx[tail] = (int16_t)nx;
            flow_qy[tail] = (int16_t)ny;
            tail++;
        }
    }

    /* 3. Pick the lowest-distance neighbour (8-way, corner-safe) */
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++) {
            uint16_t best = g->flow_dist[y][x];
            if (best == FLOW_INF || best == 0) continue;

            int bdx = 0, bdy = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (dx == 0 && dy == 0) continue;
                    int nx = x + dx;
                    int ny = y + dy;
                    if (!map_in_bounds(m, nx, ny)) continue;

                    /* don't cut diagonally across a solid wall corner */
                    if (dx != 0 && dy != 0) {
                        if (map_is_solid(m, x + dx, y) || map_is_solid(m, x, y + dy))
                            continue;
                    }

                    uint16_t d = g->flow_dist[ny][nx];
                    if (d < best) {
                        best = d;
                        bdx = dx;
                        bdy = dy;
                    }
                }
            }

            if (bdx != 0 || bdy != 0)
                g->flow_dir[y][x] = Vector2Normalize((Vector2){ (float)bdx, (float)bdy });
        }
    }
}

static void flow_update(const Entity *player)
{
    if (!player) return;
    int px = (int)floorf(player->m.pos.x / TILE_SIZE);
    int py = (int)floorf(player->m.pos.y / TILE_SIZE);
    if (px == g->flow_px && py == g->flow_py) return;

    g->flow_px = px;
    g->flow_py = py;
    flow_rebuild(&g->level.map, px, py);
}

static void flow_draw_debug(const Map *m)
{
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++) {
            Vector2 d = g->flow_dir[y][x];
            if (d.x == 0.0f && d.y == 0.0f) continue;

            Vector2 c   = { (x + 0.5f) * TILE_SIZE, (y + 0.5f) * TILE_SIZE };
            Vector2 tip = { c.x + d.x * 5.0f,       c.y + d.y * 5.0f };
            DrawLineV(c, tip, Fade(SKYBLUE, 0.7f));
            DrawPixelV(tip, WHITE);
        }
    }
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

    if (IsKeyPressed(KEY_E)) {
        const Entity *player = entity_get(&g->entities, g->player_id);
        if (talk_npc_id >= 0) {
            const Entity *npc = entity_get(&g->entities, talk_npc_id);
            const Dialogue *d = dialogue_get(npc ? npc->dialog_id : -1);
            if (!d) {
                talk_npc_id = -1;
            } else {
                int len = (int)strlen(d->lines[talk_line]);
                if ((int)talk_chars < len) {
                    talk_chars = (float)len;    /* still typing: reveal full line */
                } else {
                    talk_line++;
                    talk_chars = 0.0f;
                    if (talk_line >= d->count) {
                        talk_npc_id = -1;
                        talk_line   = 0;
                    }
                }
            }
        } else {
            int near = find_nearby_npc(player);
            if (near >= 0) {
                talk_npc_id = near;
                talk_line   = 0;
                talk_chars  = 0.0f;
            }
        }
    }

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

    if (talk_npc_id >= 0) {
        const Entity *npc = entity_get(&g->entities, talk_npc_id);
        float max_r = NPC_TALK_RANGE * 1.4f;
        if (!player || !npc || Vector2DistanceSqr(player->m.pos, npc->m.pos) > max_r * max_r) {
            talk_npc_id = -1;
        } else {
            const Dialogue *d = dialogue_get(npc->dialog_id);
            if (!d) {
                talk_npc_id = -1;
            } else {
                int len = (int)strlen(d->lines[talk_line]);
                if (talk_chars < (float)len) {
                    talk_chars += TALK_SPEED * dt;
                    if (talk_chars > (float)len) talk_chars = (float)len;
                }
            }
        }
    }

    if (player && player->hp <= 0) {
        g->dead_timer = DEATH_TIME;
        return;
    }

    flow_update(player);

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
            set_sprite(i,6,3);
        case ENT_TREASURE:
            if (player && overlap(e, player)) {
                if (e->type == ENT_KEY){ g->keys++;

                }else                    g->score += TREASURE_SCORE;
                entity_kill(&g->entities, i);
                continue;
            }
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

    if (talk_npc_id < 0) {
        const Entity *player = entity_get(&g->entities, g->player_id);
        int near = find_nearby_npc(player);
        if (near >= 0) {
            const Entity *npc = &g->entities.items[near];
            DrawText("[E]", (int)npc->m.pos.x - 8, (int)(npc->m.pos.y - npc->size - 10), 10, YELLOW);
        }
    }

    draw_fx();

    if(g->debug){
        flow_draw_debug(&g->level.map);
    }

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

/* word-wraps 'full' to max_w, then draws only the first 'vis' characters */
static void draw_wrapped_typewriter(const char *full, int vis,
                                    int x, int y, int max_w, int font_size, Color col)
{
    if (!full || vis <= 0) return;

    char buf[256];
    int p = 0;

    while (full[p] != '\0') {
        int line_start = p;
        int line_end   = p;

        while (full[p] != '\0' && full[p] != '\n') {
            /* find end of the next word (including any leading spaces) */
            int next = p;
            while (full[next] == ' ') next++;
            while (full[next] != '\0' && full[next] != ' ' && full[next] != '\n') next++;

            int cand_len = next - line_start;
            if (cand_len >= (int)sizeof(buf)) cand_len = (int)sizeof(buf) - 1;
            memcpy(buf, full + line_start, (size_t)cand_len);
            buf[cand_len] = '\0';

            /* fits on this line, or first word on the line (always take at least one) */
            if (MeasureText(buf, font_size) <= max_w || line_end == line_start) {
                line_end = next;
                p = next;
            } else {
                break;
            }
        }

        /* draw only the revealed portion of this wrapped line */
        int show = vis - line_start;
        if (show <= 0) break;

        int line_len = line_end - line_start;
        if (show > line_len) show = line_len;
        if (show >= (int)sizeof(buf)) show = (int)sizeof(buf) - 1;

        memcpy(buf, full + line_start, (size_t)show);
        buf[show] = '\0';
        DrawText(buf, x, y, font_size, col);

        y += font_size + 4;

        /* skip a single newline or spaces before the next line */
        if (full[p] == '\n') p++;
        while (full[p] == ' ') p++;
    }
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

    if (talk_npc_id >= 0) {
        /* same virtual-viewport rect as main.c */
        float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
        float scale = sw / VIEW_W < sh / VIEW_H ? sw / VIEW_W : sh / VIEW_H;
        float ox = (sw - VIEW_W * scale) * 0.5f;
        float oy = (sh - VIEW_H * scale) * 0.5f;
        /* box sized in virtual coords, then mapped to screen */
        float vw = VIEW_W * 0.85f;
        float vh = VIEW_H * 0.24f;
        int bx = (int)(ox + (VIEW_W - vw) * 0.5f * scale);
        int by = (int)(oy + (VIEW_H - vh - 10.0f) * scale);
        int bw = (int)(vw * scale);
        int bh = (int)(vh * scale);
        int pad  = (int)(6.0f * scale);
        int f_sm = (int)(6.0f * scale);
        int f_md = (int)(7.0f * scale);
        if (f_sm < 10) f_sm = 10;
        if (f_md < 12) f_md = 12;
        DrawRectangle(bx, by, bw, bh, (Color){ 18, 20, 28, 230 });
        DrawRectangleLines(bx, by, bw, bh, RAYWHITE);

        const Entity *npc = entity_get(&g->entities, talk_npc_id);
        const Dialogue *d = dialogue_get(npc ? npc->dialog_id : -1);
        if (d) {
            DrawText(d->name, bx + pad, by + pad, f_sm, GOLD);

            const char *full = d->lines[talk_line];
            int len = (int)strlen(full);
            int vis = (int)talk_chars;
            draw_wrapped_typewriter(full, vis,
                                    bx + pad, by + pad + f_sm + 6,
                                    bw - pad * 2, f_md, RAYWHITE);

            if (vis >= len) {
                const char *hint = (talk_line + 1 < d->count) ? "[E] next" : "[E] close";
                int hw = MeasureText(hint, f_sm);
                DrawText(hint, bx + bw - hw - pad, by + bh - f_sm - pad, f_sm, GRAY);
            }
        }
    }
}

Level *game_level(void) { return &g->level; }

void game_shutdown(void) {}

/* clear every entity and respawn from the map's spawn list */
void game_restart_level(bool from_editor)
{
    g->dead_timer = 0;
    g->keys       = 0;
    g->score      = g->score_start;

    g->flow_px = -1;
    g->flow_py = -1;

    talk_npc_id = -1;    /* -1 = dialogue closed */
    talk_line   = 0;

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
