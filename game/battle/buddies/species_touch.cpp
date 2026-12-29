// species_touch.cpp - the rewrite, family OURS_SPECIES: what an animal has walked into after its step. It comes to stand on
// that thing, or is put back beside it. Buddies do the same in a way of their own (unit_bump.cpp).
#include "species.h"
#include "game/battle/maths/calculations.h"
#include <cstdlib>

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TOUCHED_THINGS = ra(0x8006CA58u);   // (kinds of thing, a body, -> where to list the things it is in) -> how many
const u32 ROUTINE_TOUCHED_BODIES = ra(0x8006CD34u);   // (the same, 1): the bodies, of which a thing may have several
const u32 ROUTINE_SET_TOUCHED = ra(0x80075788u);      // (a unit, a thing or 0): unit::touched, with its ties
const u32 ROUTINE_EDGE_AT = ra(0x80080F24u);          // (a body, an angle) -> how far its edge is from its middle that way
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u);     // (a unit): its body goes where it is

constexpr u32 WHAT_STANDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
constexpr u32 DEADLY = 999;                           // more than any unit's life

// What an animal's body is in, in the order the game finds it: things, or their bodies
class Found {
public:
    Found(CPU* c, u32 one, u32 routine) : cpu_(c), one_(one), routine_(routine), list_(c, TOUCHES_MOST * 4) { look(); }
    void look() { count_ = call_game(cpu_, routine_, WHAT_STANDS, one_ + unit::BODY, list_.address(), 1); }     // once more, from where it is now
    u32 count() const { return count_; }
    u32 operator[](u32 index) const { return mem_read32(list_.at(index * 4)); }

private:
    CPU* cpu_;
    u32 one_, routine_;
    StackRoom list_;
    u32 count_ = 0;
};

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
s32 room_between(CPU* c, u32 one, u32 other_body, u32 angle) {
    return (s32)(call_game(c, ROUTINE_EDGE_AT, other_body, angle) + call_game(c, ROUTINE_EDGE_AT, one + unit::BODY, angle)) + GAP;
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
bool find_side(CPU* c, u32 one, u32 thing, Spot& spot) {
    constexpr u32 A_QUARTER = 1024;
    const u32 came_from = maths::angle_of(unit::x(one) - thing::x(thing), unit::z(one) - thing::z(thing));
    for (const u32 angle : {(u32)(s32)(s16)came_from, (came_from + A_QUARTER) & ANGLE_MASK, 0u}) {
        const Flat way = direction_at(angle);
        const s32 distance = room_between(c, one, thing + thing::BODY, angle);
        spot = {so_far_from(thing::x(thing), way.x, distance), so_far_from(thing::z(thing), way.z, distance)};
        if (is_free_of_edges(spot)) return true;
    }
    return false;
}

void go_beside(CPU* c, u32 one, u32 thing, Found& found) {
    clear_vector(unit::thrown_x.at(one));
    Spot spot;
    const bool there_is_one = find_side(c, one, thing, spot);
    call_game(c, ROUTINE_SET_TOUCHED, one, thing);
    if (!there_is_one) return;
    unit::x.set(one, spot.x);
    unit::z.set(one, spot.z);
    call_game(c, ROUTINE_BODY_FOLLOWS, one);
    found.look();
    for (u32 i = 0; i < found.count(); i++) {
        if (found[i] == unit::carries(one) || found[i] == unit::touched(one)) continue;
        go_back(one);
        call_game(c, ROUTINE_BODY_FOLLOWS, one);
        return;
    }
}

// ---------------------------------------------------------------- on two legs
void go_beside_body(CPU* c, u32 one, u32 other_body) {
    clear_vector(unit::thrown_x.at(one));
    const u32 angle = maths::angle_of(unit::x(one) - body::x(other_body), unit::z(one) - body::z(other_body));
    const s32 distance = room_between(c, one, other_body, (u32)(s32)(s16)angle);
    const Flat way = direction_at(angle);
    unit::x.set(one, so_far_from(body::x(other_body), way.x, distance));
    unit::z.set(one, so_far_from(body::z(other_body), way.z, distance));
    call_game(c, ROUTINE_SET_TOUCHED, one, body::thing(other_body));
    if (!is_on_map(unit::x(one), unit::z(one))) go_back(one);
}

void meet_body(CPU* c, u32 one, u32 other_body) {
    if (!was_over(one, other_body)) return go_beside_body(c, one, other_body);
    const u32 thing = body::thing(other_body);
    unit::y.set(one, (s16)(top_of(other_body) - 1));
    if (kind_of(c, thing) != KIND_UNIT) return stand_on(c, one, thing);
    bounce_off(one);
    unit::push.set(one, 0);
}

bool is_its_own(u32 one, u32 thing) { return thing == unit::carries(one) || thing == unit::grabbed(one) || thing == unit::held_by(one); }

// Where it is now it may be in something else that reaches higher than it was: then it does not go anywhere in this step
void stay_if_in_the_way(CPU* c, u32 one, Found& bodies, u32 met) {
    call_game(c, ROUTINE_BODY_FOLLOWS, one);
    bodies.look();
    for (u32 i = 0; i < bodies.count(); i++) {
        if (body::thing(bodies[i]) != unit::carries(one) && bodies[i] != met && !was_over(one, bodies[i])) return go_back(one);
    }
}

}  // namespace

// The end of a step of an animal on four legs. The last thing it is in counts
void meet_things_on_four_legs(CPU* c, u32 one) {
    call_game(c, ROUTINE_SET_TOUCHED, one, 0);
    if (!(unit::body_flags(one) & unit::MOVED)) return;
    Found things(c, one, ROUTINE_TOUCHED_THINGS);
    if (!things.count()) return stand_on_nothing(c, one);
    u32 met = 0;
    for (u32 i = 0; i < things.count(); i++) {
        const Feels how = feels(c, one, things[i]);
        if (how == BURSTS) {
            call_own(c, one, own_routine::TAKE_HARM, DEADLY);
            return;
        }
        if (how == FEELS_IT && things[i] != unit::carries(one)) met = things[i];
    }
    if (!met) return;
    if (!was_over(one, met + thing::BODY)) return go_beside(c, one, met, things);
    unit::y.set(one, (s16)(top_of(met + thing::BODY) - 1));
    if (kind_of(c, met) == KIND_UNIT) bounce_off(one);
    else stand_on(c, one, met);
}

// The same for one on two legs, body by body
void meet_things_on_two_legs(CPU* c, u32 one) {
    call_game(c, ROUTINE_SET_TOUCHED, one, 0);
    if (!(unit::body_flags(one) & unit::MOVED)) return;
    Found bodies(c, one, ROUTINE_TOUCHED_BODIES);
    if (!bodies.count()) return stand_on_nothing(c, one);
    u32 met = 0;
    for (u32 i = 0; i < bodies.count(); i++) {
        const u32 thing = body::thing(bodies[i]);
        const Feels how = feels(c, one, thing);
        if (how == BURSTS) {
            call_own(c, one, own_routine::TAKE_HARM, DEADLY);
            return;
        }
        if (how == FEELS_IT && !is_its_own(one, thing)) met = bodies[i];
    }
    if (!met) return;
    meet_body(c, one, met);
    stay_if_in_the_way(c, one, bodies, met);
}

}  // namespace species
