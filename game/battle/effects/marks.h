// marks.h - what is seen around a thing of a battle and goes with it (family OURS_SCENERY, marks.cpp): puffs, stars, the marks
// over a head and over a free seat, glows. Each is an effect: it has a place in the list of effects (namespace seen_effect), and
// the step of all effects asks it for its own step, by the table of routines of its kind.
#pragma once
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "mark_routines.h"

namespace marks {

// The tables of routines, one for each kind of mark: how it ends, how it is drawn, its step
const u32 STAR_ROUND_HEAD = ra(0x80053CC4u), PUFF = ra(0x80053C9Cu), STAR = ra(0x80053CECu);   // STAR: over who is in ice
const u32 SEAT_MARK = ra(0x80053D14u), RISING_MARK = ra(0x80053D3Cu), GLOW = ra(0x80053D64u);
const u32 OVER_HEAD = ra(0x80053C74u);              // what a buddy says, or what an order is about

// The pictures over what an order is about
enum OrderPicture : u8 { ATTACK = 7, BUILD = 22, DEFEND = 23 };

// A glow that stays with a thing
struct Glow {
    u32 first_look, last_look;             // the pictures it goes through, one after the other
    u32 steps_a_look;
    u32 colour;                            // blue, green and red, a byte each, from the third
    u32 size;
    s32 blend;                             // how it mixes with what is behind it (seen_effect::blend), below 0 not at all
    s32 lasts;                             // steps, 0 for as long as the thing
    bool begins_anywhere;                  // with one of its pictures by chance, not with the first
};
// `offset_at`: -> how far from the thing's place, 0 not at all. In a place of the list of effects, 0 there was none
void begin_glow(CPU* c, u32 mark, u32 whom, const Glow& glow, u32 offset_at);

} // namespace marks
