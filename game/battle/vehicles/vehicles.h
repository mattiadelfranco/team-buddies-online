// vehicles.h - what the rewrite's vehicles_*.cpp share (family OURS_VEHICLES, recomp/vehicles_ours.inc): what a vehicle or
// a turret does. Its fields and those of its type are in game_records.h (vehicle, vehicle_type). The unit's side of riding
// is unit_ride.cpp; which types there are is vehicle_set.cpp; the ways to call the game's routines are those of shots.h.
#pragma once
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>

namespace vehicles_ours {
using shots::call_game;
using shots::copy_place;

const u32 LIST = ra(0x8011736Cu);                // the vehicles of the battle (game_list)
const u32 RECORDS_AT = ra(0x80117EF4u);          // -> the record of the first place
const u32 BOSS_WEAPON_AT = ra(0x8011A68Cu);      // -> the weapon that BOMBER or BOSS has beside its own, 0 none

// vehicles with something of their own in the code, by their number
constexpr u32 BOMBER = 80, BOSS = 81;

// The routines each species has in its table (vehicle::routines)
enum Method : u32 {
    END = 1,                                     // (what to do besides)
    FORGET = 2,                                  // (a thing that is no more)
    KIND = 3,                                    // ThingKind
    LEAVE_BATTLE = 6,
    IS_HIT = 7,                                  // (what hits it)
    LOSES_LIFE = 9,
    USES_AMMO = 11,
    THROW = 12,                                  // a crate's, in the same place: (an angle, how fast, how fast upwards)
    HIDDEN_FROM = 12,                            // (a unit, whether only its own looks count)
    STEP = 13,                                   // -> 0: it is no more
    HARM_OF_SHOT = 13,                           // a shot's, in the same place: how much life it takes
    STEERS = 14,                                 // its controls: the pad's or the computer's
    SOUND_OF_ENGINE = 15,
    KICKS_BACK = 16,                             // its own shot pushes it
    TURN_GUN = 17,                               // turns what its gunner aims with
    BEFORE_STEPS = 18,                           // the step before all of them take one
    MOVE_WHEELS = 19,                            // what acts on them moves them
    SAY = 20,                                    // a unit's, in the same place: (a sound, how loud, where, 0 at the unit)
    FIND_TURN = 20,                              // its own place and turn, from those of its wheels
    FIND_AXES = 21,                              // the turn alone
    STAY_OFF_THINGS = 22,
    STAY_ON_GROUND = 23,
    STAY_ON_MAP = 24,
    PLACE_PARTS = 25,                            // the parts of its model that move by themselves
    TURN_RADIUS = 26                             // vehicle::turning_radius, for the computer's driver
};
inline u32 call_method(CPU* c, u32 one, Method method, u32 a1 = 0, u32 a2 = 0, u32 a3 = 0) {
    return shots::call_method(c, thing::routines(one), (shots::Method)method, one, a1, a2, a3);
}

// a position, a velocity: the two bytes after its three numbers go with them, as the game clears one
inline void clear_position(u32 at) {
    mem_write32(at, 0);
    mem_write32(at + 4, 0);
}

inline u32 record_of(u32 place) { return mem_read32(RECORDS_AT) + place * vehicle_size(); }

// The vehicles of the battle, one after the other. The next one is looked up first: this one may end meanwhile
template <class Do> void each(Do&& what) {
    for (u32 place = game_list::first(LIST); place != game_list::END;) {
        const u32 one = record_of(place);
        place = game_list::next(LIST, place);
        what(one);
    }
}

const u32 BATTLE_CLOCK = ra(0x800C048Cu);        // in steps
const u32 EFFECTS_VOLUME = ra(0x8004CF56u);      // s16, of 4096: how loud the settings want sounds

const u32 TEXTS_AT = ra(0x80046B14u);            // -> the level's texts, the address of each
const u32 HINT = ra(0x800C0498u), HINT_SINCE = ra(0x800C045Cu);   // the text at the foot of the screen, and the battle's step it came in
inline u32 text_of_level(u32 which) { return mem_read32(mem_read32(TEXTS_AT) + which); }

// ---- the game's routines that more than one file calls
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);
const u32 ROUTINE_START_SOUND = ra(0x800401ECu); // (a sound's number, a place, how loud): the sound, 0 none
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);  // (a thing): what made it invisible is over
const u32 ROUTINE_SOUND_OF_TURNING = ra(0x800F59E4u); // (a vehicle): `sound_of_turning`

u32 new_weapon(CPU* c, u32 the_vehicle, u32 number);     // one more in the battle, the vehicle's
// How each species ends: as what it is made from, whose routine is given, and then its place in the list is free again
void end_as(CPU* c, u32 its_routines, u32 routine);
// How much life a vehicle takes from what it runs into, while it says that it rams (vehicle::ramming): when it blows up, and
// where a walker sets its foot down. It never hits anything else (vehicles_step.cpp)
u32 harm_of_ramming(u32 the_vehicle);
void play_engine(CPU* c, u32 the_vehicle, s32 effort);   // its engine is heard working so hard, of 4096 (vehicles_step.cpp)

// ---- what the engine or the brake does to the wheels, from what the driver asks for and how fast it goes (vehicles_drive.cpp)
constexpr u32 SPEED_SHIFT = 6;                   // a speed is in 64ths of what the types say
inline s32 whole_speed(u32 the_vehicle) { return vehicle::driving_speed(the_vehicle) >> SPEED_SHIFT; }
s32 drive_with_no_wish(u32 the_vehicle, u32 type);   // it slows down
s32 drive_back(u32 the_vehicle, u32 type);       // it brakes, then goes backwards
void set_drive(u32 the_vehicle, s32 left, s32 right);    // of the first four wheels
s32 chord_of(CPU* c, s32 angle);                 // how far apart, of 4096, the two ends of an angle are
// How well its wheels hold when it moves aside (vehicle::grip ...)
struct Grip { s16 holds, holds_sliding, slides_from, slides_until; };
constexpr s16 NEVER_SLIDES = 10000;              // none goes aside so fast
void set_grip(u32 the_vehicle, const Grip& grip);
// An angle that goes back to 0, by so much in a step
inline s32 nearer_to_0(s32 angle, s32 by) {
    const s32 next = (s16)(angle > 0 ? angle - by : angle + by);
    return angle > 0 ? (next < 0 ? 0 : next) : (next > 0 ? 0 : next);
}

// ---- directions and a vehicle's turn (vehicles_frame.cpp)
shots::Vector to_length_one(CPU* c, u32 the_vehicle, const shots::Vector& v);    // a direction, 4096 long
void set_axes(u32 the_vehicle, const shots::Vector& across, const shots::Vector& down, const shots::Vector& ahead);

inline s32 within_16_bits(s64 number) { return (s32)std::clamp<s64>(number, -32768, 32767); }
// The direction square to two others, 4096 long as they are. The game has the console's unit make it for vehicles, which
// keeps what is too long at the most that fits; for shots it does not (shots::square)
shots::Vector square_to_both(const shots::Vector& a, const shots::Vector& b);

// What its first wheels, all but the last in its middle, have of a turn around some axes through that middle is taken from them
void take_turning(CPU* c, u32 the_vehicle, std::initializer_list<shots::Vector> axes);
void effect_over(CPU* c, u32 which, u32 place);  // dust and the like, a little over a place
// how far its wheels may go on the map
struct Edges { s32 least_x, most_x, least_z, most_z; };
Edges edges_for_wheels();

// ---- the legs of a walker and of the boss (vehicles_legs.cpp): a move at a time, and one over it for the leg that kicks
// how a move goes on: through its frames or back through them, and at the end over again or to standing still
enum Direction : u32 { BACKWARDS = 0, FORWARDS = 1 };
enum AtTheEnd : u32 { STANDS_AGAIN = 0, GOES_ON = 1 };
struct Legs {                                    // where the record has what walker:: says of each
    Fields<u32> moves;
    Fields<u16> frame;
    Fields<u32> goes_on, forwards;
    Field<u16> driven_steps, faced_at_brake;

    void begin(u32 the_vehicle, walker::Part part, u32 move, AtTheEnd at_the_end, Direction direction) const;
    void step(u32 the_vehicle, walker::Part part) const;     // a frame on
    bool is_at_end(u32 the_vehicle, walker::Part part) const;
    void sound_of_steps(CPU* c, u32 the_vehicle) const;
    void move_as_driven(u32 the_vehicle) const;              // as its driver's wishes have it: it gets up and walks
    void crouch(u32 the_vehicle) const;                      // with no driver, by getting up backwards
private:
    void walk(u32 the_vehicle) const;
};
constexpr Legs LEGS_OF_WALKER{walker::moves, walker::frame, walker::goes_on, walker::forwards, walker::driven_steps, walker::faced_at_brake};
constexpr Legs LEGS_OF_BOSS{boss::moves, boss::frame, boss::goes_on, boss::forwards, boss::driven_steps, boss::faced_at_brake};

// a body that is a ball or a pillar
inline void make_round(u32 body, u32 shape, u16 radius) {
    body::shape.set(body, shape);
    body::radius.set(body, radius);
    body::radius_squared.set(body, (u32)radius * radius);
}

// which seat of a vehicle a unit has, NO_SEAT none
constexpr s32 NO_SEAT = -1;
s32 seat_of(u32 the_vehicle, u32 the_unit);
}
