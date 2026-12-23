#include "map.h"

static const char SPAWN_CHAR[SPAWN_COUNT] = { 'P', 'g', 'h', 'S', 'f', 'k', 't', 'N'};

static int spawn_from_char(char c)
{
    for (int i = 0; i < SPAWN_COUNT; i++)
        if (SPAWN_CHAR[i] == c) return i;
    return -1;
}

/* SPAWNS is optional, so old files with no section still load */
static bool read_spawns(FILE *f, Map *out)
{
    char word[16];
    int n;
    out->spawn_count = 0;
    if (fscanf(f, "%15s", word) != 1) return true;        /* end of file: no spawns */
    if (strcmp(word, "SPAWNS") != 0)  return false;
    if (fscanf(f, "%d", &n) != 1 || n < 0 || n > MAX_SPAWNS) return false;
    for (int i = 0; i < n; i++) {
        char c;
        int x, y;
        if (fscanf(f, " %c %d %d", &c, &x, &y) != 3) return false;
        int t = spawn_from_char(c);
        if (t < 0 || !map_in_bounds(out, x, y)) return false;
        out->spawns[i] = (Spawn){ (uint8_t)t, (int16_t)x, (int16_t)y };
    }
    out->spawn_count = n;
    return true;
}

/* placeholder tileset ids, change to match your sheet */
enum { T_EMPTY = 0, T_FLOOR = 64, T_WALL = 2, T_DOOR = 13, T_EXIT = 12 };

static void set_cell(Map *m, int x, int y, char c) {
    m->tiles[LAYER_GROUND][y][x] = T_FLOOR;      /* floor under everything */
    switch (c) {
    case '#': m->tiles[LAYER_WALLS][y][x] = T_WALL; m->flags[y][x] = TF_SOLID;          break;
    case 'D': m->tiles[LAYER_WALLS][y][x] = T_DOOR; m->flags[y][x] = TF_DOOR;           break;
    case 'E': m->tiles[LAYER_WALLS][y][x] = T_EXIT; m->flags[y][x] = TF_ENTRANCE;       break;
    default: break;                              /* floor, spawns: no flags */
    }
}

bool map_load(Map *m, const char *path) {
    memset(m, 0, sizeof *m);
    m->layer_solid[LAYER_WALLS] = 1;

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
    TraceLog(LOG_INFO, "spawns: %d", m->spawn_count);
    int aa = 1;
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

// bool map_is_solid(const Map *m, int tx, int ty) {
//     if (!map_in_bounds(m, tx, ty)) return true;  /* outside = wall */
//     return m->flags[ty][tx] & TF_SOLID;
// }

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
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++) {
            if (m->flags[y][x] & TF_ENTRANCE)
                return (Vector2){ (float)(x * TILE_SIZE), (float)(y * TILE_SIZE) };
        }
    }
    /* fallback for old maps that still use SPAWN_PLAYER */
    for (int i = 0; i < m->spawn_count; i++) {
        const Spawn *sp = &m->spawns[i];
        if (sp->type == SPAWN_PLAYER)
            return (Vector2){ (float)(sp->x * TILE_SIZE), (float)(sp->y * TILE_SIZE) };
    }
    return (Vector2){ -1, -1 };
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


//------------------------

/* read "NAME" then h*w numbers into one u16 layer */
static bool read_layer(FILE *f, const char *name, int w, int h, uint16_t g[MAP_MAX_H][MAP_MAX_W])
{
    char word[16];
    if (fscanf(f, "%15s", word) != 1 || strcmp(word, name) != 0) return false;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned v;
            if (fscanf(f, "%u", &v) != 1) return false;
            g[y][x] = (uint16_t)v;
        }
    return true;
}

/* same, for the u8 flags */
static bool read_flags(FILE *f, int w, int h, uint8_t g[MAP_MAX_H][MAP_MAX_W])
{
    char word[16];
    if (fscanf(f, "%15s", word) != 1 || strcmp(word, "FLAGS") != 0) return false;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned v;
            if (fscanf(f, "%u", &v) != 1) return false;
            g[y][x] = (uint8_t)v;
        }
    return true;
}

/* parse the whole file into out; false on the first problem */
static bool read_map(FILE *f, Map *out)
{
    char magic[16];
    int version, w, h;

    // if (fscanf(f, "%15s %d", magic, &version) != 2) return false;
    // if (strcmp(magic, "GAUNT") != 0 || version != 1)  return false;
    // if (fscanf(f, "%d %d", &w, &h) != 2)             return false;
    // if (w < 1 || h < 1 || w > MAP_MAX_W || h > MAP_MAX_H) return false;

    if (fscanf(f, "%15s %d", magic, &version) != 2) return false;
    if (strcmp(magic, "GAUNT") != 0 || (version != 1 && version != 2)) return false;
    if (fscanf(f, "%d %d", &w, &h) != 2)             return false;
    if (w < 1 || h < 1 || w > MAP_MAX_W || h > MAP_MAX_H) return false;
    out->w = w;
    out->h = h;

    /* defaults for old GAUNT 1 files */
    out->layer_solid[LAYER_WALLS] = 1;
    if (version >= 2) {
        char word[16];
        if (fscanf(f, "%15s", word) != 1 || strcmp(word, "SOLID") != 0) return false;
        for (int l = 0; l < LAYER_COUNT; l++) {
            unsigned v;
            if (fscanf(f, "%u", &v) != 1) return false;
            out->layer_solid[l] = (uint8_t)(v != 0);
        }
    }

    out->w = w;
    out->h = h;
    if (!read_layer(f, "GROUND", w, h, out->tiles[LAYER_GROUND])) return false;
    if (!read_layer(f, "WALLS",  w, h, out->tiles[LAYER_WALLS]))  return false;
    if (!read_layer(f, "DECORATION",  w, h, out->tiles[LAYER_DECORATION]))  return false;
    if (!read_flags(f, w, h, out->flags))                         return false;
    if (!read_spawns(f, out)) return false;

    return true;
}
bool map_load_file(Map *m, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    static Map out;          /* static: a Map is ~80 KB, too big for the stack */
    out = (Map){0};
    bool ok = read_map(f, &out);
    fclose(f);               /* closed in one place, whatever happened */
    if (ok) *m = out;        /* only replace the map if the whole file was good */
    return ok;
}

/* write one layer as h lines of w numbers */
static void write_grid_u16(FILE *f, const Map *m, uint16_t g[MAP_MAX_H][MAP_MAX_W])
{
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++)
            fprintf(f, x ? " %u" : "%u", (unsigned)g[y][x]);
        fputc('\n', f);
    }
}

bool map_save(const Map *m, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    // fprintf(f, "GAUNT 1\n%d %d\n", m->w, m->h);
    fprintf(f, "GAUNT 2\n%d %d\n", m->w, m->h);
    fprintf(f, "SOLID");
    for (int l = 0; l < LAYER_COUNT; l++)
        fprintf(f, " %u", (unsigned)m->layer_solid[l]);
    fputc('\n', f);

    fprintf(f, "GROUND\n");
    write_grid_u16(f, m, (uint16_t (*)[MAP_MAX_W])m->tiles[LAYER_GROUND]);
    fprintf(f, "WALLS\n");
    write_grid_u16(f, m, (uint16_t (*)[MAP_MAX_W])m->tiles[LAYER_WALLS]);
    fprintf(f, "DECORATION\n");
    write_grid_u16(f, m, (uint16_t (*)[MAP_MAX_W])m->tiles[LAYER_DECORATION]);
    fprintf(f, "FLAGS\n");
    for (int y = 0; y < m->h; y++) {
        for (int x = 0; x < m->w; x++)
            fprintf(f, x ? " %u" : "%u", (unsigned)m->flags[y][x]);
        fputc('\n', f);
    }
    fprintf(f, "SPAWNS %d\n", m->spawn_count);
    for (int i = 0; i < m->spawn_count; i++) {
        const Spawn *s = &m->spawns[i];
        fprintf(f, "%c %d %d\n", SPAWN_CHAR[s->type], s->x, s->y);
    }

    fclose(f);
    return true;
}

// spawns

/* index of the spawn at x,y, or -1 */
int map_find_spawn(const Map *m, int x, int y)
{
    for (int i = 0; i < m->spawn_count; i++)
        if (m->spawns[i].x == x && m->spawns[i].y == y) return i;
    return -1;
}
void map_remove_spawn(Map *m, int i)
{
    if (i < 0 || i >= m->spawn_count) return;
    m->spawns[i] = m->spawns[m->spawn_count - 1];   /* swap with last, order doesn't matter */
    m->spawn_count--;
}
/* one spawn per cell, only one player */
bool map_add_spawn(Map *m, int type, int x, int y)
{
    if (type == SPAWN_PLAYER) {
        for (int i = 0; i < m->spawn_count; i++)
            if (m->spawns[i].type == SPAWN_PLAYER) { map_remove_spawn(m, i); break; }
    }
    int i = map_find_spawn(m, x, y);
    if (i < 0) {
        if (m->spawn_count >= MAX_SPAWNS) return false;
        i = m->spawn_count++;
    }
    m->spawns[i] = (Spawn){ (uint8_t)type, (int16_t)x, (int16_t)y };
    return true;
}

/* true if the world point is inside a solid tile (out of bounds counts as solid) */
bool map_solid_at(const Map *m, float wx, float wy)
{
    int tx = (int)floorf(wx / TILE_SIZE);
    int ty = (int)floorf(wy / TILE_SIZE);
    return map_is_solid(m, tx, ty);
}

bool map_is_solid(const Map *m, int tx, int ty) {
    if (!map_in_bounds(m, tx, ty)) return true;
    return (m->flags[ty][tx] & (TF_SOLID | TF_DOOR)) != 0;
}

// bool map_is_solid(const Map *m, int tx, int ty) {
//     if (!map_in_bounds(m, tx, ty)) return true;  /* outside = wall */
//     if (m->flags[ty][tx] & TF_DOOR) return true; /* closed doors always block */
//     for (int l = 0; l < LAYER_COUNT; l++) {
//         if (m->layer_solid[l] && m->tiles[l][ty][tx] != 0)
//             return true;
//     }
//     return false;
// }