#include "render_system.h"
#include "context.h"
// #define WORLD_W 2000
// #define WORLD_H 2000

#include "render_system.h"
#include "context.h"
#include "entity.h"

/* world pixels currently visible through this camera */
static Rectangle camera_view(Camera2D *cam)
{
    Vector2 tl = GetScreenToWorld2D((Vector2){ 0, 0 }, *cam);
    Vector2 br = GetScreenToWorld2D(
        (Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() }, *cam);

    return (Rectangle){ tl.x, tl.y, br.x - tl.x, br.y - tl.y };
}

void render_world(GameState *game_state, Camera2D *camera, float alpha)
{
    map_draw(&game_state->level.map,
             context()->assets.world.texture,
             camera_view(camera));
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