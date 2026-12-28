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
#include "game/battle/effects/effects.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"

namespace bodies {

using shots::call_game, shots::call_method, shots::clear_flag, shots::copy_place, shots::kind_of_thing, shots::random_number,
    shots::set_flag, shots::StackRoom, shots::Vector, shots::vector_at, shots::write_vector;

// Routines of a thing's table beyond those of shots::Method
constexpr shots::Method STANDS_ALONE = (shots::Method)5;      // 0: a vehicle carries it, and turns it
constexpr shots::Method TAKE_HARM = (shots::Method)9;         // (how much)
constexpr shots::Method WARMTH_KEPT = (shots::Method)10;      // -> unit_type::warmth_kept, or the same of another thing
constexpr shots::Method PUT_DOWN = (shots::Method)25;         // of a unit: what it carries

constexpr u32 A_TURN = 4096, HALF_A_TURN = 2048, QUARTER_TURN = 1024;
constexpr u32 ANGLE_MASK = A_TURN - 1;

const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u);    // (-> a place): the height of the ground there, up is negative
const u32 ROUTINE_CHANGE_SECTOR = ra(0x80075994u);    // (a thing, 0): it is in the sector where it stands
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u);     // (a thing): its body goes where it is
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u); // (-> three angles, -> the 3 x 3 matrix to make of them)
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);         // (along x, along z): the angle of that direction
const u32 ROUTINE_SOUND = ra(0x800402E0u);            // (which, -> a place, how loud)
const u32 ROUTINE_PUT_ITEM = ra(0x800729E0u);         // (toy, for which unit or 0, -> a place) -> item, 0: there was no room
const u32 MISSION = ra(0x8004D8CEu);                  // u16: the number of its mission script; in a battle that of its map

constexpr u32 LOUDEST = 4095;

inline s32 ground_height(CPU* c, u32 place) { return (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place); }

// A direction over the ground, 4096 long
struct Direction { s32 x, z; };
inline Direction direction_at(u32 angle) {
    const u32 table = ra(0x80014E9Cu) + (angle & ANGLE_MASK) * 4;     // two numbers for each angle
    return {(s16)mem_read16(table), (s16)mem_read16(table + 2)};
}

inline void add_to(const Field<s16>& field, u32 record, s32 more) { field.set(record, (s16)(field(record) + more)); }

// What a step adds to a speed downwards, and how much of a speed is one step's way
constexpr s32 GRAVITY = 640;
constexpr u32 SPEED_SHIFT = 6;

inline void stand_still(u32 one) {
    for (u32 axis = 0; axis < 3; axis++) thing::speed.set(one, axis, 0);
    thing::pace.set(one, 0);
}

// ---- bodies_life.cpp
// It was thrown back from a place it cannot be in, and is on the ground again
void end_launch(CPU* c, u32 one);
// how it would go if it died now (unit::ENDING); one that is to go UNSEEN stays so
void set_ending(u32 one, u32 ending);

// ---- bodies_warmth.cpp
void step_warmth(CPU* c, u32 one);
inline s32 usual_temperature() { return (s32)mem_read32(ra(0x800B57C8u)); }   // of the map, in degrees
constexpr s32 A_DEGREE = 64;                          // of thing::warmth
constexpr s32 BURNS_FROM = 50 * A_DEGREE;             // nothing below 51 degrees burns

// ---- bodies_move.cpp
void step_body(CPU* c, u32 one);

// ---- bodies_unseen.cpp
void come_in_sight(CPU* c, u32 one);
// whether a unit or a vehicle is invisible to a unit, 0: to anyone. It only reads: the scene asks it too
bool is_invisible_to(u32 one, u32 who);

// ---- bodies_tunnels.cpp
void step_in_tunnel(CPU* c, u32 one);
bool enter_tunnel(CPU* c, u32 one);

}  // namespace bodies
