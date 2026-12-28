// unit_target.cpp - the rewrite's units family: whom a unit has as its target. A player's Buddy gets the best one in
// front of it when its player asks for one (R1); the computer picks its units' targets itself and only has them taken here.
//
// A target is a pointer in the unit, and the game must know of it: when a thing goes, whoever points at it is told.
// So every pointer is tied when it is set and untied when it is dropped.
#include "game_records.h"
#include "units.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (x, z) -> the angle of that direction
const u32 ROUTINE_SECTORS_AROUND = ra(0x8006E5E8u);  // (-> a place, how far, -> a list, its room) -> how many sectors it put there
const u32 ROUTINE_BODY_RADIUS = ra(0x80081428u);     // (a body) -> how far it reaches from its middle
const u32 ROUTINE_PAD_UNDER = ra(0x800E91B0u);       // (a crate) -> the pad it stands on, 0 none
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 FISTS_REACH = 1024;                    // how far a unit with empty hands finds a target,
constexpr s32 FISTS_ANGLE = 1000;                    // and how far to each side: nearly a quarter turn
constexpr u32 NEVER_A_TARGET = 34;                   // the type of unit that no search finds
constexpr u32 BEHIND_SHIFT = 5;                      // a search starts a 32nd of 4096 behind the unit, so that it finds what touches it
constexpr s32 BASE_COMES_LATER = 1024;               // the handicap of a piece of scenery that is no base; next to nothing
constexpr u32 MOST_SECTORS = 25;

// what a unit is told of the target it took: the computer's mind goes by it
enum Verdict : u32 {
    GOOD = 16,
    FISTS = 8,                                       // it has no weapon
    TOO_FAR = 32,                                    // for its fists; or there is nothing to hit with them
    BEYOND_WEAPON = 49,                              // out of its weapon's range
    NO_TARGET = 128
};

constexpr u32 kind_bit(ThingKind kind) { return 1u << kind; }
constexpr u32 BASES_ONLY = 0x400;                    // of the scenery only the bases; with KIND_SCENERY's own bit it says nothing

struct Search {
    u32 seeker;
    u32 most, near;                                  // how far it looks; and so near, the direction does not matter
    s32 half_angle;                                  // how far to each side of its facing
    u32 kinds;                                       // a bit for each kind of thing, and BASES_ONLY
    u32 own_pad;                                     // given one: no crate that stands on it, no one of the own team, no other pad
    u32 spared_team;                                 // its units and its base are no targets
};

u32 body_radius(CPU* c, u32 one) { return call_game(c, ROUTINE_BODY_RADIUS, one + thing::BODY); }

// ---------------------------------------------------------------- what may be a target
bool unit_is_target(CPU* c, u32 one, const Search& search) {
    c->r[6] = 0;                                     // the routine's third argument: no exceptions
    if (call_own(c, one, own_routine::HIDDEN_FROM, search.seeker)) return false;
    if (unit::state_flags(one) & unit::DYING) return false;
    if (unit_type::number(unit::type(one)) == NEVER_A_TARGET) return false;
    const u32 team = unit::team(one);
    if (search.own_pad && team == unit::team(search.seeker)) return false;
    if (team == search.spared_team) return false;
    return !(unit::held_by(one) && setup::has(SETUP, battle_trait::CAPTIVES));
}

// A hidden vehicle is one only for those who know who is in it
bool vehicle_is_target(CPU* c, u32 one, u32 seeker) {
    c->r[6] = 0;
    if (!call_own(c, one, own_routine::HIDDEN_FROM, seeker)) return true;
    const u32 driver = vehicle::driver(one);
    return driver && unit::team(driver) == unit::team(seeker);
}

bool scenery_is_target(u32 one, bool bases_only, u32 spared_team) {
    if (scenery::flags(one) & scenery::BASE) {
        const u32 base = scenery::base(one);
        return !base || base::team(base) != spared_team;
    }
    return !bases_only && !(scenery::flags(one) & scenery::NO_TARGET);
}

bool crate_is_target(CPU* c, u32 one, u32 own_pad) {
    if (crate::on_pad(one) != crate::NO_PAD && call_game(c, ROUTINE_PAD_UNDER, one) == own_pad) return false;
    return !crate::holder(one) && !(crate::state(one) & crate::IN_VEHICLE);
}

bool is_target(CPU* c, u32 one, ThingKind kind, bool bases_only, const Search& search) {
    switch (kind) {
    case KIND_UNIT:    return unit_is_target(c, one, search);
    case KIND_CRATE:   return crate_is_target(c, one, search.own_pad);
    case KIND_VEHICLE: return vehicle_is_target(c, one, search.seeker);
    case KIND_SCENERY: return scenery_is_target(one, bases_only, search.spared_team);
    case KIND_PAD:     return one == search.own_pad;
    default:           return true;
    }
}

// ---------------------------------------------------------------- which of them is the best
// A search looks along the seeker's facing from a little behind it.
struct Sight {
    Flat from, way;                                  // where from, and the direction with a length of 4096
    s32 side_for_ahead;                              // how far to the side a target may be for each step ahead, 4096 = 1
    u32 most_squared, near_squared;
};

Sight sight_of(const Search& search) {
    const u32 seeker_body = search.seeker + thing::BODY;
    const Flat way = direction_at(unit::facing(search.seeker)), edge = direction_at(search.half_angle);
    Sight sight;
    sight.from = {(s16)(body::x(seeker_body) - (way.x >> BEHIND_SHIFT)), (s16)(body::z(seeker_body) - (way.z >> BEHIND_SHIFT))};
    sight.way = way;
    sight.side_for_ahead = edge.z ? (edge.x << 12) / edge.z : 0;   // a quarter turn has no such number; no search asks for one
    sight.most_squared = search.most * search.most;
    sight.near_squared = search.near ? search.near * search.near : 1;
    return sight;
}

constexpr s32 OUT_OF_SIGHT = 0x7FFFFFFF;

// How far off a thing is, the less the better: the way ahead to it, and the way to its side twice. 4096 to a map unit.
s32 distance_in_sight(CPU* c, const Sight& sight, const Search& search, u32 one) {
    const u32 its_body = one + thing::BODY;
    const Flat to = {(s16)(body::x(its_body) - sight.from.x), (s16)(body::z(its_body) - sight.from.z)};
    const u32 distance_squared = (u32)dot(to, to);
    if (distance_squared > sight.most_squared) return OUT_OF_SIGHT;

    s32 ahead = dot(to, sight.way);
    if (kind_of(c, search.seeker) == KIND_UNIT) ahead -= (s32)(body_radius(c, search.seeker) << 12);
    if (ahead < 0) return OUT_OF_SIGHT;
    const s32 across = product(to.x, sight.way.z) - product(to.z, sight.way.x), aside = across < 0 ? -across : across;
    const bool within_angle = product(ahead >> 12, sight.side_for_ahead) >= aside;
    if (!within_angle && distance_squared > sight.near_squared) return OUT_OF_SIGHT;
    return ahead + aside * 2;
}

// The best target, 0 none
u32 best_target(CPU* c, Search search) {
    const bool bases_only = (search.kinds & (BASES_ONLY | kind_bit(KIND_SCENERY))) == BASES_ONLY;
    if (bases_only) search.kinds = (search.kinds & ~BASES_ONLY) | kind_bit(KIND_SCENERY);

    constexpr u32 ROOM = MOST_SECTORS * 4 + 4;       // on the stack, for the list of sectors
    c->r[29] -= ROOM;
    const u32 sectors = c->r[29];
    c->r[6] = sectors;
    c->r[7] = MOST_SECTORS;
    const s32 sector_count = (s16)call_game(c, ROUTINE_SECTORS_AROUND, thing::x.at(search.seeker), search.most);

    const Sight sight = sight_of(search);
    u32 best = 0;
    s32 best_distance = OUT_OF_SIGHT;
    for (u32 list = 0; search.kinds >> list; list++) {
        if (!(search.kinds >> list & 1)) continue;
        for (s32 i = sector_count - 1; i >= 0; i--) {
            const u32 here = mem_read32(sectors + (u32)i * 4);
            for (u32 one = sector::first(here, list); one; one = thing::next_in_sector(one)) {
                if (one == search.seeker) continue;
                const ThingKind kind = kind_of(c, one);
                if (!is_target(c, one, kind, bases_only, search)) continue;
                s32 distance = distance_in_sight(c, sight, search, one);
                if (distance == OUT_OF_SIGHT) continue;
                if (kind == KIND_SCENERY && !(scenery::flags(one) & scenery::BASE)) distance += BASE_COMES_LATER;
                if (distance >= best_distance) continue;
                best = one;
                best_distance = distance;
            }
        }
    }
    c->r[29] += ROOM;
    return best;
}

// The kinds of thing a weapon aims at by itself, as a search asks for them
u32 kinds_for(u32 weapon_targets) {
    u32 kinds = 0;
    if (weapon_targets & weapon_type::BASES) kinds |= BASES_ONLY;
    if (weapon_targets & weapon_type::CRATES) kinds |= kind_bit(KIND_CRATE);
    if (weapon_targets & weapon_type::TOYS) kinds |= kind_bit(KIND_TOY);
    if (weapon_targets & weapon_type::VEHICLES) kinds |= kind_bit(KIND_VEHICLE);
    if (weapon_targets & weapon_type::UNITS) kinds |= kind_bit(KIND_UNIT);
    if (weapon_targets & weapon_type::SHOTS) kinds |= kind_bit(KIND_SHOT);
    return kinds;
}

// The search of a unit for a target of its own, by what it has in its hands
Search own_search(u32 buddy) {
    const u32 weapon = unit::in_hand(buddy), own_team = unit::team(buddy);
    if (!weapon) {
        const u32 kinds = kind_bit(KIND_UNIT) | kind_bit(KIND_SEVEN) | kind_bit(KIND_EIGHT);
        return {buddy, FISTS_REACH, FISTS_REACH, FISTS_ANGLE, kinds, 0, own_team};
    }
    const u32 type = weapon::type(weapon);
    return {buddy, weapon_type::lock_most(type), weapon_type::lock_least(type), (s16)weapon_type::aim_round(type),
            kinds_for(weapon_type::targets(type)), 0, own_team};
}

// ---------------------------------------------------------------- taking a target
// From just before the unit, where its hands are, to a place. An original defect: the game adds the way to the hands
// where it should take it off, so it measures from as far behind the unit.
Space from_hands_to(CPU* c, u32 buddy, Space to_target) {
    const Flat way = direction_at(unit::facing(buddy));
    const s32 radius = (s32)body_radius(c, buddy);
    return {to_target.x + (product(radius, way.x) >> 12), to_target.y, to_target.z + (product(radius, way.z) >> 12)};
}

Space middle_of_body(u32 one) {
    const u32 its_body = one + thing::BODY, shape = body::shape(its_body);
    if (shape == body::BOX || shape == body::PILLAR) return {body::middle_x(its_body), body::middle_y(its_body), body::middle_z(its_body)};
    return {body::x(its_body), body::y(its_body), body::z(its_body)};
}

Verdict judge_for_weapon(CPU* c, u32 buddy, u32 weapon, u32 target) {
    if (!keeps_reach(buddy)) set_in_reach(buddy, false);
    const Space to_target = {thing::x(target) - unit::x(buddy), thing::y(target) - unit::y(buddy), thing::z(target) - unit::z(buddy)};
    const u32 distance_squared = length_squared(from_hands_to(c, buddy, to_target));
    const u32 most = weapon_type::lock_most(weapon::type(weapon)), reach = (u32)reach_of(weapon);
    if (distance_squared > most * most) return BEYOND_WEAPON;
    if (distance_squared < reach * reach) set_in_reach(buddy, true);
    return GOOD;
}

// An original defect: without a weapon the game never sets the verdict it adds its bits to, so what the caller had in
// that register comes along with them.
u32 judge_for_fists(CPU* c, u32 buddy, u32 target) {
    constexpr u32 S6 = 22;
    const u32 verdict = (c->r[S6] | FISTS) & 0xFFFF;
    if (!target) return verdict | TOO_FAR;
    const Space middle = middle_of_body(buddy);
    const u32 distance_squared = length_squared({thing::x(target) - middle.x, thing::y(target) - middle.y, thing::z(target) - middle.z});
    const bool in_reach = distance_squared < (u32)(ARMS_LENGTH * ARMS_LENGTH);
    set_in_reach(buddy, in_reach);
    return in_reach ? verdict : verdict | TOO_FAR;
}

bool is_stunned_unit(CPU* c, u32 one) {
    const ThingKind kind = kind_of(c, one);
    return (kind == KIND_UNIT || kind == KIND_SEVEN || kind == KIND_EIGHT) && unit::state_flags(one) & unit::STUNNED;
}

void set_target(CPU* c, u32 buddy, u32 target) {
    const u32 before = unit::target(buddy);
    if (target == before || target == unit::vehicle(buddy)) return;
    if (before) call_game(c, ROUTINE_UNTIE, buddy, before);
    unit::target.set(buddy, target);
    call_game(c, ROUTINE_TIE, buddy, target);
    if (unit::state_flags(buddy) & unit::TARGET_IN_REACH && is_stunned_unit(c, target))
        unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::TARGET_STUNNED);
}

// Makes a thing the unit's target, or none with 0, and says how good a one it is
u32 take_target(CPU* c, u32 buddy, u32 target) {
    const u32 weapon = unit::in_hand(buddy);
    u32 verdict = NO_TARGET;
    if (!weapon) {
        verdict = judge_for_fists(c, buddy, target);
    } else if (target) {
        if (kind_of(c, target) == KIND_UNIT && unit::vehicle(target)) target = unit::vehicle(target);   // the weapon must break that first
        verdict = judge_for_weapon(c, buddy, weapon, target);
    }
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~unit::TARGET_STUNNED);
    if (target) {
        set_target(c, buddy, target);
    } else {
        if (unit::target(buddy)) let_target_go(c, buddy);
        if (!keeps_reach(buddy)) set_in_reach(buddy, false);
    }
    return verdict;
}

// ---------------------------------------------------------------- facing it
void face(u32 buddy, s32 angle) {
    unit::facing_wanted.set(buddy, (s16)angle);
    unit::facing.set(buddy, (s16)angle);
}

// Turns a unit to its target at once and notes whether it is in reach
void face_target(CPU* c, u32 buddy, u32 target) {
    const s32 from_target_x = (s16)map_sub16((u16)unit::x(buddy), (u16)thing::x(target));
    const s32 from_target_z = (s16)map_sub16((u16)unit::z(buddy), (u16)thing::z(target));
    const u32 angle_back = call_game(c, ROUTINE_ANGLE_OF, (u32)from_target_x, (u32)from_target_z);
    face(buddy, (s32)(angle_back + HALF_TURN) & ANGLE_MASK);

    const u32 distance_squared = length_squared(from_hands_to(c, buddy, {-from_target_x, 0, -from_target_z}));
    const u32 weapon = unit::in_hand(buddy), reach = weapon ? (u32)reach_of(weapon) : (u32)ARMS_LENGTH;
    if (distance_squared < reach * reach) set_in_reach(buddy, true);
    else if (!keeps_reach(buddy)) set_in_reach(buddy, false);
}

// Without a target it looks where it walks: while its aim is on its way back, at once
void face_ahead(u32 buddy) {
    const s32 ahead = (s16)unit::walk_angle(buddy);
    if (unit::facing(buddy) == ahead || !unit::aim_returns(buddy)) return;
    face(buddy, ahead);
    const Flat way = direction_at((u32)ahead);
    unit::facing_sine.set(buddy, (s16)way.x);
    unit::facing_cosine.set(buddy, (s16)way.z);
    unit::state.set(buddy, unit::state(buddy) | unit::LOOKS_AHEAD);
}

}  // namespace

// ---------------------------------------------------------------- what the aim uses too (units.h)
void set_in_reach(u32 buddy, bool in_reach) {
    const u32 state = unit::state_flags(buddy);
    unit::state_flags.set(buddy, in_reach ? state | unit::TARGET_IN_REACH : state & ~unit::TARGET_IN_REACH);
}

s32 reach_of(u32 weapon) {
    return (s32)std::max<u32>(weapon_type::lock_least(weapon::type(weapon)), ARMS_LENGTH);
}

void let_target_go(CPU* c, u32 buddy) {
    call_game(c, ROUTINE_UNTIE, buddy, unit::target(buddy));
    unit::target.set(buddy, 0);
    unit::aim_returns.set(buddy, 1);
}

// ---------------------------------------------------------------- the routines
// ENG 8005A390 (unit) -> take_target's verdict: a player's Buddy takes the best target in front of it
bool unit_pick_target(CPU* c) {
    const u32 buddy = c->r[4];
    const u32 found = mouse_aim_target(buddy, best_target(c, own_search(buddy)));   // the mouse may have it otherwise (battle_mouse.cpp)
    c->r[2] = take_target(c, buddy, found);
    return true;
}

// ENG 8005A480 (unit, how far, how near is near, the half angle, on the stack: kinds, the own pad, the spared team)
// -> the best target, 0 none
bool unit_best_target(CPU* c) {
    const u32 on_stack = c->r[29] + 16;
    const Search search = {c->r[4], c->r[5], c->r[6], (s16)c->r[7], mem_read32(on_stack), mem_read32(on_stack + 4), mem_read32(on_stack + 8)};
    c->r[2] = best_target(c, search);
    return true;
}

// ENG 800592EC (unit, target or 0) -> the verdict
bool unit_take_target(CPU* c) {
    const u32 buddy = c->r[4], target = c->r[5];
    c->r[2] = take_target(c, buddy, target);
    return true;
}

// ENG 8005AA00 (unit) -> 1 if it has a target: turns it to that, or to where it walks
bool unit_face_target(CPU* c) {
    const u32 buddy = c->r[4], target = unit::target(buddy);
    if (target) face_target(c, buddy, target);
    else face_ahead(buddy);
    c->r[2] = target != 0;
    return true;
}
