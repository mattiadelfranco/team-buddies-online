// powerup_routines.h - power-ups: those of a set, and those a level gives by the clock.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void timed_powerups_begin(CPU* c);           // timed_powerups.cpp
REC_API void timed_powerups_read(CPU* c);
REC_API void timed_powerups_step(CPU* c);

// power-ups made of effects (powerup_set.cpp, recomp/powerup.inc): the effects of up to 256 units, 64 bytes each
const u32 POWERUP_STATE = PORT_RAM + 0x6C000, POWERUP_STATE_BYTES = 0x4000;
REC_API extern s32 g_powerups;   // this battle has such power-ups; 0: the game's own rules, and nothing is written
REC_API void powerup_battle();
REC_API bool powerup_take(CPU* c);
REC_API void powerup_tick(u32 unit);
REC_API void powerup_drop(u32 unit);
REC_API u32 powerup_among(u32 unit, u32 own, u32 first, u32 second, u32 third);
REC_API u32 powerup_ticks(u32 unit, u32 toy);
REC_API u32 powerup_speed_of(u32 unit, u32 speed);
REC_API u32 powerup_reload_of(u32 unit, u32 ticks);
REC_API u32 powerup_damage_of(u32 unit, u32 damage);
int powerup_toy_shown(u32 unit);
// What the game's code asks of a unit, answered with the effects it has. In a battle without such power-ups each gives
// back what the game had. The two fields are unit::powerup and unit::powerup_ticks of game_records.h, which includes this file.
const u32 UNIT_POWERUP = 820, UNIT_POWERUP_TICKS = 822;
// the toy of the power-up the unit has, when the game looks for one of these toys (0: no other)
inline u16 powerup_slot(u32 unit, u32 first, u32 second = 0, u32 third = 0) {
    const u16 own = mem_read16(unit + UNIT_POWERUP);
    return g_powerups ? (u16)powerup_among(unit, own, first, second, third) : own;
}
// for how many steps of the rules it still has that power-up
inline u16 powerup_left(u32 unit, u32 toy) {
    return g_powerups ? (u16)powerup_ticks(unit, toy) : mem_read16(unit + UNIT_POWERUP_TICKS);
}
inline u32 powerup_speed(u32 unit, u32 speed) { return g_powerups ? powerup_speed_of(unit, speed) : speed; }
// the wait before its weapon shoots again; no wait stays none
inline u16 powerup_reload(u32 unit, u32 ticks) { return (u16)(g_powerups && ticks ? powerup_reload_of(unit, ticks) : ticks); }
inline u32 powerup_damage(u32 unit, u32 damage) { return g_powerups && damage ? powerup_damage_of(unit, damage) : damage; }
