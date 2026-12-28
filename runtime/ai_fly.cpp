// ai_fly.cpp - how the computer flies a plane or a helicopter (ai.h). The stick to the sides leans it into a turn, and back
// takes it up. A plane never stops: a place inside the circle it turns in it has to leave behind first.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 ANGLE_OF = ra(0x80022E5Cu);           // x, z: the angle of that direction
}

constexpr u32 TURN_SHIFT = 5;                       // vehicle::turns is in 32nds
constexpr u32 ONE_SHIFT = 12;                       // a direction is 4096 long

void lean(u32 buddy, bool to_the_right) { unit::pad_x.set(buddy, to_the_right ? FULL : -FULL); }

// How much its heading changes in a step
s32 turning_now(u32 its_vehicle) { return vehicle::turns(its_vehicle) >> TURN_SHIFT; }

// Up is negative: seven eighths of the height it is to keep
bool is_too_low(u32 its_vehicle) {
    const s32 height = vehicle_type::cruising_height(vehicle::type(its_vehicle));
    return (height >> 3) - height < thing::y(its_vehicle);
}

// ------------------------------------------------------------------ a plane
// One of the planes stays low, and goes up a little further once it has an enemy
bool has_to_climb(u32 its_vehicle, u32 enemy) {
    const u32 LOW_PLANE = 74;                       // its row in the game's table of vehicles
    const s32 LOWEST = 768, LOWEST_IN_A_FIGHT = 1536;
    if (vehicle_type::number(vehicle::type(its_vehicle)) != LOW_PLANE) return is_too_low(its_vehicle);
    const s32 height = -thing::y(its_vehicle);
    return height < LOWEST || (enemy && height < LOWEST_IN_A_FIGHT);
}

// On the ground it gathers speed, with the nose up; when it does not come off it lets the gas go now and then
void take_off(u32 buddy, u32 its_vehicle) {
    const u32 ROUND = 128, WITH_GAS = 61;           // steps
    const u32 on_the_ground = vehicle::grounded_steps(its_vehicle);
    const bool rolls = on_the_ground >= 2;
    if (rolls) push_back(buddy);
    if (!rolls || on_the_ground % ROUND < WITH_GAS) hold_gas(buddy);
}

// Whether a place is in the circle it would fly if it turned to that side from now on. The game's fault: it takes the way to
// the middle of the circle in plain 16 bits on a big map too.
bool is_in_its_circle(u32 its_vehicle, bool to_the_right, u32 place) {
    const Flat ahead = direction_at(vehicle::heading(its_vehicle));
    const Flat aside = {ahead.z, (s16)-ahead.x};
    const s32 radius = vehicle::turning_radius(its_vehicle);
    const s32 to_middle = to_the_right ? radius : -radius;
    const Flat middle = {thing::x(its_vehicle) + (product(aside.x, to_middle) >> ONE_SHIFT),
                         thing::z(its_vehicle) + (product(aside.z, to_middle) >> ONE_SHIFT)};
    const Flat way = way_between_on_a_small_map(flat_at(place), middle);
    return (u32)dot(way, way) < (u32)product(radius, radius);
}

// Leans into the turn, the less the nearer it is to looking there
void turn_plane(u32 buddy, u32 its_vehicle, Shares way) {
    const s32 FAR_OFF = 4000, ALMOST = 4080;        // of WHOLE
    const s32 LEAN_LEFT_OVER = 32;
    const s32 roll = vehicle::roll(its_vehicle);
    const s32 turning = turning_now(its_vehicle);
    const bool to_the_right = way.aside > 0;
    if (way.ahead < FAR_OFF) {
        const s32 wanted = 3 * way.aside;
        if (to_the_right ? roll < wanted : roll > wanted) lean(buddy, to_the_right);
    } else if (way.ahead < ALMOST) {
        lean(buddy, to_the_right ? roll + turning <= LEAN_LEFT_OVER : roll + turning < -LEAN_LEFT_OVER);
    } else if (roll > 0) {
        lean(buddy, roll <= -turning);
    } else if (roll < 0) {
        lean(buddy, roll < -turning);
    }
}

void fly_plane(const Job& job, u32 its_vehicle, Flat way, u32 place) {
    take_off(job.buddy, its_vehicle);
    if (has_to_climb(its_vehicle, job.enemy)) push_back(job.buddy);
    const Shares shares = shares_of(job.c, its_vehicle, way);
    const bool to_the_right = shares.aside > 0;
    if (is_in_its_circle(its_vehicle, to_the_right, place)) lean(job.buddy, !to_the_right);
    else turn_plane(job.buddy, its_vehicle, shares);
}

// ------------------------------------------------------------------ a helicopter
// GAME 800DE0EC: off the ground, then up, and only then it turns and goes there
void fly_helicopter(const Job& job, u32 its_vehicle, Flat way) {
    const s32 LEVEL = 0;
    if (vehicle::wheels_down(its_vehicle)) {
        unit::buttons_held.set(job.buddy, unit::GAS_BUTTON);
    } else if (is_too_low(its_vehicle)) {
        unit::buttons_held.set(job.buddy, unit::CLIMB_BUTTON);
        unit::pad_z.set(job.buddy, FULL);
    } else {
        const u32 angle = call(job.c, routine::ANGLE_OF, (u32)way.x, (u32)way.z);
        if (turn_to_angle(job.buddy, its_vehicle, (s32)angle, LEVEL)) unit::buttons_held.set(job.buddy, unit::GAS_BUTTON);
    }
}

} // namespace

// GAME 800DE1CC: turns a helicopter to an angle, and its nose to `pitch` when that is not 0. It has turned as soon as it
// looks no more than a little to one side of it; on the other side the game does not count it.
bool turn_to_angle(u32 buddy, u32 its_vehicle, s32 angle, s32 pitch) {
    const u32 ANGLES = 4096, HALF_TURN = ANGLES / 2, A_LITTLE = 128;
    const s32 LEVEL_ENOUGH = 100;
    const s32 wanted = (s16)(angle - HALF_TURN);
    const s32 now = (s16)(vehicle::heading(its_vehicle) - HALF_TURN);
    const s32 off = (s16)(wanted - now);
    const s32 goes_on_turning = 3 * turning_now(its_vehicle);
    if (off > 0) {
        if (goes_on_turning < off) lean(buddy, true);
    } else {
        if (off < goes_on_turning) lean(buddy, false);
    }
    if (pitch) {
        const s32 nose = -(vehicle::pitch(its_vehicle) + pitch);
        if (nose > LEVEL_ENOUGH) push_back(buddy);
        if (nose < -LEVEL_ENOUGH) unit::pad_z.set(buddy, FULL);
    }
    return (u32)off % ANGLES < A_LITTLE;
}

// GAME 800DDBB8, 800DDC28 and 800DDCC8
void fly_to(const Job& job, u32 place) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    const Flat way = way_between(flat_at(place_of(job.buddy)), flat_at(place));
    release_pad(job.of_mind);
    switch (vehicle::species(its_vehicle)) {
    case vehicle::SAUCER: return drive_along(job, way);
    case vehicle::HELICOPTER: case vehicle::HELICOPTER_TOO: return fly_helicopter(job, its_vehicle, way);
    default: return fly_plane(job, its_vehicle, way, place);
    }
}

// GAME 800DDABC: up and round, or round a thing
void fly_round(const Job& job, u32 what) {
    const u32 its_vehicle = unit::vehicle(job.buddy);
    release_pad(job.of_mind);
    bool to_the_right = true;
    if (what) {
        const Flat way = way_between(flat_at(place_of(its_vehicle)), flat_at(place_of(what)));
        const s32 up = (s16)map_sub16((u32)thing::y(what), (u32)thing::y(its_vehicle));
        to_the_right = shares_of(job.c, its_vehicle, way, up).aside >= 0;
    }
    lean(job.buddy, to_the_right);
    push_back(job.buddy);
}

} // namespace ai
