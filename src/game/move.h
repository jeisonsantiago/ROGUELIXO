#ifndef MOVE_H
#define MOVE_H
#include <math.h>
#include "raylib.h"

typedef struct {
    Vector2 pos, prev;  /* float world pixels */
    Vector2 vel;        /* pixels per tick */
    float speed;
    float accel;
    float friction;
} Mover;

static inline float approach(float v, float target, float amount)
{
    if (v < target) return fminf(v + amount, target);
    return fmaxf(v - amount, target);
}

static inline void mover_steer(Mover *m, Vector2 dir)
{
    m->vel.x = approach(m->vel.x, dir.x * m->speed,
                        dir.x != 0 ? m->accel : m->friction);
    m->vel.y = approach(m->vel.y, dir.y * m->speed,
                        dir.y != 0 ? m->accel : m->friction);
}

static inline void mover_move(Mover *m)
{
    m->prev = m->pos;
    m->pos.x += m->vel.x;
    m->pos.y += m->vel.y;
}

static inline Vector2 mover_lerp(const Mover *m, float alpha)
{
    return (Vector2){
        m->prev.x + (m->pos.x - m->prev.x) * alpha,
        m->prev.y + (m->pos.y - m->prev.y) * alpha,
    };
}

#endif