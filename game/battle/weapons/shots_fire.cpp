// shots_fire.cpp - the rewrite, family OURS_SHOTS: a shot leaves the weapon that fires it, and a shot that bursts sends
// out others.
//
// Three of the port's functions for weapon sets (weapon_set.cpp) hang on these routines and on those of shots_ray.cpp:
// they change the number by which the game picks what a shot looks like and how it is thrown, and are asked here too.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "game/battle/sounds/battle_sounds.h"
#include "shots.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_SEAT_OF = ra(0x800F3170u);       // (a vehicle, a unit): its seat's number, -1 none
const u32 ROUTINE_TURN_OF_ANGLES = ra(0x800B1000u); // (-> three angles, -> the 3 x 3 matrix to make of them)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);    // (): the record of a new effect, 0 when there are too many
const u32 ROUTINE_MAKE_GLOW = ra(0x8008E3D8u);     // (an effect, the thing it stays with, ...): the effect
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);     // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_BURST_OF_LIGHT = ra(0x800871F0u); // (a small effect, how it looks, -> its place, its size, 0)
const u32 ROUTINE_NEW_DRAWN = ra(0x800ADA68u);     // (): the record of what is drawn for a thing
const u32 ROUTINE_MAKE_DRAWN = ra(0x800ADAD8u);    // (what is drawn, what kind of thing it is for, which of that kind)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 ROUTINE_BODY_RADIUS = ra(0x80081428u);   // (a body)
const u32 ROUTINE_ROOT = ra(0x80023488u);          // the square root of a number, both with 4096 for 1
// ours, each of them a routine of the game's too
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);
const u32 ROUTINE_MAKE_SHOT = ra(0x8010779Cu);     // (where, whether the battle is to know of it)
const u32 ROUTINE_MAKE_PUDDLE = ra(0x8010E1A0u);   // the same
const u32 ROUTINE_ANGLES_TO_LOOK_ALONG = ra(0x8010A73Cu);
const u32 ROUTINE_CHOOSE_PREY = ra(0x8010852Cu);   // (a shot): a thing, 0 none
const u32 ROUTINE_PLACE_BODY = ra(0x8010B7E0u);
const u32 ROUTINE_STRIKE_AT_ONCE = ra(0x8010C390u); // (a shot that is a beam)

const u32 SHOTS_LIST = ra(0x801198F8u);
const u32 SHOT_TYPES = ra(0x8011A698u);            // for each row of PROJECTILES.BIN, -> the type made of it
const u32 CLOCK = ra(0x800C0464u);

constexpr s32 QUARTER_TURN = 1024;
constexpr u32 WAVING = 77;                         // the shot whose weapon waves about by itself
constexpr u32 WITHOUT_MODEL = 83;                  // a shot that has none

u32 number_of(u32 the_shot) { return shot_type::number(shot::type(the_shot)) & 0xFFFF; }

// ---- leaving a weapon
// Whether the shots of a weapon leave level, however the weapon is held: grenades, bombs and the like
bool leaves_level(CPU* c, u32 weapon_numbers) {
    constexpr u32 V0 = 2, S4 = 20;                 // where weapon_set_thrown finds the number and the weapon
    const CPU before = *c;
    c->r[S4] = weapon_numbers;
    c->r[V0] = weapon::number(weapon_numbers);
    weapon_set_thrown(c);
    const u32 number = c->r[V0];
    *c = before;
    switch (number) {
    case 2: case 5: case 51: case 54: case 58: case 59: case 62: case 63: case 67: case 68: case 71: case 72: case 75: case 76:
        return true;
    default:
        return false;
    }
}

// how much of a pace goes along an angle from it
s32 pace_along(u32 mover, u32 angle) { return (s16)(unit::pace(mover) * cosine((s32)angle) >> 12); }

// How fast who fires goes the way the weapon looks: the shot has that speed too
s32 pace_of_shooter(CPU* c, u32 who, u32 held) {
    if (kind_of_thing(c, who) == KIND_VEHICLE) {
        const u32 type = vehicle::type(who);
        const bool on_mount = (held == vehicle::weapon(who) && vehicle_type::weapon_turns(type)) ||
                              (held == vehicle::second_weapon(who) && vehicle_type::second_weapon_turns(type));
        return on_mount ? pace_along(who, vehicle::weapon_facing(who)) : unit::pace(who);
    }
    const u32 ride = unit::vehicle(who);
    if (!ride) return unit::pace(who);
    const u32 seat = call_game(c, ROUTINE_SEAT_OF, ride, who);
    return pace_along(ride, vehicle::seat_facing(ride, seat));
}

// a part of a velocity; the game rounds what is a little below nothing to nothing
s32 part_of_speed(s32 heading, s32 speed) {
    const s32 part = heading * speed;
    return part < 0 && part > -ONE ? 0 : part >> 12;
}

// Where it looks and how fast it goes. `aside` is the angle it leaves at to one side
void aim(CPU* c, u32 the_shot, u32 who, u32 held, s32 aside) {
    const u32 numbers = weapon::type(held);
    s32 pace = pace_of_shooter(c, who, held);
    s32 tilt = (s32)weapon_type::tilt(numbers);
    if (leaves_level(c, numbers)) tilt = pace = 0;
    if (number_of(the_shot) == WAVING) {
        const s32 now = (s32)mem_read32(CLOCK);
        aside = cosine(now * 128) >> 4;
        tilt = (sine(now * 256) - 256) >> 5;
    }
    set(shot::heading, the_shot, turned(unit::aim_tilt, who, {0, -sine(tilt), cosine(tilt)}, {0, 0, 0}));
    set(shot::heading, the_shot, turned(unit::body_turn, who, get(shot::heading, the_shot), {0, 0, 0}));
    if (aside) set(shot::heading, the_shot, turned_around(get(shot::heading, the_shot), aside));

    const s32 speed = (s16)(weapon_type::shot_speed(weapon::type(unit::in_hand(who))) + pace);
    const Vector heading = get(shot::heading, the_shot);
    set(shot::velocity, the_shot, {part_of_speed(heading.x, speed), part_of_speed(heading.y, speed), part_of_speed(heading.z, speed)});
    shot::speed.set(the_shot, (s16)speed);
    if (shot::thrust(the_shot) < speed) shot::thrust.set(the_shot, (u16)speed);
}

// its model looks where it goes; models stand upright, so a quarter of a turn is taken off
void turn_model(CPU* c, u32 the_shot) {
    const u32 heading_at = shot::heading.at(the_shot, 0), angles_at = shot::angles.at(the_shot, 0);
    call_game(c, ROUTINE_ANGLES_TO_LOOK_ALONG, the_shot, mem_read32(heading_at), mem_read32(heading_at + 4), angles_at);
    mem_write16(angles_at, (u16)(mem_read16(angles_at) - QUARTER_TURN));
    mem_write16(angles_at + 2, (u16)((QUARTER_TURN - mem_read16(angles_at + 2)) & (ONE - 1)));
    call_game(c, ROUTINE_TURN_OF_ANGLES, angles_at, shot::turned.at(the_shot, 0));
}

// ---- what is seen of it
// The model it is drawn as, unless it is nothing but light
void give_model(CPU* c, u32 the_shot) {
    const u32 type = shot::type(the_shot);
    if (number_of(the_shot) == WITHOUT_MODEL || shot_type::beam(type) || shot_type::seeks_aside(type)) return;
    const u32 drawn = call_game(c, ROUTINE_NEW_DRAWN);
    const u32 kind = kind_of_thing(c, the_shot);
    drawn_thing::mesh.set(drawn, 0);
    drawn_thing::figure.set(drawn, 0);
    call_game(c, ROUTINE_MAKE_DRAWN, drawn, kind, number_of(the_shot));
    shot::model.set(the_shot, drawn);
}

struct Glow { u32 look, colour, size, unknown_3, unknown_4; };     // the colour is blue, green and red

void add_glow(CPU* c, u32 the_shot, const Glow& glow) {
    constexpr u32 UNKNOWN_1 = 1, UNKNOWN_2 = (u32)-1;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    shot::trail.set(the_shot, call_game(c, ROUTINE_MAKE_GLOW, {effect, the_shot, glow.look, glow.colour, glow.size, UNKNOWN_1, UNKNOWN_2,
                                                               glow.unknown_3, glow.unknown_4, 0, 0}));
}

// Some shots are a light that flies and not a model. out: whether this is one. The last glow is the one it keeps
bool give_glow(CPU* c, u32 the_shot) {
    constexpr u32 V1 = 3;                          // where weapon_set_trail finds the shot's number
    const CPU before = *c;
    c->r[V1] = number_of(the_shot);
    weapon_set_trail(c);
    const u32 number = c->r[V1];
    *c = before;

    constexpr u32 WHITE = 0x808080;
    switch (number) {
    case 23:
        add_glow(c, the_shot, {3, 0x002040, 250, 3, 0});
        add_glow(c, the_shot, {24, 0x204070, 320, 31, 1});
        break;
    case 61:
        add_glow(c, the_shot, {3, 0x202040, 300, 3, 0});
        add_glow(c, the_shot, {24, 0x507080, 380, 31, 1});
        break;
    case 19: add_glow(c, the_shot, {3, WHITE, 300, 3, 0}); break;
    case 42: add_glow(c, the_shot, {3, WHITE, 200, 3, 0}); break;
    case 0: case 1: case 14: case 15: case 16: case 17: case 39: case 56: case 64:
        if (shot::state(the_shot) & shot::BETTER_WEAPON) add_glow(c, the_shot, {80, WHITE, 200, 3, 0});
        else add_glow(c, the_shot, {73, WHITE, 120, 3, 0});
        break;
    default:
        return false;
    }
    return true;
}

// ---- bursting
// So fast that what falls from this height comes down at the end of its range
u32 speed_to_reach(CPU* c, s32 height, u32 range) {
    constexpr u32 USUAL_RANGE = 512, FALL = 0xA000;
    const u32 fall = std::max((u32)abs(height), 1u);
    return (range ? range : USUAL_RANGE) * call_game(c, ROUTINE_ROOT, FALL / fall) >> 12;
}

// the angle between two of so many shots: 512, or less for them all to fit in half a turn
u32 angle_between(s32 count) {
    constexpr s32 WIDEST = 512, HALF_TURN = 2048;
    return count <= 0 ? 0 : (u32)std::min(WIDEST, HALF_TURN / count);
}

u32 new_child(CPU* c, u32 child_type) {
    if (game_list::used(SHOTS_LIST) >= shots_most()) return 0;
    const u32 maker = shot_type::kind(child_type) == shot_type::PUDDLE ? ROUTINE_MAKE_PUDDLE : ROUTINE_MAKE_SHOT;
    return call_game(c, maker, call_game(c, ROUTINE_TAKE_PLACE), 1);
}

// one of the shots that another bursts into
void send_child(CPU* c, u32 parent, u32 child_type, const Vector& ahead, u32 angle, u32 between, u32 speed) {
    const u32 child = new_child(c, child_type);
    if (!child) return;
    call_method(c, shot::routines(child), LAUNCH, child, child_type, shot::owner(parent));
    give_model(c, child);
    const u32 by_chance = between * (random_number(c) & (ONE - 1)) >> 12;
    set(shot::heading, child, turned_around(ahead, (s32)(angle - between / 2 + by_chance)));
    set(shot::velocity, child, scaled(get(shot::heading, child), (s32)speed));
    shot::speed.set(child, (s16)speed);
    const u32 from = shot::place.at(parent, 0), to = shot::place.at(child, 0);
    mem_write32(to, mem_read32(from));                     // two words, as everywhere the game copies a place
    mem_write32(to + 4, mem_read32(from + 4));
    call_game(c, ROUTINE_PLACE_BODY, child);
    shot::weapon.set(child, shot::weapon(parent));
}

void show_burst(CPU* c, u32 child_type, u32 place_at) {
    constexpr u32 RED = 0x0000C0, BLUE = 0xC00000, SIZE = 400;
    for (u32 i = 0; i < 4; i++) {
        const u32 base = shot_type::temperature(child_type) > 0 ? RED : BLUE;
        const u32 colour = base + ((random_number(c) & 127) << 8);
        for (const u32 look : {4u, 6u}) show_flame(c, place_at, look, SIZE, colour, QUARTERED);
    }
}

}

// GAME 8010B81C: a shot that was made and launched leaves the weapon in its owner's hands.
// in: the shot, the angle it leaves at to one side
void leave_weapon(CPU* c) {
    const u32 the_shot = c->r[4];
    const s32 aside = (s16)c->r[5];
    const u32 who = shot::owner(the_shot), held = unit::in_hand(who), type = shot::type(the_shot);
    const u32 place_at = shot::place.at(the_shot, 0), last_at = shot::last_place.at(the_shot, 0);
    for (u32 word = 0; word < 8; word += 4) {
        const u32 value = mem_read32(weapon::muzzle.at(held, 0) + word);
        mem_write32(place_at + word, value);
        mem_write32(last_at + word, value);
    }
    aim(c, the_shot, who, held, aside);
    turn_model(c, the_shot);

    if (give_glow(c, the_shot)) clear_flag(shot::body_flags, the_shot, shot::SHOWN);
    else give_model(c, the_shot);
    if (shot_type::beam(type)) {
        call_game(c, ROUTINE_STRIKE_AT_ONCE, the_shot);
        clear_flag(shot::body_flags, the_shot, shot::SHOWN);
    }
    if (shot_type::kind(type) == shot_type::SEEKER) {
        shot::prey.set(the_shot, call_game(c, ROUTINE_CHOOSE_PREY, the_shot));
        shot::choose_again.set(the_shot, (s16)shot_type::choose_every(type));
    }
}

// GAME 8010CBE8: the end of a shot that bursts into others: they leave in a half circle before it, or a puddle stays.
// in: the shot
void burst(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 type = shot::type(the_shot), place_at = shot::place.at(the_shot, 0);
    if (shot_type::child(type) < 0) return;
    play_sound(c, sounds::BURST, the_shot);
    const s32 facing = (s16)mem_read16(shot::angles.at(the_shot, 0) + 2);
    const Vector ahead = {sine(facing), 0, cosine(facing)};
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place_at);
    const u32 child_type = mem_read32(SHOT_TYPES + (u32)shot_type::child(type) * 4);
    const bool all_light = shot_type::seeks_aside(child_type);
    const s32 height = shot::place(the_shot, 1) - ground;
    const s32 radius = (s32)call_game(c, ROUTINE_BODY_RADIUS, the_shot + thing::BODY);
    constexpr s32 CLEAR_OF_GROUND = 64;
    u32 speed = shot_type::top_speed(child_type);
    if (height + radius >= 0) shot::place.set(the_shot, 1, (s16)(ground - (radius + CLEAR_OF_GROUND)));
    else if (!all_light && shot_type::kind(type) == shot_type::CLUSTER) speed = speed_to_reach(c, height, shot_type::range(child_type));

    const s32 count = shot_type::children(type);
    const u32 between = angle_between(count);
    u32 angle = (0 - between * (u32)(count - 1)) >> 1;
    for (s32 i = 0; i < count; i++, angle += between) send_child(c, the_shot, child_type, ahead, angle, between, speed);

    if (all_light) {
        constexpr u32 LOOK = 1, SIZE = 768;
        call_game(c, ROUTINE_MAKE_BURST_OF_LIGHT, {call_game(c, ROUTINE_NEW_SPARK), LOOK, place_at, SIZE, 0});
    } else {
        show_burst(c, child_type, place_at);
    }
}

}
