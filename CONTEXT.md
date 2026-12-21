# BSP_Map / Gauntlet-style game: project context
Saved 2026-12-16. Plain C99 + raylib, no OOP (structs, functions, fixed arrays), no goto, CMake in Qt Creator. Built in small steps, for learning.

## Core architecture
- Fixed timestep: FIXED_DT = 1/60. Mover speeds are px per tick; mover_move / map_move apply vel each tick.
- Per-frame input (mouse wheel, element keys) goes in game_frame_input(), called once per frame before the fixed loop and skipped while the editor is open. Input read inside the fixed step can be missed or doubled.
- Entity pool: entity_spawn, entity_get, entity_kill, entity_pool_clear.
- defs[ENT_TYPE_COUNT] = {size, speed, accel, friction, hp, hurt} (hurt 0 = use size).
- Never restart or load a level inside the entity loop. Set flags and handle them at the top of game_update.
- Map tile flags: TF_SOLID, TF_DOOR, TF_EXIT.
- Levels: game_level_path(n), game_load_level(n) (uses FileExists, calls game_restart_level(false)), game_level_index(). The editor's Ctrl+S / Ctrl+L uses game_level_path(game_level_index()).
- game_restart_level(from_editor) resets dead_timer, keys=0, score=score_start, clears the pool, sets player_id=-1, restores the map if !from_editor, calls spawn_from_map, warns if there's no P, snaps the camera to the NEW player, and clears fx with memset.
- game_init must NOT call spawn_from_map after game_load_level(1), or the level spawns twice.

## Player: mage with 4 elements (replaced the archer)
- Charge = damage only. Each element has its own fixed speed.
- fire_projectile(shooter, damage): straight shot spawned 8 px ahead, sprite sheet 5 tile 58, angle = atan2 + 45,
  vel = dir * elems[g.element].speed, b->element = g.element, life = PROJ_LIFETIME.
- Element enum (game_definitions.h):
  ELEM_COLD 2.0 {120,200,255}, ELEM_SHOCK 5.0 {255,240,100}, ELEM_HEAT 3.5 {255,120,40}, ELEM_TOXIN 2.5 {120,220,80}
  ElementDef {name, speed, color}. Entity.element (uint8_t), GameState.element (int).
- Select with the mouse wheel or keys 1-4. Projectiles are tinted with the element color. The HUD shows "element %s" at 20,120.

## Hit detection
- Hurt box: hurt_size(e), point_in_hurt(p, t). Arrow tip = pos + normalize(vel)*4.
  Hurt values: GRUNT 8, GHOST 8, SPAWNER 12. F3 draws hurt boxes.
- overlap() is still used for contact damage and pickups.

## Status effects (timers on Entity)
- Cold: slow_timer, COLD_TIME 2.0, COLD_MUL 0.4 (update_chaser scales steering). Blue tint.
- Heat: burn_timer, burn_tick, HEAT_TIME 3.0, HEAT_TICK 0.5, HEAT_DMG 1. Orange tint.
  Burn tick: hurt_enemy(i, HEAT_DMG, ELEM_HEAT); if(!e->active) continue;
- Shock: shock_chain(from, at, dmg, frozen). SHOCK_JUMPS 2, SHOCK_RADIUS 40, jumps to the nearest un-hit enemy,
  chain dmg = dmg/2 (min 1). Yellow line fx.
- Toxin: shot leaves ENT_PUDDLE (size 24) at pos - vel. TOXIN_TIME 4, TOXIN_TICK 0.5, TOXIN_DMG 1.
  Puddles are drawn first in game_draw (DrawCircleV {120,220,80,90}) and skipped in render_entities.

## Element reactions (apply_element), REACT_DMG 2
- Cold on burning: clears burn, -REACT_DMG.
- Heat on slowed: clears slow, -REACT_DMG.
- Shock on frozen: +1 jump, 1.5x radius, double chain damage.
- Heat shot on toxin puddle: explosion (EXPLODE_R 32, EXPLODE_DMG 4, ELEM_HEAT, orange ring), shot is used up.
- Cold shot on puddle: removes the puddle (blue ring), shot keeps flying.
- Shock on toxin: neutral.

## Weaknesses / immunities
- Resist { R_NORMAL=0, R_WEAK, R_RESIST, R_IMMUNE }, RESIST_MUL {1.0, 2.0, 0.5, 0.0}, ELEM_NONE -1.
- resist[ENT_TYPE_COUNT][ELEM_COUNT]:
  GRUNT {HEAT=WEAK}; GHOST {TOXIN=IMMUNE, SHOCK=WEAK, COLD=RESIST}; SPAWNER {TOXIN=IMMUNE, COLD=IMMUNE, HEAT=WEAK}.
- elem_mul(type, element) returns 1.0 if element < 0.
- hurt_enemy(j, dmg, element) is the ONLY damage path: immune means a grey ring fx and no damage,
  otherwise d = roundf(dmg*mul) with a minimum of 1, hurt_timer 0.15, kill at hp <= 0.
- Status effects are skipped on immune targets (if elem_mul > 0, apply_element).

## Helpers
- is_enemy(type): GRUNT, GHOST, SPAWNER.
- Fx {a, b, radius, t, color}, MAX_FX 32, FX_TIME 0.15. add_fx / draw_fx (radius 0 = line, otherwise a ring).
  Timers tick after the entity loop. draw_fx runs after render_entities inside BeginMode2D.

## Status when saved
- Element steps 1-3, reactions, shock, toxin and the resist table were given but not yet confirmed tested.
- Ideas not started: weakness extends status duration (e.g. HEAT_TIME * elem_mul), tuning, an element
  indicator / mage sprites, enemy-specific attacks, explosion damage to the player.
