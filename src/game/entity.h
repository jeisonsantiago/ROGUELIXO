#ifndef ENTITY_H
#define ENTITY_H

#include "game/move.h"

#define MAX_ENTITIES 512

#define CONTACT_DAMAGE  10
#define HURT_TIME       0.5f   /* seconds of invulnerability after a hit */

typedef enum {
    ENT_NONE,
    ENT_PLAYER,
    ENT_NPC,
    ENT_GRUNT,
    ENT_GHOST,
    ENT_PROJECTILE,
    ENT_SPAWNER,
    ENT_FOOD,
    ENT_KEY,
    ENT_TREASURE,
    ENT_PUDDLE,
    ENT_TYPE_COUNT
} EntityType;

typedef struct SpriteComponent{
    int asset_texture_index;    // which texture tileset
    int texture_index;          // which index from texture
    int texture_index_base;     // the first tile in the character tileset
    bool face_right;
    float angle;
    Vector2 origin;
}SpriteComponent;

typedef struct AnimationComponent{

}AnimationComponent;

typedef struct Entity{
    EntityType type;
    bool  active;
    Mover m;
    float size;
    int   hp;

    float charge;   /* seconds the fire button has been held */
    int   damage;   /* projectiles: hp removed on hit */
    float hurt_timer;

    // elements
    uint8_t element;

    float slow_timer;      /* > 0 while frozen/slowed */

    float burn_timer;      /* > 0 while on fire */
    float burn_tick;       /* counts down to the next burn damage */

    // components
    SpriteComponent sprite;

    // projectile specifics (or not)
    Vector2 facing;     /* last move direction, normalized; player starts facing down {0,1} */
    float   cooldown;   /* seconds until the player can fire again */
    float   life;       /* seconds left before a projectile dies */

    int16_t dialog_id;     /* index into dialogues[]; -1 = none */
} Entity;

typedef struct EntityPool{
    Entity items[MAX_ENTITIES];
    int    free_list[MAX_ENTITIES]; /* stack of free indices */
    int    free_count;
    int    active_count;
} EntityPool;

void    entity_pool_init(EntityPool *p);
void    entity_pool_clear(EntityPool *p);
int     entity_spawn(EntityPool *p, EntityType type, Vector2 pos); /* index or -1 */
void    entity_kill(EntityPool *p, int i);
Entity *entity_get(EntityPool *p, int i); /* NULL if not active */
// void    entity_update(EntityPool *p, int i); /* NULL if not active */

#endif