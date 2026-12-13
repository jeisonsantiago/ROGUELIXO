#include "helpers.h"

#include "game/game_definitions.h"

float hurt_size(const Entity *e)
{
    float h = defs[e->type].hurt;
    return h > 0 ? h : e->size;
}

bool point_in_hurt(Vector2 p, const Entity *t)
{
    float r = hurt_size(t) * 0.5f;
    return fabsf(p.x - t->m.pos.x) < r && fabsf(p.y - t->m.pos.y) < r;
}
