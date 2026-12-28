// shots_flight.cpp - the rewrite, family OURS_SHOTS: a shot in the air. Its step from one place to the next, how its
// model is turned, how one that seeks turns to its target, the edge of the map.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "shots.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);     // (a body, where its middle comes)
const u32 ROUTINE_TURN_OF_ANGLES = ra(0x800B1000u); // (-> three angles, -> the 3 x 3 matrix to make of them)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);     // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_RIM_SPARK = ra(0x80087264u); // (a small effect, x, y, z, its size): it lights the edge of the map
const u32 ROUTINE_SHOW = ra(0x80084868u);          // (which of the ready-made effects, -> a place, -> a direction or 0)
// ours, each of them a routine of the game's too
const u32 ROUTINE_FOLLOW_VELOCITY = ra(0x8010A1D4u); // (a shot)
const u32 ROUTINE_SLOW_BY_DRAG = ra(0x80109CC0u);
const u32 ROUTINE_STOP = ra(0x8010A6D8u);
const u32 ROUTINE_GAIN_SPEED = ra(0x8010A050u);
const u32 ROUTINE_LOSE_SPEED = ra(0x8010A140u);
const u32 ROUTINE_BEND_PATH = ra(0x8010A8CCu);
const u32 ROUTINE_CHOOSE_PREY = ra(0x8010852Cu);   // (a shot): a thing, 0 none
const u32 ROUTINE_PLACE_BODY = ra(0x8010B7E0u);

// the edges of the map, 16 bits each, in what a place is measured in
const u32 MAP_LEAST_X = ra(0x800BE008u), MAP_LEAST_Z = ra(0x800BE010u);
const u32 MAP_MOST_X = ra(0x800BE01Cu), MAP_MOST_Z = ra(0x800BE024u);

bool has_type_flag(u32 the_shot, u32 flag) { return shot_type::flags(shot::type(the_shot)) & flag; }
bool falls(u32 the_shot) { return shot::body_flags(the_shot) & shot::FALLS; }
bool in_range(u32 the_shot) { return (shot::state(the_shot) & shot::HAS_RANGE) && shot::range_left(the_shot) > 0; }

// ---- a step through the air
void fall_faster(CPU* c, u32 the_shot) {
    constexpr s32 USUAL_LIGHTNESS = 4096;
    const u32 type = shot::type(the_shot);
    const s32 pull = shot_type::gravity(type) - (shot_type::lightness(type) - USUAL_LIGHTNESS);
    shot::velocity.set(the_shot, 1, (s16)(shot::velocity(the_shot, 1) + (pull * 5 >> 11)));
    call_game(c, ROUTINE_FOLLOW_VELOCITY, the_shot);
    set_flag(shot::body_flags, the_shot, shot::FALLS);
}

void set_column(u32 the_shot, u32 column, const Vector& v) {
    shot::turned.set(the_shot, column, (s16)v.x);
    shot::turned.set(the_shot, 3 + column, (s16)v.y);
    shot::turned.set(the_shot, 6 + column, (s16)v.z);
}
constexpr u32 ACROSS = 0, UP = 1, AHEAD = 2;       // the columns

// what is square to a heading and points up (down on the screen: y grows downward) as far as it can
Vector up_from(u32 the_shot, const Vector& heading) {
    if (heading.x || heading.z)
        return {(s16)-(heading.y * heading.x >> 12), (s16)(ONE - (heading.y * heading.y >> 12)), (s16)-(heading.y * heading.z >> 12)};
    // straight up or down: it stays turned as it was
    const s32 x = shot::turned(the_shot, UP), z = shot::turned(the_shot, 6 + UP);
    return x || z ? Vector{x, 0, z} : Vector{ONE, 0, 0};
}

// The model looks along the heading
void look_ahead(CPU* c, u32 the_shot) {
    const Vector heading = get(shot::heading, the_shot);
    if (!heading.x && !heading.y) {                // level along z: half a turn, or none
        const s16 along_z = (s16)(heading.z < 0 ? -ONE : ONE);
        set_column(the_shot, ACROSS, {along_z, 0, 0});
        set_column(the_shot, UP, {0, ONE, 0});
        set_column(the_shot, AHEAD, {0, 0, along_z});
        return;
    }
    const Vector up = direction_of(c, up_from(the_shot, heading));
    set_column(the_shot, ACROSS, square(up, heading));
    set_column(the_shot, UP, up);
    set_column(the_shot, AHEAD, heading);
}

// and is turned around it by the shot's spin
void roll(CPU* c, u32 the_shot) {
    constexpr u32 ANGLES_BYTES = 8, MATRIX_BYTES = 24;
    const StackRoom room(c, ANGLES_BYTES + MATRIX_BYTES);
    const u32 angles = room.address(), matrix = angles + ANGLES_BYTES;
    write_vector(angles, {0, 0, shot::spin(the_shot)});
    call_game(c, ROUTINE_TURN_OF_ANGLES, angles, matrix);
    constexpr Fields<s16> made(0, 9);
    Vector rolled[3];
    for (u32 i = 0; i < 3; i++)
        rolled[i] = turned(shot::turned, the_shot, {made(matrix, i), made(matrix, 3 + i), made(matrix, 6 + i)}, {0, 0, 0});
    for (u32 i = 0; i < 3; i++) set_column(the_shot, i, rolled[i]);
}

// ---- one that seeks
// From a thing to a shot, or from the shot to the thing.
// map_sub16: a big map is wider than 16 bits. The port has it for y and z only, not for x
struct Apart { Vector to_shot, to_prey; };
Apart apart(u32 the_shot, u32 prey) {
    const Vector here = get(shot::place, the_shot);
    const u32 its_body = prey + thing::BODY;
    const Vector there = {body::x(its_body), body::y(its_body), body::z(its_body)};
    const auto less = [](s32 a, s32 b) { return (s32)(s16)map_sub16((u32)a, (u32)b); };
    return {{(s16)(here.x - there.x), less(here.y, there.y), less(here.z, there.z)},
            {(s16)(there.x - here.x), less(there.y, here.y), less(there.z, here.z)}};
}

// near enough to its target to explode; it takes the size of its explosion then
bool reaches(u32 the_shot, u32 prey) {
    const Vector way = apart(the_shot, prey).to_shot;
    const u32 type = shot::type(the_shot);
    const u32 reach = shot_type::reach(type);
    if ((u32)(way.x * way.x + way.y * way.y + way.z * way.z) > reach * reach) return false;
    set_reach(the_shot, blast_reach(type));
    clear_flag(shot::state, the_shot, shot::GOING);
    return true;
}

void go_along(u32 the_shot, const Vector& heading) {
    set(shot::heading, the_shot, heading);
    set(shot::velocity, the_shot, scaled(get(shot::heading, the_shot), shot::speed(the_shot)));
}

// With nothing to go for. A kind that glides slows down, and once high above the ground turns towards it
void seek_nothing(CPU* c, u32 the_shot) {
    constexpr s32 SLOWEST = 128, HIGH = 256, LEAST_DOWN = 32;
    Vector heading = get(shot::heading, the_shot);
    if (has_type_flag(the_shot, shot_type::GLIDES_ALONE)) {
        const s32 speed = shot::speed(the_shot) - shot_type::speed_loss(shot::type(the_shot));
        shot::speed.set(the_shot, (s16)std::max(speed, SLOWEST));
        const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, shot::place.at(the_shot, 0));
        const bool is_high = shot::place(the_shot, 1) < ground - HIGH;   // up is negative
        if (is_high && heading.y <= 0 && !falls(the_shot)) {
            heading.y = (s16)std::max(-heading.y, LEAST_DOWN);
            heading = direction_of(c, heading);
        }
        go_along(the_shot, heading);
    } else if (!has_type_flag(the_shot, shot_type::SLOWS_TO_TURN)) {
        call_game(c, ROUTINE_GAIN_SPEED, the_shot);
        set(shot::heading, the_shot, direction_of(c, heading));
    }
}

// Turns a shot towards its target, by no more than its type can turn in a step
void turn_to(CPU* c, u32 the_shot, u32 prey) {
    constexpr s32 STRAIGHT_AHEAD = 4000, HARDLY_TURNS = 1000;
    const u32 type = shot::type(the_shot);
    const bool slows_to_turn = has_type_flag(the_shot, shot_type::SLOWS_TO_TURN);
    const Vector heading = get(shot::heading, the_shot);
    const Vector wanted = direction_of(c, apart(the_shot, prey).to_prey);
    const Vector axis = square(heading, wanted);           // it turns around this
    s32 turn_sine = along(axis, direction_of(c, axis)), turn_cosine = along(heading, wanted);

    if (turn_cosine > STRAIGHT_AHEAD && abs(turn_sine) < HARDLY_TURNS) {
        if (slows_to_turn) call_game(c, ROUTINE_GAIN_SPEED, the_shot);
        return;
    }
    if (turn_sine == 0 && turn_cosine < 0) {               // right behind it: any side is as good
        const s32 speed = shot::speed(the_shot) - shot_type::speed_loss(type);
        if (slows_to_turn) shot::speed.set(the_shot, (s16)std::max(speed, 0));
        call_game(c, ROUTINE_BEND_PATH, the_shot);
        return;
    }
    const s32 most = shot_type::bend(type);
    const bool too_far_round = turn_cosine < cosine(most);
    if (too_far_round) {
        const s32 angle = turn_sine < 0 ? ONE - most : most;
        turn_sine = sine(angle);
        turn_cosine = cosine(angle);
    }
    const Vector side = direction_of(c, square(axis, heading));   // square to the heading, on the target's side
    go_along(the_shot, {(turn_cosine * heading.x + turn_sine * side.x) >> 12, (turn_cosine * heading.y + turn_sine * side.y) >> 12,
                        (turn_cosine * heading.z + turn_sine * side.z) >> 12});
    call_game(c, slows_to_turn && too_far_round ? ROUTINE_LOSE_SPEED : ROUTINE_GAIN_SPEED, the_shot);
}

}

// GAME 8010B7E0: what a shot hits with comes to where the shot is. A ray's stays where it left the weapon.
// in: the shot
void place_body(CPU* c) {
    const u32 the_shot = c->r[4];
    if (shot_type::kind(shot::type(the_shot)) == shot_type::RAY) return;
    call_game(c, ROUTINE_MOVE_BODY, the_shot + thing::BODY, shot::place.at(the_shot, 0));
}

// GAME 8010A264: a shot goes on by one step: its velocity, gravity, the air's drag, and how its model is turned then.
// in: the shot
void move(CPU* c) {
    constexpr s32 TOO_SLOW_TO_TURN = 10, ROLL = 164;       // ROLL: an angle, once around in 25 steps
    const u32 the_shot = c->r[4];
    const u32 place_at = shot::place.at(the_shot, 0), last_at = shot::last_place.at(the_shot, 0);
    mem_write32(last_at, mem_read32(place_at));            // two words: the two bytes after the place go with it
    mem_write32(last_at + 4, mem_read32(place_at + 4));

    if (shot::speed(the_shot)) {
        const Vector place = get(shot::place, the_shot), velocity = get(shot::velocity, the_shot);
        set(shot::place, the_shot, {place.x + velocity.x, place.y + velocity.y, place.z + velocity.z});
    } else if (!(shot::state(the_shot) & shot::HAS_RANGE)) {
        set_flag(shot::body_flags, the_shot, shot::FALLS);
    }
    const bool goes_down = shot::velocity(the_shot, 1) > 0;
    if (falls(the_shot) || (goes_down && !in_range(the_shot)))
        fall_faster(c, the_shot);
    else if (shot::body_flags(the_shot) & shot::ON_GROUND)
        shot::place.set(the_shot, 1, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, place_at));
    call_game(c, ROUTINE_SLOW_BY_DRAG, the_shot);
    call_game(c, ROUTINE_PLACE_BODY, the_shot);

    if (shot::speed(the_shot) > TOO_SLOW_TO_TURN) look_ahead(c, the_shot);
    shot::spin.set(the_shot, (s16)((shot::spin(the_shot) + ROLL) & (ONE - 1)));
    if (!shot_type::keeps_level(shot::type(the_shot))) roll(c, the_shot);
}

// GAME 80109E78: a shot whose next step leads off the map stops at its edge, which lights up there.
// in: the shot. out: 1 if it stays on the map, 0 if it was stopped
u32 stay_on_map(CPU* c) {
    constexpr u32 LIGHT_SIZE = 500;
    const u32 the_shot = c->r[4];
    const Vector place = get(shot::place, the_shot), velocity = get(shot::velocity, the_shot);
    const s32 next_x = place.x + velocity.x, next_z = place.z + velocity.z;
    const s32 least_x = (s16)mem_read16(MAP_LEAST_X), least_z = (s16)mem_read16(MAP_LEAST_Z);
    const s32 most_x = (s16)mem_read16(MAP_MOST_X), most_z = (s16)mem_read16(MAP_MOST_Z);
    const s32 x = (s16)next_x, z = (s16)next_z;
    if (least_x < x && x < most_x && least_z < z && z < most_z) return 1;

    const u32 light = call_game(c, ROUTINE_NEW_SPARK);
    call_game(c, ROUTINE_MAKE_RIM_SPARK, {light, (u32)x, (u32)place.y, (u32)z, LIGHT_SIZE});
    const auto stop_along = [&](u32 axis, s32 next, s32 least, s32 most) {
        if (least < next && next < most) return;
        shot::velocity.set(the_shot, axis, 0);
        shot::place.set(the_shot, axis, (s16)(next <= least ? least + 1 : most - 1));
    };
    stop_along(0, next_x, least_x, most_x);
    stop_along(2, next_z, least_z, most_z);
    shot::speed.set(the_shot, 0);
    shot::thrust.set(the_shot, 0);
    clear_flag(shot::state, the_shot, shot::GOING);
    if (shot::state(the_shot) & shot::HAS_FUSE) set_flag(shot::state, the_shot, shot::FUSE_BURNS);
    call_game(c, ROUTINE_STOP, the_shot);
    return 0;
}

// GAME 801091C0: a step of a shot that seeks: it turns to what it goes for, or looks for something. Near enough to it, it
// is at its end; out of range it falls.
// in: the shot
void seek(CPU* c) {
    const u32 the_shot = c->r[4];
    if (shot::prey(the_shot) && reaches(the_shot, shot::prey(the_shot))) {
        call_game(c, ROUTINE_STOP, the_shot);
        return;
    }
    if (shot::range_left(the_shot) <= 0) {
        set_flag(shot::body_flags, the_shot, shot::FALLS);
        return;
    }
    const s32 wait = shot::choose_again(the_shot);
    if (wait > 0) shot::choose_again.set(the_shot, (s16)(wait - 1));
    if (!shot::prey(the_shot) && shot::choose_again(the_shot) <= 0) {
        shot::prey.set(the_shot, call_game(c, ROUTINE_CHOOSE_PREY, the_shot));
        shot::choose_again.set(the_shot, (s16)shot_type::choose_every(shot::type(the_shot)));
    }
    const u32 prey = shot::prey(the_shot);
    if (!prey) seek_nothing(c, the_shot);
    else if (!reaches(the_shot, prey)) turn_to(c, the_shot, prey);
}

// GAME 8010C2E4: what the two shots of fire (23, a ball of it, and 61) leave behind in each step: a flame, or smoke.
// in: the shot
void leave_fire(CPU* c) {
    constexpr u32 SMOKE_INSTEAD = 128, SHOW_SMOKE = 20;
    constexpr u32 LOOK = 6, RED = 0x0000C0, END_MASK = 0x3F30;
    const u32 place_at = shot::place.at(c->r[4], 0);
    if (random_number(c) & SMOKE_INSTEAD) {
        call_game(c, ROUTINE_SHOW, SHOW_SMOKE, place_at, 0);
        return;
    }
    const u32 colour = (random_number(c) & 127) << 8 | RED;
    const u32 size = (random_number(c) & 63) + 70;
    show_flame(c, place_at, LOOK, size, colour, END_MASK);
}

}
