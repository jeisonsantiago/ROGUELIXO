#include "level.h"

Vector2 level_get_player_start_position(Level *self){
    return map_player_start(&self->map);
}
// int level_load(Level *self, const char *filename)
// {
//     int loaded = map_load(&self->map,filename);
//     self->player_start = map_player_start(&self->map);

//     return loaded;
// }

bool level_load(Level *self, const char *map_path)
{
    *self = (Level){0};
    if(map_load_file(&self->map, map_path)){
        self->player_start = map_player_start(&self->map);
        return true;
    }

    return false;
}
