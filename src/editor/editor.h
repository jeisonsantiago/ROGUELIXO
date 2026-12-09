#ifndef EDITOR_H
#define EDITOR_H

#include "game/map.h"

typedef struct {
    Camera2D cam;   /* the editor's own camera, not the follow camera */
    int  hover_x, hover_y;   /* tile under the mouse */
    bool hover_ok;           /* true if that tile is inside the map */

    int  layer;   /* LAYER_GROUND or LAYER_WALLS */
    int  tile;    /* tileset id to paint, 0 = empty */
    bool palette_open;

    bool spawn_mode;
    int  spawn_type;   /* SpawnType */

} Editor;

void editor_init(Editor *ed, const Map *map);
void editor_update(Editor *ed, Map *map);
void editor_draw(Editor *ed, Map *map);

#endif // EDITOR_H
