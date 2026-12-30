// input_routines.h - the mouse that aims, the Buddy a player goes on to, and the orders given with the pointer.
#pragma once
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/rec.h"
#include <optional>

// battle_mouse.cpp: the mouse aims: a view's camera set; a unit with its pad read, before its pose and at the end of its
// update; the target the game found for it; the way it walks from where it looks
void mouse_aim_view(u32 the_view);
void mouse_aim_unit(u32 u);
u32 mouse_aim_pose(u32 u);
void mouse_aim_unit_end(CPU* c);
u32 mouse_aim_target(u32 u, u32 target);
u32 mouse_aim_step(u32 u, u32 turn);
// buddy_pick.cpp: a unit with its pad read; the buddy a player goes on to, instead of `next`
void buddy_pick_unit(u32 u);
u32 buddy_pick_next(u32 player, u32 next);

// pointer_orders.cpp: an order that a player gives with the pointer, and that the player's Buddy gives on with the game's own orders
const u32 POINTER_ORDERS = PORT_RAM + 0x7F400;         // one for each player (game_records.h, pointer_order)
namespace pointer_orders {
struct Order {
    pointer_order::Whom whom = pointer_order::NO_ONE;
    u32 member = 0;                                    // with MEMBER: the place in the team's list
    bool about_thing = false;                          // or else about the ground itself
    ThingKind kind = KIND_UNIT;                        // of the thing
    maths::Vector place;                               // where the thing is, or the place of the ground
};
// This machine's player gives one: the frame of the pad that carries it, in the place of what the pad holds
void put_in_frame(PadState& pad, const Order& order);
// On every machine, each frame: a frame with an order is taken off its player's pad and the order waits for that player's Buddy
// (`unit_of_player`: the unit each player steers, 0 none)
void apply(AllPads& pads, int frames, u32 (*unit_of_player)(int player));
// A player's order still waits for that player's Buddy to give it on: another one would take its place
bool is_waiting(u32 player);
// Whether one waits for this Buddy to look at what it is about: NO_ONE, or NEAREST for one that goes to one member, or ALL
pointer_order::Whom waits_for(u32 buddy);
// The Buddy looks: what its order is about. A thing that is no longer there is 0, and the order is about nothing then
struct Pointed { bool at_thing; u32 thing; maths::Vector place; };
std::optional<Pointed> look(u32 buddy);
// Then the Buddy chooses who goes: whom the player said, NEAREST or MEMBER with its place. With this the order is over
struct Chosen { pointer_order::Whom whom; u32 member; u32 about; };   // about: 0 the ground, or the thing's ThingKind + 1
std::optional<Chosen> choose(u32 buddy);
// The thing of a kind at a place, as an order names it: the nearest within a square of the ground, 0 none
u32 thing_at(ThingKind kind, const maths::Vector& place);
// Scenery that an order can be about: a base, or what can be broken
bool scenery_takes_orders(u32 one);
}
