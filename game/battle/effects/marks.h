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

// begin_...: `mark` is a place in the list of effects; with 0 there was none, and nothing begins. `whom`: the thing it goes with
// step_...: a step of it -> whether it goes on. The end of a mark that has none here is effects::end_effect

void begin_puff(u32 mark, u32 whom, u32 way, u16 grows);     // `way`: 0 to 3, `grows`: by how much in a step
bool step_puff(u32 mark);

void begin_star(u32 mark, u32 whom);                         // at some place around its middle
void begin_star_round_head(u32 mark, u32 whom, s16 angle);   // one of those round the head of who is stunned
bool step_star(u32 mark);
bool step_star_round_head(u32 mark);
void end_star(u32 mark, bool frees_place);

// Shows the player where a unit can get into a vehicle, with the button that does it
void begin_seat_mark(u32 mark, u32 the_vehicle, u32 buddy, s16 seat);
bool step_seat_mark(u32 mark);

// What a buddy says, or what an order is about
struct OverHead {
    u32 its_team;                          // whose order it is, or 0
    u32 at;                                // -> its place
    s32 blend;                             // how it mixes with what is behind it, as of a glow
    u32 whom;
    s16 highest;                           // how high it swings
    s32 order;                             // below 0: the icon of what the buddy says, all its bits turned over
};
void begin_over_head(CPU* c, u32 mark, const OverHead& says);
u16 step_over_head(CPU* c, u32 mark);      // -> the steps it still has
void end_over_head(CPU* c, u32 mark, bool frees_place);

bool step_rising_mark(u32 mark);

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
bool step_glow(CPU* c, u32 mark);

} // namespace marks
