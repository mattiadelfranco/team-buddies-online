// unit_step.cpp - the rewrite's units family: the step of a unit on foot (units.cpp says how a unit moves). Once for
// every step of the rules it turns the unit, works out its speed from its legs, the ground and what others did to it,
// and moves it. Its height is not touched here: the unit's round does that after the step.
#include "game_records.h"
#include "units.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the game's numbers
constexpr s32 MOST_SPEED_UP_OR_DOWN = 12800;
constexpr u32 LEAVES_THE_SLOPE = 4020 * 4020;        // squares of speeds: a unit that slides faster takes off
constexpr u32 MOST_SLIDING = 4000 * 4000;            // the most it slides at, and what it is brought back to
constexpr u32 MOST_OVER_GROUND = 20000 * 20000;      // the same for any other
constexpr s32 KEPT_SLIDING = 125, KEPT_OVER_GROUND = 625; // those two speeds as a share of 128 of a direction of length 4096
constexpr s32 WHOLE = 4096;                          // a share: all of it

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_INVERSE_ROOT = ra(0x80022BACu);    // (n, -> factor, -> shift) -> -1 if n is 0; 4096 / root of n = factor >> shift
const u32 ROUTINE_NEW_EDGE_GLOW = ra(0x800843E4u);   // () -> a free place for the glow, 0 none
const u32 ROUTINE_SHOW_EDGE_GLOW = ra(0x80087264u);  // (the place, x, y, z, its size)
constexpr u32 EDGE_GLOW_SIZE = 1024;
const u32 MAP_LEAST = ra(0x80119BF8u), MAP_MOST = MAP_LEAST + 8; // the battlefield's first and last place: x, y, z, 16 bits each
constexpr Field<s16> PLACE_X{0}, PLACE_Z{4};

// ---------------------------------------------------------------- small helpers
// The game keeps a place or a speed in four 16-bit numbers, the last unused, and clears them two at a time
void clear_vector(u32 vector) {
    mem_write32(vector, 0);
    mem_write32(vector + 4, 0);
}

s32 magnitude(s32 value) { return value < 0 ? -value : value; }

Flat speed_of(u32 buddy) { return {unit::speed_x(buddy), unit::speed_z(buddy)}; }

void set_speed(u32 buddy, Flat speed) {
    unit::speed_x.set(buddy, (s16)speed.x);
    unit::speed_z.set(buddy, (s16)speed.z);
}

// The same direction with a length of 4096
Flat direction_of(CPU* c, Flat way) {
    constexpr u32 ROOM = 8;                          // on the stack, for the two answers
    c->r[29] -= ROOM;
    const u32 factor_at = c->r[29], shift_at = factor_at + 4;
    c->r[6] = shift_at;
    const s32 found = (s32)call_game(c, ROUTINE_INVERSE_ROOT, (u32)dot(way, way), factor_at);
    const s32 factor = (s32)mem_read32(factor_at);
    const u32 shift = mem_read32(shift_at) & 31;
    c->r[29] += ROOM;
    if (found < 0) return {0, 0};
    return {product(way.x, factor) >> shift, product(way.z, factor) >> shift};
}

bool leaves_ground(u32 buddy) { return unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED); }

void take_off(u32 buddy) { unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::IN_AIR | unit::JUMPED); }

// ---------------------------------------------------------------- the parts of a step
void turn(u32 buddy) {
    const s32 most = unit_type::turn(unit::type(buddy));
    unit::facing.set(buddy, (s16)turn_towards(unit::facing(buddy), unit::facing_wanted(buddy), most));
}

// What was thrown at a unit counts for nothing on one that is planted, for a quarter on one that is launched
void weaken_throw(u32 buddy) {
    if (unit::body_flags(buddy) & unit::PLANTED) {
        clear_vector(unit::thrown_x.at(buddy));
        clear_vector(unit::speed_x.at(buddy));
    }
    if (unit::body_flags(buddy) & unit::LAUNCHED) {
        unit::thrown_x.set(buddy, (s16)unit::thrown_x(buddy) >> 2);
        unit::thrown_y.set(buddy, (s16)unit::thrown_y(buddy) >> 2);
        unit::thrown_z.set(buddy, (s16)unit::thrown_z(buddy) >> 2);
    }
}

// Up is negative: a unit that is on its way up has left the ground
void throw_up(u32 buddy) {
    unit::speed_y.set(buddy, (s16)(unit::speed_y(buddy) + unit::thrown_y(buddy)));
    if (unit::speed_y(buddy) < 0) take_off(buddy);
}

void find_footing(CPU* c, u32 buddy) {
    const bool on_thing = unit::body_flags(buddy) & unit::ON_THING;
    if (leaves_ground(buddy) && !on_thing) find_footing_in_air(c, buddy);
    else find_footing_on_ground(c, buddy);
}

// How much speed a unit loses in a step when its legs do not push that way
s32 brake_of(u32 buddy) {
    const u32 body = unit::body_flags(buddy), state = unit::state_flags(buddy);
    const bool out_of_control = body & (unit::SPUN | unit::KNOCKED_OFF | unit::PLANTED);
    if (out_of_control && !(state & unit::STUNNED)) return 0;
    const s32 held = product(unit_type::brake(unit::type(buddy)), unit::grip(buddy)) >> 6;
    return product(held, unit::brake_share(buddy)) >> 12;
}

// A speed one step of braking later: nothing once the brake is enough to stop it
s32 braked(s32 speed, s32 brake) {
    if (magnitude(speed) <= brake) return 0;
    return (s16)(speed > 0 ? speed - brake : speed + brake);
}

// The speed along the way it walks: the push adds to it up to the top speed, and one above that brakes down to it
s32 pushed(s32 speed, s32 push, s32 brake, s32 top) {
    if (push > 0) return (s16)(speed < top ? std::min(speed + push, top) : std::max(speed - brake, top));
    if (push < 0) return (s16)(speed > -top ? std::max(speed + push, -top) : std::min(speed + brake, -top));
    return braked(speed, brake);
}

// Its legs: its speed along the way it walks follows the push, its speed to the side is braked
void walk(u32 buddy, Flat way) {
    const s32 top = (u16)(product((s32)top_speed_of(buddy), unit::top_share(buddy)) >> 6);
    const s32 brake = brake_of(buddy);
    const Flat speed = speed_of(buddy), side = {way.z, -way.x};
    const s32 along = (s32)((u32)dot(speed, way) << 4) >> 16;        // products of two numbers of 12 bits after the point,
    const s32 aside = (s32)((u32)dot(speed, side) << 4) >> 16;       // back to a speed of 16 bits
    unit::speed_y.set(buddy, (s16)std::clamp<s32>(unit::speed_y(buddy), -MOST_SPEED_UP_OR_DOWN, MOST_SPEED_UP_OR_DOWN));

    const s32 new_along = pushed(along, unit::push(buddy), brake, top);
    const bool sliding = unit::state_flags(buddy) & unit::SLIDING;
    const s32 new_aside = sliding ? aside : braked(aside, brake);
    set_speed(buddy, {(product(new_along, way.x) + product(new_aside, side.x)) >> 12,
                      (product(new_along, way.z) + product(new_aside, side.z)) >> 12});
}

void throw_over_ground(u32 buddy) {
    const Flat speed = speed_of(buddy);
    set_speed(buddy, {speed.x + unit::thrown_x(buddy), speed.z + unit::thrown_z(buddy)});
    clear_vector(unit::thrown_x.at(buddy));
}

// On a slope too steep to stand on: it is pushed down, cannot climb, and takes off when it gets too fast
void slide(CPU* c, u32 buddy) {
    const Flat slope = {unit::slope_x(buddy), unit::slope_z(buddy)};   // the way down
    Flat speed = speed_of(buddy);
    set_speed(buddy, {speed.x + slope.x / 2, speed.z + slope.z / 2});
    speed = speed_of(buddy);

    s32 down = dot(speed, slope);
    if (down < 0) {
        if (unit::body_flags(buddy) & unit::ON_THING) {
            clear_vector(unit::speed_x.at(buddy));
        } else {                                      // takes away the part of its speed that climbs
            const Flat straight_down = direction_of(c, slope);
            down = dot(speed, straight_down) >> 12;
            set_speed(buddy, {speed.x - (product(straight_down.x, down) >> 12), speed.z - (product(straight_down.z, down) >> 12)});
        }
    }
    speed = speed_of(buddy);
    if ((u32)dot(speed, speed) > LEAVES_THE_SLOPE && down > 0) {
        take_off(buddy);
        unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::SLIDING);
    }
}

// Whatever drives it, a unit has a greatest speed. Answers the direction it goes in.
Flat limit_speed(CPU* c, u32 buddy) {
    const Flat speed = speed_of(buddy), direction = direction_of(c, speed);
    const bool sliding = unit::state_flags(buddy) & unit::SLIDING;
    const s32 kept = sliding ? KEPT_SLIDING : KEPT_OVER_GROUND;
    if ((u32)dot(speed, speed) > (sliding ? MOST_SLIDING : MOST_OVER_GROUND))
        set_speed(buddy, {product(direction.x, kept) >> 7, product(direction.z, kept) >> 7});
    return direction;
}

// How much of its speed a unit on its feet keeps: all of it on the level and downhill, less the steeper it climbs
s32 kept_uphill(u32 buddy, Flat direction) {
    const s32 down = dot({unit::slope_x(buddy), unit::slope_z(buddy)}, direction);
    return down < 0 ? (down >> 13) + WHOLE : WHOLE;
}

void move(u32 buddy, Flat way, Flat direction) {
    const Flat speed = speed_of(buddy);
    if (!speed.x && !unit::speed_y(buddy) && !speed.z) {
        unit::pace.set(buddy, 0);
        return;
    }
    const s32 pace = (s16)magnitude(dot(speed, way) >> 18);
    const s32 x = unit::x(buddy), z = unit::z(buddy);
    if (leaves_ground(buddy)) {
        unit::pace.set(buddy, (s16)pace);
        unit::x.set(buddy, (s16)(x + (speed.x >> 6)));
        unit::z.set(buddy, (s16)(z + (speed.z >> 6)));
    } else {
        const s32 kept = kept_uphill(buddy, direction);
        unit::pace.set(buddy, (s16)(product(pace, kept) >> 12));
        unit::x.set(buddy, (s16)(x + (product(speed.x, kept) >> 18)));
        unit::z.set(buddy, (s16)(z + (product(speed.z, kept) >> 18)));
    }
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::MOVED);
}

void show_edge_glow(CPU* c, u32 buddy) {
    const u32 glow = call_game(c, ROUTINE_NEW_EDGE_GLOW);
    constexpr u32 FIFTH_ARGUMENT = 16;                // on the stack, above the room of the first four
    c->r[6] = (u32)(s32)unit::y(buddy);
    c->r[7] = (u32)(s32)unit::z(buddy);
    mem_write32(c->r[29] - STACK_FOR_CALL + FIFTH_ARGUMENT, EDGE_GLOW_SIZE);
    call_game(c, ROUTINE_SHOW_EDGE_GLOW, glow, (u32)(s32)unit::x(buddy));
}

// One of the two ways across the battlefield: beyond an edge it is put back just inside and sent the other way
void turn_back(u32 buddy, const Field<s16>& place, const Field<s16>& speed, s32 least, s32 most) {
    const s32 now = place(buddy), pace = magnitude(speed(buddy));
    if (now >= most) {
        place.set(buddy, (s16)(most - 1));
        speed.set(buddy, (s16)-pace);
    } else if (now <= least) {
        place.set(buddy, (s16)(least + 1));
        speed.set(buddy, (s16)pace);
    }
}

void stay_on_map(CPU* c, u32 buddy) {
    const s32 least_x = PLACE_X(MAP_LEAST), least_z = PLACE_Z(MAP_LEAST), most_x = PLACE_X(MAP_MOST), most_z = PLACE_Z(MAP_MOST);
    const s32 x = unit::x(buddy), z = unit::z(buddy);
    if (x > least_x && x < most_x && z > least_z && z < most_z) return;
    show_edge_glow(c, buddy);
    turn_back(buddy, unit::x, unit::speed_x, least_x, most_x);
    turn_back(buddy, unit::z, unit::speed_z, least_z, most_z);
}

}  // namespace

// ENG 80056AB4 (unit): one step of a unit on foot
bool unit_step(CPU* c) {
    const u32 buddy = c->r[4];
    if (unit::state_flags(buddy) & (unit::CAUGHT | unit::STEPLESS)) return true;
    turn(buddy);
    weaken_throw(buddy);
    throw_up(buddy);
    find_footing(c, buddy);

    const Flat way = direction_at(unit::walk_angle(buddy));
    if (!(unit::body_flags(buddy) & unit::LAUNCHED)) walk(buddy, way);
    throw_over_ground(buddy);
    if (unit::state_flags(buddy) & unit::SLIDING) slide(c, buddy);
    const Flat direction = limit_speed(c, buddy);
    move(buddy, way, direction);
    stay_on_map(c, buddy);
    return true;
}
