// bodies_move.cpp - the rewrite, family OURS_BODIES (bodies.h): a body that slides over the ground, flies and falls; how far
// it went; whether two touch; and a unit that something heavy runs over.
#include "game/battle/sounds/battle_sounds.h"
#include "bodies.h"
#include <algorithm>
#include <cstdlib>

namespace bodies {
namespace {

bool is_crate_or_toy(CPU* c, u32 one) {
    const u32 kind = kind_of_thing(c, one);
    return kind == KIND_CRATE || kind == KIND_TOY;
}

bool is_on_map(s32 x, s32 z) {
    constexpr s32 MARGIN = 256;
    const auto edge = [](u32 usa_address) { return (s32)(s16)mem_read16(usa_address); };
    const u32 WEST = ra(0x800C04FCu), NORTH = ra(0x800C0504u), EAST = ra(0x800C0510u), SOUTH = ra(0x800C0518u);
    return x > edge(WEST) + MARGIN && z > edge(NORTH) + MARGIN && x < edge(EAST) - MARGIN && z < edge(SOUTH) - MARGIN;
}

// A crate or a toy slides the way it was pushed. At the edge of the map that way lights up, and it turns back
void slide(CPU* c, u32 one) {
    constexpr u32 GLOW_SIZE = 700;
    const s32 pace = (s16)thing::pace(one);
    if (!pace) return;
    Direction way = direction_at(thing::heading(one));
    const s32 next_x = (s16)(thing::x(one) + (way.x * pace >> 12)), next_z = (s16)(thing::z(one) + (way.z * pace >> 12));
    if (!is_on_map(next_x, next_z)) {
        effects::make_edge_glow_at(effects::take_small_effect(c), {next_x, thing::y(one), next_z}, GLOW_SIZE);
        thing::heading.set(one, (u16)((thing::heading(one) + HALF_A_TURN) & ANGLE_MASK));
        way = direction_at(thing::heading(one));
    }
    add_to(thing::x, one, way.x * pace >> 12);
    add_to(thing::z, one, way.z * pace >> 12);
    set_flag(thing::body_flags, one, unit::MOVED);
}

// It has come down as far as the ground. Where that is too steep a crate or a toy slides on downhill, still falling
void come_down(CPU* c, u32 one, s32 ground) {
    const u32 ROUTINE_GROUND_NORMAL = ra(0x800A9794u);   // (x, z, -> where to): the direction square to the ground
    const u32 ROUTINE_TOO_STEEP = ra(0x800A9858u);       // (x, z): 1 where no one can stand
    constexpr s16 AT_REST = 1;                           // what the game leaves to all others: next to nothing
    const bool slides = is_crate_or_toy(c, one);
    if (slides) {
        const StackRoom room(c, effects::PLACE_BYTES);
        const s32 x = thing::x(one), z = thing::z(one);
        call_game(c, ROUTINE_GROUND_NORMAL, (u32)x, (u32)z, room.address());
        if (call_game(c, ROUTINE_TOO_STEEP, (u32)x, (u32)z)) {
            const Vector normal = vector_at(room.address());
            add_to(thing::x, one, normal.x >> 7);
            add_to(thing::z, one, normal.z >> 7);
            thing::y.set(one, (s16)ground_height(c, one + thing::POSITION));
            thing::pace.set(one, 0);
            return;
        }
    }
    thing::y.set(one, (s16)ground);
    clear_flag(thing::body_flags, one, unit::IN_AIR | unit::JUMPED | unit::SPUN);
    set_flag(thing::body_flags, one, unit::ON_THING);
    end_launch(c, one);
    thing::speed.set(one, 1, slides ? 0 : AT_REST);
}

void fall(CPU* c, u32 one, s32 ground) {
    const s32 speed = thing::speed(one, 1);
    add_to(thing::y, one, speed >> SPEED_SHIFT);
    thing::speed.set(one, 1, (s16)(speed + GRAVITY));
    if (thing::y(one) >= ground) come_down(c, one, ground);
    set_flag(thing::body_flags, one, unit::MOVED);
}
}  // namespace

void step_body(CPU* c, u32 one) {
    clear_flag(thing::body_flags, one, unit::MOVED);
    set_flag(thing::body_flags, one, unit::TURNED);
    if (is_crate_or_toy(c, one)) slide(c, one);

    const s32 ground = ground_height(c, one + thing::POSITION);
    clear_flag(thing::body_flags, one, unit::ON_THING);
    if (thing::body_flags(one) & (unit::IN_AIR | unit::JUMPED)) {
        fall(c, one, ground);
    } else if (thing::body_flags(one) & unit::ON_FOOT) {
        thing::y.set(one, (s16)ground);
        thing::speed.set(one, 1, 0);
    }
    if (thing::speed(one, 0) || thing::speed(one, 1) || thing::speed(one, 2)) set_flag(thing::body_flags, one, unit::MOVED);

    if (kind_of_thing(c, one) != KIND_FOUR && call_method(c, thing::routines(one), STANDS_ALONE, one))
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, one + thing::ANGLES, thing::turned.at(one, 0));
    call_game(c, ROUTINE_CHANGE_SECTOR, one, 0);
    call_game(c, ROUTINE_BODY_FOLLOWS, one);
    step_warmth(c, one);
}

// ENG 80075AC8: a step of a body by the speed it has. in: the thing
void body_step(CPU* c) { step_body(c, c->r[4]); }

// ENG 80075F88: how far a thing's last step took it, along x and z together. in: the thing
u32 length_of_step(CPU* c) {
    const u32 one = c->r[4];
    const Vector before = vector_at(one + thing::LAST_PLACE);
    return (u32)(std::abs(thing::x(one) - before.x) + std::abs(thing::z(one) - before.z));
}

// ENG 800760A4: whether someone stands so near a thing that they touch, or in it. in: who, the thing
u32 is_beside(CPU* c) {
    const u32 ROUTINE_PLACE_IN_BODY = ra(0x800808ACu);   // (a body, a place, 1): a bit for each axis along which it is within
    const u32 ROUTINE_HALF_WIDTH = ra(0x80080F24u);      // (a body, an angle): how far it reaches from its middle
    constexpr u32 ALONG_X_AND_Z = 5, STRAIGHT_AHEAD = 0;
    const u32 one = c->r[4], other = c->r[5], other_body = other + thing::BODY;
    if ((call_game(c, ROUTINE_PLACE_IN_BODY, other_body, one + thing::POSITION, 1) & ALONG_X_AND_Z) == ALONG_X_AND_Z) return 1;
    const s32 across = shots::apart(thing::x(one), thing::x(other)), along = shots::apart(thing::z(one), thing::z(other));
    const u32 half = call_game(c, ROUTINE_HALF_WIDTH, one + thing::BODY, STRAIGHT_AHEAD);
    const u32 other_half = call_game(c, ROUTINE_HALF_WIDTH, other_body, STRAIGHT_AHEAD);
    const u32 near = half + other_half * 2;
    return (u32)(across * across) + (u32)(along * along) < near * near;
}

// ---------------------------------------------------------------- a unit is run over
namespace {
constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39, CYBORG = 31, OTHER_CYBORG = 38;   // types of unit too heavy for it

// Flat on the ground, and planted there, until it springs up again. What it carries or holds up it loses
void flatten(CPU* c, u32 buddy, s32 ground) {
    const u32 ROUTINE_CARRIES = ra(0x800546F8u);     // (a unit): 1 if it carries a crate
    const u32 ROUTINE_GRAB = ra(0x8005B35Cu);        // (a unit, another): that is the one it holds up now, 0 none
    constexpr s16 NEARLY_FLAT = -3840;               // of unit::lean
    constexpr u32 SOUND = 3;
    constexpr s32 HOW_LOUD = 3000;
    unit::thrown_z.set(buddy, 0);
    unit::thrown_y.set(buddy, 0);
    unit::thrown_x.set(buddy, 0);
    unit::y.set(buddy, (s16)ground);
    if (!(unit::body_flags(buddy) & unit::PLANTED)) {
        unit::lean.set(buddy, unit::LEAN_UP, NEARLY_FLAT);
        set_flag(unit::body_flags, buddy, unit::PLANTED);
        sounds::play(SOUND, buddy + unit::POSITION, HOW_LOUD);
    }
    unit::lean_speed.set(buddy, unit::LEAN_UP, 0);
    if (call_game(c, ROUTINE_CARRIES, buddy)) call_method(c, unit::routines(buddy), PUT_DOWN, buddy);
    if (unit::grabbed(buddy)) call_game(c, ROUTINE_GRAB, buddy, 0);
    if (unit::held_by(buddy)) call_game(c, ROUTINE_GRAB, unit::held_by(buddy), 0);
}

void push_away(u32 buddy, const Direction& way, s32 pace) {
    unit::thrown_x.set(buddy, (u16)(unit::thrown_x(buddy) - (pace * way.x >> 4)));
    unit::thrown_z.set(buddy, (u16)(unit::thrown_z(buddy) - (pace * way.z >> 4)));
}
}  // namespace

// ENG 800787D4: something heavy, that rolls or falls, meets a unit. A slow one pushes it away; a fast one flattens it
// if it stands on the ground. in: what rolls, the unit
void run_over(CPU* c) {
    constexpr s32 FLATTENS_FROM = 641;
    const u32 roller = c->r[4], buddy = c->r[5];
    switch (unit_type::number(unit::type(buddy))) {
    case SUPERBUDDY: case OTHER_SUPERBUDDY: case CYBORG: case OTHER_CYBORG: return;
    }
    const u32 its_body = roller + thing::BODY, buddy_body = buddy + unit::BODY;
    const Direction way = direction_at(call_game(c, ROUTINE_ANGLE_OF, (u32)(body::x(its_body) - body::x(buddy_body)),
                                                 (u32)(body::z(its_body) - body::z(buddy_body))));      // from the unit to it
    const auto along_way = [&](s32 x, s32 z) { return x * way.x + z * way.z; };
    const s32 speed_x = thing::speed(roller, 0), speed_z = thing::speed(roller, 2);
    const s32 towards_buddy = -along_way(speed_x, speed_z) >> 12;
    const s32 nearing = along_way(speed_x - unit::speed_x(buddy), speed_z - unit::speed_z(buddy)) >> 12;   // below 0: they come nearer
    const s32 blow = std::max<s32>(towards_buddy, thing::speed(roller, 1));

    const u32 place = buddy + unit::POSITION;
    const bool is_flat = unit::body_flags(buddy) & unit::PLANTED;
    if (is_flat || (unit::y(buddy) >= ground_height(c, place) && blow >= FLATTENS_FROM)) return flatten(c, buddy, ground_height(c, place));
    if (nearing < 0) push_away(buddy, way, std::abs((s16)thing::pace(roller)));
}
}  // namespace bodies
