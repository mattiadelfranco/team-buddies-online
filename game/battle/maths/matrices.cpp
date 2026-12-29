// matrices.cpp - the rewrite, family OURS_GROUND: 3 x 3 matrices (matrices.h), which the whole battle uses.
#include "matrices.h"
#include "game/battle/map/ground_routines.h"
#include "game/battle/physics/physics.h"
#include <algorithm>

namespace maths {
namespace {

constexpr s32 ONE = 4096;
constexpr u32 SIDES = 3;
const Fields<s16> NUMBERS{0, SIDES * SIDES};

s32 times(s32 a, s32 b) { return a * b >> 12; }
s32 held_in_16(s64 number) { return (s32)std::clamp<s64>(number, -32768, 32767); }

struct Wave { s32 sine, cosine; };
Wave wave_of(s32 angle) { return {sine(angle), cosine(angle)}; }

} // namespace

Matrix matrix_at(u32 at) {
    const auto row = [at](u32 first) { return Vector{NUMBERS(at, first), NUMBERS(at, first + 1), NUMBERS(at, first + 2)}; };
    return {{row(0), row(SIDES), row(2 * SIDES)}};
}

u32 write_matrix(u32 at, const Matrix& matrix) {
    for (u32 i = 0; i < SIDES; i++) shots::write_vector(NUMBERS.at(at, i * SIDES), matrix.rows[i]);
    return at;
}

Matrix turning(const Vector& angles) {
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(x.sine, y.sine), cosine_sine = times(x.cosine, y.sine);
    return {{{times(z.cosine, y.cosine), -times(z.sine, y.cosine), y.sine},
             {times(z.cosine, sines) + times(x.cosine, z.sine), times(x.cosine, z.cosine) - times(z.sine, sines), -times(y.cosine, x.sine)},
             {times(x.sine, z.sine) - times(z.cosine, cosine_sine), times(x.sine, z.cosine) + times(z.sine, cosine_sine), times(y.cosine, x.cosine)}}};
}

Matrix turning_y_last(const Vector& angles) {
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(y.sine, x.sine), cosine_sine = times(y.cosine, x.sine);
    return {{{times(y.cosine, z.cosine) + times(z.sine, sines), times(z.cosine, sines) - times(y.cosine, z.sine), times(x.cosine, y.sine)},
             {times(z.sine, x.cosine), times(z.cosine, x.cosine), -x.sine},
             {times(z.sine, cosine_sine) - times(y.sine, z.cosine), times(z.cosine, cosine_sine) + times(y.sine, z.sine), times(x.cosine, y.cosine)}}};
}

Matrix turning_z_last(const Vector& angles) {
    const Wave x = wave_of(angles.x), y = wave_of(angles.y), z = wave_of(angles.z);
    const s32 sines = times(x.sine, y.sine), cosine_sine = times(x.cosine, y.sine);
    return {{{times(z.cosine, y.cosine), times(z.cosine, sines) - times(x.cosine, z.sine), times(z.cosine, cosine_sine) + times(x.sine, z.sine)},
             {times(z.sine, y.cosine), times(z.sine, sines) + times(x.cosine, z.cosine), times(z.sine, cosine_sine) - times(x.sine, z.cosine)},
             {-y.sine, times(y.cosine, x.sine), times(y.cosine, x.cosine)}}};
}

Vector turned(const Matrix& matrix, const Vector& v, const Vector& moved) {
    const auto along = [&v](const Vector& row, s32 by) {
        return held_in_16(((s64)by * ONE + (s64)row.x * v.x + (s64)row.y * v.y + (s64)row.z * v.z) >> 12);
    };
    return {along(matrix.rows[0], moved.x), along(matrix.rows[1], moved.y), along(matrix.rows[2], moved.z)};
}

Matrix stretched(const Matrix& matrix, const Vector& shares) {
    Matrix longer;
    for (u32 i = 0; i < SIDES; i++) {
        const Vector& row = matrix.rows[i];
        longer.rows[i] = {held_in_16(times(row.x, shares.x)), held_in_16(times(row.y, shares.y)), held_in_16(times(row.z, shares.z))};
    }
    return longer;
}

// An angle has 8 bits, a round is 256; each number of the place has 13. From the highest bit of the first word: one that means
// nothing, then x of the place, and after the angles' three bytes y and z of it
BoneRest bone_rest(u32 first, u32 second) {
    constexpr u32 ANGLE_BITS = 8, PLACE_BITS = 13;
    const auto angle = [first](u32 place) { return (s32)(first >> place * ANGLE_BITS & 0xFF) * 16; };
    const auto coordinate = [](u32 bits) { return (s32)(bits << (32 - PLACE_BITS)) >> (32 - PLACE_BITS); };
    return {{angle(2), angle(1), angle(0)},
            {coordinate(first >> 24 << 6 | second >> 26), coordinate(second >> PLACE_BITS), coordinate(second)}};
}

} // namespace maths

// ---------------------------------------------------------------- still called by their addresses (recomp/ground.inc)
namespace terrain {
namespace {

using namespace maths;
using shots::vector_at, shots::write_vector;

void write_bone_rest(const BoneRest& rest, u32 angles, u32 place) {
    write_vector(angles, rest.angles);
    write_vector(place, rest.place);
    for (const u32 vector : {angles, place}) mem_write16(vector + 6, 1);   // the fourth number of each, which nothing reads
}

} // namespace

u32 matrix_of_angles(CPU* c) { return write_matrix(c->r[5], turning(vector_at(c->r[4]))); }                // ENG 800B1000
u32 matrix_of_angles_y_last(CPU* c) { return write_matrix(c->r[5], turning_y_last(vector_at(c->r[4]))); }  // ENG 800B1190
u32 matrix_of_angles_z_last(CPU* c) { return write_matrix(c->r[5], turning_z_last(vector_at(c->r[4]))); }  // ENG 800B0E84
void unpack_bone(CPU* c) { write_bone_rest(bone_rest(c->r[4], c->r[5]), c->r[6], c->r[7]); }               // ENG 800B1778
void stretch_matrix(CPU* c) { write_matrix(c->r[4], stretched(matrix_at(c->r[4]), vector_at(c->r[5]))); }  // ENG 800B130C
void take_away_along(CPU* c) { write_vector(c->r[6], physics::mistaken_way_aside(vector_at(c->r[5]), vector_at(c->r[4]))); }   // ENG 800B13D4

} // namespace terrain
