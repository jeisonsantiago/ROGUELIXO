#include "level.h"

Vector2 level_get_player_start_position(Level *self){
    return map_player_start(&self->map);
}
int level_load(Level *self, const char *filename)
{
    int loaded = map_load(&self->map,filename);
    self->player_start = map_player_start(&self->map);

    return loaded;
}
