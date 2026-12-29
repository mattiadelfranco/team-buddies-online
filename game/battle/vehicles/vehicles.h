// vehicles.h - what the rewrite's vehicles_*.cpp share (family OURS_VEHICLES, recomp/vehicles_ours.inc): what a vehicle or
// a turret does. Its fields and those of its type are in game_records.h (vehicle, vehicle_type). The unit's side of riding
// is unit_ride.cpp; which types there are is vehicle_set.cpp.
#pragma once
#include "game/recompiled/region.h"
#include "game/battle/physics/physics.h"
#include "game/battle/weapons/shots.h"
#include "vehicle_routines.h"
#include <algorithm>

namespace vehicles_ours {
using shots::copy_place;
using shots::vector_of;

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

u32 new_weapon(CPU* c, u32 the_vehicle, u32 number);     // one more in the battle, the vehicle's
// How each species ends: as what it is made from, and then its place in the list is free again
using End = void (*)(CPU* c, u32 the_vehicle, bool free_its_place);
void end_as(CPU* c, u32 the_vehicle, u32 its_routines, End end_of_base, bool free_its_place);
// How much life a vehicle takes from what it runs into, while it says that it rams (vehicle::ramming): when it blows up, and
// where a walker sets its foot down. It never hits anything else (vehicles_step.cpp)
u32 harm_of_ramming(u32 the_vehicle);
void play_engine(u32 the_vehicle, s32 effort);   // its engine is heard working so hard, of 4096 (vehicles_step.cpp)

// ---- what the engine or the brake does to the wheels, from what the driver asks for and how fast it goes (vehicles_drive.cpp)
constexpr u32 SPEED_SHIFT = 6;                   // a speed is in 64ths of what the types say
inline s32 whole_speed(u32 the_vehicle) { return vehicle::driving_speed(the_vehicle) >> SPEED_SHIFT; }
s32 drive_with_no_wish(u32 the_vehicle, u32 type);   // it slows down
s32 drive_back(u32 the_vehicle, u32 type);       // it brakes, then goes backwards
void set_drive(u32 the_vehicle, s32 left, s32 right);    // of the first four wheels
s32 chord_of(s32 angle);                 // how far apart, of 4096, the two ends of an angle are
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
shots::Vector to_length_one(const shots::Vector& v);    // a direction, 4096 long
void set_axes(u32 the_vehicle, const shots::Vector& across, const shots::Vector& down, const shots::Vector& ahead);

inline s32 within_16_bits(s64 number) { return (s32)std::clamp<s64>(number, -32768, 32767); }
// The direction square to two others, 4096 long as they are. The game has the console's unit make it for vehicles, which
// keeps what is too long at the most that fits; for shots it does not (shots::square)
shots::Vector square_to_both(const shots::Vector& a, const shots::Vector& b);

// What its first wheels, all but the last in its middle, have of a turn around some axes through that middle is taken from them
void take_turning(u32 the_vehicle, std::initializer_list<shots::Vector> axes);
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
    void sound_of_steps(u32 the_vehicle) const;
    void move_as_driven(u32 the_vehicle) const;              // as its driver's wishes have it: it gets up and walks
    void crouch(u32 the_vehicle) const;                      // with no driver, by getting up backwards
private:
    void walk(u32 the_vehicle) const;
};
constexpr Legs LEGS_OF_WALKER{walker::moves, walker::frame, walker::goes_on, walker::forwards, walker::driven_steps, walker::faced_at_brake};
constexpr Legs LEGS_OF_BOSS{boss::moves, boss::frame, boss::goes_on, boss::forwards, boss::driven_steps, boss::faced_at_brake};

// a body that is a ball or a pillar
// as `box` of its type has it: how wide, high and long
inline void give_box(u32 body, const shots::Vector& sides) { physics::set_box(body, (u16)sides.x, (u16)sides.y, (u16)sides.z); }
inline void make_round(u32 body, u32 shape, u16 radius) {
    body::shape.set(body, shape);
    body::radius.set(body, radius);
    body::radius_squared.set(body, (u32)radius * radius);
}

// which seat of a vehicle a unit has, NO_SEAT none
constexpr s32 NO_SEAT = -1;
s32 seat_of(u32 the_vehicle, u32 the_unit);

// ================================================================ what is done with a vehicle
// `end` and `make` of a species do first what those of the one it is made from do. A function with a CPU* still calls a routine
// of the game by its address: a species' own (call_own), or one of a part that has no functions yet. In the
// files a comment that begins with a word in capitals names the Method that the function is for some species.

// ---- how one begins and ends, and what is asked of them (vehicles_life.cpp)
u32 take_place();                                       // for a new one. -> its record, 0 when the battle is full
void give_back_place(u32 the_vehicle);
u32 create(CPU* c, u32 number, u32 place);              // the vehicle of that number, at a place: 0 when there is no room or its model is not loaded
u32 make(CPU* c, u32 the_vehicle, u32 number, u32 place);   // what all begin with. -> the same record, as for each species below
void end(CPU* c, u32 the_vehicle, bool free_its_place);
void forget(CPU* c, u32 the_vehicle, u32 gone);         // something is no more, perhaps one of its riders
void step_every_vehicle(CPU* c);
u32 nearest(u32 place, u32 but);                        // -> 0 none. but: one that does not count, 0 all do
u32 nearest_of_species(u32 place, u32 species, u32 but, bool manned_too);   // that someone could get into. species: a bit each
bool is_there_one(u32 number);                          // of the vehicles of that number in the battle
s32 which_crate(u32 the_vehicle, u32 crate);            // of those it carries, -1 none
u32 taken_seats(u32 the_vehicle);
u32 empty_seats(u32 the_vehicle);
bool hidden_from(u32 the_vehicle, u32 who, bool only_looks);   // who: a unit, 0 anyone. only_looks: whatever it carries
u32 friction(u32 the_vehicle);                          // how much of its speed is left after a step on the ground, of 4096

// ---- who and what is on board (vehicles_seats.cpp)
void seat_taken(u32 the_vehicle, u32 rider, u32 seat);
void seat_left(CPU* c, u32 the_vehicle, u32 rider);
void place_seats(u32 the_vehicle);                      // where they are in the world, and what else moves along with it
void place_riders(u32 the_vehicle);                     // and everyone in them, looking where they aim
s32 half_round(s32 angle);                              // the same, from half a round to the left (below 0) to half a round to the right
bool can_look(u32 the_vehicle, s32 to, u32 seat);       // whether that seat lets who is in it look at an angle
bool pick_up(CPU* c, u32 the_vehicle, u32 one);         // a crate, 0 none. -> it has it now
void drop_crates(u32 the_vehicle);

// ---- its guns and its sounds (vehicles_guns.cpp)
void step_gun(u32 the_vehicle);
void begin_to_shoot(CPU* c, u32 the_vehicle, u32 who);  // who: only its gunner is heard
void stop_shooting(u32 the_vehicle, u32 who);
void step_weapons(CPU* c, u32 the_vehicle);
void step_sounds(CPU* c, u32 the_vehicle);
void sound_of_turning(u32 the_vehicle);                 // something turns its gun

// ---- a step of any of them, a hit, and how one blows up (vehicles_step.cpp)
bool step(CPU* c, u32 the_vehicle);                     // -> false: it has blown up
void blow_up(CPU* c, u32 the_vehicle);
void smoke(CPU* c, u32 the_vehicle);
void is_hit(CPU* c, u32 the_vehicle, u32 what);
void sound_of_engine(u32 the_vehicle);

// ---- one that moves (vehicles_wheels.cpp)
u32 make_moving(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_moving(CPU* c, u32 the_vehicle, bool free_its_place);
void face(u32 the_vehicle, u16 angle);                  // it stands turned that way from the beginning, its wheels too
bool step_moving(CPU* c, u32 the_vehicle);              // -> false: it is no more
void turn_gun(u32 the_vehicle);
void before_steps(u32 the_vehicle);
void move_wheels(CPU* c, u32 the_vehicle);
void stay_on_ground(u32 the_vehicle);

// ---- where it is and how it is turned, from its wheels (vehicles_frame.cpp)
void find_turn(CPU* c, u32 the_vehicle);
void find_axes(u32 the_vehicle);
void find_axes_of_walker(u32 the_vehicle);
void angles_of_turn(u32 matrix, u32 angles);            // the three angles that make a rotation, written there
shots::Vector middle_of_front(u32 the_vehicle);   // half way between its two front wheels
void untangle(u32 the_vehicle);
void push_all(u32 the_vehicle, const shots::Vector& push, const shots::Vector& from);   // from: the way from its middle to where
void kick_back(u32 the_vehicle);
void stay_on_map(CPU* c, u32 the_vehicle);
void trail_of_wheels(CPU* c, u32 the_vehicle);
void count_steep_wheels(u32 the_vehicle, u32 one_side, u32 other_side, u32 front, u32 back);   // where to count each, a byte
void fall_asleep(u32 the_vehicle);
void stay_off_things(CPU* c, u32 the_vehicle);          // vehicles_touch.cpp

// ---- those that drive: on four wheels, on two, on tracks (vehicles_drive.cpp)
u32 make_four_wheels(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_four_wheels(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_four_wheels(u32 the_vehicle);
void turn_radius_of_wheels(u32 the_vehicle);
u32 make_two_wheels(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_two_wheels(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_two_wheels(u32 the_vehicle);
void find_axes_of_two_wheels(u32 the_vehicle);
u32 make_tracked(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_tracked(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_tracks(u32 the_vehicle);
void turn_radius_of_tracks(u32 the_vehicle);
void sound_of_tracks(u32 the_vehicle);

// ---- those that glide: hovercraft and saucers (vehicles_hover.cpp)
u32 make_hover(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_hover(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_hover(u32 the_vehicle);
void stop_turning(u32 the_vehicle);
u32 make_saucer(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_saucer(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_saucer(u32 the_vehicle);
void float_over_ground(u32 the_vehicle);

// ---- those that fly: aeroplanes and helicopters (vehicles_flight.cpp)
u32 make_aeroplane(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_aeroplane(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_aeroplane(u32 the_vehicle);
void fly_aeroplane(u32 the_vehicle);
void move_parts_of_aeroplane(u32 the_vehicle);
void come_back(u32 the_vehicle);                        // from beyond the edge of the map
u32 make_helicopter(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_helicopter(CPU* c, u32 the_vehicle, bool free_its_place);
void steer_helicopter(u32 the_vehicle);
void fly_helicopter(u32 the_vehicle);
void move_parts_of_helicopter(u32 the_vehicle);
void come_back_slowly(u32 the_vehicle);
void stop_turning_in_air(u32 the_vehicle);
void look_for_edge(CPU* c, u32 the_vehicle);
void turn_radius_in_air(u32 the_vehicle);

// ---- the walker (vehicles_walker.cpp)
u32 make_walker(CPU* c, u32 the_vehicle, u32 number, u32 place);
void end_walker(CPU* c, u32 the_vehicle, bool free_its_place);
void move_legs(CPU* c, u32 the_vehicle);
void step_moves(CPU* c, u32 the_vehicle);
void step_kick(CPU* c, u32 the_vehicle);

// ---- the boss (vehicles_boss.cpp)
u32 make_boss(CPU* c, u32 the_boss, u32 number, u32 place);
void end_boss(CPU* c, u32 the_boss, bool free_its_place);
void boss_forgets(CPU* c, u32 the_boss, u32 gone);
bool step_boss(CPU* c, u32 the_boss);                   // -> false: it is no more
void mend(CPU* c, u32 the_boss);
bool crew_gets_in(CPU* c, u32 the_boss);                // -> all of them are in it
void throw_crew_out(CPU* c, u32 the_boss);
void fling_crew(u32 the_boss);
void leap(u32 the_boss, u32 to);                        // to a place
void leap_at_unit(u32 the_boss, u32 prey);
void step_leap(u32 the_boss);
void throw_caught(CPU* c, u32 the_boss);
void move_legs_of_boss(CPU* c, u32 the_boss);
void step_legs_of_boss(CPU* c, u32 the_boss);
void announce();                                        // that it wants its crew
u32 who_tells(CPU* c);                                  // -> the Buddy that says what is to be said of it, 0 none
void tell_of_boss(CPU* c, s32 words);                   // a sound's number

// ---- turrets (vehicles_turret.cpp)
u32 make_turret(CPU* c, u32 the_turret, u32 number, u32 place);
void end_turret(CPU* c, u32 the_turret, bool free_its_place);
void turret_forgets(CPU* c, u32 the_turret, u32 gone);
void turret_is_hit(CPU* c, u32 the_turret, u32 what);
u32 nearest_enemy(CPU* c, u32 the_turret, u32 its_team);   // its_team: 0 none, everyone is its enemy. -> 0 no one
bool step_turret(CPU* c, u32 the_turret);               // -> false: it has blown up
void steer_turret(CPU* c, u32 the_turret);
}
