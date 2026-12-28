// bodies_warmth.cpp - the rewrite, family OURS_BODIES (bodies.h): how warm things are. Each has a warmth of its own that goes
// towards the temperature of the place it is in: that of the map, or of a zone of the rules that freezes or warms. Above 50
// degrees a thing burns and loses life, and at 100 below 0 it is a block of ice.
#include "bodies.h"
#include <cstdlib>

namespace bodies {
namespace {

const u32 HOTTEST = ra(0x800B57F0u);                  // in degrees: what hits a thing cannot make it hotter
constexpr s32 COLDEST = -300 * A_DEGREE;
constexpr s32 COLD_AS_ICE = -100 * A_DEGREE;

// The temperature of the last of the rules' zones a place is in that has one, or else the map's
s32 warmth_of_place(CPU* c, u32 place) {
    const u32 ROUTINE_ZONES_AT = ra(0x800EC824u);     // (-> a place, -> where to list them): how many of the rules' zones it is in
    const StackRoom list(c, 8);                       // for two; the port has a place of its own for more (zone_here_place)
    for (u32 left = call_game(c, ROUTINE_ZONES_AT, place, list.address()); left; left--) {
        const u32 zone = mem_read32(zone_here_place(list.address(), (left - 1) * 4));
        if (sensor::mode(zone) == sensor::TEMPERATURE_ZONE) return (s32)sensor::strength(zone) * A_DEGREE;
    }
    return usual_temperature() * A_DEGREE;
}

void take_own_colour(u32 one) { thing::colour.set(one, thing::own_colour(one)); }

// What is left of its difference to the place a step later
s32 warmth_after_step(CPU* c, u32 one, s32 around) {
    constexpr s32 WARMS_SLOWLY_BELOW = -19150;        // so cold it stays for a while: 1 in a step
    const s32 warmth = thing::warmth(one);
    if (warmth < WARMS_SLOWLY_BELOW) return warmth + 1;
    const u32 kept = call_method(c, thing::routines(one), WARMTH_KEPT, one);
    return (s32)((u32)(warmth - around) * kept) / 4096 + around;
}

// How high the top of its body is
s32 top_of(u32 its_body) {
    const s32 middle = body::y(its_body);
    switch (body::shape(its_body)) {
    case body::BALL: return middle - body::radius(its_body);
    case body::PILLAR: return middle - body::pillar_height(its_body) / 2;
    case body::BOX: return middle - body::box_height(its_body) / 2;
    default: return 0;
    }
}

// Smoke or a flame that stays with a thing for a while, so far from it
struct Glow { u32 colour, size, steps; };
void show_glow(CPU* c, u32 one, const Vector& aside, const Glow& glow) {
    const u32 ROUTINE_MAKE_GLOW = ra(0x8008E3D8u);    // (an effect, the thing, its first picture, its colour, its size, how it
                                                      // mixes, for how many steps, its last picture, steps for each, 1: it begins
                                                      // at any of them, -> how far from the thing)
    constexpr u32 FIRST_PICTURE = 33, LAST_PICTURE = 40, STEPS_FOR_EACH = 1, BEGINS_AT_ANY = 1;
    const StackRoom room(c, effects::PLACE_BYTES);
    write_vector(room.address(), aside);
    const u32 effect = effects::take_effect(c);
    call_game(c, ROUTINE_MAKE_GLOW, {effect, one, FIRST_PICTURE, glow.colour, glow.size, seen_effect::ADDED, glow.steps, LAST_PICTURE,
                                     STEPS_FOR_EACH, BEGINS_AT_ANY, room.address()});
}

// It burns: the hotter, the sooner it loses the next point of its life, and then flames come out of it
void burn(CPU* c, u32 one) {
    const u32 ROUTINE_FEEL_PAIN = ra(0x800CD96Cu);    // (a mind, how much)
    constexpr u32 BURNT_A_DEGREE = 54, A_POINT = 4096;
    constexpr s32 OUT_OF_BODY = 32, OVER_TOP = 128;
    const s32 warmth = thing::warmth(one);
    thing::burnt.set(one, thing::burnt(one) + (u32)((warmth - BURNS_FROM) / A_DEGREE) * BURNT_A_DEGREE);

    // a place at the edge of its body, at any height; drawn by chance in every step, also when no flame comes of it
    const u32 its_body = one + thing::BODY;
    const s32 radius = (s16)(call_game(c, ra(0x80081428u), its_body) + OUT_OF_BODY);
    const Direction way = direction_at(random_number(c));
    const s32 top = (s16)top_of(its_body);
    const s32 height = (s32)(random_number(c) & ANGLE_MASK);
    const Vector at_edge = {radius * way.x >> 12, (s16)((top - thing::y(one)) * height >> 12), radius * way.z >> 12};

    const u32 lost = thing::burnt(one) / A_POINT;
    if (!lost) return;
    thing::burnt.set(one, thing::burnt(one) % A_POINT);
    show_glow(c, one, at_edge, {0x808080, (u32)(warmth / A_DEGREE + 64) & 0xFFFF, 20});
    show_glow(c, one, {-at_edge.x / 2, top - thing::y(one) - OVER_TOP, -at_edge.z / 2}, {0x505050, 400, 10});
    call_method(c, thing::routines(one), TAKE_HARM, one, lost);
    if (kind_of_thing(c, one) != KIND_UNIT) return;
    call_game(c, ROUTINE_FEEL_PAIN, one + unit::MIND, lost);
    set_ending(one, unit::BURNT);
}
}  // namespace

void step_warmth(CPU* c, u32 one) {
    constexpr s32 NEAR = 4 * A_DEGREE;                // a cold thing that is so near is as warm as its place
    clear_flag(thing::body_flags, one, unit::IN_ICE);
    const bool is_unit = kind_of_thing(c, one) == KIND_UNIT;
    const s32 around = is_unit ? warmth_of_place(c, one + thing::POSITION) : usual_temperature() * A_DEGREE;

    const bool shielded = is_unit && (s16)powerup_slot(one, toy::SHIELD) == (s32)toy::SHIELD;
    if (shielded || (thing::warmth(one) == around && around == usual_temperature() * A_DEGREE)) {
        thing::warmth.set(one, around);
        thing::burnt.set(one, 0);
        return take_own_colour(one);
    }

    const s32 warmth = warmth_after_step(c, one, around);
    thing::warmth.set(one, warmth);
    if (warmth < 0 && std::abs(warmth - around) < NEAR) {
        thing::warmth.set(one, around);
        return take_own_colour(one);
    }
    if (warmth > BURNS_FROM) burn(c, one);
    else if (warmth <= COLD_AS_ICE) set_flag(thing::body_flags, one, unit::IN_ICE);
}

// ENG 80076214: a step of a thing's warmth. in: the thing
void warmth_step(CPU* c) { step_warmth(c, c->r[4]); }

// ENG 80076714: something hot or cold touches a thing.
// in: the thing, how much; 0: that is a temperature in degrees, and the thing's goes halfway to it; not 0: it is added
void take_heat(CPU* c) {
    const u32 one = c->r[4];
    const s32 heat = (s32)c->r[5];
    s32 warmth = thing::warmth(one);
    if (c->r[6]) {
        warmth += heat;
    } else {
        if (warmth <= COLD_AS_ICE && heat < 0) return;
        warmth = (warmth + heat * A_DEGREE) >> 1;
        const s32 hottest = (s32)mem_read32(HOTTEST);
        if (warmth >> 6 > hottest) warmth = hottest * A_DEGREE;
    }
    thing::warmth.set(one, warmth >> 6 < -99 ? COLDEST : warmth);
}
}  // namespace bodies
