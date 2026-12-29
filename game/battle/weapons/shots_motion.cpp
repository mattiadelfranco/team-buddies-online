// shots_motion.cpp - the rewrite, family OURS_SHOTS: how a shot moves. The speed it gains and loses, the direction it
// goes in, the bend of its path, how it throws what it hits.
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory, the game's mistakes
// included: online play and the recorded results depend on every number.
#include "game/battle/maths/calculations.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/effects/effects.h"
#include "game/battle/effects/marks.h"
#include "game/recompiled/region.h"
#include "shots.h"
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
Vector direction_of(const Vector& v) {
    if (is_zero(v)) return v;
    if (!v.x && !v.z) return {0, v.y < 0 ? -(ONE - 1) : ONE - 1, 0};
    s32 around;
    if (v.x) around = maths::angle_of(v.z, v.x);
    else around = v.z > 0 ? QUARTER_TURN : -QUARTER_TURN;
    const s32 around_sine = sine(around);
    const s32 around_cosine = cosine(around);

    // the triangle of the tilt is seen from one side of the ground, x if there is one: the height shrinks with it
    const s32 side = v.x ? abs(v.x) : abs(v.z);
    const s32 side_share = v.x ? around_cosine : around_sine;
    const s32 height = (abs(v.y * side_share) >> 12) & 0xFFFF;
    s32 tilt = abs(maths::angle_of(side, height));
    if (v.y < 0) tilt = HALF_TURN - tilt;

    const s32 on_the_ground = sine(tilt);
    return {around_cosine * on_the_ground >> 12, cosine(tilt), around_sine * on_the_ground >> 12};
}

void write_direction(const Vector& v, u32 to) {
    if (!is_zero(v)) write_vector(to, direction_of(v));
}

void show_flame(u32 at, u32 kind, u32 size, u32 colour, u32 loss_mask) {
    constexpr u8 PICTURE = 3;
    effects::make_cloud_at(effects::take_effect(), at, 0, {kind, (s32)size, PICTURE, colour, colour >> 2 & loss_mask});
}

u32 glow_with(CPU* c, u32 the_shot, const GlowOfShot& glow) {
    constexpr s32 ADDED = 1, FOR_GOOD = -1;
    const u32 mark = effects::take_effect();
    marks::begin_glow(c, mark, the_shot, {glow.first_look, glow.last_look, glow.steps_a_look, glow.colour, glow.size, ADDED, FOR_GOOD, false}, 0);
    return mark;
}

void play_sound(u32 which, u32 the_shot) {
    sounds::play_of_weapon(which, shot::place.at(the_shot, 0), shot::weapon(the_shot));
}

// The damage a shot does. An upgraded weapon's does half as much again.
u32 damage(u32 the_shot) {
    const u32 usual = shot_type::damage(shot::type(the_shot));
    if (!(shot::state(the_shot) & shot::UPGRADED)) return usual;
    return (usual + usual / 2) & 0xFF;
}

// A step of a burning fuse. When it is over the shot takes the size of its explosion, and its own step
// (80107B3C) ends it there.
bool burn_fuse(u32 the_shot) {
    shot::fuse_left.set(the_shot, (s16)(shot::fuse_left(the_shot) - 1));
    if (shot::fuse_left(the_shot) > 0) return true;
    set_reach(the_shot, blast_reach(shot::type(the_shot)));
    shot::fuse_left.set(the_shot, 0);
    return false;
}

// The speed a shot gains in a step, up to its type's top speed. One at the end of its range gains no more, nor
// does one that falls, unless it is of a kind that pushes itself.
void gain_speed(u32 the_shot) {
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

// The speed a shot loses in a step, for the kind that slows down by itself. One that falls is left alone.
void lose_speed(u32 the_shot) {
    if (shot::body_flags(the_shot) & shot::FALLS) return;
    const s32 speed = shot::speed(the_shot) - shot_type::speed_loss(shot::type(the_shot));
    set_speed(the_shot, std::max(speed, SLOWEST));
}

// A shot's heading becomes the direction it moves in.
void follow_velocity(u32 the_shot) {
    write_direction(get(shot::velocity, the_shot), shot::heading.at(the_shot, 0));
}

// A step of the air's drag on a shot. One that the air has stopped no longer pushes itself: it falls.
void slow_by_drag(u32 the_shot) {
    const u32 type = shot::type(the_shot);
    const s32 drag = shot::drag(the_shot);
    const bool engine_on = in_range(the_shot) && shot_type::speed_gain(type);
    if (!drag || engine_on) return;

    const s32 climb_before = get(shot::velocity, the_shot).y;
    set(shot::velocity, the_shot, scaled(get(shot::velocity, the_shot), ONE - drag));
    const Vector velocity = get(shot::velocity, the_shot);
    write_direction(velocity, shot::heading.at(the_shot, 0));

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

// A shot stops where it is, and from there it falls.
// (The game's routine then looks how high the ground is, only to set the same flag again.)
void stop(u32 the_shot) {
    set(shot::velocity, the_shot, {0, 0, 0});
    set_flag(shot::body_flags, the_shot, shot::FALLS);
}

// The s16 after the angles is cleared, but only for a vector without a side on the ground.
void write_angles_to_look_along(const Vector& v, u32 to) {
    if (!v.x && !v.z) {
        write_vector(to, {0, v.y < 0 ? HALF_TURN : 0, 0});
        return;
    }
    s32 around;
    if (v.x) around = maths::angle_of(v.z, v.x) & (s32)ANGLE_MASK;
    else around = v.z > 0 ? QUARTER_TURN : 3 * QUARTER_TURN;

    // the tilt is seen from the longer side of the ground
    const bool longer_along_x = abs(v.z) < abs(v.x);
    const s32 side = longer_along_x ? abs(v.x) : abs(v.z);
    const s32 side_share = longer_along_x ? cosine(around) : sine(around);
    const s32 height = abs(v.y * side_share >> 12);
    const s32 half_turn_mask = HALF_TURN - 1;
    s32 tilt = maths::angle_of(side, height) & half_turn_mask;
    if (v.y < 0 && tilt < QUARTER_TURN) tilt = (HALF_TURN - tilt) & half_turn_mask;

    mem_write16(to, (u16)tilt);
    mem_write16(to + 2, (u16)around);
}

// A step of a path that bends by itself, by the angle of the shot's type.
// (For a shot without any heading the game uses what an earlier routine left on the stack; here it stays without one.
// None was ever seen: a shot is always sent off in a direction.)
void bend_path(u32 the_shot) {
    const s32 angle = shot_type::bend(shot::type(the_shot));
    const Vector heading = bent(get(shot::heading, the_shot), sine(angle), cosine(angle));
    set(shot::heading, the_shot, heading);
    set(shot::velocity, the_shot, scaled(heading, shot::speed(the_shot)));
}

// A shot is sent off.
void send_off(u32 the_shot, u32 direction_at, s32 speed) {
    // two words, so the two bytes after the direction are copied with it
    const u32 heading_at = shot::heading.at(the_shot, 0);
    mem_write32(heading_at, mem_read32(direction_at));
    mem_write32(heading_at + 4, mem_read32(direction_at + 4));
    shot::speed.set(the_shot, (s16)speed);
    set(shot::velocity, the_shot, scaled(get(shot::heading, the_shot), speed));
}

// Adds what a shot gives to the push on something it hits: along its path, or away from the shot when
// it is an explosion.
void add_push(u32 the_shot, u32 hit_place, u32 push_at) {
    const u32 type = shot::type(the_shot);
    Vector way = get(shot::heading, the_shot);
    if (shot_type::reach(type) > WIDE_REACH) {
        const Vector there = vector_at(hit_place);
        const Vector here = get(shot::place, the_shot);
        const Vector to_it = {apart(there.x, here.x), apart(there.y, here.y), apart(there.z, here.z)};
        if (!is_zero(to_it)) way = direction_of(to_it);
    }
    const Vector push = scaled(way, std::min<s32>(shot_type::push(type), STRONGEST_PUSH));
    const Vector before = vector_at(push_at);
    write_vector(push_at, {before.x + push.x, before.y + push.y, before.z + push.z});
}

// ---------------------------------------------------------------- still called by their addresses (recomp/shots.inc)
namespace {
u32 write_square(const Vector& a, const Vector& b, u32 to) {
    const Vector result = square(a, b);
    write_vector(to, result);
    return (u32)along(result, direction_of(result));
}
}
u32 damage(CPU* c) { return damage(c->r[4]); }                                                              // GAME 80108500
u32 burn_fuse(CPU* c) { return burn_fuse(c->r[4]); }                                                        // GAME 80108BE8
void direction(CPU* c) { write_direction(from_registers(c->r[5], c->r[6]), c->r[7]); }                      // GAME 80109938
void slow_by_drag(CPU* c) { slow_by_drag(c->r[4]); }                                                        // GAME 80109CC0
void gain_speed(CPU* c) { gain_speed(c->r[4]); }                                                            // GAME 8010A050
void lose_speed(CPU* c) { lose_speed(c->r[4]); }                                                            // GAME 8010A140
void follow_velocity(CPU* c) { follow_velocity(c->r[4]); }                                                  // GAME 8010A1D4
void stop(CPU* c) { stop(c->r[4]); }                                                                        // GAME 8010A6D8
void angles_to_look_along(CPU* c) { write_angles_to_look_along(from_registers(c->r[5], c->r[6]), c->r[7]); }   // GAME 8010A73C
void bend_path(CPU* c) { bend_path(c->r[4]); }                                                              // GAME 8010A8CC
u32 square_to_both(CPU* c) { return write_square(vector_at(c->r[5]), vector_at(c->r[6]), c->r[7]); }        // GAME 8010AB3C
void send_off(CPU* c) { send_off(c->r[4], c->r[5], (u16)c->r[6]); }                                         // GAME 8010C12C
void add_push(CPU* c) { add_push(c->r[4], c->r[5], c->r[6]); }                                              // GAME 8010C194

}
