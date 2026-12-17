#include "editor.h"

#include "core/context.h"
#include "core/input.h"
#include "game.h"

#define PAN_SPEED 400.0f   /* screen pixels per second */

#define PAL_X     10
#define PAL_Y     60
#define PAL_SCALE 2     /* 16px tiles drawn 32px */

static const Color SPAWN_COL[SPAWN_COUNT] = { GREEN, RED, SKYBLUE, PURPLE, ORANGE, GOLD, YELLOW };
static const char *SPAWN_TXT[SPAWN_COUNT] = { "P", "g", "h", "S", "f", "k", "t" };

/* screen rect of the palette = whole tileset texture, scaled */
static Rectangle palette_rect(void)
{
    Texture2D t = context()->assets.world.texture;
    return (Rectangle){ PAL_X, PAL_Y, t.width * PAL_SCALE, t.height * PAL_SCALE };
}

/* default flags for a tile id, so you don't paint collision twice.
   Use the same ids as map.c (T_WALL = 2, T_DOOR = 13, T_EXIT = 12). */
static uint8_t default_flags(int tile)
{
    switch (tile) {
    case 2:     return TF_SOLID;
    case 172:   return TF_DOOR | TF_SOLID | TF_EXIT;
    case 13:    return TF_ENTRANCE;
    default:    return 0;
    }
}
/* flags come from the walls layer: an empty walls cell means no flags */
static void paint(Map *m, int layer, int x, int y, int tile)
{
    m->tiles[layer][y][x] = (uint16_t)tile;
    if (layer == LAYER_WALLS)
        m->flags[y][x] = default_flags(tile);
}

void editor_init(Editor *ed, const Map *map)
{
    *ed = (Editor){0};
    ed->cam.zoom   = 2.0f;
    ed->cam.target = (Vector2){ map->w * TILE_SIZE / 2.0f, map->h * TILE_SIZE / 2.0f };

    ed->layer = LAYER_WALLS;
    ed->tile  = 2;          /* wall */
}
void editor_update(Editor *ed, Map *map)
{
    if (IsKeyPressed(KEY_PAGE_DOWN)) game_load_level(game_level_index() + 1);
    if (IsKeyPressed(KEY_PAGE_UP) && game_level_index() > 1) game_load_level(game_level_index() - 1);

    // saving with control
    bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    // const char *path = TextFormat("%smaps/level1.map", RESOURCES_PATH);
    const char *path  = game_level_path(game_level_index());

    if (ctrl && IsKeyPressed(KEY_S)) {
        bool ok = map_save(map, path);
        TraceLog(ok ? LOG_INFO : LOG_WARNING, "editor: save %s %s", path, ok ? "ok" : "FAILED");
    }
    if (ctrl && IsKeyPressed(KEY_L)) {
        bool ok = map_load_file(map, path);
        TraceLog(ok ? LOG_INFO : LOG_WARNING, "editor: load %s %s", path, ok ? "ok" : "FAILED");
    }
    if (ctrl) return;   /* so Ctrl+S doesn't also pan down with S */

    /* keep the world center in the middle of the window */
    ed->cam.offset = (Vector2){ GetScreenWidth() / 2.0f, GetScreenHeight() / 2.0f };
    /* WASD / arrows pan; divide by zoom so speed feels the same at any zoom */
    float step = PAN_SPEED * GetFrameTime() / ed->cam.zoom;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  ed->cam.target.x -= step;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) ed->cam.target.x += step;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    ed->cam.target.y -= step;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  ed->cam.target.y += step;

    /* middle mouse drag pans */
    if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        Vector2 d = GetMouseDelta();
        ed->cam.target.x -= d.x / ed->cam.zoom;
        ed->cam.target.y -= d.y / ed->cam.zoom;
    }
    /* wheel zooms */
    float wheel = GetMouseWheelMove();
    if (wheel != 0) {
        ed->cam.zoom *= (wheel > 0) ? 1.25f : 0.8f;
        if (ed->cam.zoom < 0.5f) ed->cam.zoom = 0.5f;
        if (ed->cam.zoom > 8.0f) ed->cam.zoom = 8.0f;
    }

    /* mouse -> world -> tile. floorf so negative coords round the right way */
    Vector2 w = input_mouse_world(ed->cam);
    ed->hover_x  = (int)floorf(w.x / TILE_SIZE);
    ed->hover_y  = (int)floorf(w.y / TILE_SIZE);
    ed->hover_ok = map_in_bounds(map, ed->hover_x, ed->hover_y);

    if (IsKeyPressed(KEY_ONE)) ed->layer = LAYER_GROUND;
    if (IsKeyPressed(KEY_TWO)) ed->layer = LAYER_WALLS;
    if (IsKeyPressed(KEY_THREE)) ed->layer = LAYER_DECORATION;
    if (IsKeyPressed(KEY_TAB)) ed->palette_open = !ed->palette_open;

    /* palette uses SCREEN mouse, not world mouse */
    Vector2 sm = GetMousePosition();
    bool over_palette = ed->palette_open && CheckCollisionPointRec(sm, palette_rect());

    // spawn
    if (IsKeyPressed(KEY_FOUR)) ed->spawn_mode = !ed->spawn_mode;
    if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_THREE))
        ed->spawn_mode = false;                       /* picking a layer leaves spawn mode */
    if (ed->spawn_mode) {
        if (IsKeyPressed(KEY_Q)) ed->spawn_type = (ed->spawn_type + SPAWN_COUNT - 1) % SPAWN_COUNT;
        if (IsKeyPressed(KEY_E)) ed->spawn_type = (ed->spawn_type + 1) % SPAWN_COUNT;
        if (ed->hover_ok) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                map_add_spawn(map, ed->spawn_type, ed->hover_x, ed->hover_y);
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
                map_remove_spawn(map, map_find_spawn(map, ed->hover_x, ed->hover_y));
        }
        return;   /* don't paint tiles in spawn mode */
    }

    if (ed->hover_ok && !ed->palette_open) {
        /* Down, not Pressed, so dragging paints a line of tiles */
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT))
            paint(map, ed->layer, ed->hover_x, ed->hover_y, ed->tile);
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT))
            paint(map, ed->layer, ed->hover_x, ed->hover_y, 0);
    }

    if (over_palette) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            int cols = context()->assets.world.texture.width / TILE_SIZE;
            int tx = (int)((sm.x - PAL_X) / (TILE_SIZE * PAL_SCALE));
            int ty = (int)((sm.y - PAL_Y) / (TILE_SIZE * PAL_SCALE));
            ed->tile = ty * cols + tx;          /* same id math as map_draw */
            // ed->palette_open = false;           /* close after picking */
        }
        return;                                 /* don't paint the map under it */
    }
}
void editor_draw(Editor *ed, Map *map)
{
    Vector2 tl = GetScreenToWorld2D((Vector2){ 0, 0 }, ed->cam);
    Vector2 br = GetScreenToWorld2D((Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() }, ed->cam);
    Rectangle view = { tl.x, tl.y, br.x - tl.x, br.y - tl.y };
    BeginMode2D(ed->cam);
    map_draw(map, context()->assets.world.texture, view);

    /* map border, so you can see where it ends */
    DrawRectangleLinesEx((Rectangle){ 0, 0, map->w * TILE_SIZE, map->h * TILE_SIZE },
                         1.0f / ed->cam.zoom, YELLOW);

    if (ed->hover_ok) {
        Rectangle r = { ed->hover_x * TILE_SIZE, ed->hover_y * TILE_SIZE, TILE_SIZE, TILE_SIZE };
        DrawRectangleRec(r, Fade(WHITE, 0.25f));
        DrawRectangleLinesEx(r, 1.0f / ed->cam.zoom, WHITE);
    }


    for (int i = 0; i < map->spawn_count; i++) {
        const Spawn *s = &map->spawns[i];
        Rectangle r = { s->x * TILE_SIZE + 2, s->y * TILE_SIZE + 2, TILE_SIZE - 4, TILE_SIZE - 4 };
        DrawRectangleLinesEx(r, 1, SPAWN_COL[s->type]);
        DrawText(SPAWN_TXT[s->type], (int)r.x + 3, (int)r.y + 1, 10, SPAWN_COL[s->type]);
    }

    // map max
    DrawRectangleLinesEx((Rectangle){0,0,MAP_MAX_W,MAP_MAX_H},1,RED);

    EndMode2D();
    DrawText("EDITOR  F1 play  WASD/MMB pan  wheel zoom", 10, 10, 20, RAYWHITE);
    DrawText("EDITOR  PAGE UP/DOWN select level ", 10, 40, 20, RAYWHITE);

    if (ed->hover_ok) {
        const Map *m = map;
        DrawText(TextFormat("tile %d,%d  ground %d  walls %d  decoration %d  flags %d",
                            ed->hover_x, ed->hover_y,
                            m->tiles[LAYER_GROUND][ed->hover_y][ed->hover_x],
                            m->tiles[LAYER_WALLS][ed->hover_y][ed->hover_x],
                            m->tiles[LAYER_DECORATION][ed->hover_y][ed->hover_x],
                            m->flags[ed->hover_y][ed->hover_x]),
                 10, 70, 20, RAYWHITE);
    }

    Texture2D tex = context()->assets.world.texture;
    int cols = tex.width / TILE_SIZE;
    Rectangle src = { (ed->tile % cols) * TILE_SIZE, (ed->tile / cols) * TILE_SIZE, TILE_SIZE, TILE_SIZE };

    /* current brush preview, top-right */

    float bx = GetScreenWidth() - 74.0f;
    DrawTexturePro(tex, src, (Rectangle){ bx, 10, 64, 64 }, (Vector2){0}, 0, WHITE);
    DrawRectangleLines((int)bx, 10, 64, 64, WHITE);

    if(ed->spawn_mode){
        DrawText(TextFormat("SPAWN: %s  (Q/E)", SPAWN_TXT[ed->spawn_type]),(int)bx - 230, 100, 20, RAYWHITE);
    }

    switch (ed->layer) {
    case LAYER_GROUND:{
        DrawText(TextFormat("GROUND [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
        break;
    }
    case LAYER_WALLS:{
        DrawText(TextFormat("WALLS [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
        break;
    }
    case LAYER_DECORATION:{
        DrawText(TextFormat("DECORATION [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
        break;
    }
    default:
        break;
    }

    // DrawText(TextFormat("GROUND [%i]  id %d  [Tab]",ed->layer == LAYER_GROUND ? "GROUND [1]" : "WALLS [2]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);

    // DrawText(TextFormat("%s  id %d  [Tab]",ed->layer == LAYER_GROUND ? "GROUND [1]" : "WALLS [2]", ed->tile),
    //          (int)bx - 230, 80, 20, RAYWHITE);

    if (ed->palette_open) {
        Rectangle pr = palette_rect();
        DrawRectangleRec(pr, Fade(BLACK, 0.85f));
        DrawTexturePro(tex, (Rectangle){ 0, 0, tex.width, tex.height }, pr, (Vector2){0}, 0, WHITE);

        /* highlight hovered tile */
        Vector2 sm = GetMousePosition();
        if (CheckCollisionPointRec(sm, pr)) {
            int s  = TILE_SIZE * PAL_SCALE;
            int hx = (int)((sm.x - PAL_X) / s), hy = (int)((sm.y - PAL_Y) / s);
            DrawRectangleLines(PAL_X + hx * s, PAL_Y + hy * s, s, s, YELLOW);
        }
        /* mark current tile */
        int s = TILE_SIZE * PAL_SCALE;
        DrawRectangleLines(PAL_X + (ed->tile % cols) * s, PAL_Y + (ed->tile / cols) * s, s, s, RED);
    }




}