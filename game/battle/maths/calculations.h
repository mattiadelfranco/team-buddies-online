// calculations.h - the arithmetic that all the rules share: roots, angles, directions, light. Whole numbers only, and the same
// answer on every computer, which online play needs. Each function works on its arguments alone.
//
// Two measures return everywhere: ONE, 4096, stands for 1 in shares and directions; a full turn is 4096 too.
#pragma once
#include "game/recompiled/rec.h"

namespace maths {

// A place, a velocity or a direction
struct Vector { s32 x, y, z; };

// ---- roots
// Of a number below 0 there is none, and they give 0. The console's looked such a number up in front of its table, and found 0 there
// most times and something without a meaning now and then
s32 square_root(s32 number);               // up to one part in 128 too small: only the first eight digits of the number count
s32 square_root_of_share(s32 share);       // the same, of a number in which ONE stands for 1, as in the answer

// ONE / the square root of a number, as factor >> shift: what a direction is multiplied by to be ONE long. Of 0 there is none either:
// both are 0, and so is the direction.
struct InverseRoot {
    s32 factor;
    u32 shift;
    s32 of(s32 part) const { return (s32)((u32)part * (u32)factor) >> shift; }   // the low 32 bits of the product count
};
InverseRoot inverse_root(s32 number);

// ---- angles
// The angle of a direction on the ground, -2048 to 2048: 0 along z, a quarter turn, 1024, along x. Of no direction, 0
s32 angle_of(s32 x, s32 z);

// The way back: how far along x and along z a direction ONE long goes, at any angle
s32 sine(s32 angle);
s32 cosine(s32 angle);

// ---- directions
// The same direction, ONE long. The sum of the squares of its sides has to fit in 31 bits
Vector with_length_one(const Vector& direction);

// Three directions, each of them a row
struct Matrix { Vector rows[3]; };
// The same turning with its rows square to each other and ONE long again, for one that has been turned a little many times and has
// lost its shape. The second row keeps its direction, the third is made square to the first two, then the first to the others.
// None may be longer than two times ONE
Matrix squared_up(const Matrix& matrix);

// ---- light
// Three lamps far away, and the light there is in the shade. A share of ONE is full light
struct Lights {
    Vector towards[3];                     // where each lamp is, from what it lights
    Vector colours[3];                     // red, green and blue: for each the shares of the three lamps
    Vector shade;                          // red, green and blue
};
// What a colour (red, green and blue, a byte each from the lowest) becomes on a surface that looks this way
u32 lit(u32 colour, const Vector& facing, const Lights& lights);

}
