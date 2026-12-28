// units.h - shared by the files of the units family (units.cpp, unit_step.cpp, unit_list.cpp): calling a routine of
// the game, the game's arithmetic on flat directions, and what a unit's step asks of its hands and feet.
#pragma once
#include "psx.h"
#include "region.h"

// ---------------------------------------------------------------- calling the game's routines
constexpr u32 STACK_FOR_CALL = 24;             // what a routine may use of its caller's stack, as the console's compiler left it

inline u32 call_game(CPU* c, u32 routine, u32 first = 0, u32 second = 0) {
    c->r[4] = first;
    c->r[5] = second;
    c->r[29] -= STACK_FOR_CALL;
    rt_call(c, routine);
    c->r[29] += STACK_FOR_CALL;
    return c->r[2];
}

// ---------------------------------------------------------------- angles and directions
constexpr s32 ANGLE_MASK = 0xFFF, HALF_TURN = 2048;
const u32 SINE_AND_COSINE = ra(0x80014E9Cu);   // for each angle two 16-bit numbers, 4096 = 1

struct Flat { s32 x, z; };                     // a direction, a speed or a push over the ground, without its height

// The console keeps the low 32 bits of a product, and some of these overflow on purpose or not: the same here.
inline s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }
inline s32 dot(Flat a, Flat b) { return product(a.x, b.x) + product(a.z, b.z); }

inline Flat direction_at(u32 angle) {
    const u32 sine_and_cosine = SINE_AND_COSINE + (angle & ANGLE_MASK) * 4;
    return {(s16)mem_read16(sine_and_cosine), (s16)mem_read16(sine_and_cosine + 2)};
}

// One step of a turn towards an angle the short way round, `most` at a time. Near enough it is the wanted angle.
inline s32 turn_towards(s32 angle, s32 wanted, s32 most) {
    const s32 difference = wanted - angle;
    const s32 distance = difference < 0 ? -difference : difference;
    if (distance <= most) return wanted;
    const bool upwards = difference >= 0 ? difference < HALF_TURN : difference < -HALF_TURN;
    return (angle + (upwards ? most : -most)) & ANGLE_MASK;
}

// ---------------------------------------------------------------- a unit's hands and feet (units.cpp)
u32 top_speed_of(u32 buddy);                   // how fast it may run, before the ground has its say
void find_footing_on_ground(CPU* c, u32 buddy); // notes how the ground takes a unit that stands on it, and what its power-up makes of that
void find_footing_in_air(CPU* c, u32 buddy);   // the same for a unit in the air
