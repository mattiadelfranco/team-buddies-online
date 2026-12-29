// species_touch.cpp - the rewrite, family OURS_SPECIES: what an animal has walked into after its step. It comes to stand on
// that thing, or is put back beside it. Buddies do the same in a way of their own (unit_bump.cpp).
#include "species.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/physics.h"
#include <cstdlib>
#include <vector>

namespace species {
namespace {


constexpr u32 WHAT_STANDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
constexpr u32 DEADLY = 999;                           // more than any unit's life

// What an animal's body is in, in the order the game finds it: things, or their bodies
std::vector<u32> things_it_is_in(u32 one) { return physics::things_touching(WHAT_STANDS, one + unit::BODY); }
std::vector<u32> bodies_it_is_in(CPU* c, u32 one) {
    constexpr bool THEIR_PARTS = true;
    return physics::bodies_touching(c, WHAT_STANDS, one + unit::BODY, THEIR_PARTS);
}

// Pumped up to the full it does not feel scenery, unless that pricks
enum Feels { FEELS_IT, FEELS_NOTHING, BURSTS };
Feels feels(CPU* c, u32 one, u32 thing) {
    if (unit::swollen(one) < PUMPED_FULL || kind_of(c, thing) != KIND_SCENERY) return FEELS_IT;
    return scenery_type::flags(scenery::type(thing)) & scenery_type::PRICKS ? BURSTS : FEELS_NOTHING;
}

// It bounces off the head of another
void bounce_off(u32 one) {
    set_flag(unit::body_flags, one, unit::SPUN | unit::IN_AIR);
    const Flat ahead = direction_at(unit::walk_angle(one));
    unit::speed_x.set(one, 0);
    unit::speed_y.set(one, BOUNCE_UPWARDS);
    unit::speed_z.set(one, 0);
    unit::thrown_x.set(one, (u16)(ahead.x * BOUNCE_SPEED >> 6));
    unit::thrown_z.set(one, (u16)(ahead.z * BOUNCE_SPEED >> 6));
}

bool was_over(u32 one, u32 other_body) { return top_of(other_body) >= position::y(one + unit::LAST_PLACE); }

// The next place beside a thing, that many units away from it when both just do not touch
s32 room_between(u32 one, u32 other_body, u32 angle) {
    return (s32)(physics::reach_at(other_body, (s16)angle) + physics::reach_at(one + unit::BODY, (s16)angle)) + GAP;
}
s16 so_far_from(s16 place, s32 way, s32 distance) { return (s16)(place + (product(way, distance) >> 12)); }

void go_back(u32 one) {
    unit::x.set(one, position::x(one + unit::LAST_PLACE));
    unit::z.set(one, position::z(one + unit::LAST_PLACE));
}

// ---------------------------------------------------------------- on four legs
struct Spot { s16 x, z; };
bool is_free_of_edges(Spot spot) { return std::abs(spot.x) <= MAP_HX && std::abs(spot.z) <= MAP_HZ; }

// Where it can stand beside the thing: on the side it came from; where that is off the map, a quarter of a turn further; and
// last the game means the side across from that, but always comes to the angle 0
bool find_side(u32 one, u32 thing, Spot& spot) {
    constexpr u32 A_QUARTER = 1024;
    const u32 came_from = maths::angle_of(unit::x(one) - thing::x(thing), unit::z(one) - thing::z(thing));
    for (const u32 angle : {(u32)(s32)(s16)came_from, (came_from + A_QUARTER) & ANGLE_MASK, 0u}) {
        const Flat way = direction_at(angle);
        const s32 distance = room_between(one, thing + thing::BODY, angle);
        spot = {so_far_from(thing::x(thing), way.x, distance), so_far_from(thing::z(thing), way.z, distance)};
        if (is_free_of_edges(spot)) return true;
    }
    return false;
}

void go_beside(u32 one, u32 thing) {
    clear_vector(unit::thrown_x.at(one));
    Spot spot;
    const bool there_is_one = find_side(one, thing, spot);
    lists::touch(one, thing);
    if (!there_is_one) return;
    unit::x.set(one, spot.x);
    unit::z.set(one, spot.z);
    physics::body_follows(one);
    for (const u32 other : things_it_is_in(one)) {
        if (other == unit::carries(one) || other == unit::touched(one)) continue;
        go_back(one);
        physics::body_follows(one);
        return;
    }
}

// ---------------------------------------------------------------- on two legs
void go_beside_body(u32 one, u32 other_body) {
    clear_vector(unit::thrown_x.at(one));
    const u32 angle = maths::angle_of(unit::x(one) - body::x(other_body), unit::z(one) - body::z(other_body));
    const s32 distance = room_between(one, other_body, (u32)(s32)(s16)angle);
    const Flat way = direction_at(angle);
    unit::x.set(one, so_far_from(body::x(other_body), way.x, distance));
    unit::z.set(one, so_far_from(body::z(other_body), way.z, distance));
    lists::touch(one, body::thing(other_body));
    if (!is_on_map(unit::x(one), unit::z(one))) go_back(one);
}

void meet_body(CPU* c, u32 one, u32 other_body) {
    if (!was_over(one, other_body)) return go_beside_body(one, other_body);
    const u32 thing = body::thing(other_body);
    unit::y.set(one, (s16)(top_of(other_body) - 1));
    if (kind_of(c, thing) != KIND_UNIT) return stand_on(c, one, thing);
    bounce_off(one);
    unit::push.set(one, 0);
}

bool is_its_own(u32 one, u32 thing) { return thing == unit::carries(one) || thing == unit::grabbed(one) || thing == unit::held_by(one); }

// Where it is now it may be in something else that reaches higher than it was: then it does not go anywhere in this step
void stay_if_in_the_way(CPU* c, u32 one, u32 met) {
    physics::body_follows(one);
    for (const u32 other : bodies_it_is_in(c, one)) {
        if (body::thing(other) != unit::carries(one) && other != met && !was_over(one, other)) return go_back(one);
    }
}

}  // namespace

// The end of a step of an animal on four legs. The last thing it is in counts
void meet_things_on_four_legs(CPU* c, u32 one) {
    lists::touch(one, 0);
    if (!(unit::body_flags(one) & unit::MOVED)) return;
    const std::vector<u32> things = things_it_is_in(one);
    if (things.empty()) return stand_on_nothing(one);
    u32 met = 0;
    for (const u32 thing : things) {
        const Feels how = feels(c, one, thing);
        if (how == BURSTS) {
            type_of_unit(one).lose_life(c, one, DEADLY);
            return;
        }
        if (how == FEELS_IT && thing != unit::carries(one)) met = thing;
    }
    if (!met) return;
    if (!was_over(one, met + thing::BODY)) return go_beside(one, met);
    unit::y.set(one, (s16)(top_of(met + thing::BODY) - 1));
    if (kind_of(c, met) == KIND_UNIT) bounce_off(one);
    else stand_on(c, one, met);
}

// The same for one on two legs, body by body
void meet_things_on_two_legs(CPU* c, u32 one) {
    lists::touch(one, 0);
    if (!(unit::body_flags(one) & unit::MOVED)) return;
    const std::vector<u32> bodies = bodies_it_is_in(c, one);
    if (bodies.empty()) return stand_on_nothing(one);
    u32 met = 0;
    for (const u32 its_body : bodies) {
        const u32 thing = body::thing(its_body);
        const Feels how = feels(c, one, thing);
        if (how == BURSTS) {
            type_of_unit(one).lose_life(c, one, DEADLY);
            return;
        }
        if (how == FEELS_IT && !is_its_own(one, thing)) met = its_body;
    }
    if (!met) return;
    meet_body(c, one, met);
    stay_if_in_the_way(c, one, met);
}

}  // namespace species
