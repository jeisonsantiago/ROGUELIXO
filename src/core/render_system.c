#include "render_system.h"
#include "context.h"
// #define WORLD_W 2000
// #define WORLD_H 2000

#include "render_system.h"
#include "context.h"
#include "entity.h"
#include "game/game_definitions.h"

#include "helpers.h"

/* world pixels currently visible through this camera */
static Rectangle camera_view(Camera2D *cam)
{
    Vector2 tl = GetScreenToWorld2D((Vector2){ 0, 0 }, *cam);
    Vector2 br = GetScreenToWorld2D(
        (Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() }, *cam);

    return (Rectangle){ tl.x, tl.y, br.x - tl.x, br.y - tl.y };
}

/* player hp bar, top-left of the screen */
void draw_hp_bar(GameState *game_state)
{
    const Entity *p = entity_get(&game_state->entities, game_state->player_id);
    if (!p || !p->active) return;
    int max_hp = defs[ENT_PLAYER].hp;          /* the 100 in your defs; use its real field name */
    float t = (float)p->hp / (float)max_hp;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    int x = 20, y = 70, w = 200, h = 16;
    Color c = t > 0.5f ? GREEN : (t > 0.25f ? ORANGE : RED);

    DrawRectangle(x - 2, y - 2, w + 4, h + 4, BLACK);          /* outline */
    DrawRectangle(x, y, w, h, (Color){ 60, 20, 20, 255 });     /* empty part */
    DrawRectangle(x, y, (int)(w * t), h, c);                   /* current hp */
    DrawText(TextFormat("%d / %d", p->hp, max_hp), x + w + 10, y, 16, RAYWHITE);
}

// static void draw_aim_line(const GameState *g, float alpha)
// {
//     const Entity *p = entity_get((EntityPool *)&g->entities, g->player_id);
//     if (!p || !p->active || p->charge <= 0) return;
//     float t    = p->charge / CHARGE_MAX;                               /* 0..1 */
//     // float dist = RANGE_MIN + (RANGE_MAX - RANGE_MIN) * t;
//     // Vector2 from = Vector2Lerp(p->m.prev, p->m.pos, alpha);            /* match the drawn sprite */
//     // Vector2 to   = Vector2Add(from, Vector2Scale(p->facing, dist));
//     // Vector2 max  = Vector2Add(from, Vector2Scale(p->facing, RANGE_MAX));
//     DrawLineV(from, max, Fade(WHITE, 0.15f));                           /* full range, faint */

//     Color red = Fade(RED,0.3f);
//     Color yellow = Fade(YELLOW,0.3f);

//     DrawLineV(from, to, t >= 1.0f ? red: yellow);                      /* current power */
//     DrawCircleV(to, 2.0f, t >= 1.0f ? red : yellow);                    /* landing spot */
// }

/* small bar above the player while charging; color shows the damage tier */
static void draw_charge_bar(GameState *game_state, float alpha)
{
    const Entity *p = entity_get(&game_state->entities, game_state->player_id);
    if (!p || !p->active || p->charge <= 0) return;
    float t = p->charge / CHARGE_MAX;

    if (t > 1.0f) t = 1.0f;
    Vector2 pos = Vector2Lerp(p->m.prev, p->m.pos, alpha);   /* follow the drawn sprite */
    float w = 14.0f, h = 2.0f;
    float x = pos.x - w / 2;
    float y = pos.y - p->size / 2 - 5.0f;                     /* just above the head */
    Color c = t >= 1.0f ? RED : (t >= 0.5f ? ORANGE : YELLOW);

    if(p->charge >= 0.2f){
        DrawRectangleRec((Rectangle){ x - 1, y - 1, w + 2, h + 2 }, BLACK);   /* outline */
        DrawRectangleRec((Rectangle){ x, y, w * t, h }, c);                   /* fill */
    }
}

void render_world(GameState *game_state, Camera2D *camera, float alpha)
{
    map_draw(&game_state->level.map,
             context()->assets.world.texture,
             camera_view(camera));


    draw_charge_bar(game_state,alpha);
    // draw_aim_line(game_state,alpha);
}

void render_entities(GameState *game_state, Camera2D *camera, float alpha){

    AssetManager *asset = &context()->assets;

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &game_state->entities.items[i];
        if (e->active && e->type == ENT_PUDDLE)
            DrawCircleV(e->m.pos, e->size / 2, (Color){ 120, 220, 80, 90 });
    }

    for (int i = 0; i < MAX_ENTITIES; i++) {
        Entity *e = &game_state->entities.items[i];
        if (!e->active) continue;

        // e->sprite.face_right = (

        // // if(e->type != ENT_PROJECTILE){
        // if(e->m.vel.x > 0){
        //     e->sprite.face_right = false;
        // }else if(e->m.vel.x < 0){
        //     e->sprite.face_right = true;
        // }
        // }


        if (game_state->debug) {
            float h = hurt_size(e);
            DrawRectangleLinesEx((Rectangle){ e->m.pos.x - h/2, e->m.pos.y - h/2, h, h }, 0.5f, RED);
        }


        TextureAsset *txasset = &asset->texture_assets[e->sprite.asset_texture_index];
        Rectangle src = asset_manager_get_texture_rect_by_index(e->sprite.texture_index,txasset);

        src.width *= (e->sprite.face_right)?-1:1;

        Vector2 p = mover_lerp(&e->m, alpha);

        Rectangle dest = (Rectangle){ p.x - e->size / 2, p.y - e->size / 2 , e->size, e->size };
        // DrawRectangleV((Vector2){ p.x - e->size / 2, p.y - e->size / 2 },
        //                (Vector2){ e->size, e->size }, WHITE);
        // DrawTexturePro(txasset->texture,src,dest,e->sprite.origin,e->sprite.angle,WHITE);

        Color tint = WHITE;

        // visual effect
        if (e->slow_timer > 0) tint = elems[ELEM_COLD].color;
        if (e->burn_timer > 0) tint = elems[ELEM_HEAT].color;

        if(e->type == ENT_PROJECTILE){
            src.width = fabsf(src.width);
            // dest = (Rectangle){ p.x, p.y, e->size, e->size };
            // dest = (Rectangle){ p.x, p.y, e->size, e->size };
            dest = (Rectangle){ p.x, p.y, e->size, e->size };

            if (e->type == ENT_PROJECTILE) {
                DrawEllipseV((Vector2){e->m.pos.x,e->m.pos.y+3},2.5, 1.5f,(Color){0, 0, 0, 50});
                // DrawEllipse((int)e->m.pos.x, (int)e->m.pos.y+3, 3, 1.5f, (Color){0, 0, 0, 50});
            }

            tint = elems[e->element].color;
        }

        if(e->type == ENT_PUDDLE){
            tint = elems[e->element].color;
        }

        if (e->hurt_timer > 0 && ((int)(e->hurt_timer * 20) % 2 == 0))
            tint = RED;                       /* blink ~10 times per second */

        // DrawTexturePro(tex, src, dest, e->sprite.origin, e->sprite.angle, tint);

        DrawTexturePro(txasset->texture,src,dest,e->sprite.origin,e->sprite.angle,tint);

        DrawCircleLinesV(p,0.2f,RED);
    }
}