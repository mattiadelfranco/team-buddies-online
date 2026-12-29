// hd_model.cpp - how the HD look sees a model: where the light falls on it and where it is seen from.
#include "hd_kept.h"
#include "game/hd/ground/hd_world.h"
#include <cmath>

namespace {

// The mock-up's light: one direction in the world, for all
struct Way { float x, y, z; };
constexpr Way LIGHT = {-0.683f, 0.75f, -0.347f};

} // namespace

void hd_model_light(const double (&world)[3][4], float (&light)[3]) {
    const double from[3] = {LIGHT.x, -LIGHT.y, LIGHT.z}; // in the game's world down is more
    for (int row = 0; row < 3; row++) {
        const double* r = world[row];
        const double length = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]); // the picture is squeezed through the matrix
        light[row] = length > 0 ? (float)((r[0] * from[0] + r[1] * from[1] + r[2] * from[2]) / length) : 0;
    }
}

// Where the camera is, by the axes of what it sees; false: it sees that squeezed flat, and there is no such place
bool hd_eye_by(const double (&m)[3][3], const double (&at)[3], double (&eye)[3]) {
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    for (int r = 0; r < 3; r++) {
        eye[r] = 0;
        for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            eye[r] -= (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det * at[c];
        }
    }
    return true;
}
