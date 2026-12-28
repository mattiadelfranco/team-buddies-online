// shots_motion.cpp - the rewrite, family OURS_SHOTS: how a shot moves. The speed it gains and loses, the direction it
// goes in, the bend of its path, how it throws what it hits.
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on every number.
#include "shots.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

constexpr s32 HALF_TURN = 2048;
constexpr s32 QUARTER_TURN = 1024;
constexpr u32 ANGLE_MASK = 4095;           // an angle within the full turn

constexpr s32 SLOWEST = 64;                // a shot that slows down keeps this speed
constexpr s32 SPENT = 10;                  // at this speed the air has stopped a shot
constexpr u32 WIDE_REACH = 256;            // beyond it a shot is an explosion: it throws things away from itself
constexpr s32 STRONGEST_PUSH = 7 * ONE;

constexpr u32 FRAME = 96;                  // stack left between ours and a routine of the game's that we call: SCRATCH and
constexpr u32 STACKED_ARGUMENTS = 16;      // from here up the arguments after the fourth

// angle between the sides z and x of a right triangle, -2048 to 2048 (the console's library)
s32 angle_of(CPU* c, s32 z, s32 x) {
    return (s32)call_game(c, ra(0x80022E5Cu), (u32)z, (u32)x);
}

bool is_zero(const Vector& v) {
    return !v.x && !v.y && !v.z;
}

// a vector passed in two registers: x and y in the first, z in the second
Vector from_registers(u32 xy, u32 z) {
    return {(s16)xy, (s16)(xy >> 16), (s16)z};
}

// a shot of a limited range that has some of it left
bool in_range(u32 the_shot) {
    return (shot::state(the_shot) & shot::HAS_RANGE) && shot::range_left(the_shot) > 0;
}

// the shot goes on in its direction at this speed
void set_speed(u32 the_shot, s32 speed) {
    shot::speed.set(the_shot, (s16)speed);
    set(shot::velocity, the_shot, scaled(get(shot::heading, the_shot), shot::speed(the_shot)));
}

// A direction after the path has bent by an angle of this sine and cosine. Going along both sides of the ground it
// bends around; along one side only, or straight up, it bends up and down.
Vector bent(const Vector& h, s32 sine_of, s32 cosine_of) {
    if (h.x && h.z) return {(h.x * cosine_of + h.z * sine_of) >> 12, h.y, (h.z * cosine_of - h.x * sine_of) >> 12};
    if (h.y && h.z) return {h.x, (h.y * cosine_of - h.z * sine_of) >> 12, (h.z * cosine_of + h.y * sine_of) >> 12};
    if (h.y && h.x) {
        // a mistake of the game's, kept: the height is made from x, shrunk twice, and what it was is lost
        const s32 ahead = h.x * cosine_of + h.y * sine_of;
        return {ahead >> 12, ahead >> 24, 0};
    }
    if (h.y) return {0, h.y * cosine_of >> 12, -h.y * sine_of >> 12};
    // level, along x or along z: the game treats a shot along z as if it went along x
    const s32 side = h.x ? h.x : h.z;
    return {side * cosine_of >> 12, 0, -side * sine_of >> 12};
}

}

// the game's table of all the 4096 angles: the sine and the cosine of each, two s16
s32 sine(s32 angle) {
    return (s16)mem_read16(ra(0x80014E9Cu) + ((u32)angle & ANGLE_MASK) * 4);
}
s32 cosine(s32 angle) {
    return (s16)mem_read16(ra(0x80014E9Cu) + ((u32)angle & ANGLE_MASK) * 4 + 2);
}

s32 along(const Vector& v, const Vector& direction) {
    return (v.x * direction.x + v.y * direction.y + v.z * direction.z) >> 12;
}

Vector scaled(const Vector& v, s32 share) {
    return {v.x * share >> 12, v.y * share >> 12, v.z * share >> 12};
}

// the console's own unit for turning keeps each number within 16 bits
static s32 within_16_bits(s64 v) { return (s32)std::clamp<s64>(v, -32768, 32767); }

Vector turned(const Fields<s16>& matrix, u32 record, const Vector& v, const Vector& moved) {
    const auto row = [&](u32 first, s32 by) {
        const s64 sum = (s64)matrix(record, first) * v.x + (s64)matrix(record, first + 1) * v.y +
                        (s64)matrix(record, first + 2) * v.z;
        return within_16_bits(((s64)by * 4096 + sum) >> 12);
    };
    return {row(0, moved.x), row(3, moved.y), row(6, moved.z)};
}

Vector turned_around(const Vector& v, s32 angle) {
    const s64 of_x = sine(angle), of_z = cosine(angle);
    return {within_16_bits((of_z * v.x + of_x * v.z) >> 12), v.y, within_16_bits((of_z * v.z - of_x * v.x) >> 12)};
}

Vector square(const Vector& a, const Vector& b) {
    return {(s16)((a.y * b.z - a.z * b.y) >> 12), (s16)((a.z * b.x - a.x * b.z) >> 12), (s16)((a.x * b.y - a.y * b.x) >> 12)};
}

// The game has no square root for this: it takes the angle on the ground, then the angle from straight down, and builds
// the direction from their sines. The result is a few units off, and straight up or down is 4095 and not 4096.
void write_direction(CPU* c, const Vector& v, u32 to) {
    if (is_zero(v)) return;
    if (!v.x && !v.z) {
        write_vector(to, {0, v.y < 0 ? -(ONE - 1) : ONE - 1, 0});
        return;
    }
    s32 around;
    if (v.x) around = angle_of(c, v.z, v.x);
    else around = v.z > 0 ? QUARTER_TURN : -QUARTER_TURN;
    const s32 around_sine = sine(around);
    const s32 around_cosine = cosine(around);

    // the triangle of the tilt is seen from one side of the ground, x if there is one: the height shrinks with it
    const s32 side = v.x ? abs(v.x) : abs(v.z);
    const s32 side_share = v.x ? around_cosine : around_sine;
    const s32 height = (abs(v.y * side_share) >> 12) & 0xFFFF;
    s32 tilt = abs(angle_of(c, side, height));
    if (v.y < 0) tilt = HALF_TURN - tilt;

    const s32 on_the_ground = sine(tilt);
    write_vector(to, {around_cosine * on_the_ground >> 12, cosine(tilt), around_sine * on_the_ground >> 12});
}

Vector direction_of(CPU* c, const Vector& v) {
    if (is_zero(v)) return v;
    const u32 written_at = c->r[29] - SCRATCH;
    write_direction(c, v, written_at);
    return vector_at(written_at);
}

u32 random_number(CPU* c) { return call_game(c, ra(0x800209DCu)); }

void show_flame(CPU* c, u32 at, u32 look, u32 size, u32 colour, u32 end_mask) {
    constexpr u32 UNKNOWN_3 = 3;
    const u32 effect = call_game(c, ra(0x80084314u));      // the record of a new one, 0 when there are too many
    call_game(c, ra(0x80086228u), {effect, at, 0, look, size, UNKNOWN_3, colour, colour >> 2 & end_mask});
}

void play_sound(CPU* c, u32 which, u32 the_shot) {
    constexpr u32 LOUDEST = 4095;
    call_game(c, ra(0x8004033Cu), which, shot::place.at(the_shot, 0), LOUDEST, shot::weapon(the_shot));
}

u32 call_game(CPU* c, u32 routine, u32 a0, u32 a1, u32 a2, u32 a3) {
    const CPU before = *c;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[7] = a3;
    c->r[29] -= FRAME;
    rt_call(c, routine);
    const u32 result = c->r[2];
    *c = before;
    return result;
}

u32 call_game(CPU* c, u32 routine, std::initializer_list<u32> arguments) {
    const u32 stack = c->r[29] - FRAME;
    const u32* argument = arguments.begin();
    for (u32 i = 4; i < arguments.size(); i++) mem_write32(stack + STACKED_ARGUMENTS + (i - 4) * 4, argument[i]);
    return call_game(c, routine, argument[0], argument[1], argument[2], argument[3]);
}

u32 call_method(CPU* c, u32 routines, Method method, u32 record, u32 a1, u32 a2, u32 a3) {
    const u32 entry = routines + method * 8;
    const s32 added = (s16)mem_read16(entry);
    return call_game(c, mem_read32(entry + 4), record + added, a1, a2, a3);
}

// GAME 80108500: the damage a shot does. An upgraded weapon's does half as much again.
// in: the shot. out: the damage, 0 to 255
u32 damage(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 usual = shot_type::damage(shot::type(the_shot));
    if (!(shot::state(the_shot) & shot::UPGRADED)) return usual;
    return (usual + usual / 2) & 0xFF;
}

// GAME 80108BE8: a step of a burning fuse. When it is over the shot takes the size of its explosion, and its own step
// (80107B3C) ends it there.
// in: the shot. out: 1 while the fuse burns, 0 when it is over
u32 burn_fuse(CPU* c) {
    const u32 the_shot = c->r[4];
    shot::fuse_left.set(the_shot, (s16)(shot::fuse_left(the_shot) - 1));
    if (shot::fuse_left(the_shot) > 0) return 1;
    set_reach(the_shot, blast_reach(shot::type(the_shot)));
    shot::fuse_left.set(the_shot, 0);
    return 0;
}

// GAME 8010A050: the speed a shot gains in a step, up to its type's top speed. One at the end of its range gains no more, nor
// does one that falls, unless it is of a kind that pushes itself.
// in: the shot
void gain_speed(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 type = shot::type(the_shot);
    const u32 kind = shot_type::kind(type);
    const bool range_is_over = (shot::state(the_shot) & shot::HAS_RANGE) && shot::range_left(the_shot) <= 0;
    const bool falls = shot::body_flags(the_shot) & shot::FALLS;
    const bool pushes_itself = kind == shot_type::FUSED || kind == shot_type::SEEKER;
    if (range_is_over || (falls && !pushes_itself)) return;

    const s32 speed = shot::speed(the_shot);
    const s32 top_speed = shot_type::top_speed(type);
    if (speed >= top_speed || !shot::thrust(the_shot)) return;
    set_speed(the_shot, std::min(speed + shot_type::speed_gain(type), top_speed));
}

// GAME 8010A140: the speed a shot loses in a step, for the kind that slows down by itself. One that falls is left alone.
// in: the shot
void lose_speed(CPU* c) {
    const u32 the_shot = c->r[4];
    if (shot::body_flags(the_shot) & shot::FALLS) return;
    const s32 speed = shot::speed(the_shot) - shot_type::speed_loss(shot::type(the_shot));
    set_speed(the_shot, std::max(speed, SLOWEST));
}

// GAME 80109938: the direction of a vector.
// in: (unused), the vector in two registers, where to write its direction: left as it is for a vector of zero
void direction(CPU* c) {
    const Vector v = from_registers(c->r[5], c->r[6]);
    const u32 to = c->r[7];
    write_direction(c, v, to);
}

// GAME 8010A1D4: a shot's heading becomes the direction it moves in.
// in: the shot
void follow_velocity(CPU* c) {
    const u32 the_shot = c->r[4];
    write_direction(c, get(shot::velocity, the_shot), shot::heading.at(the_shot, 0));
}

// GAME 80109CC0: a step of the air's drag on a shot. One that the air has stopped no longer pushes itself: it falls.
// in: the shot
void slow_by_drag(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 type = shot::type(the_shot);
    const s32 drag = shot::drag(the_shot);
    const bool engine_on = in_range(the_shot) && shot_type::speed_gain(type);
    if (!drag || engine_on) return;

    const s32 climb_before = get(shot::velocity, the_shot).y;
    set(shot::velocity, the_shot, scaled(get(shot::velocity, the_shot), ONE - drag));
    const Vector velocity = get(shot::velocity, the_shot);
    write_direction(c, velocity, shot::heading.at(the_shot, 0));

    const s32 speed = along(velocity, get(shot::heading, the_shot));
    const bool top_of_its_climb = climb_before < 0 && velocity.y == 0;
    if (in_range(the_shot) && !top_of_its_climb) {
        shot::thrust.set(the_shot, shot_type::top_speed(type));
    } else if (speed > SPENT) {
        shot::thrust.set(the_shot, (u16)speed);
    } else {
        shot::thrust.set(the_shot, 0);
        shot::range_left.set(the_shot, 0);
        set_flag(shot::body_flags, the_shot, shot::FALLS);
    }
    const bool hardly_moves_on = abs(velocity.x) < SPENT && abs(velocity.z) < SPENT;
    if (hardly_moves_on) set_flag(shot::body_flags, the_shot, shot::FALLS);
}

// GAME 8010A6D8: a shot stops where it is, and from there it falls.
// (The game's routine then looks how high the ground is, only to set the same flag again.)
// in: the shot
void stop(CPU* c) {
    const u32 the_shot = c->r[4];
    set(shot::velocity, the_shot, {0, 0, 0});
    set_flag(shot::body_flags, the_shot, shot::FALLS);
}

// GAME 8010A73C: the two angles a model is turned by to look along a vector.
// in: (unused), the vector in two registers, where to write the angles: s16 tilt, then s16 around. The s16 after them is
// cleared, but only for a vector without a side on the ground
void angles_to_look_along(CPU* c) {
    const Vector v = from_registers(c->r[5], c->r[6]);
    const u32 to = c->r[7];
    if (!v.x && !v.z) {
        write_vector(to, {0, v.y < 0 ? HALF_TURN : 0, 0});
        return;
    }
    s32 around;
    if (v.x) around = angle_of(c, v.z, v.x) & (s32)ANGLE_MASK;
    else around = v.z > 0 ? QUARTER_TURN : 3 * QUARTER_TURN;

    // the tilt is seen from the longer side of the ground
    const bool longer_along_x = abs(v.z) < abs(v.x);
    const s32 side = longer_along_x ? abs(v.x) : abs(v.z);
    const s32 side_share = longer_along_x ? cosine(around) : sine(around);
    const s32 height = abs(v.y * side_share >> 12);
    const s32 half_turn_mask = HALF_TURN - 1;
    s32 tilt = angle_of(c, side, height) & half_turn_mask;
    if (v.y < 0 && tilt < QUARTER_TURN) tilt = (HALF_TURN - tilt) & half_turn_mask;

    mem_write16(to, (u16)tilt);
    mem_write16(to + 2, (u16)around);
}

// GAME 8010A8CC: a step of a path that bends by itself, by the angle of the shot's type.
// (For a shot without any heading the game uses what an earlier routine left on the stack; here it stays without one.
// None was ever seen: a shot is always sent off in a direction.)
// in: the shot
void bend_path(CPU* c) {
    const u32 the_shot = c->r[4];
    const s32 angle = shot_type::bend(shot::type(the_shot));
    const Vector heading = bent(get(shot::heading, the_shot), sine(angle), cosine(angle));
    set(shot::heading, the_shot, heading);
    set(shot::velocity, the_shot, scaled(heading, shot::speed(the_shot)));
}

// GAME 8010AB3C: the vector square to two directions, for a shot that seeks: it turns around it. The more the two
// differ the longer it is.
// in: (unused), a direction, another, where to write the vector. out: its length, 0 for two directions alike
u32 square_to_both(CPU* c) {
    const Vector a = vector_at(c->r[5]);
    const Vector b = vector_at(c->r[6]);
    const u32 to = c->r[7];
    const Vector result = square(a, b);
    write_vector(to, result);
    return (u32)along(result, direction_of(c, result));
}

// GAME 8010C12C: a shot is sent off.
// in: the shot, where its direction is, its speed
void send_off(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 direction_at = c->r[5];
    const s32 speed = (u16)c->r[6];
    // two words, so the two bytes after the direction are copied with it
    const u32 heading_at = shot::heading.at(the_shot, 0);
    mem_write32(heading_at, mem_read32(direction_at));
    mem_write32(heading_at + 4, mem_read32(direction_at + 4));
    shot::speed.set(the_shot, (s16)speed);
    set(shot::velocity, the_shot, scaled(get(shot::heading, the_shot), speed));
}

// GAME 8010C194: adds what a shot gives to the push on something it hits: along its path, or away from the shot when
// it is an explosion.
// in: the shot, where the place of what is hit is, where the push to add to is
void add_push(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 hit_place = c->r[5];
    const u32 push_at = c->r[6];
    const u32 type = shot::type(the_shot);
    Vector way = get(shot::heading, the_shot);
    if (shot_type::reach(type) > WIDE_REACH) {
        const Vector there = vector_at(hit_place);
        const Vector here = get(shot::place, the_shot);
        const Vector to_it = {apart(there.x, here.x), apart(there.y, here.y), apart(there.z, here.z)};
        if (!is_zero(to_it)) way = direction_of(c, to_it);
    }
    const Vector push = scaled(way, std::min<s32>(shot_type::push(type), STRONGEST_PUSH));
    const Vector before = vector_at(push_at);
    write_vector(push_at, {before.x + push.x, before.y + push.y, before.z + push.z});
}

}
