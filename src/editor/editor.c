#include "editor.h"


#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

#include "core/context.h"
#include "core/input.h"
#include "game.h"

#define PAN_SPEED 400.0f   /* screen pixels per second */

#define PAL_X     10
#define PAL_Y     60
#define PAL_SCALE 2     /* 16px tiles drawn 32px */

static const Color SPAWN_COL[SPAWN_COUNT] = { GREEN, RED, SKYBLUE, PURPLE, ORANGE, GOLD, YELLOW, LIME,BEIGE };
static const char *SPAWN_TXT[SPAWN_COUNT] = { "P", "g", "h", "S", "f", "k", "t","p","N" };
static const char *LAYER_NAME[LAYER_COUNT] = { "GROUND", "WALLS", "DECORATION" };
static const Color LAYER_COL[LAYER_COUNT] = { SKYBLUE, RED, ORANGE };
static bool show_solid = true;
static bool paint_solid = true;   /* brush marks painted cells as solid */

static bool    flag_mode  = false;
static uint8_t cur_flag   = TF_DOOR;

/* screen rect of the palette = whole tileset texture, scaled */
static Rectangle palette_rect(void)
{
    Texture2D t = context()->assets.world.texture;
    return (Rectangle){ PAL_X, PAL_Y, t.width * PAL_SCALE, t.height * PAL_SCALE };
}


static void stamp_flag(Map *m, int x, int y, uint8_t flag)
{
    if (flag == TF_ENTRANCE) {
        /* only one entrance per level: clear any old one first */
        for (int ry = 0; ry < m->h; ry++)
            for (int rx = 0; rx < m->w; rx++)
                map_clear(m, rx, ry, TF_ENTRANCE);
    }
    map_set(m, x, y, flag);
}

static void draw_solid_overlay(const Editor *ed, const Map *m, Rectangle view)
{
    if (!show_solid) return;

    int x0 = (int)(view.x / TILE_SIZE);
    int y0 = (int)(view.y / TILE_SIZE);
    int x1 = (int)((view.x + view.width) / TILE_SIZE) + 1;
    int y1 = (int)((view.y + view.height) / TILE_SIZE) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > m->w) x1 = m->w;
    if (y1 > m->h) y1 = m->h;

    Color fill = Fade(RED, 0.30f);
    Color edge = Fade(RED, 0.75f);
    float thick = 1.0f / ed->cam.zoom;

    for (int y = y0; y < y1; y++) {
        for (int x = x0; x < x1; x++) {
            if (!(m->flags[y][x] & TF_SOLID)) continue;
            Rectangle r = { (float)x * TILE_SIZE, (float)y * TILE_SIZE, TILE_SIZE, TILE_SIZE };
            DrawRectangleRec(r, fill);
            DrawRectangleLinesEx(r, thick, edge);
        }
    }
}

static void paint(Map *m, int layer, int x, int y, int tile)
{
    m->tiles[layer][y][x] = (uint16_t)tile;
    if (!paint_solid) return;

    if (tile != 0) map_set(m, x, y, TF_SOLID);
    else           map_clear(m, x, y, TF_SOLID);
}

// static void paint(Map *m, int layer, int x, int y, int tile)
// {
//     m->tiles[layer][y][x] = (uint16_t)tile;
// }



static void draw_panel(Editor *ed, Map *map)
{
    float px = (float)(GetScreenWidth() - PANEL_W);
    float ph = (float)GetScreenHeight();
    DrawRectangle((int)px, 0, PANEL_W, (int)ph, (Color){ 32, 34, 40, 245 });
    DrawLine((int)px, 0, (int)px, (int)ph, (Color){ 70, 74, 86, 255 });

    float x = px + 14;
    float w = PANEL_W - 28;
    float y = 14;

    /* --- Brush preview --- */
    Texture2D tex = context()->assets.world.texture;
    int cols = tex.width / TILE_SIZE;
    Rectangle src = { (ed->tile % cols) * TILE_SIZE, (ed->tile / cols) * TILE_SIZE, TILE_SIZE, TILE_SIZE };
    DrawTexturePro(tex, src, (Rectangle){ x, y, 56, 56 }, (Vector2){0}, 0, WHITE);
    DrawRectangleLines((int)x, (int)y, 56, 56, WHITE);
    DrawText(TextFormat("Tile #%d", ed->tile), (int)(x + 68), (int)(y + 6), 18, RAYWHITE);
    if (GuiButton((Rectangle){ x + 68, y + 30, w - 68, 26 }, ed->palette_open ? "Close Tiles" : "Tiles [Tab]"))
        ed->palette_open = !ed->palette_open;
    y += 72;

    /* --- Layers + per-layer Solid checkbox --- */
    DrawText("LAYERS", (int)x, (int)y, 16, GRAY);
    for (int l = 0; l < LAYER_COUNT; l++) {
        bool active = (!ed->spawn_mode && ed->layer == l);
        if (active)
            DrawRectangle((int)(x - 4), (int)(y - 2), (int)(w + 8), 32, (Color){ 65, 95, 140, 255 });
        if (GuiButton((Rectangle){ x, y, w, 28 }, LAYER_NAME[l])) {
            ed->layer = l;
            ed->spawn_mode = false;
            paint_solid = (l == LAYER_WALLS);
        }
        y += 34;
    }
    GuiCheckBox((Rectangle){ x, y, 20, 20 }, "Paint Solid (C)", &paint_solid);
    y += 28;
    GuiCheckBox((Rectangle){ x, y, 20, 20 }, "Show Solid", &show_solid);
    y += 34;

    /* --- Spawns --- */
    DrawText("SPAWNS", (int)x, (int)y, 16, GRAY);
    y += 24;
    GuiCheckBox((Rectangle){ x, y, 22, 22 }, "Spawn Mode [4]", &ed->spawn_mode);
    y += 32;
    if (GuiButton((Rectangle){ x, y, 36, 28 }, "<"))
        ed->spawn_type = (ed->spawn_type + SPAWN_COUNT - 1) % SPAWN_COUNT;
    DrawText(TextFormat("Type: %s", SPAWN_TXT[ed->spawn_type]), (int)(x + 48), (int)(y + 6), 18, SPAWN_COL[ed->spawn_type]);
    if (GuiButton((Rectangle){ x + w - 36, y, 36, 28 }, ">"))
        ed->spawn_type = (ed->spawn_type + 1) % SPAWN_COUNT;
    y += 44;

    /* --- Special Flags --- */
    DrawText("FLAGS", (int)x, (int)y, 16, GRAY);
    y += 22;
    bool was_flag = flag_mode;
    GuiCheckBox((Rectangle){ x, y, 20, 20 }, "Flag Mode", &flag_mode);
    if (flag_mode && !was_flag) ed->spawn_mode = false;
    y += 28;
    float bw = (w - 8) / 3.0f;
    if (GuiButton((Rectangle){ x,                y, bw, 28 }, "Door"))     { cur_flag = TF_DOOR;     flag_mode = true; ed->spawn_mode = false; }
    if (GuiButton((Rectangle){ x + bw + 4,       y, bw, 28 }, "Exit"))     { cur_flag = TF_EXIT;     flag_mode = true; ed->spawn_mode = false; }
    if (GuiButton((Rectangle){ x + (bw + 4) * 2, y, bw, 28 }, "Start"))    { cur_flag = TF_ENTRANCE; flag_mode = true; ed->spawn_mode = false; }
    y += 40;

    /* --- Level & Save/Load --- */
    DrawText(TextFormat("LEVEL %d", game_level_index()), (int)x, (int)y, 16, GRAY);
    y += 24;
    if (GuiButton((Rectangle){ x, y, (w - 8) / 2, 28 }, "Prev") && game_level_index() > 1)
        game_load_level(game_level_index() - 1);
    if (GuiButton((Rectangle){ x + (w + 8) / 2, y, (w - 8) / 2, 28 }, "Next"))
        game_load_level(game_level_index() + 1);
    y += 38;

    const char *path = game_level_path(game_level_index());
    if (GuiButton((Rectangle){ x, y, (w - 8) / 2, 32 }, "Save"))
        map_save(map, path);
    if (GuiButton((Rectangle){ x + (w + 8) / 2, y, (w - 8) / 2, 32 }, "Load"))
        map_load_file(map, path);
}

void editor_init(Editor *ed, const Map *map)
{

    GuiSetStyle(DEFAULT,TEXT_SIZE,16);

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

    // if (IsKeyPressed(KEY_C))
    //     map->layer_solid[ed->layer] = !map->layer_solid[ed->layer];
    if (IsKeyPressed(KEY_C)) paint_solid = !paint_solid;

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

    /* palette uses SCREEN mouse, not world mouse */
    Vector2 sm = GetMousePosition();
    bool over_panel = sm.x >= GetScreenWidth() - PANEL_W;
    bool over_palette = ed->palette_open && CheckCollisionPointRec(sm, palette_rect());

    /* wheel zooms */
    float wheel = GetMouseWheelMove();
    if (wheel != 0 && !over_panel) {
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


    // spawn
    if (IsKeyPressed(KEY_FOUR)) ed->spawn_mode = !ed->spawn_mode;
    if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_THREE))
        ed->spawn_mode = false;                       /* picking a layer leaves spawn mode */
    if (ed->spawn_mode && !over_panel) {
        if (IsKeyPressed(KEY_Q)) ed->spawn_type = (ed->spawn_type + SPAWN_COUNT - 1) % SPAWN_COUNT;
        if (IsKeyPressed(KEY_E)) ed->spawn_type = (ed->spawn_type + 1) % SPAWN_COUNT;
        if (ed->hover_ok && !over_panel) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                map_add_spawn(map, ed->spawn_type, ed->hover_x, ed->hover_y);
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
                map_remove_spawn(map, map_find_spawn(map, ed->hover_x, ed->hover_y));
        }
        return;   /* don't paint tiles in spawn mode */
    }

    if (flag_mode) {
        if (ed->hover_ok && !over_panel) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                stamp_flag(map, ed->hover_x, ed->hover_y, cur_flag);
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
                map_clear(map, ed->hover_x, ed->hover_y, TF_DOOR | TF_EXIT | TF_ENTRANCE);
        }
        return;   /* don't paint tiles in flag mode */
    }

    if (ed->hover_ok && !ed->palette_open && !over_panel) {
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
    draw_solid_overlay(ed, map, view);

    for (int y = 0; y < map->h; y++) {
           for (int x = 0; x < map->w; x++) {
               uint8_t fl = map->flags[y][x];
               if (!(fl & (TF_DOOR | TF_EXIT | TF_ENTRANCE))) continue;
               Rectangle r = { (float)(x * TILE_SIZE + 1), (float)(y * TILE_SIZE + 1), TILE_SIZE - 2, TILE_SIZE - 2 };
               if (fl & TF_DOOR)     { DrawRectangleLinesEx(r, 1, GOLD);   DrawText("D",  (int)r.x + 2, (int)r.y + 1, 10, GOLD); }
               if (fl & TF_EXIT)     { DrawRectangleLinesEx(r, 1, MAGENTA);DrawText("EX", (int)r.x + 2, (int)r.y + 1, 10, MAGENTA); }
               if (fl & TF_ENTRANCE) { DrawRectangleLinesEx(r, 1, GREEN);  DrawText("IN", (int)r.x + 2, (int)r.y + 1, 10, GREEN); }
           }
       }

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

    DrawText(TextFormat("%s [%d]  %s (C)  id %d  [Tab]",
                        LAYER_NAME[ed->layer], ed->layer + 1,
                        map->layer_solid[ed->layer] ? "SOLID" : "walk",
                        ed->tile),
             (int)bx - 340, 80, 20,
             map->layer_solid[ed->layer] ? ORANGE : RAYWHITE);

    if(ed->spawn_mode){
        DrawText(TextFormat("SPAWN: %s  (Q/E)", SPAWN_TXT[ed->spawn_type]),(int)bx - 230, 100, 20, RAYWHITE);
    }

    // switch (ed->layer) {
    // case LAYER_GROUND:{
    //     DrawText(TextFormat("GROUND [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
    //     break;
    // }
    // case LAYER_WALLS:{
    //     DrawText(TextFormat("WALLS [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
    //     break;
    // }
    // case LAYER_DECORATION:{
    //     DrawText(TextFormat("DECORATION [%i]  id %d  [Tab]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);
    //     break;
    // }
    // default:
    //     break;
    // }

    // DrawText(TextFormat("GROUND [%i]  id %d  [Tab]",ed->layer == LAYER_GROUND ? "GROUND [1]" : "WALLS [2]",ed->layer,ed->tile),(int)bx - 230, 80, 20, RAYWHITE);

    // DrawText(TextFormat("%s  id %d  [Tab]",ed->layer == LAYER_GROUND ? "GROUND [1]" : "WALLS [2]", ed->tile),
    //          (int)bx - 230, 80, 20, RAYWHITE);

    draw_panel(ed,map);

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