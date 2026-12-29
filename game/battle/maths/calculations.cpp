// calculations.cpp - roots, angles, directions and light (calculations.h). They give what the console's library gave, digit by
// digit (calculations_test.cpp): the battles, their recordings and online play count on every one of them. That is why a root is
// rounded down from so few digits, and an angle is that of a ratio cut to 1024 parts.
#include "calculations.h"
#include <algorithm>
#include <cstdlib>

namespace maths {
namespace {

constexpr s32 ONE = 4096, HALF_TURN = 2048, QUARTER_TURN = 1024;

// ---------------------------------------------------------------- tables, made by the compiler
template <class Number, u32 COUNT> struct Table { Number of[COUNT]; };

constexpr u32 whole_root(u32 number) {
    u32 root = 0;
    for (u32 bit = 1u << 15; bit; bit >>= 1)
        if ((root + bit) * (root + bit) <= number) root += bit;
    return root;
}

// A number is looked up by its first eight digits, or seven: 64 to 255, taken as 1 to almost 4
constexpr u32 FIRST_LEADING = 64, LEADINGS = 256 - FIRST_LEADING;

constexpr Table<u16, LEADINGS> make_roots() {
    Table<u16, LEADINGS> table = {};
    for (u32 i = 0; i < LEADINGS; i++) table.of[i] = (u16)whole_root((u32)(ONE * ONE) / FIRST_LEADING * (FIRST_LEADING + i));
    return table;
}
constexpr Table<u16, LEADINGS> make_inverse_roots() {
    Table<u16, LEADINGS> table = {};
    for (u32 i = 0; i < LEADINGS; i++) table.of[i] = (u16)whole_root((u32)(ONE * ONE) * FIRST_LEADING / (FIRST_LEADING + i));
    return table;
}

// Euler's series, for 0 to a little over 1. Only the compiler works it out, in the same way on every computer
constexpr double arc_tangent(double ratio) {
    const double square = ratio * ratio, step = square / (1 + square);
    double term = ratio / (1 + square), sum = 0;
    for (u32 n = 1; term > 1e-12; n++) {
        sum += term;
        term *= step * (2 * n) / (2 * n + 1);
    }
    return sum;
}

// The angles of the ratios 0 to 1, in 1024 parts. A ratio is cut to whole parts before it is looked up, so each stands for one
// that is 3/8 of a part more.
constexpr u32 RATIO_PARTS = 1024;
constexpr double CUT_OFF = 0.375, PI = 3.14159265358979323846;

constexpr Table<u16, RATIO_PARTS + 1> make_angles() {
    Table<u16, RATIO_PARTS + 1> table = {};
    for (u32 i = 0; i <= RATIO_PARTS; i++) table.of[i] = (u16)(arc_tangent((i + CUT_OFF) / RATIO_PARTS) * HALF_TURN / PI + 0.5);
    return table;
}

// Taylor's series, for 0 to a quarter turn
constexpr double sine_of(double radians) {
    double term = radians, sum = 0;
    for (u32 n = 1; term > 1e-12 || term < -1e-12; n++) {
        sum += term;
        term *= -radians * radians / ((2 * n) * (2 * n + 1));
    }
    return sum;
}

// Rounded to the nearest. None comes nearer than 1/2000 to the middle between two numbers, so no rounding depends on the last digits
constexpr Table<s16, QUARTER_TURN + 1> make_sines() {
    Table<s16, QUARTER_TURN + 1> table = {};
    for (s32 angle = 0; angle <= QUARTER_TURN; angle++) table.of[angle] = (s16)(sine_of(angle * PI / HALF_TURN) * ONE + 0.5);
    return table;
}

constexpr auto ROOTS = make_roots();
constexpr auto INVERSE_ROOTS = make_inverse_roots();
constexpr auto ANGLES = make_angles();
constexpr auto SINES = make_sines();

// ---------------------------------------------------------------- roots
// A number above 0 as (1 to almost 4) * 4 to the power of `fours`
struct Scaled { u32 place, fours; };       // place: in the tables of roots
Scaled scaled(s32 above_0) {
    const u32 number = (u32)above_0;
    u32 fours = 0;
    while (number >> 2 * fours >= 4) fours++;
    const u32 DIGITS_AFTER_FIRST = 6;      // FIRST_LEADING is 1 followed by so many
    const u32 leading = 2 * fours > DIGITS_AFTER_FIRST ? number >> (2 * fours - DIGITS_AFTER_FIRST) : number << (DIGITS_AFTER_FIRST - 2 * fours);
    return {leading - FIRST_LEADING, fours};
}

// ---------------------------------------------------------------- directions
// The direction square to two others, as long as the two lengths multiplied when they are square to each other. ONE is 1
Vector square_to(const Vector& a, const Vector& b) {
    return {(a.y * b.z - a.z * b.y) >> 12, (a.z * b.x - a.x * b.z) >> 12, (a.x * b.y - a.y * b.x) >> 12};
}

// ---------------------------------------------------------------- light
// How much of `a` lies along `b`, no less than none: what is turned away from a lamp gets nothing from it
s32 light_along(const Vector& a, const Vector& b, s32 already = 0) {
    const s64 sum = (s64)a.x * b.x + (s64)a.y * b.y + (s64)a.z * b.z;
    return (s32)std::clamp<s64>(((s64)already * ONE + sum) >> 12, 0, 32767);
}

}

s32 square_root(s32 number) {
    if (number <= 0) return 0;
    const Scaled its = scaled(number);
    return (s32)((u32)ROOTS.of[its.place] << its.fours >> 12);
}

s32 square_root_of_share(s32 share) {
    if (share <= 0) return 0;
    constexpr u32 FOURS_IN_ONE = 6;        // ONE is 4 to that power
    const Scaled its = scaled(share);
    return (s32)((u32)ROOTS.of[its.place] << its.fours >> FOURS_IN_ONE);
}

InverseRoot inverse_root(s32 number) {
    if (number <= 0) return {0, 0};
    const Scaled its = scaled(number);
    return {INVERSE_ROOTS.of[its.place], its.fours};
}

// The first quarter goes up, the second comes down the same way, and the other half is the same below 0
s32 sine(s32 angle) {
    const s32 in_quarter = angle & (QUARTER_TURN - 1);
    const bool comes_back = angle & QUARTER_TURN, below_0 = angle & HALF_TURN;
    const s32 size = SINES.of[comes_back ? QUARTER_TURN - in_quarter : in_quarter];
    return below_0 ? -size : size;
}

s32 cosine(s32 angle) { return sine((s32)((u32)angle + QUARTER_TURN)); }

s32 angle_of(s32 x, s32 z) {
    if (!x && !z) return 0;
    const u32 along_x = (u32)std::abs(x), along_z = (u32)std::abs(z);
    // the shorter side over the longer, in 1024 parts. Of long sides the last digits are lost, for the product to fit in 32 bits
    const auto ratio = [](u32 shorter, u32 longer) {
        constexpr u32 LONG = 1u << 21;
        return shorter >= LONG ? shorter / (longer / RATIO_PARTS) : shorter * RATIO_PARTS / longer;
    };
    s32 angle = along_x < along_z ? ANGLES.of[ratio(along_x, along_z)] : QUARTER_TURN - ANGLES.of[ratio(along_z, along_x)];
    if (z < 0) angle = HALF_TURN - angle;
    return x < 0 ? -angle : angle;
}

Vector with_length_one(const Vector& direction) {
    const auto square = [](s32 side) { return (u32)(side * side); };
    const InverseRoot root = inverse_root(square(direction.x) + square(direction.y) + square(direction.z));
    return {root.of(direction.x), root.of(direction.y), root.of(direction.z)};
}

Matrix squared_up(const Matrix& matrix) {
    const Vector& second = matrix.rows[1];
    const Vector third = square_to(matrix.rows[0], second), first = square_to(second, third);
    return {{with_length_one(first), with_length_one(second), with_length_one(third)}};
}

u32 lit(u32 colour, const Vector& facing, const Lights& lights) {
    const Vector of_lamps = {light_along(lights.towards[0], facing), light_along(lights.towards[1], facing), light_along(lights.towards[2], facing)};
    const s32 shade[3] = {lights.shade.x, lights.shade.y, lights.shade.z};
    u32 seen = 0;
    for (u32 i = 0; i < 3; i++) {
        const u32 part = colour >> 8 * i & 255;
        const u32 light = (u32)light_along(lights.colours[i], of_lamps, shade[i]);
        seen |= std::min(part * light / ONE, 255u) << 8 * i;
    }
    return seen;
}

}
