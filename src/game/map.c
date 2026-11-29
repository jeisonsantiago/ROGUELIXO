#include "map.h"
#include <stdio.h>
#include <string.h>

/* placeholder tileset ids, change to match your sheet */
enum { T_EMPTY = 0, T_FLOOR = 64, T_WALL = 2, T_DOOR = 13, T_EXIT = 12 };

static void set_cell(Map *m, int x, int y, char c) {
    m->tiles[LAYER_GROUND][y][x] = T_FLOOR;      /* floor under everything */
    switch (c) {
    case '#': m->tiles[LAYER_WALLS][y][x] = T_WALL; m->flags[y][x] = TF_SOLID;          break;
    case 'D': m->tiles[LAYER_WALLS][y][x] = T_DOOR; m->flags[y][x] = TF_DOOR;           break;
    case 'E': m->tiles[LAYER_WALLS][y][x] = T_EXIT; m->flags[y][x] = TF_EXIT;           break;
    default: break;                              /* floor, spawns: no flags */
    }
}

bool map_load(Map *m, const char *path) {
    memset(m, 0, sizeof *m);
    FILE *f = fopen(path, "r");
    if (!f) {TraceLog(LOG_ERROR, "map: can't open %s", path); return false;}

    char line[MAP_MAX_W + 4];
    while (fgets(line, sizeof line, f) && m->h < MAP_MAX_H) {
        line[strcspn(line, "\r\n")] = 0;
        int len = (int)strlen(line);
        if (len == 0) continue;
        if (len > MAP_MAX_W) len = MAP_MAX_W;
        for (int x = 0; x < len; x++) set_cell(m, x, m->h, line[x]);
        if (len > m->w) m->w = len;
        m->h++;
    }
    fclose(f);
    TraceLog(LOG_INFO, "map: %s %dx%d", path, m->w, m->h);
    return true;
}

bool map_in_bounds(const Map *m, int tx, int ty) {
    return tx >= 0 && ty >= 0 && tx < m->w && ty < m->h;
}

bool map_has(const Map *m, int tx, int ty, uint8_t flag) {
    return map_in_bounds(m, tx, ty) && (m->flags[ty][tx] & flag);
}

void map_set(Map *m, int tx, int ty, uint8_t flag) {
    if (map_in_bounds(m, tx, ty)) m->flags[ty][tx] |= flag;
}

void map_clear(Map *m, int tx, int ty, uint8_t flag) {
    if (map_in_bounds(m, tx, ty)) m->flags[ty][tx] &= (uint8_t)~flag;
}

bool map_is_solid(const Map *m, int tx, int ty) {
    if (!map_in_bounds(m, tx, ty)) return true;  /* outside = wall */
    return m->flags[ty][tx] & TF_SOLID;
}

void map_draw(const Map *m, Texture2D tileset, Rectangle view) {
    int cols = tileset.width / TILE_SIZE;
    int x0 = (int)(view.x / TILE_SIZE),                 y0 = (int)(view.y / TILE_SIZE);
    int x1 = (int)((view.x + view.width) / TILE_SIZE) + 1, y1 = (int)((view.y + view.height) / TILE_SIZE) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > m->w) x1 = m->w;
    if (y1 > m->h) y1 = m->h;

    for (int l = 0; l < LAYER_COUNT; l++)
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                int id = m->tiles[l][y][x];
                if (id == 0) continue;
                Rectangle src = { (float)(id % cols) * TILE_SIZE, (float)(id / cols) * TILE_SIZE, TILE_SIZE, TILE_SIZE };
                DrawTextureRec(tileset, src, (Vector2){ (float)x * TILE_SIZE, (float)y * TILE_SIZE }, WHITE);
            }
}
Vector2 map_player_start(const Map *m)
{
    for (int l = 0; l < LAYER_COUNT; l++){
        for (int y = 0; y < m->h; ++y) {
            for (int x = 0; x < m->w; ++x) {
                if(m->tiles[l][y][x] == T_DOOR){
                    return (Vector2){x * TILE_SIZE,y * TILE_SIZE};
                }
            }
        }
    }

    return (Vector2){-1,-1};
}

static bool aabb_hits_solid(const Map *map, float x0, float y0, float x1, float y1)
{
    int tx0 = (int)floorf(x0 / (float)TILE_SIZE);
    int ty0 = (int)floorf(y0 / (float)TILE_SIZE);
    int tx1 = (int)ceilf (x1 / (float)TILE_SIZE) - 1;
    int ty1 = (int)ceilf (y1 / (float)TILE_SIZE) - 1;
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            if (map_is_solid(map, tx, ty))
                return true;
    return false;
}

void map_move(const Map *map, Mover *m, float size)
{
    float h = size * 0.5f;   /* half-size; pos is the center */
    m->prev = m->pos;        /* same as mover_move, for the alpha lerp */
    /* --- X axis --- */
    m->pos.x += m->vel.x;
    if (aabb_hits_solid(map, m->pos.x - h, m->pos.y - h,
                              m->pos.x + h, m->pos.y + h)) {
        if (m->vel.x > 0.0f) {
            /* moving right: the right edge is inside a solid tile.
             * Snap that edge to the tile's left side. */
            int tx = (int)floorf((m->pos.x + h) / (float)TILE_SIZE);
            m->pos.x = (float)tx * (float)TILE_SIZE - h;
        } else if (m->vel.x < 0.0f) {
            /* moving left: snap the left edge to the tile's right side */
            int tx = (int)floorf((m->pos.x - h) / (float)TILE_SIZE);
            m->pos.x = (float)(tx + 1) * (float)TILE_SIZE + h;
        }
        m->vel.x = 0.0f;     /* stop on this axis only, so you can still slide */
    }
    /* --- Y axis, using the already-resolved X --- */
    m->pos.y += m->vel.y;
    if (aabb_hits_solid(map, m->pos.x - h, m->pos.y - h,
                              m->pos.x + h, m->pos.y + h)) {
        if (m->vel.y > 0.0f) {
            int ty = (int)floorf((m->pos.y + h) / (float)TILE_SIZE);
            m->pos.y = (float)ty * (float)TILE_SIZE - h;
        } else if (m->vel.y < 0.0f) {
            int ty = (int)floorf((m->pos.y - h) / (float)TILE_SIZE);
            m->pos.y = (float)(ty + 1) * (float)TILE_SIZE + h;
        }
        m->vel.y = 0.0f;
    }
}
