// hd_model.cpp - what the game's models are to the HD look: by which number a mesh is known, where the light falls on one and where
// it is seen from.
#include "hd_kept.h"
#include "game/hd/ground/hd_world.h"
#include "game/battle/vehicles/vehicle_set.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <utility>

namespace {

u32 hash_of(u32 a) {
    u32 h = 2166136261u;
    for (int guard = 0; guard < 4096; guard++) {
        const u32 w = mem_read32(a);
        const int n = !w ? 1 : !(w >> 31) ? 10 : w >> 30 & 1 ? 3 : 1;
        for (int k = 0; k < n; k++, a += 4) h = (h ^ mem_read32(a)) * 16777619u;
        if (!w) break;
    }
    return h;
}
// each corner of a mesh, as the game reads it (ENG 800AFBF8): three come at once, for the faces after them
template <class Each> void each_corner(u32 mesh, const Each& each) {
    static const u32 PLACE[3][3] = {{4, 6, 36}, {8, 10, 16}, {12, 14, 18}};   // of x, y and z of the three
    const u32 CORNERS_BYTES = 40, TWO_WORDS = 12, ONE_WORD = 4;
    u32 at = mesh;
    for (int guard = 0; guard < 4096; guard++) {
        const u32 word = mem_read32(at);
        if (!word) return;
        if (word >> 31) {   // a face
            at += word >> 30 & 1 ? TWO_WORDS : ONE_WORD;
            continue;
        }
        for (const auto& place : PLACE) each({(s16)mem_read16(at + place[0]), (s16)mem_read16(at + place[1]), (s16)mem_read16(at + place[2])});
        at += CORNERS_BYTES;
    }
}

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

// For who makes a model for a vehicle (tools/hd_textured_obj.py): the hash of each of its meshes and the box it lies in
void hd_tell_vehicle_part(u32 vehicle, u32 mesh) {
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    static std::set<std::pair<int, u32>> told;
    if (!tell) return;
    const int number = vehicle_of_object(vehicle);
    const u32 hash = hash_of(mesh);
    if (!told.insert({number, hash}).second) return;
    int lowest[3] = {32767, 32767, 32767}, highest[3] = {-32768, -32768, -32768};
    each_corner(mesh, [&](const int (&corner)[3]) {
        for (int k = 0; k < 3; k++) {
            lowest[k] = std::min(lowest[k], corner[k]);
            highest[k] = std::max(highest[k], corner[k]);
        }
    });
    plog("hd: vehicle %d mesh %08X box %d,%d,%d,%d,%d,%d\n", number, hash, lowest[0], lowest[1], lowest[2], highest[0], highest[1], highest[2]);
}

u32 hd_mesh_hash(u32 mesh) { return hash_of(mesh); }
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
