#include "render_system.h"
#include "context.h"
// #define WORLD_W 2000
// #define WORLD_H 2000

#include "render_system.h"
#include "context.h"
#include "entity.h"
#include "game/game_definitions.h"

/* world pixels currently visible through this camera */
static Rectangle camera_view(Camera2D *cam)
{
    Vector2 tl = GetScreenToWorld2D((Vector2){ 0, 0 }, *cam);
    Vector2 br = GetScreenToWorld2D(
        (Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() }, *cam);

    return (Rectangle){ tl.x, tl.y, br.x - tl.x, br.y - tl.y };
}

// static void draw_aim_line(const GameState *g, float alpha)
// {
//     const Entity *p = entity_get((EntityPool *)&g->entities, g->player_id);
//     if (!p || !p->active || p->charge <= 0) return;
//     float t    = p->charge / CHARGE_MAX;                               /* 0..1 */
//     float dist = SHOT_MIN_DIST + (SHOT_MAX_DIST - SHOT_MIN_DIST) * t;
//     Vector2 from = Vector2Lerp(p->m.prev, p->m.pos, alpha);            /* match the drawn sprite */
//     Vector2 to   = Vector2Add(from, Vector2Scale(p->facing, dist));
//     Vector2 max  = Vector2Add(from, Vector2Scale(p->facing, SHOT_MAX_DIST));
//     DrawLineV(from, max, Fade(WHITE, 0.15f));                           /* full range, faint */
//     DrawLineV(from, to, t >= 1.0f ? RED : YELLOW);                      /* current power */
//     DrawCircleV(to, 2.0f, t >= 1.0f ? RED : YELLOW);                    /* landing spot */
// }

void render_world(GameState *game_state, Camera2D *camera, float alpha)
{
    map_draw(&game_state->level.map,
             context()->assets.world.texture,
             camera_view(camera));

    // draw_aim_line(game_state,alpha);
}

void render_entities(GameState *game_state, Camera2D *camera, float alpha){

    AssetManager *asset = &context()->assets;

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &game_state->entities.items[i];
        if (!e->active) continue;

        // if(e->type != ENT_PROJECTILE){
        if(e->m.vel.x > 0){
            e->sprite.face_right = false;
        }else if(e->m.vel.x < 0){
            e->sprite.face_right = true;
        }
        // }


        TextureAsset *txasset = &asset->texture_assets[e->sprite.asset_texture_index];
        Rectangle src = asset_manager_get_texture_rect_by_index(e->sprite.texture_index,txasset);

        src.width *= (e->sprite.face_right)?-1:1;

        Vector2 p = mover_lerp(&e->m, alpha);

        Rectangle dest = (Rectangle){ p.x - e->size / 2, p.y - e->size / 2 , e->size, e->size };
        // DrawRectangleV((Vector2){ p.x - e->size / 2, p.y - e->size / 2 },
        //                (Vector2){ e->size, e->size }, WHITE);
        // DrawTexturePro(txasset->texture,src,dest,e->sprite.origin,e->sprite.angle,WHITE);
        if(e->type == ENT_PROJECTILE){
            src.width = fabsf(src.width);
            dest = (Rectangle){ p.x, p.y, e->size, e->size };
        }

        DrawTexturePro(txasset->texture,src,dest,e->sprite.origin,e->sprite.angle,WHITE);

        DrawCircleLinesV(p,0.2f,RED);
    }
}