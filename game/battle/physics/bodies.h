// bodies.h - shared by the files of the bodies family (bodies_*.cpp, recomp/bodies.inc): what units, vehicles, crates and
// the things that lie on the ground have in common as bodies. They slide, fly and fall, they are hurt, they warm up,
// burn and freeze, and they flash when something hits them. Units also go through tunnels, which take them from one
// end to the other in many ways, become invisible, and take a weapon in their hands or let it fall.
//
//   bodies_life.cpp      life lost and given back, how a thing flashes, how the record of a unit or a vehicle ends
//   bodies_warmth.cpp    what the temperature of a place and of what hits a thing does to it
//   bodies_move.cpp      a step of a body that slides, flies or falls, and a unit run over by a vehicle
//   bodies_weapon.cpp    a weapon comes into a unit's hands, fires and falls to the ground
//   bodies_unseen.cpp    invisible units
//   bodies_tunnels.cpp   the ways through the tunnels, and the teleport power-up
//
// The rules see all of this: it draws numbers by chance and its order counts. The records are in game_records.h (thing,
// unit, tunnel).
#pragma once
#include "game/battle/maths/matrices.h"
#include "game/battle/effects/effects.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "body_routines.h"
#include "physics.h"

namespace bodies {

using maths::random_number;
using shots::clear_flag, shots::copy_place, shots::kind_of_thing, shots::set_flag,
    shots::StackRoom, shots::Vector, shots::vector_at, shots::write_vector;

// Routines of a thing's table beyond those of shots::Method
constexpr u32 STANDS_ALONE = 5;                               // 0: a vehicle carries it, and turns it
constexpr u32 TAKE_HARM = 9;                                  // (how much)
constexpr u32 WARMTH_KEPT = 10;                               // -> unit_type::warmth_kept, or the same of another thing
constexpr u32 PUT_DOWN = 25;                                  // of a unit: what it carries

constexpr u32 A_TURN = 4096, HALF_A_TURN = 2048, QUARTER_TURN = 1024;
constexpr u32 ANGLE_MASK = A_TURN - 1;

const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);    // (-> a place): the height of the ground there, up is negative
const u32 ROUTINE_PUT_ITEM = ra(0x800729E0u);         // (toy, for which unit or 0, -> a place) -> item, 0: there was no room
const u32 MISSION = ra(0x8004D8CEu);                  // u16: the number of its mission script; in a battle that of its map


inline maths::Matrix turning_of(u32 one) { return maths::turning(vector_at(one + thing::ANGLES)); }
inline s32 ground_height(CPU* c, u32 place) { return (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place); }

// A direction over the ground, 4096 long
struct Direction { s32 x, z; };
inline Direction direction_at(u32 angle) { return {maths::sine((s32)angle), maths::cosine((s32)angle)}; }

inline void add_to(const Field<s16>& field, u32 record, s32 more) { field.set(record, (s16)(field(record) + more)); }

// What a step adds to a speed downwards, and how much of a speed is one step's way
constexpr s32 GRAVITY = 640;
constexpr u32 SPEED_SHIFT = 6;

inline void stand_still(u32 one) {
    for (u32 axis = 0; axis < 3; axis++) thing::speed.set(one, axis, 0);
    thing::pace.set(one, 0);
}

// CPU* stays in what still calls a routine that is not a normal function yet: of a thing's own table, the ground's, a weapon's ...

// ---- bodies_life.cpp
void heal(u32 one, s32 given);
void change_whole_life(u32 one, s32 change);          // how much life it has when unhurt
bool lose_life(u32 one, s32 lost);                    // true when it has lost all of it
s32 share_of_life(u32 one);                           // what is left of it, of 4096
s32 percent_of_life(u32 one);
void use_ammunition(u32 one, u32 used);
void add_ammunition(u32 one, u32 more);
void begin_flash(u32 one, u32 which, u32 steps);      // which: thing::HURT ... or 0; for so many steps more than usual
void point_out(u32 one, u32 order, u32 steps);        // an order is about it: it flashes, to attack it in one way and to defend it in another
u32 step_flash(u32 one);                              // how many steps are left
void forget_touched(u32 one, u32 other);              // other is no more: one may have bumped into it
void drop_bell(CPU* c, u32 one);                      // in a battle for bells, one that is gone leaves the one it had, which flies off anywhere
// The end of what a unit and a vehicle have in common: the weapon goes with them, and the thing they are (shots::FREE_ITS_PLACE)
void end_armed_thing(CPU* c, u32 one, u32 flags);
// It was thrown back from a place it cannot be in, and is on the ground again
void end_launch(CPU* c, u32 one);
// how it would go if it died now (unit::ENDING); one that is to go UNSEEN stays so
void set_ending(u32 one, u32 ending);

// ---- bodies_warmth.cpp
void step_warmth(CPU* c, u32 one);
void add_warmth(u32 one, s32 more);
void go_halfway_to(u32 one, s32 degrees);             // something so hot or cold touches it
inline s32 usual_temperature() { return (s32)mem_read32(ra(0x800B57C8u)); }   // of the map, in degrees
constexpr s32 A_DEGREE = 64;                          // of thing::warmth
constexpr s32 BURNS_FROM = 50 * A_DEGREE;             // nothing below 51 degrees burns

// ---- bodies_move.cpp
void step_body(CPU* c, u32 one);                      // by the speed it has
s32 length_of_step(u32 one);                          // of its last one, along x and z together
bool is_beside(u32 one, u32 other);                   // one stands so near the other that they touch, or in it
// Something heavy, that rolls or falls, meets a unit. A slow one pushes it away; a fast one flattens it if it stands on the ground
void run_over(CPU* c, u32 roller, u32 buddy);

// ---- bodies_weapon.cpp
// A unit loses its weapon: it throws it away, or else the weapon hops up and is gone. -> the item on the ground, 0 none
u32 drop_weapon(CPU* c, u32 buddy, bool throws);
void take_weapon(CPU* c, u32 one, u32 number, bool is_used, bool drops_old);   // in the place of the one it has, which can be left lying there
void fire(CPU* c, u32 one);                           // if its weapon can; it is seen again

// ---- bodies_unseen.cpp
void come_in_sight(CPU* c, u32 one);                  // in a ring of puffs if it was out of sight
// A step in which one that sneaks does nothing: for how many it has now. One that is cold or burns never fades away wholly
u32 fade_away(u32 one);
// whether a unit or a vehicle is invisible to a unit, 0: to anyone. It only reads: the scene asks it too
bool is_invisible_to(u32 one, u32 who);

// ---- bodies_tunnels.cpp
void step_in_tunnel(CPU* c, u32 one);                 // of a unit's way through it, or by the teleport power-up
void step_in_hole(CPU* c, u32 one, bool only_sand);   // the same through a hole, or only the sand that flies up
bool enter_tunnel(CPU* c, u32 one);                   // sets out through the one on whose end it stands. true: it does
void step_unit_or_vehicle(CPU* c, u32 one);           // on its way through a tunnel, or else over the ground

}  // namespace bodies
