#include "game/entity.h"
#include "game_definitions.h"

void entity_pool_init(EntityPool *p)
{
    *p = (EntityPool){0};
    /* push in reverse so index 0 is handed out first */
    for (int i = MAX_ENTITIES - 1; i >= 0; i--)
        p->free_list[p->free_count++] = i;
}

void entity_pool_clear(EntityPool *p)
{
    // p->free_list = 0;
    p->free_count = 0;
    for (int i = MAX_ENTITIES - 1; i >= 0; i--) {
        p->items[i].active = false;
        p->free_list[p->free_count++] = i;   /* push in reverse so slot 0 comes out first */
    }
}

int entity_spawn(EntityPool *p, EntityType type, Vector2 pos)
{
    if (p->free_count == 0) return -1;

    int i = p->free_list[--p->free_count];
    const EntityDef *d = &defs[type];

    p->items[i] = (Entity){
        .type   = type,
        .active = true,
        .m = {
            .pos = pos, .prev = pos,
            .speed = d->speed, .accel = d->accel, .friction = d->friction,
        },
        .size = d->size,
        .hp   = d->hp,
        .dialog_id = -1,   /* no dialogue until spawn assigns one */
    };
    p->active_count++;
    return i;
}

void entity_kill(EntityPool *p, int i)
{
    if (i < 0 || i >= MAX_ENTITIES || !p->items[i].active) return;
    p->items[i].active = false;
    p->items[i].type   = ENT_NONE;
    p->free_list[p->free_count++] = i;
    p->active_count--;
}

Entity *entity_get(EntityPool *p, int i)
{
    if (i < 0 || i >= MAX_ENTITIES || !p->items[i].active) return NULL;
    return &p->items[i];
}