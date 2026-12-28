// shots_ray.cpp - the rewrite, family OURS_SHOTS: the weapons whose shot is a ray. One sort lives for some steps and leaps
// from each thing it strikes to the next (lightning, flames); the other, a beam, strikes once, as it leaves the weapon.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "shots.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_POINTS_AT = ra(0x800725A4u);     // (a record, a thing): the record is to hear when the thing ends
const u32 ROUTINE_NO_LONGER = ra(0x80074B50u);     // the same two: it need not any more
const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);   // (a number)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 ROUTINE_FIND_ON_LINE = ra(0x8006E120u);  // (kinds of thing, from where, to where, a thing to pass by): a thing or 0
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);     // (a body, where its middle comes)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);     // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_BOLT = ra(0x80087574u);     // (a small effect, from where, to where, its width, how it looks, ...)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);    // (): the record of a new effect, 0 when there are too many
const u32 ROUTINE_MAKE_GLOW = ra(0x8008E3D8u);     // (an effect, the thing it stays with, ...): the effect
const u32 ROUTINE_MAKE_FLAME = ra(0x80086228u);    // (an effect, where, 0, how it looks, its size, ...): the effect
const u32 ROUTINE_SHOW = ra(0x80084868u);          // (which of the ready-made effects, -> a place, -> a direction or 0)
// ours, each of them a routine of the game's too
const u32 ROUTINE_CHOOSE_PREY = ra(0x8010852Cu);   // (a shot): a thing, 0 none
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);
const u32 ROUTINE_MAKE_BLAST = ra(0x8010DF64u);    // (where, whether the battle is to know of it)

const u32 SHOTS_LIST = ra(0x801198F8u);

constexpr u32 PLACE_BYTES = 8;                     // three numbers and two bytes that the game copies along
constexpr u32 STRUCK_BY_RAYS = 1 << KIND_UNIT | 1 << KIND_CRATE | 1 << KIND_VEHICLE | 1 << KIND_SCENERY;

// the rays with something of their own, by their row in PROJECTILES.BIN
constexpr u32 FIRE_11 = 11, VIOLET = 40, WIDE_68 = 68, DOWNWARDS = 76;

u32 number_of(u32 the_shot) { return shot_type::number(shot::type(the_shot)) & 0xFFFF; }
void hit(CPU* c, u32 one, u32 the_shot) { call_method(c, thing::routines(one), IS_HIT, one, the_shot); }
void show(CPU* c, u32 which, u32 place_at) { call_game(c, ROUTINE_SHOW, which, place_at, 0); }

void copy_place(u32 to, u32 from) {
    for (u32 word = 0; word < PLACE_BYTES; word += 4) mem_write32(to + word, mem_read32(from + word));
}

void show_bolt(CPU* c, u32 from, u32 to, u32 width, u32 look, u32 unknown = 0) {
    const u32 effect = call_game(c, ROUTINE_NEW_SPARK);
    call_game(c, ROUTINE_MAKE_BOLT, {effect, from, to, width, look, unknown});
}

// two flames, one around the other; colours are blue, green and red, a byte each
void show_strike(CPU* c, u32 place_at, u32 colour, u32 end_colour) {
    constexpr u32 LOOK = 4, UNKNOWN_4 = 4;
    for (const u32 size : {250u, 320u}) {
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        call_game(c, ROUTINE_MAKE_FLAME, {effect, place_at, 0, LOOK, size, UNKNOWN_4, colour, end_colour});
    }
}
void show_violet_strike(CPU* c, u32 place_at) { show_strike(c, place_at, 0x800080, 0x180018); }
void show_blue_strike(CPU* c, u32 place_at) { show_strike(c, place_at, 0x808000, 0x181800); }

// ---- the ray that leaps
// What it strikes in this step, 0 nothing: whoever sits in a vehicle is struck through it
u32 next_struck(CPU* c, u32 ray) {
    u32 prey = call_game(c, ROUTINE_CHOOSE_PREY, ray);
    if (prey && kind_of_thing(c, prey) == KIND_UNIT && unit::vehicle(prey)) {
        const u32 ride = unit::vehicle(prey);
        call_game(c, ROUTINE_NO_LONGER, ray, prey);
        call_game(c, ROUTINE_POINTS_AT, ray, ride);
        prey = ride;
    }
    const u32 last = shot::shooter(ray);
    if (last && last != shot::owner(ray)) call_game(c, ROUTINE_NO_LONGER, ray, last);
    shot::prey.set(ray, prey);
    shot::shooter.set(ray, prey);
    return prey;
}

// A leap uses up its length, and never less than this
void use_up_range(CPU* c, u32 ray, u32 prey) {
    constexpr s32 SHORTEST = 500;
    const Vector here = get(shot::place, ray);
    const u32 its_body = prey + thing::BODY;
    // (the port widens the numbers of a big map, `apart`, for y and z only)
    const s32 x = (s16)(here.x - body::x(its_body)), y = apart(here.y, body::y(its_body)), z = apart(here.z, body::z(its_body));
    const s32 length = (s32)call_game(c, ROUTINE_SQUARE_ROOT, (u32)(x * x + y * y + z * z));
    shot::range_left.set(ray, shot::range_left(ray) - std::max(length, SHORTEST));
}

void show_leap(CPU* c, u32 from, u32 to, u32 number) {
    if (number == VIOLET) {
        show_bolt(c, from, to, 160, 7);
        return;
    }
    const bool wide = number == WIDE_68;
    const u32 look = wide ? 3 : 2;
    show_bolt(c, from, to, wide ? 165 : 125, look);
    show_bolt(c, from, to, wide ? 60 : 50, look);
}

// a unit that was hurt glows, a little above its feet
void show_hurt(CPU* c, u32 one) {
    const StackRoom room(c, PLACE_BYTES);
    write_vector(room.address(), {0, -200, 0});
    mem_write16(room.address() + 6, 0);
    const auto glow = [&](u32 look, u32 colour, u32 size, u32 unknown_1, u32 unknown_2) {
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        return call_game(c, ROUTINE_MAKE_GLOW,
                         {effect, one, look, colour, size, unknown_1, unknown_2, look, 1, 1, room.address()});
    };
    const u32 first = glow(42, 0x808080, 580, (u32)-1, 1);
    glow(3, 0xA04040, 500, 1, 2);
    if (first) seen_effect::half_16.set(first, (s16)(256 - (random_number(c) & 511)));
}

s32 life_left(u32 one) { return (s16)(thing::life(one) - thing::hurt(one)); }

void strike(CPU* c, u32 ray, u32 prey) {
    const s32 life_before = life_left(prey);
    use_up_range(c, ray, prey);
    const u32 number = number_of(ray);
    show_leap(c, shot::place.at(ray, 0), prey + thing::BODY + body::POSITION, number);
    hit(c, prey, ray);
    if (number != WIDE_68 && number != FIRE_11 && number != DOWNWARDS) return;
    const u32 still_there = shot::prey(ray);               // 0 if that was its end
    if (still_there && call_method(c, thing::routines(still_there), PERSON, still_there) == 1 && life_left(still_there) != life_before)
        show_hurt(c, still_there);
}

// The violet ray that finds nothing reaches a little way ahead of who fires it
void show_violet_miss(CPU* c, u32 ray) {
    const StackRoom room(c, PLACE_BYTES);
    const u32 end_at = room.address(), place_at = shot::place.at(ray, 0);
    const s32 facing = unit::facing(shot::owner(ray)), half_x = (s32)MAP_HX, half_z = (s32)MAP_HZ;
    const Vector here = get(shot::place, ray);
    write_vector(end_at, {std::clamp<s32>((s16)(here.x + (sine(facing) >> 2)), -half_x, half_x), here.y,
                          std::clamp<s32>((s16)(here.z + (cosine(facing) >> 2)), -half_z, half_z)});
    shot::range_left.set(ray, 0);
    show_bolt(c, place_at, end_at, 160, 7);
    show_violet_strike(c, end_at);
}

// and this one the ground under it
void show_bolt_down(CPU* c, u32 ray) {
    const StackRoom room(c, PLACE_BYTES);
    const u32 ground_at = room.address(), place_at = shot::place.at(ray, 0);
    Vector ground = get(shot::place, ray);
    ground.y = (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place_at);
    write_vector(ground_at, ground);
    mem_write16(ground_at + 2, (u16)call_game(c, ROUTINE_GROUND_HEIGHT, ground_at));
    show_bolt(c, place_at, ground_at, 125, 2);
    show_bolt(c, place_at, ground_at, 50, 2);
}

// a ray that has struck nothing at all since it was fired
void show_miss(CPU* c, u32 ray) {
    const u32 number = number_of(ray);
    if (number == VIOLET) {
        show_violet_miss(c, ray);
    } else if (number == DOWNWARDS) {
        show_bolt_down(c, ray);
    } else {
        constexpr u32 LOOK = 8, SIZE = 400, UNKNOWN_4 = 4, COLOUR = 0xFFFF80, END_COLOUR = 0x303018;
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        const u32 flame = call_game(c, ROUTINE_MAKE_FLAME,
                                    {effect, shot::place.at(ray, 0), 0, LOOK, SIZE, UNKNOWN_4, COLOUR, END_COLOUR});
        if (!flame) return;
        for (u32 i = 0; i < 3; i++) seen_effect::halves_32.set(flame, i, 0);
        seen_effect::half_46.set(flame, 0);
    }
}

// ---- the beam
// Who fires on foot and has a target strikes at that, wherever the weapon looks
void turn_to_target(CPU* c, u32 beam) {
    const u32 who = shot::owner(beam);
    if (!who || kind_of_thing(c, who) != KIND_UNIT || !unit::target(who)) return;
    const Vector here = get(shot::place, beam);
    const u32 its_body = unit::target(who) + thing::BODY;
    const Vector way = {(s16)(body::x(its_body) - here.x), (s16)(body::y(its_body) - here.y), (s16)(body::z(its_body) - here.z)};
    write_direction(c, way, shot::heading.at(beam, 0));
}

// The first thing on its way, 0 none
u32 find_struck(CPU* c, u32 beam, u32 start_at) {
    const StackRoom room(c, PLACE_BYTES);
    const u32 end_at = room.address();
    const Vector start = vector_at(start_at), way = scaled(get(shot::heading, beam), shot_type::range(shot::type(beam)));
    const Vector end = {start.x + way.x, start.y + way.y, start.z + way.z};
    const u32 passes_by = shot::locked(beam) ? shot::locked(beam) : shot::owner(beam);
    write_vector(end_at, end);
    const u32 found = call_game(c, ROUTINE_FIND_ON_LINE, STRUCK_BY_RAYS, start_at, end_at, passes_by);
    const u32 number = number_of(beam);
    if (found || (number != 5 && number != 62)) return found;

    // these two look once more, lower
    write_vector(start_at, {start.x, start.y + 300, start.z});
    write_vector(end_at, {end.x, end.y + 350, end.z});
    const u32 found_lower = call_game(c, ROUTINE_FIND_ON_LINE, STRUCK_BY_RAYS, start_at, end_at, passes_by);
    write_vector(start_at, start);
    return found_lower;
}

constexpr s32 PACE = 256;                          // the beam feels its way in steps of this length

bool above_ground(CPU* c, u32 beam) {
    return shot::place(beam, 1) < (s32)call_game(c, ROUTINE_GROUND_HEIGHT, shot::place.at(beam, 0));   // up is negative
}
void go_a_pace(u32 beam) {
    const Vector here = get(shot::place, beam), heading = get(shot::heading, beam);
    set(shot::place, beam, {here.x + (heading.x >> 4), here.y + (heading.y >> 4), here.z + (heading.z >> 4)});
}

// Up to what it strikes. out: whether it got there; the ground may be in the way
bool go_to(CPU* c, u32 beam, u32 struck) {
    const Vector here = get(shot::place, beam);
    const Vector way = {(s16)(unit::x(struck) - here.x), (s16)(unit::y(struck) - here.y), (s16)(unit::z(struck) - here.z)};
    for (s32 left = abs(along(way, get(shot::heading, beam))); left > PACE; left -= PACE) {
        if (!above_ground(c, beam)) return false;
        go_a_pace(beam);
    }
    return true;
}

// with nothing on its way: to the ground, the edge of the map or the end of its range
void go_all_the_way(CPU* c, u32 beam) {
    const s32 paces = shot_type::range(shot::type(beam)) / PACE;
    for (s32 i = 0; above_ground(c, beam) && abs(shot::place(beam, 0)) < (s32)MAP_HX && abs(shot::place(beam, 2)) < (s32)MAP_HZ &&
                    i < paces; i++)
        go_a_pace(beam);
}

// an explosion where the beam ends (make_blast), which hits all that is within reach
void explode(CPU* c, u32 beam) {
    if (game_list::used(SHOTS_LIST) >= shots_most()) return;
    const u32 blast = call_game(c, ROUTINE_MAKE_BLAST, call_game(c, ROUTINE_TAKE_PLACE), 1);
    if (!blast) return;
    call_method(c, shot::routines(blast), LAUNCH, blast, shot::type(beam), shot::owner(beam));
    call_game(c, ROUTINE_MOVE_BODY, blast + thing::BODY, shot::place.at(beam, 0));
    set_reach(blast, shot_type::reach(shot::type(beam)));
    copy_place(shot::place.at(blast, 0), shot::place.at(beam, 0));
    copy_place(shot::heading.at(blast, 0), shot::heading.at(beam, 0));
}

// both ends go to the side by a share of the heading, as seen from above
void shift_aside(u32 beam, u32 start_at, s32 x, s32 z) {
    const Vector start = vector_at(start_at), end = get(shot::place, beam);
    write_vector(start_at, {start.x + x, start.y, start.z + z});
    set(shot::place, beam, {end.x + x, end.y, end.z + z});
}

// two thin bolts side by side
void show_twin_bolts(CPU* c, u32 beam, u32 start_at) {
    const u32 end_at = shot::place.at(beam, 0);
    const Vector heading = get(shot::heading, beam);
    show(c, 2, start_at);
    show(c, 4, start_at);
    shift_aside(beam, start_at, heading.z >> 7, -(heading.x >> 7));
    show_bolt(c, start_at, end_at, 50, 0);
    show(c, 4, end_at);
    shift_aside(beam, start_at, -(heading.z >> 6), heading.x >> 6);
    show_bolt(c, start_at, end_at, 50, 0);
    show(c, 4, end_at);
}

// What is seen from the weapon to where the beam ends. `start_at`: where it left; `struck`: whether it hit a thing
void show_beam(CPU* c, u32 beam, u32 start_at, bool struck) {
    constexpr u32 V1 = 3;                          // where weapon_set_end_effect finds the shot's number
    const CPU before = *c;
    c->r[V1] = number_of(beam);
    weapon_set_end_effect(c);
    const u32 number = c->r[V1];
    *c = before;

    const u32 end_at = shot::place.at(beam, 0), muzzle_at = weapon::muzzle.at(unit::in_hand(shot::owner(beam)), 0);
    switch (number) {
    case 5: case 62:
        show_bolt(c, muzzle_at, end_at, 150, 4, 1);
        break;
    case 10:
        show(c, 2, start_at);
        show_bolt(c, muzzle_at, end_at, 80, 0, 1);
        break;
    case 12: case 37: case 48:
        show_bolt(c, muzzle_at, end_at, 150, 5);
        if (!struck) break;
        show_strike(c, end_at, 0xC08080, 0x181818);
        explode(c, beam);
        break;
    case 36:
        show_twin_bolts(c, beam, start_at);
        break;
    case 77:
        show_bolt(c, start_at, end_at, 90, 0);
        show(c, 4, end_at);
        break;
    default:
        show(c, 2, start_at);
        show_bolt(c, muzzle_at, end_at, 80, 0);
    }
}

}

// GAME 8010AC74: a step of a ray: it leaps from where it is to the nearest thing it can strike.
// in: the ray. out: 1 while it goes on, 0 when its range is used up or there is nothing to strike
u32 step_ray(CPU* c) {
    const u32 ray = c->r[4];
    const u32 struck = next_struck(c, ray);
    if (struck) strike(c, ray, struck);
    else if (shot::range_left(ray) == shot_type::range(shot::type(ray))) show_miss(c, ray);

    if (number_of(ray) == VIOLET) show_violet_strike(c, shot::place.at(ray, 0));
    else show_blue_strike(c, shot::place.at(ray, 0));
    if (!struck || shot::range_left(ray) <= 0) return 0;

    const u32 prey = shot::prey(ray);                      // the game does not ask whether that was its end
    const Vector here = get(shot::place, ray);
    write_direction(c, {apart(unit::x(prey), here.x), apart(unit::y(prey), here.y), apart(unit::z(prey), here.z)},
                    shot::heading.at(ray, 0));
    copy_place(shot::place.at(ray, 0), prey + thing::BODY + body::POSITION);
    return 1;
}

// GAME 8010C390: a beam strikes, as it leaves the weapon: the first thing on its way, if the ground is not before it.
// in: the beam
void strike_at_once(CPU* c) {
    const u32 beam = c->r[4];
    const StackRoom room(c, PLACE_BYTES);
    const u32 start_at = room.address();
    copy_place(start_at, shot::place.at(beam, 0));
    turn_to_target(c, beam);
    const u32 found = find_struck(c, beam, start_at);
    bool struck = false;
    if (!found) {
        go_all_the_way(c, beam);
    } else if (go_to(c, beam, found)) {
        struck = true;
        hit(c, found, beam);
        play_sound(c, SOUND_OF_HIT, beam);
    }
    show_beam(c, beam, start_at, struck);
}

}
