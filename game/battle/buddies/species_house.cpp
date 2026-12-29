// species_house.cpp - the rewrite, family OURS_SPECIES: the animals that live in a house of the level. When the computer
// tells one to go home it jumps in and is not seen until it is told to come out; the house shakes each time.
#include "species.h"
#include "game/battle/maths/calculations.h"
#include <algorithm>

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_GO_IN = ra(0x80091FC4u);            // (a piece of scenery, a unit): the unit is in it
const u32 ROUTINE_COME_OUT = ra(0x80091FECu);         // (a piece of scenery, a unit): the unit is not in it any more
const u32 ROUTINE_SWAYS = ra(0x80091A50u);            // (a piece of scenery): it takes a step from now on, until it stands still again
const u32 ROUTINE_BODY_SIZE = ra(0x80081428u);        // (a body) -> how big it is across

bool goes_home(u32 one) { return unit::state_flags(one) & unit::GOES_HOME; }
bool is_at_house(u32 one) { return biped::flags(one) & biped::AT_HOUSE; }
bool is_seen(u32 one) { return unit::body_flags(one) & unit::SHOWN; }

void show_with_load(u32 one, bool seen) {
    for (const u32 thing : {one, unit::carries(one)}) {      // SHOWN is the same bit for all
        if (!thing) continue;
        if (seen) set_flag(unit::body_flags, thing, unit::SHOWN);
        else clear_flag(unit::body_flags, thing, unit::SHOWN);
    }
}

s16 bottom_of(u32 of_body) { return (s16)(body::y(of_body) * 2 - top_of(of_body)); }

// It jumps off the way it looks at that moment
void jump(u32 one, u32 angle) {
    const Flat way = direction_at(angle);
    const s32 speed = unit_type::top_speed(unit::type(one));
    unit::speed_x.set(one, (s16)(speed * (s16)way.x >> 6));
    unit::speed_y.set(one, (s16)(-speed * 64));
    unit::speed_z.set(one, (s16)(speed * (s16)way.z >> 6));
}

// ---------------------------------------------------------------- the house shakes
bool is_swinging(u32 house) { return scenery::bend(house, 0) || scenery::bend(house, 1); }

// It leans away from who went in or came out, and splinters fly between the two
void shake_house(CPU* c, u32 one, u32 house) {
    constexpr s32 LEANS = 20, LEANS_MOST = 2048;
    constexpr u32 SPLINTERS = 21, HOW_MANY = 6;
    if (!can_be_lived_in(c, house) || is_swinging(house)) return;
    const u32 angle = maths::angle_of(thing::x(house) - unit::x(one), thing::z(house) - unit::z(one));
    const Flat to_house = direction_at(angle);
    const Vector back = {-to_house.x, 0, -to_house.z};
    // the game adds this to a lean it never set
    const auto lean = [&](s32 way) { return (s16)std::min(std::max(way * LEANS / 64, -LEANS_MOST), LEANS_MOST); };
    scenery::lean.set(house, 0, lean(back.x));
    scenery::lean.set(house, 1, lean(back.z));

    const u32 its_body = house + thing::BODY;
    const s32 across = (s32)call_game(c, ROUTINE_BODY_SIZE, its_body);
    const StackRoom room(c, 2 * position::SIZE);
    const u32 way = room.address(), side = room.at(position::SIZE);
    shots::write_vector(way, back);
    shots::write_vector(side, {thing::x(house) + (product(back.x, across) >> 12), (top_of(its_body) + bottom_of(its_body)) / 2,
                               thing::z(house) + (product(back.z, across) >> 12)});
    for (u32 left = HOW_MANY; left > 0; left--) {
        call_game(c, ROUTINE_EFFECT_AT, SPLINTERS, side, way);
        call_game(c, ROUTINE_EFFECT_AT, SPLINTERS, body::x.at(one + unit::BODY), way);
    }
    call_game(c, ROUTINE_SWAYS, house);
    set_flag(scenery::flags, house, scenery::SLOPING);
}

// ---------------------------------------------------------------- in and out
void set_off(u32 one, u32 house) {
    const u32 angle = maths::angle_of(thing::x(house) - unit::x(one), thing::z(house) - unit::z(one));
    unit::facing.set(one, (s16)angle);
    biped::flags.set(one, biped::flags(one) | biped::AT_HOUSE);
    set_flag(unit::body_flags, one, unit::IN_AIR | unit::JUMPED);
    jump(one, angle);
}

void go_in(CPU* c, u32 one, u32 house) {
    shake_house(c, one, house);
    call_own(c, one, own_routine::NO_PUSH);
    clear_flag(unit::body_flags, one, unit::IN_AIR | unit::JUMPED);
    show_with_load(one, false);
    call_game(c, ROUTINE_GO_IN, house, one);
}

// It jumps out the way it came in and turns round to where it goes
void come_out(CPU* c, u32 one) {
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(one));
    const u32 house = house_of(one), looked_at = (u32)unit::facing(one);
    set_flag(unit::body_flags, one, unit::IN_AIR | unit::JUMPED);
    unit::facing.set(one, (s16)((looked_at + HALF_TURN) & ANGLE_MASK));
    jump(one, looked_at);
    if (house) {
        shake_house(c, one, house);
        unit::y.set(one, (s16)((ground + top_of(house + thing::BODY)) >> 1));
        call_game(c, ROUTINE_COME_OUT, house, one);
    } else {
        unit::y.set(one, (s16)ground);
    }
    show_with_load(one, true);
    biped::flags.set(one, biped::flags(one) & ~biped::AT_HOUSE);
}

bool is_free_for(CPU* c, u32 house, u32 one) {
    if (!house || kind_of(c, house) != KIND_SCENERY) return false;
    const u32 inhabitant = scenery::inhabitant(house);
    return !inhabitant || inhabitant == one;
}

}  // namespace

bool can_be_lived_in(CPU* c, u32 thing) {
    return kind_of(c, thing) == KIND_SCENERY && !(scenery::flags(thing) & scenery::WRECKED) &&
           scenery_type::flags(scenery::type(thing)) & scenery_type::SHEDS_LEAVES;
}

// Where its house is taken it stays outside, and that is all it does in that step
void house_animal_step(CPU* c, u32 one) {
    const u32 house = house_of(one);
    if (!goes_home(one)) {
        if (is_at_house(one)) come_out(c, one);
    } else if (!is_free_for(c, house, one)) {
        clear_flag(unit::state_flags, one, unit::GOES_HOME);
        show_with_load(one, true);
        return;
    } else if (is_seen(one)) {
        if (!is_at_house(one)) set_off(one, house);
        else if (unit::speed_y(one) >= 0) go_in(c, one, house);
    }
    step_on_two_legs(c, one);
}

// At home the crate stays there for good
u32 house_animal_put_down(CPU* c, u32 one) {
    const u32 load = unit::carries(one), answer = two_put_down(c, one);
    const u32 house = house_of(one);
    if (is_at_house(one) && load && house && can_be_lived_in(c, house)) end_for_good(c, load);
    return answer;
}

// ---------------------------------------------------------------- still called by their addresses
void house_animal_step(CPU* c) { house_animal_step(c, c->r[4]); }                  // ENG 80069E60
void house_animal_hold_load(CPU* c) { hold_load(c, c->r[4], IN_BOTH_HANDS); }      // ENG 8006A180
u32 house_animal_put_down(CPU* c) { return house_animal_put_down(c, c->r[4]); }    // ENG 8006A620
void house_shakes(CPU* c) { shake_house(c, c->r[4], c->r[5]); }                    // ENG 8006B910
void house_animal_comes_out(CPU* c) { come_out(c, c->r[4]); }                      // ENG 8006BCC0

}  // namespace species
