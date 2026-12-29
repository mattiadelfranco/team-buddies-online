// shots.h - what the rewrite's shots_*.cpp share (family OURS_SHOTS, recomp/shots.inc). The fields of a shot and of its
// type are in game_records.h.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game/battle/map/map_size_routines.h"
#include "game/console/psx.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/own_routines.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/weapons/weapon_set.h"
#include "shot_routines.h"

namespace shots {

using maths::random_number;
using maths::Vector;                       // the game keeps the three numbers one after the other, as s16

// How far one place is from another along a side of the map: a big map is wider than 16 bits
inline s32 apart(s32 place, s32 from) { return (s16)map_sub16((u32)place, (u32)from); }

inline Vector vector_at(u32 address) {
    return {(s16)mem_read16(address), (s16)mem_read16(address + 2), (s16)mem_read16(address + 4)};
}
inline Vector vector_of(const s16 (&numbers)[3]) { return {numbers[0], numbers[1], numbers[2]}; }   // of a table of game/data/
inline void write_vector(u32 address, const Vector& v) {
    mem_write16(address, (u16)v.x);
    mem_write16(address + 2, (u16)v.y);
    mem_write16(address + 4, (u16)v.z);
}
// a place with the two bytes after it, as the game copies one
inline void copy_place(u32 to, u32 from) {
    const u32 first = mem_read32(from), second = mem_read32(from + 4);
    mem_write32(to, first);
    mem_write32(to + 4, second);
}
inline Vector get(const Fields<s16>& field, u32 record) { return vector_at(field.at(record, 0)); }
inline void set(const Fields<s16>& field, u32 record, const Vector& v) { write_vector(field.at(record, 0), v); }

inline void set_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) | flag); }

inline void clear_flag(const Field<u32>& flags, u32 record, u32 flag) { flags.set(record, flags(record) & ~flag); }

// ---- directions and angles (shots_motion.cpp). A direction is 4096 long, a turn is 4096 to a round
constexpr s32 ONE = 4096;
using maths::cosine;
using maths::sine;
s32 along(const Vector& v, const Vector& direction);   // the length of v along a direction
Vector turned_around(const Vector& v, s32 angle);      // as seen from above
Vector scaled(const Vector& v, s32 share);
// v turned by a 3 x 3 matrix of a record and then moved
Vector turned(const Fields<s16>& matrix, u32 record, const Vector& v, const Vector& moved);
Vector square(const Vector& a, const Vector& b);       // the vector square to two others; 0 for two alike
Vector direction_of(const Vector& v);          // v itself when it is zero
// Writes the direction of v at `to`, or nothing when v is zero
void write_direction(const Vector& v, u32 to);

// The number of the game's shot that a type of shot is taken for: its own, or for one of a weapon set what the set says.
// All that is picked by a shot's number goes by this.
inline u32 known_as(u32 type, ShotAspect aspect) { return weapon_set_shot_known_as(shot_type::number(type) & 0xFFFF, aspect); }

constexpr u32 SCRATCH = 24;                // so far under the stack of a routine of ours there is room for a vector of its own

// The table of the game's routines that a record's kind has (shot::routines ...): 8 bytes each, what is to be added to the
// record's address before the call and then the routine. These are the places in it.
enum Method : u32 {
    END = 1,
    KIND = 3,                              // what it is: a unit, a crate ... (ThingKind, units.h)
    PERSON = 4,                            // of a unit: 1 for all that walk
    IS_HIT = 7,                            // (what hits it)
    TOUCHES = 11,                          // whether it touches anything where it is, which is hit then
    MOVE = 12,
    LAUNCH = 14,
    STEP = 15,
    IS_BLOW = 16,                          // 1: a blow, and not a shot
    FIRST_PLACE = 18,                      // of a blow: where it begins
    TOUCH = 19                             // (HIT_THEM): what a blow or an explosion touches is hit
};
inline u32 kind_of_thing(CPU* c, u32 one) { return call_own(c, one, KIND); }

using ::StackRoom;

// ---- how far an explosion reaches
constexpr u32 SMALLEST_REACH = 64;         // none is smaller
inline u32 blast_reach(u32 type) { const u32 reach = shot_type::reach(type); return reach > SMALLEST_REACH ? reach : SMALLEST_REACH; }
inline u32 upgraded_reach(u32 reach) { return (reach + reach / 2) & 0xFFFF; }   // that of an upgraded weapon
inline void set_reach(u32 the_shot, u32 reach) {
    shot::reach.set(the_shot, (u16)reach);
    shot::reach_squared.set(the_shot, reach * reach);
}

// ---- what is seen (shots_motion.cpp)
// A flame at the place whose address is `at`. A colour is blue, green and red, a byte each, from the highest; at its end
// it has a quarter of it, of which `loss_mask` leaves some bits
void show_flame(u32 at, u32 kind, u32 size, u32 colour, u32 loss_mask);
struct GlowOfShot { u32 first_look, last_look, steps_a_look, colour, size; };   // as marks::Glow has them
u32 glow_with(CPU* c, u32 the_shot, const GlowOfShot& glow);   // it glows for as long as it is there. -> the glow, 0 none
constexpr u32 QUARTERED = 0x3F3F3F;        // for loss_mask: all that is left of a quarter of a colour

// one of the sounds of the weapon that fired a shot, where the shot is
void play_sound(u32 which, u32 the_shot);

// what TOUCH is given to hit what it finds; with anything else it finds things and does nothing to them
constexpr u32 HIT_THEM = 1;

// the bit of an end's second argument that says to free the record's place too
constexpr u32 FREE_ITS_PLACE = 1;
inline bool frees_place(u32 flags) { return (flags & FREE_ITS_PLACE) != 0; }
// what the game itself passes to end a thing for good: that bit, and one that no shot looks at
constexpr u32 END_FOR_GOOD = 3;

// ---- how a shot begins and ends (shots_life.cpp, where the four kinds that share the list are told: a shot, a blow, a blast
// that is an explosion, a puddle)
u32 take_place();                                       // a place in the list for a new one, not made yet; 0: all are in use
void give_back_place(u32 the_shot);
u32 make_and_launch(CPU* c, u32 type, u32 shooter);     // a weapon's new shot, still without a place and a direction. 0: no type, or no place
void step_every_shot(CPU* c);                           // once for every step of the rules; one that says it is over ends
// Each makes its kind in a place of the list. -> the same. battle_knows: others may watch it
u32 make(CPU* c, u32 the_shot, bool battle_knows);
u32 make_unused(CPU* c, u32 the_shot);                  // puts in order a place that no shot has used yet, as the battle is loaded
enum class BlowSort : u32 { FIRST = 1, SECOND = 2, THIRD = 3 };   // THIRD: what a unit does to a stunned one, to grab it
u32 make_blow(CPU* c, u32 blow, bool battle_knows, BlowSort sort);
u32 make_blast(CPU* c, u32 blast, bool battle_knows);
u32 make_puddle(CPU* c, u32 puddle, bool battle_knows);
// They take what their type says. Their place, their direction and an explosion's size are given to them later. shooter: 0 no one
void launch(u32 the_shot, u32 type, u32 shooter);
void launch_blast(u32 blast, u32 type, u32 shooter);
void launch_puddle(CPU* c, u32 puddle, u32 type, u32 shooter);   // with a glow that stays with it
void end(CPU* c, u32 the_shot, bool free_its_place);    // of any kind: nothing is drawn for it any more, the battle no longer knows of it
void forget(CPU* c, u32 the_shot, u32 ended);           // something it points at has ended
void forget_striker(u32 blow, u32 ended);               // the same for a blow

// ---- how it moves (shots_motion.cpp)
u32 damage(u32 the_shot);                               // that it does, 0 to 255: half as much again from an upgraded weapon
bool burn_fuse(u32 the_shot);                           // a step of its fuse. false: it is over, and the shot has the size of its explosion
void gain_speed(u32 the_shot);                          // in a step, up to its type's top speed
void lose_speed(u32 the_shot);                          // in a step, for the kind that slows down by itself
void follow_velocity(u32 the_shot);                     // its heading becomes the direction it moves in
void slow_by_drag(u32 the_shot);                        // a step of the air's drag
void stop(u32 the_shot);                                // where it is, and from there it falls
void write_angles_to_look_along(const Vector& v, u32 to);   // the two a model is turned by, s16 each: tilt, then around
void bend_path(u32 the_shot);                           // in a step, by the angle of its type
void send_off(u32 the_shot, u32 direction_at, s32 speed);
void add_push(u32 the_shot, u32 hit_place, u32 push_at);   // what it gives to the push on something it hits, whose place is at hit_place

// ---- in the air (shots_flight.cpp)
void move(CPU* c, u32 the_shot);                        // by a step
void place_body(u32 the_shot);                          // what it hits with comes to where it is
bool stay_on_map(CPU* c, u32 the_shot);                 // false: its next step led off the map, and it was stopped at the edge
void seek(CPU* c, u32 the_shot);                        // a step of one that seeks
void leave_fire(CPU* c, u32 the_shot);                  // what a ball of fire leaves behind in a step: a flame, or smoke

// ---- what it seeks, and the ground (shots_target.cpp). A thing, 0: none
u32 choose_prey(CPU* c, u32 the_shot);                  // and the shot is to hear when that ends
u32 find_prey(CPU* c, u32 the_shot);                    // the best one in its sector and those around it
u32 player_as_prey(u32 the_shot);                       // of a shot of the boss that finds nothing
void meet_ground(CPU* c, u32 the_shot);                 // what the ground does to it after its step

// ---- its step, its end, and the rays (shots_step.cpp, shots_fire.cpp, shots_ray.cpp). A step says whether it goes on
bool step(CPU* c, u32 the_shot);
void leave_weapon(CPU* c, u32 the_shot, s32 aside);     // it was made and launched, and leaves what its owner holds. aside: an angle
void burst(CPU* c, u32 the_shot);                       // the end of one that bursts into others
bool step_ray(CPU* c, u32 ray);                         // it leaps to the nearest thing it can strike
void strike_at_once(CPU* c, u32 beam);                  // as it leaves the weapon

// ---- what is touched (shots_contact.cpp). hit_them: what is found is hit, and not only looked for
bool shot_touches(CPU* c, u32 the_shot);                // one without an explosion hits it here; the others at their end
void strike(CPU* c, u32 blow, u32 striker, u32 bone_number, s16 which_move);   // a unit strikes with this bone, in this of its two moves (unit::UPPER, LEGS)
u32 blow_damage(u32 blow);                              // 0 to 255
void first_place(u32 blow);                             // its size and where it begins
void move_blow(u32 blow);                               // with the bone that strikes
bool step_blow(CPU* c, u32 blow);
bool blow_touches(CPU* c, u32 blow, bool hit_them);
bool third_blow_touches(CPU* c, u32 blow, bool hit_them);   // that touches anything, hurt or not
void step_blast(CPU* c, u32 blast);                     // its only one
void blast_touches(CPU* c, u32 blast, bool hit_them);   // an explosion or a puddle
bool step_puddle(CPU* c, u32 puddle);

}
