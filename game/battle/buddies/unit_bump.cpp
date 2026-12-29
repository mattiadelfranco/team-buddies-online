// unit_bump.cpp - the rewrite's units family: what a unit's body is in after its step. It comes to stand on that thing
// or is put back beside it, and lands on another unit's head to that one's harm.
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/crates/crates.h"
#include "game/battle/teams/teams.h"
#include "game/battle/map/scenery.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's numbers
constexpr u32 DEADLY = 999;                          // more than any unit's life
constexpr u32 ENDS_OPENED = 3;                       // how a crate goes
constexpr u32 OPENED_VOICE = 34, SQUASHED_VOICE = 54;
constexpr u32 ROLLER = 31;                           // a type of unit that rolls over the others
constexpr u32 BULKY = 5, BULKY_PLACED = 39, OTHER_ROLLER = 38;   // types it does not
constexpr u32 NEXT_TRY = 512;                        // an eighth of a turn
constexpr u32 WHAT_STANDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;

void drop_state(u32 buddy, u32 flags) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flags); }

// The bodies a unit's body is in now, in the order they are found
std::vector<u32> bodies_it_is_in(CPU* c, u32 buddy) { return physics::bodies_touching(c, WHAT_STANDS, buddy + unit::BODY, true); }

bool is_its_own(u32 buddy, u32 thing) {
    return thing == unit::carries(buddy) || thing == unit::grabbed(buddy) || thing == unit::held_by(buddy);
}

// The last of what it touches counts, whatever else it is in. Pumped up to the full it does not feel scenery, unless
// that pricks
struct Bump { u32 body; bool bursts; };              // 0: nothing but what it carries or what holds it
Bump find_bump(CPU* c, u32 buddy, const std::vector<u32>& touched) {
    Bump bump{0, false};
    for (const u32 other : touched) {
        const u32 thing = body::thing(other);
        if (unit::swollen(buddy) >= PUMPED_FULL && kind_of(c, thing) == KIND_SCENERY) {
            if (scenery_type::flags(scenery::type(thing)) & scenery_type::PRICKS) return {other, true};
        } else if (!is_its_own(buddy, thing)) {
            bump.body = other;
        }
    }
    return bump;
}

// ---------------------------------------------------------------- on its way into the battle
// Whatever it comes down on, but for another unit, it has arrived
void arrive_on(CPU* c, u32 buddy, u32 thing) {
    if (!(unit::state_flags(buddy) & unit::JUST_BORN) || kind_of(c, thing) == KIND_UNIT) return;
    drop_state(buddy, unit::JUST_BORN | unit::HELPLESS);
    unit::body_flags.set(buddy, (unit::body_flags(buddy) | unit::ON_FOOT) & ~unit::SPUN);
    bodies::end_launch(c, buddy);
    const u32 followed = teams::member_in_view(unit::team(buddy));
    if (followed) give_view_back(c, followed);
}

// A mission's black crate opens for whoever touches it
bool opens_black_crate(CPU* c, u32 buddy, u32 thing) {
    if (kind_of(c, thing) != KIND_CRATE || !(crate::flags(thing) & crate::BLACK)) return false;
    crates::open(c, thing, buddy);
    call_own(c, thing, own_routine::END, ENDS_OPENED);
    say(c, buddy, OPENED_VOICE);
    return true;
}

// ---------------------------------------------------------------- on top of it
bool is_squashed(u32 buddy, u32 other) {
    if (team::number(unit::team(other)) == team::number(unit::team(buddy))) return false;
    const u32 number = (u16)unit_type::number(unit::type(other));
    return number != BULKY && number != BULKY_PLACED && number != ROLLER && number != OTHER_ROLLER;
}

// It bounces off the head of another, which is hit if it is of another team
void bounce_off(CPU* c, u32 buddy, u32 other) {
    if (unit::team(other) != unit::team(buddy)) call_own(c, other, own_routine::HIT, buddy);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SPUN | unit::IN_AIR);
    if (unit_type::number(unit::type(buddy)) == ROLLER) {
        bodies::run_over(c, buddy, other);
        if (is_squashed(buddy, other)) say(c, buddy, SQUASHED_VOICE);
    }
    const Flat ahead = direction_at(unit::walk_angle(buddy));
    unit::speed_y.set(buddy, BOUNCE_UPWARDS);
    unit::push.set(buddy, 0);
    unit::speed_x.set(buddy, (s16)(ahead.x * BOUNCE_SPEED >> 6));
    unit::speed_z.set(buddy, (s16)(ahead.z * BOUNCE_SPEED >> 6));
}

// A sloping top pushes off who stands on it
void slide_off(CPU* c, u32 buddy, u32 thing) {
    if (kind_of(c, thing) != KIND_SCENERY || !(scenery::flags(thing) & scenery::SLOPING)) return;
    const u32 push = unit::thrown_x.at(buddy), speed = unit::speed_x.at(buddy);
    shots::write_vector(push, scenery_ours::pushed_off(thing, shots::vector_at(unit::x.at(buddy)), shots::vector_at(push), shots::vector_at(speed)));
}

// ---------------------------------------------------------------- beside it
// It comes to touch the thing from the side it is on; where that is off the map, from the next side that is not
void put_beside(u32 buddy, u32 other_body) {
    clear_vector(unit::thrown_x.at(buddy));
    u32 angle = maths::angle_of(unit::x(buddy) - body::x(other_body), unit::z(buddy) - body::z(other_body));
    const u32 its_way = (u32)(s32)(s16)angle;
    s32 apart = (s32)physics::reach_at(other_body, (s16)its_way);
    apart += (s32)physics::reach_at(buddy + unit::BODY, (s16)its_way) + GAP;
    do {
        const Flat way = direction_at(angle);
        unit::x.set(buddy, (s16)(body::x(other_body) + (product(way.x, apart) >> 12)));
        unit::z.set(buddy, (s16)(body::z(other_body) + (product(way.z, apart) >> 12)));
        angle += NEXT_TRY;
    } while (!is_on_map(unit::x(buddy), unit::z(buddy)));
}

void meet(CPU* c, u32 buddy, u32 other_body) {
    const u32 thing = body::thing(other_body);
    lists::touch(buddy, thing);
    if (top_of(other_body) < position::y(buddy + unit::LAST_PLACE)) return put_beside(buddy, other_body);
    unit::y.set(buddy, top_of(other_body) - 1);
    if (kind_of(c, thing) == KIND_UNIT) return bounce_off(c, buddy, thing);
    stand_on(c, buddy, thing);
    slide_off(c, buddy, thing);
}

// Where it has been put it may be in something else: then it does not go anywhere in this step
void stay_if_in_the_way(CPU* c, u32 buddy, u32 met) {
    physics::body_follows(buddy);
    bool blocked = false;
    for (const u32 other : bodies_it_is_in(c, buddy))
        if (body::thing(other) != unit::carries(buddy) && other != met) blocked = true;
    if (!blocked) return;
    unit::x.set(buddy, position::x(buddy + unit::LAST_PLACE));
    unit::z.set(buddy, position::z(buddy + unit::LAST_PLACE));
}

}  // namespace

s16 top_of(u32 of_body) {
    const s32 middle = (u16)body::y(of_body);
    switch (body::shape(of_body)) {
    case body::BALL: return (s16)(middle - body::radius(of_body));
    case body::PILLAR: return (s16)(middle - body::pillar_height(of_body) / 2);
    case body::BOX: return (s16)(middle - body::box_height(of_body) / 2);
    }
    return 0;
}

bool is_on_map(s16 x, s16 z) {
    return position::x(MAP_LEAST) < x && x < position::x(MAP_MOST) && position::z(MAP_LEAST) < z && z < position::z(MAP_MOST);
}

void stand_on(CPU* c, u32 one, u32 thing) {
    unit::body_flags.set(one, ((unit::body_flags(one) & ~unit::IN_AIR) | unit::ON_THING) & ~unit::SPUN);
    bodies::end_launch(c, one);
    const u32 before = unit::stands_on(one);
    unit::speed_y.set(one, 0);
    if (before) lists::watch_once_less(one, before);
    lists::start_to_watch(one, thing);
    unit::stands_on.set(one, thing);
}

void stand_on_nothing(u32 one) {
    if (const u32 before = unit::stands_on(one)) lists::watch_once_less(one, before);
    unit::stands_on.set(one, 0);
}

// Part of the turn of a unit whose last step took it somewhere. True: it was pumped up and has burst
bool bump_into_things(CPU* c, u32 buddy) {
    const std::vector<u32> touched = bodies_it_is_in(c, buddy);
    if (touched.empty()) {
        stand_on_nothing(buddy);
        return false;
    }
    const Bump bump = find_bump(c, buddy, touched);
    if (bump.bursts) {
        call_own(c, buddy, own_routine::TAKE_HARM, DEADLY);
        return true;
    }
    if (!bump.body) return false;
    const u32 thing = body::thing(bump.body);
    arrive_on(c, buddy, thing);
    const bool opened = opens_black_crate(c, buddy, thing);
    if (!opened) meet(c, buddy, bump.body);
    stay_if_in_the_way(c, buddy, opened ? 0 : bump.body);
    return false;
}

// Over its own stacking pad a unit holds its load where that would come down, not in its hands (unit_place_load)
void hold_load_over_pad(CPU* c, u32 buddy) {
    if (!unit::carries(buddy)) return;
    const u32 held_at = buddy + unit::CARRIED_AT;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    clear_vector(place);
    unit_place_to_put_down(buddy, place);
    const u32 its_pad = team::pad(unit::team(buddy));
    const s32 from_x = position::x(place) - pad::x(its_pad), from_z = position::z(place) - pad::z(its_pad);
    if (from_x > 0 && from_x < (u16)pad::width(its_pad) && from_z > 0 && from_z < (u16)pad::depth(its_pad)) {
        position::y.set(place, (s16)crates::top_of_pad(c, its_pad, place));
        mem_write32(held_at, mem_read32(place));
        mem_write32(held_at + 4, mem_read32(place + 4));
    } else {
        clear_vector(held_at);
    }
}
