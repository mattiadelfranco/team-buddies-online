// unit_aim.cpp - how a unit with a weapon aims it. Its feet stand as it faces; its body turns
// on them towards the target, and its arms tilt up or down with the weapon. Both go only so far, and a step at a time.
//
// The game keeps an aim as directions, never as angles: a pair of numbers, the sine and the cosine, or three with the
// height, 4096 long. To hold a turn within a limit it looks at the cosine, which falls as the angle grows.
//
// Without a target the aim goes straight ahead. A unit that loses its target gets there step by step (aim_returns).
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/maths/matrices.h"
#include "game/battle/weapons/shots.h"
#include "units.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the game's routines used here

// ---------------------------------------------------------------- the game's numbers
constexpr s32 WHOLE = 4096;                          // a sine or a cosine: 1
constexpr s32 MOST_TILT = 1024, MOST_ROUND = 1920, MOST_STEP = 2048;   // no weapon turns further than these angles
constexpr s32 LENGTH_IS_RIGHT = 200;                 // so far a squared length may be off that of 4096
constexpr u32 LIMITS = 4;                            // that an aim must keep before it counts as back

constexpr Field<u32> MODEL_SHAPE{0}, SHAPE_PARTS{36}, PARTS_FIRST{8};  // the way from a model to its parts
constexpr u32 PART_BYTES = 116;
constexpr Field<u16> PART_X{8};

// ---------------------------------------------------------------- directions
// The console keeps what its geometry unit works out in 16 bits, and holds what does not fit at the nearest that does
s32 held_to_16_bits(s64 value) { return (s32)std::clamp<s64>(value, -32768, 32767); }

// The parts along and to the side of `ahead`, of 4096: a direction as someone who looks that way sees it
Space seen_from(Flat ahead, Space way) {
    return {held_to_16_bits(((s64)ahead.z * way.x - (s64)ahead.x * way.z) >> 12), way.y,
            held_to_16_bits(((s64)ahead.x * way.x + (s64)ahead.z * way.z) >> 12)};
}

// and back
Space seen_from_outside(Flat ahead, Space way) { return seen_from({-ahead.x, ahead.z}, way); }

Space cut_to_16_bits(Space way) { return {(s16)way.x, (s16)way.y, (s16)way.z}; }

// The same direction with a length of 4096
Space direction_of(Space way) {
    const maths::InverseRoot root = maths::inverse_root(length_squared(way));
    return cut_to_16_bits({root.of(way.x), root.of(way.y), root.of(way.z)});
}

// How far a weapon may turn, as the unit's type makes it: an angle, `share` of 4096
Flat limit_at(u32 angle, u32 share, s32 most) {
    return direction_at((u32)std::min((s32)(angle * share >> 12), most));
}

// ---------------------------------------------------------------- an aim under way
struct Aim {
    Flat facing;                                     // where the feet point
    Space to;                                        // the way to the target, in map units; or straight ahead, 4096 long
    Space way;                                       // the direction of `to`, with its height
    Space round;                                     // where the body turns to: a direction over the ground
    u32 distance_squared;                            // over the ground, once the way is held back with its height
    s32 distance;                                    // over the ground, along `round`
    u32 kept = 0;                                    // how many limits it has kept so far
};

bool has_target(u32 buddy) { return unit::target(buddy) != 0; }
bool returns(u32 buddy) { return unit::aim_returns(buddy) != 0; }
void clear_state(u32 buddy, u32 flags) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flags); }

s32 square(s32 number) { return product(number, number); }

// The top of a body
s32 top_of(u32 its_body) {
    const s32 y = body::y(its_body);
    switch (body::shape(its_body)) {
    case body::BALL:     return (s16)(y - body::radius(its_body));
    case body::PILLAR: return (s16)(y - body::pillar_height(its_body) / 2);
    case body::BOX:      return (s16)(y - body::box_height(its_body) / 2);
    default:             return 0;
    }
}

// How far beside the middle of the weapon the barrel is that shoots next, turned with the unit's body
Space muzzle_of(u32 buddy, u32 weapon) {
    const u32 part = weapon::barrels(weapon, weapon::barrel(weapon));
    const u32 parts = PARTS_FIRST(SHAPE_PARTS(MODEL_SHAPE(weapon::model(weapon))));
    const s32 beside = (s16)-PART_X(parts + part * PART_BYTES);
    return {product(unit::body_turn(buddy, 0), beside) >> 12, product(unit::body_turn(buddy, 3), beside) >> 12,
            product(unit::body_turn(buddy, 6), beside) >> 12};
}

// From the muzzle to the target, half way between its middle and its top
Space way_to_target(u32 buddy, u32 weapon) {
    const u32 own_body = buddy + thing::BODY, its_body = unit::target(buddy) + thing::BODY;
    const s32 higher = (top_of(its_body) - body::y(its_body)) >> 1;
    const Space muzzle = muzzle_of(buddy, weapon);
    return {body::x(its_body) - body::x(own_body) + muzzle.x, body::y(its_body) - body::y(own_body) + higher + muzzle.y,
            body::z(its_body) - body::z(own_body) + muzzle.z};
}

void aim_ahead(Aim& aim) {
    aim.to = aim.way = aim.round = {aim.facing.x, 0, aim.facing.z};
}

// Where the unit wants to aim, before any limit. A weapon that is not aimed from its muzzle is held straight ahead.
Aim wanted_aim(u32 buddy, u32 weapon, bool holds_on) {
    Aim aim;
    aim.facing = direction_at((u32)unit::facing(buddy));
    unit::facing_sine.set(buddy, (s16)aim.facing.x);
    unit::facing_cosine.set(buddy, (s16)aim.facing.z);
    aim.distance = WHOLE;                            // of an aim that goes ahead, which is as long as a direction. The game forgot
                                                     // to set it there, and had whatever its caller left in the register
    const u32 type = weapon::type(weapon);
    if (!has_target(buddy) || returns(buddy) || !(weapon_type::flags(type) & weapon_type::FROM_THE_MUZZLE)) {
        unit::aim_returns.set(buddy, 1);
        aim_ahead(aim);
        aim.distance_squared = length_squared({aim.to.x, 0, aim.to.z});
        return aim;
    }

    aim.to = way_to_target(buddy, weapon);
    aim.way = direction_of(aim.to);
    const Space over_ground = {aim.to.x, 0, aim.to.z};
    aim.distance_squared = length_squared(over_ground);
    if (aim.distance_squared > (u32)square((s32)weapon_type::lock_most(type)) && !holds_on) {
        aim_ahead(aim);
        clear_state(buddy, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
        let_target_go(buddy);
        return aim;
    }
    aim.round = direction_of(over_ground);
    aim.distance = dot({aim.to.x, aim.to.z}, {aim.round.x, aim.round.z}) >> 12;
    return aim;
}

// The target seems to be where the body can turn to, as far away and as high as it is
void aim_beside_target(Aim& aim) {
    aim.to.x = product(aim.round.x, aim.distance) >> 12;
    aim.to.z = product(aim.round.z, aim.distance) >> 12;
    aim.distance_squared = length_squared(aim.to);
    aim.way = direction_of(aim.to);
}

void aim_along_body(Aim& aim) {
    aim.way.x = aim.round.x;
    aim.way.z = aim.round.z;
}

// Holds a turn of the body away from the facing within a limit. Answers whether it had to.
bool hold_turn(Aim& aim, Flat limit) {
    Space seen = seen_from(aim.facing, aim.round);
    if (seen.z >= limit.z) {
        aim.kept++;
        return false;
    }
    seen.z = limit.z;
    seen.x = seen.x > 0 ? limit.x : -limit.x;
    aim.round = seen_from_outside(aim.facing, seen);
    return true;
}

// The weapon reaches only so far round. A target further round than that is let go, unless it is a good way off and
// either in range or held on to.
void hold_within_reach(u32 buddy, u32 weapon, Aim& aim, bool holds_on) {
    const u32 type = weapon::type(weapon), own_type = unit::type(buddy);
    if (!hold_turn(aim, limit_at(weapon_type::aim_round(type), unit_type::aim_freedom(own_type), MOST_ROUND))) return;
    clear_state(buddy, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
    const bool in_range = aim.distance_squared < (u32)square((s32)weapon_type::lock_most(type));
    if (has_target(buddy) && aim.distance_squared > (u32)square(reach_of(weapon)) && (in_range || holds_on)) {
        aim_beside_target(aim);
        return;
    }
    aim_along_body(aim);
    if (has_target(buddy)) let_target_go(buddy);
    unit::aim_returns.set(buddy, 1);
}

// and turns only so far in one step
void hold_to_step(u32 buddy, u32 weapon, Aim& aim, Flat step) {
    if (!hold_turn(aim, step)) return;
    clear_state(buddy, unit::AIM_ARRIVED);
    const u32 most = (u32)square((s32)weapon_type::lock_most(weapon::type(weapon)));
    const bool out_of_reach = aim.distance_squared > (u32)square(reach_of(weapon));
    if (has_target(buddy) && out_of_reach && aim.distance_squared < most) aim_beside_target(aim);
    else aim_along_body(aim);
}

// ---------------------------------------------------------------- the tilt of the arms
// As a direction in the upright plane of the aim: x is down, z is ahead
Flat wanted_tilt(u32 buddy, Aim& aim, Flat limit) {
    Flat tilt = {aim.way.y, (s16)(dot({aim.way.x, aim.way.z}, {aim.round.x, aim.round.z}) >> 12)};
    const bool no_tilt = limit.z == WHOLE;           // a weapon that cannot be tilted: its aim is left as it is
    if (tilt.z >= limit.z || no_tilt) {
        aim.kept++;
        return tilt;
    }
    clear_state(buddy, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
    return {tilt.x > 0 ? limit.x : -limit.x, limit.z};
}

// One step from the tilt the arms have now towards the wanted one, no more
Flat stepped_tilt(u32 buddy, Aim& aim, Flat wanted, Flat step) {
    Space now = {0, (s16)-unit::tilt_sine(buddy), unit::tilt_cosine(buddy)};
    if (dot(wanted, {now.y, now.z}) >> 12 >= step.z) {
        aim.kept++;
        return wanted;
    }
    clear_state(buddy, unit::AIM_ARRIVED);
    const s32 too_long = dot({now.y, now.z}, {now.y, now.z}) - WHOLE * WHOLE;
    if (too_long > LENGTH_IS_RIGHT || too_long < -LENGTH_IS_RIGHT) now = direction_of(now);
    const s32 down = now.y < wanted.x ? step.x : -step.x;
    return {held_to_16_bits(((s64)step.z * now.y + (s64)down * now.z) >> 12),
            held_to_16_bits(((s64)step.z * now.z - (s64)down * now.y) >> 12)};
}

// ---------------------------------------------------------------- the unit's matrices
void set_matrix(const Fields<s16>& matrix, u32 buddy, const s32 (&values)[9]) {
    for (u32 i = 0; i < 9; i++) matrix.set(buddy, i, (s16)values[i]);
}

void hold_aim(u32 buddy, Flat round, Flat tilt) {
    set_matrix(unit::body_turn, buddy, {round.z, 0, round.x, 0, WHOLE, 0, -round.x, 0, round.z});
    set_matrix(unit::aim_tilt, buddy, {WHOLE, 0, 0, 0, tilt.z, tilt.x, 0, -tilt.x, tilt.z});
    unit::facing_sine.set(buddy, (s16)round.x);
    unit::facing_cosine.set(buddy, (s16)round.z);
    unit::tilt_sine.set(buddy, (s16)-tilt.x);
    unit::tilt_cosine.set(buddy, (s16)tilt.z);
}

// A unit that does not aim: its body and its weapon stand as its feet do
void hold_still(u32 buddy, u32 weapon) {
    const maths::Matrix as_its_feet = maths::turning(shots::vector_at(buddy + unit::ANGLES));
    maths::write_matrix(unit::body_turn.at(buddy, 0), as_its_feet);
    if (weapon) maths::write_matrix(weapon + weapon::TURN, as_its_feet);
    clear_state(buddy, unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
    const Flat facing = direction_at((u32)unit::facing(buddy));
    unit::facing_sine.set(buddy, (s16)facing.x);
    unit::facing_cosine.set(buddy, (s16)facing.z);
    if (!has_target(buddy) && !unit::goal_unit(buddy)) set_in_reach(buddy, false);
}

void aim_weapon(u32 buddy, u32 weapon, bool holds_on) {
    const u32 type = weapon::type(weapon), own_type = unit::type(buddy);
    Aim aim = wanted_aim(buddy, weapon, holds_on);
    const bool out_of_reach = aim.distance_squared > (u32)square(reach_of(weapon)) && !(unit::busy(buddy, unit::UPPER) & activity::BLOWS);
    if (!has_target(buddy) || out_of_reach) set_in_reach(buddy, false);

    const Flat step = limit_at(weapon_type::aim_step(type), unit_type::aim_quickness(own_type), MOST_STEP);
    hold_within_reach(buddy, weapon, aim, holds_on);
    hold_to_step(buddy, weapon, aim, step);
    const Flat most_tilt = limit_at(weapon_type::aim_up(type), unit_type::aim_freedom(own_type), MOST_TILT);
    const Flat tilt = stepped_tilt(buddy, aim, wanted_tilt(buddy, aim, most_tilt), step);
    if (returns(buddy) && aim.kept == LIMITS) unit::aim_returns.set(buddy, 0);
    hold_aim(buddy, {aim.round.x, aim.round.z}, tilt);
}

}  // namespace

// The aim of a unit, once a step. holds_on: its player keeps it on the target
void unit_aim(u32 buddy, bool holds_on) {
    const u32 weapon = unit::in_hand(buddy);
    const bool of_use_to_fists = unit::state_flags(buddy) & unit::TARGET_STUNNED;   // such a one it can catch
    if (has_target(buddy) && !weapon && !of_use_to_fists) let_target_go(buddy);
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::AIM_ARRIVED | unit::AIM_POSSIBLE);
    if (weapon && (has_target(buddy) || returns(buddy))) aim_weapon(buddy, weapon, holds_on);
    else hold_still(buddy, weapon);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void unit_aim(CPU* c) { unit_aim(c->r[4], c->r[5] != 0); }   // ENG 80058254
