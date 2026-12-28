// ground_angles.cpp - the rewrite, family OURS_GROUND: the sums with angles and 3 x 3 matrices that the whole battle uses. The
// geometry unit of the console did them: a product of two numbers of 4096 = 1 loses its fraction before the next one.
#include "game/battle/map/ground.h"
#include "game/battle/physics/physics.h"
#include <algorithm>

namespace terrain {
namespace {

using shots::cosine, shots::ONE, shots::sine;

constexpr u32 SIDES = 3;
const Fields<s16> MATRIX{0, SIDES * SIDES};        // row by row
s32 times(s32 a, s32 b) { return a * b >> 12; }
s32 held_in_16(s32 number) { return std::clamp(number, -32768, 32767); }

void write_matrix(u32 at, const s32 (&numbers)[SIDES * SIDES]) {
    for (u32 i = 0; i < SIDES * SIDES; i++) MATRIX.set(at, i, (s16)numbers[i]);
}

struct Wave { s32 sine, cosine; };
Wave wave_of(s32 angle) { return {sine(angle), cosine(angle)}; }

} // namespace

// ENG 800B1000 (-> three angles, -> where to): the matrix that turns by them around z, then y, then x. -> the matrix
u32 matrix_of_angles(CPU* c) {
    const Vector angles = vector_at(c->r[4]);
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(x.sine, y.sine), cosine_sine = times(x.cosine, y.sine);
    write_matrix(c->r[5], {times(z.cosine, y.cosine), -times(z.sine, y.cosine), y.sine,
                           times(z.cosine, sines) + times(x.cosine, z.sine), times(x.cosine, z.cosine) - times(z.sine, sines), -times(y.cosine, x.sine),
                           times(x.sine, z.sine) - times(z.cosine, cosine_sine), times(x.sine, z.cosine) + times(z.sine, cosine_sine), times(y.cosine, x.cosine)});
    return c->r[5];
}

// ENG 800B1190 (the same): around z, then x, then y
u32 matrix_of_angles_y_last(CPU* c) {
    const Vector angles = vector_at(c->r[4]);
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(y.sine, x.sine), cosine_sine = times(y.cosine, x.sine);
    write_matrix(c->r[5], {times(y.cosine, z.cosine) + times(z.sine, sines), times(z.cosine, sines) - times(y.cosine, z.sine), times(x.cosine, y.sine),
                           times(z.sine, x.cosine), times(z.cosine, x.cosine), -x.sine,
                           times(z.sine, cosine_sine) - times(y.sine, z.cosine), times(z.cosine, cosine_sine) + times(y.sine, z.sine), times(x.cosine, y.cosine)});
    return c->r[5];
}

// ENG 800B0E84 (the same): around x, then y, then z
u32 matrix_of_angles_z_last(CPU* c) {
    const Vector angles = vector_at(c->r[4]);
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(x.sine, y.sine), cosine_sine = times(x.cosine, y.sine);
    write_matrix(c->r[5], {times(z.cosine, y.cosine), times(z.cosine, sines) - times(x.cosine, z.sine), times(z.cosine, cosine_sine) + times(x.sine, z.sine),
                           times(z.sine, y.cosine), times(z.sine, sines) + times(x.cosine, z.cosine), times(z.sine, cosine_sine) - times(x.sine, z.cosine),
                           -y.sine, times(y.cosine, x.sine), times(y.cosine, x.cosine)});
    return c->r[5];
}

// ENG 800B1778 (two words, -> where to write three angles, -> and a place): how a bone lies, as the disc has it (pose_file,
// mesh_part_file). An angle has 8 bits, a round is 256; each number of the place has 13. From the highest bit of the first word:
// one that means nothing, then x of the place, and after the angles' three bytes y and z of it
void unpack_bone(CPU* c) {
    constexpr u32 ANGLE_BITS = 8, PLACE_BITS = 13;
    const u32 first = c->r[4], second = c->r[5];
    const auto angle = [first](u32 place) { return (s32)(first >> place * ANGLE_BITS & 0xFF) * 16; };
    const auto coordinate = [](u32 bits) { return (s32)(bits << (32 - PLACE_BITS)) >> (32 - PLACE_BITS); };
    write_vector(c->r[6], {angle(2), angle(1), angle(0)});
    write_vector(c->r[7], {coordinate(first >> 24 << 6 | second >> 26), coordinate(second >> PLACE_BITS), coordinate(second)});
    for (const u32 vector : {c->r[6], c->r[7]}) mem_write16(vector + 6, 1);   // the fourth number of each, which nothing reads
}

// ENG 800B130C (a matrix, -> three shares): each of its columns is made so much longer
void stretch_matrix(CPU* c) {
    const Vector shares = vector_at(c->r[5]);
    const s32 share_of[SIDES] = {shares.x, shares.y, shares.z};
    for (u32 i = 0; i < SIDES * SIDES; i++) MATRIX.set(c->r[4], i, (s16)held_in_16(times(MATRIX(c->r[4], i), share_of[i % SIDES])));
}

// ENG 800B13D4 (-> a direction, -> a way, -> where to)
void take_away_along(CPU* c) { write_vector(c->r[6], physics::mistaken_way_aside(vector_at(c->r[5]), vector_at(c->r[4]))); }

} // namespace terrain
