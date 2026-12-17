#ifndef HELPERS_H
#define HELPERS_H

#include "game/entity.h"
#include "game/map.h"



float hurt_size(const Entity *e);
bool point_in_hurt(Vector2 p, const Entity *t);
void add_fx(Vector2 a, Vector2 b, float radius, Color c);
void draw_fx(void);
bool is_enemy(int type);
int charge_damage(float charge);
bool overlap(const Entity *a, const Entity *b);
void apply_element(Entity *t, int element);
float elem_mul(int type, int element);
void hurt_enemy(int j, int dmg, int element);
void shock_chain(int from, Vector2 at, int dmg, bool frozen);
void explode(Vector2 p);
bool projectile_vs_puddles(Entity *shot);
bool projectile_hit(Entity *shot);
Vector2 tile_center(int tx, int ty);
void clamp_mover(Map *map, Mover *m, float half);
void set_sprite(int id, int sheet, int tile);
void spawn_puddle(Vector2 p);
void spawn_from_map(const Map *m);
int count_type(EntityType type);
bool spawner_emit(const Entity *s);
float view_scale(void);
void update_chaser(Entity *e, Entity *target);
void update_player(Entity *e, float dt, Camera2D *camera);
void open_door(Map *m, int sx, int sy);
void separate_enemies(void);
void nudge(const Map *map, Mover *m, float size, Vector2 offset);
void fire_projectile(const Entity *shooter, int damage);


#endif // HELPERS_H
