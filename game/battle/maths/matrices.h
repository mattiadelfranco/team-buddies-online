// matrices.h - 3 x 3 matrices, which turn a thing or a bone. The geometry unit of the console did these sums: a product of two
// numbers of which 4096 is 1 loses its fraction before the next one. A record keeps a matrix as nine s16, row by row.
#pragma once
#include "calculations.h"

namespace maths {

Matrix matrix_at(u32 at);
u32 write_matrix(u32 at, const Matrix& matrix);        // -> the same place

// The matrix that turns by three angles, one side after the other
Matrix turning(const Vector& angles);                  // around z, then y, then x: things
Matrix turning_y_last(const Vector& angles);           // around z, then x, then y: vehicles
Matrix turning_z_last(const Vector& angles);           // around x, then y, then z: bones

Vector turned(const Matrix& matrix, const Vector& v, const Vector& moved);   // turned, and then moved
Matrix stretched(const Matrix& matrix, const Vector& shares);                // each column made so much longer, 4096: as it is

// How a bone lies, from the two words that the disc has of it (pose_file, mesh_part_file)
struct BoneRest { Vector angles, place; };
BoneRest bone_rest(u32 first, u32 second);

} // namespace maths
