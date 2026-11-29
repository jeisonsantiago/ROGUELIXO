#include "game/entity.h"

/* per-type defaults: one table instead of classes */
typedef struct {
    float size, speed, accel, friction;
    int   hp;
} EntityDef;

static const EntityDef defs[ENT_TYPE_COUNT] = {
    [ENT_PLAYER] = { 12, 0.8f, 0.25f, 0.05f, 100 },
    [ENT_GRUNT]  = { 12, 0.5f, 0.05f, 0.05f, 3   },
    [ENT_GHOST]  = { 12, 0.3f, 0.30f, 0.30f, 1   },
};

void entity_pool_init(EntityPool *p)
{
    *p = (EntityPool){0};
    /* push in reverse so index 0 is handed out first */
    for (int i = MAX_ENTITIES - 1; i >= 0; i--)
        p->free_list[p->free_count++] = i;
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