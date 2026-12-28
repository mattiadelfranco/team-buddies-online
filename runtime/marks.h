// marks.h - what is seen around a thing of a battle and goes with it (family OURS_SCENERY, marks.cpp): puffs, stars, the mark
// over a free seat, glows. Each is an effect: it has a place in the list of effects (namespace seen_effect), and the step of all
// effects asks it for its own step, by the table of routines of its kind.
#pragma once
#include "shots.h"

namespace marks {

// A glow that stays with a thing
struct Glow {
    u32 first_look, last_look;             // the pictures it goes through, one after the other
    u32 steps_a_look;
    u32 colour;                            // blue, green and red, a byte each, from the third
    u32 size;
    s32 mixing;                            // how what is behind it shows through (seen_effect::mixing), below 0 it does not
    s32 lasts;                             // steps, 0 for as long as the thing
    bool begins_anywhere;                  // with one of its pictures by chance, not with the first
};
// `offset_at`: -> how far from the thing's place, 0 not at all. In a place of the list of effects, 0 there was none
void begin_glow(CPU* c, u32 mark, u32 whom, const Glow& glow, u32 offset_at);

} // namespace marks
