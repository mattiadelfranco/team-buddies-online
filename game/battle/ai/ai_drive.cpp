// ai_drive.cpp - how the computer drives a vehicle on the ground (ai.h). Its driver has the same pad as on foot: a button for
// the gas, the stick to the sides to steer, and back to brake and then to go back.
//
// At every thought the way it wants to go is compared with where the vehicle goes now: how much of it is ahead and how
// much to the side. What is pressed for that depends on how the vehicle moves (vehicle::species).
#include "ai.h"
#include "game/battle/buddies/units.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 SQUARE_ROOT = ra(0x80023180u);
}

constexpr s32 ALL_BUT_AHEAD = 4000;                 // of WHOLE: from that on it goes there

void steer(u32 buddy, bool to_the_right) { unit::pad_x.set(buddy, to_the_right ? FULL : -FULL); }

// ------------------------------------------------------------------ each its own way
// One with tracks turns where it stands, and goes on only once it looks there
void steer_tracks(const Job& job, u32 its_vehicle, Shares way) {
    const s32 HARDLY_ASIDE = 82;
    const s32 two_steps = 2 * vehicle_type::steering(vehicle::type(its_vehicle));
    if (way.ahead >= WHOLE - two_steps) hold_gas(job.buddy);
    if (way.aside > HARDLY_ASIDE) steer(job.buddy, true);
    if (way.aside < -HARDLY_ASIDE) steer(job.buddy, false);
}

// GAME 800DC55C: one with wheels turns only while it goes, and going back it turns the other way
void turn_wheels(const Job& job, u32 its_vehicle, Shares way) {
    const s32 AS_GOOD_AS_AHEAD = 4080;
    if (next_step_within(job.of_mind, AT_THE_STEP)) return;
    const bool goes_on = unit::buttons_held(job.buddy) != 0;
    const bool goes_back = unit::pad_z(job.buddy) != 0;
    const bool to_the_right = way.aside > 0 ? goes_on : way.aside < 0 && goes_back;
    if (way.ahead < ALL_BUT_AHEAD) return steer(job.buddy, to_the_right);
    if (way.ahead >= AS_GOOD_AS_AHEAD) return;

    // almost there: no more than two steps of the wheels
    const s32 two_steps = 2 * vehicle_type::steering(vehicle::type(its_vehicle));
    const s32 turned = (s16)vehicle::front_turned(its_vehicle);
    const bool is_enough = to_the_right ? turned > two_steps : turned < -two_steps;
    if (!is_enough) steer(job.buddy, to_the_right);
}

// A place inside the circle it turns in can't be reached by turning: it goes back first
void steer_wheels(const Job& job, u32 its_vehicle, Shares way) {
    const u32 A_LITTLE_MORE = 256;
    const Flat step = way_between(flat_at(place_of(its_vehicle)), flat_at(path_next(job.of_mind)));
    const u32 radius = vehicle::turning_radius(its_vehicle);
    const u32 circle = radius * radius + (pace_of(its_vehicle) < 0 ? A_LITTLE_MORE : 0);
    if (circle < (u32)dot(step, step) || way.ahead > ALL_BUT_AHEAD) hold_gas(job.buddy);
    else push_back(job.buddy);
    turn_wheels(job, its_vehicle, way);
}

// GAME 800DC674: one that turns on the spot goes on turning for a while: it steers against that in time
void steer_spinning(const Job& job, u32 its_vehicle, Shares way) {
    const s32 gained = vehicle_type::hover_turning(vehicle::type(its_vehicle));
    const s32 spin = hovering::turns_by(its_vehicle);
    // a vehicle of a player's own may gain none: the console divides by 0 without a word, and this is what it gives then
    const s32 BY_ZERO = -1;
    const s32 still_turns = gained ? spin * (spin > 0 ? spin - gained : spin + gained) / (2 * gained) : BY_ZERO;
    bool to_the_right = way.aside > 0;
    const bool turns_there = to_the_right ? spin >= 0 : spin <= 0;
    if ((WHOLE - way.ahead) / 4 < still_turns && turns_there) to_the_right = !to_the_right;
    steer(job.buddy, to_the_right);
    if (way.ahead > ALL_BUT_AHEAD) hold_gas(job.buddy);
    else unit::buttons_held.set(job.buddy, 0);
}

// ------------------------------------------------------------------ to stop somewhere
// How far it still goes when it brakes now
s32 braking_distance(u32 its_vehicle) {
    const s32 WITHOUT_BRAKES = 384;
    const u32 PACE_SHIFT = 6;                       // a pace is in units, what the brakes take from it in 64ths
    const s32 brakes = vehicle_type::braking(vehicle::type(its_vehicle));
    if (brakes <= 0) return WITHOUT_BRAKES;
    const s32 pace = pace_of(its_vehicle) << PACE_SHIFT;
    return (product(pace, pace + brakes) / (2 * brakes)) >> PACE_SHIFT;
}

// GAME 800DBFB0: drives along a way and stops at the next place of its path. Its goal waits for the one that makes it stop.
void drive_and_stop(const Job& job, Flat way, bool at_once) {
    const u32 STOP = 639;
    const u32 its_vehicle = unit::vehicle(job.buddy);
    drive_along(job, way);
    const s32 pace = pace_of(its_vehicle);
    if (pace <= 0) return;
    const s32 braking = braking_distance(its_vehicle);
    const Flat step = way_between(flat_at(place_of(job.buddy)), flat_at(path_next(job.of_mind)));
    const u32 distance = call(job.c, routine::SQUARE_ROOT, (u32)dot(step, step));
    if (at_once || distance < (u32)(braking + pace)) {
        let_go_of_gas(job.buddy);
        push_back(job.buddy);
        if (at_once) return;
        goal_make(job.c, job.of_goal, STOP);
        goal_to_start_again(job.of_goal);
    } else if (distance < (u32)(braking + braking / 2)) {
        let_go_of_gas(job.buddy);
    }
}

// GAME: ENG 8007B834. Makes a way WHOLE long, in the same direction; one that goes nowhere stays as it is
void make_whole(CPU* c, u32 way_at) {
    const Space way = {position::x(way_at), position::y(way_at), position::z(way_at)};
    const InverseRoot root = inverse_root(c, length_squared(way));
    position::x.set(way_at, (s16)root.of(way.x));
    position::y.set(way_at, (s16)root.of(way.y));
    position::z.set(way_at, (s16)root.of(way.z));
}

// Writes the direction of a way, WHOLE long
void write_whole(CPU* c, u32 to, Flat way, s32 up) {
    write_place(to, way.x, up, way.z);
    make_whole(c, to);
}

Flat way_to(const Job& job, u32 what) { return way_between(flat_at(place_of(job.buddy)), flat_at(place_of(what))); }

// Moves to and fro until it looks somewhere else: for as many thoughts on as back
bool is_going_on(u32 of_goal) {
    const u32 THOUGHTS_EACH = 32;
    return (u16)goal::time(of_goal) / THOUGHTS_EACH % 2 == 1;
}

void rock(const Job& job, u32 its_vehicle) {
    const s32 SLOWLY = 10;
    const s32 pace = pace_of(its_vehicle);
    if (is_going_on(job.of_goal)) {
        if (pace <= SLOWLY) hold_gas(job.buddy);
    } else {
        if (pace >= -SLOWLY) push_back(job.buddy);
    }
}

} // namespace

// ------------------------------------------------------------------ what the other files ask for
Flat made_whole(CPU* c, Flat way) {
    const s32 LEVEL = 0;
    const StackRoom direction(c, position::SIZE);
    write_whole(c, direction.address(), way, LEVEL);
    return flat_at(direction.address());
}

Shares shares_of(CPU* c, u32 its_vehicle, Flat way, s32 up) {
    const StackRoom room(c, position::SIZE);
    const u32 direction = room.address();
    write_whole(c, direction, way, up);
    return {share_aside(its_vehicle, direction), share_ahead(its_vehicle, direction)};
}

Flat way_to_step(u32 of_mind) { return way_between(flat_at(place_of(mind::unit(of_mind))), flat_at(path_next(of_mind))); }

void hold_gas(u32 buddy) { press(buddy, unit::GAS_BUTTON); }
void let_go_of_gas(u32 buddy) { unit::buttons_held.set(buddy, unit::buttons_held(buddy) & ~unit::GAS_BUTTON); }
void push_back(u32 buddy) { unit::pad_z.set(buddy, -FULL); }

// GAME 800DC2F0. What flies is not for this, but for a saucer.
void drive_along(const Job& job, Flat way) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    release_pad(job.of_mind);
    const Shares shares = shares_of(job.c, its_vehicle, way);
    switch (vehicle_type::species(vehicle::type(its_vehicle))) {
    case vehicle::TRACKS: return steer_tracks(job, its_vehicle, shares);
    case vehicle::FOUR_WHEELS: case vehicle::TWO_WHEELS: return steer_wheels(job, its_vehicle, shares);
    case vehicle::WALKER: case vehicle::HOVERCRAFT: case vehicle::SAUCER: case vehicle::BOSS:
        return steer_spinning(job, its_vehicle, shares);
    }
}

// GAME 800DC254
void drive_to_step(const Job& job) { drive_along(job, way_to_step(job.of_mind)); }

// GAME 800DC1E4
void drive_to(const Job& job, u32 what) { drive_along(job, way_to(job, what)); }

// GAME 800DBE48
void drive_and_stop_at_step(const Job& job, bool at_once) { drive_and_stop(job, way_to_step(job.of_mind), at_once); }

// GAME 800DBEF0: the thing's place is on its path for as long as this takes
void drive_and_stop_by(const Job& job, u32 what, bool at_once) {
    path_add(job.of_mind, place_of(what));
    drive_and_stop(job, way_to(job, what), at_once);
    const StackRoom taken(job.c, position::SIZE);
    path_take(job.of_mind, taken.address());
}

// Turns to look along a way and stays where it is, more or less. One with wheels has to rock to and fro for that; one that
// can't turn at all, like a turret, does as much, always to the right.
void turn_on_the_spot(const Job& job, Flat way) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    release_pad(job.of_mind);
    switch (vehicle::species(its_vehicle)) {
    case vehicle::TRACKS: case vehicle::WALKER: case vehicle::HOVERCRAFT: case vehicle::SAUCER: case vehicle::BOSS:
        drive_along(job, way);
        unit::buttons_held.set(job.buddy, 0);
        return;
    case vehicle::FOUR_WHEELS: case vehicle::TWO_WHEELS:
        rock(job, its_vehicle);
        return steer(job.buddy, is_going_on(job.of_goal));
    default:
        rock(job, its_vehicle);
        return steer(job.buddy, true);
    }
}

// GAME 800DCF5C, 800DD084 and 800DCFB4: as well as it can: it turns by so much in a step
bool points_to(const Job& job, u32 place) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    const u32 its_type = vehicle::type(its_vehicle);
    const s32 spin = vehicle_type::hover_most_turn(its_type);
    const s32 steering = vehicle_type::steering(its_type);
    const s32 a_step = spin < steering ? steering : spin;
    const Shares way = shares_of(job.c, its_vehicle, way_between(flat_at(place_of(its_vehicle)), flat_at(place)));
    return way.ahead > WHOLE - a_step;
}

} // namespace ai

// ------------------------------------------------------------------ in the game's place (recomp/ai.inc)
void ai_make_whole(CPU* c) { ai::make_whole(c, c->r[4]); }
