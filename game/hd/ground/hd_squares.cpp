// hd_squares.cpp - the HD ground of a view, drawn from its scene and not from what the game writes. The shapes of a square are
// those of hd_ground.cpp; here is where its corners are and which square covers which.
#include "hd_squares.h"
#include "game/battle/map/ground.h"
#include "hd_world.h"
#include "game/hd/scene/scene.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {

constexpr double SQUARE = terrain::SQUARE;
constexpr u32 CORNERS = ground_square::CORNERS;
constexpr int LAST_CORNER = CORNERS - 1;       // the one across from a corner is this less its number

// What undoes a camera's three rows
struct Undone { double m[3][3]; };             // [axis of the world][row]
Undone undo(const SceneCamera& camera) {
    const double (&m)[3][4] = camera.m;
    const auto cross = [&](int one, int other, int axis) {
        const int next = (axis + 1) % 3, last = (axis + 2) % 3;
        return m[one][next] * m[other][last] - m[one][last] * m[other][next];
    };
    const double volume = m[0][0] * cross(1, 2, 0) + m[0][1] * cross(1, 2, 1) + m[0][2] * cross(1, 2, 2);
    Undone undone = {};
    if (volume == 0) return undone;
    for (int axis = 0; axis < 3; axis++)
        for (int row = 0; row < 3; row++) undone.m[axis][row] = cross((row + 1) % 3, (row + 2) % 3, axis) / volume;
    return undone;
}

struct Eye { double column, row; };            // where the camera is over the map, in squares
Eye eye_of(const SceneCamera& camera) {
    const HdWorldPlace eye = hd_eye_of(camera);
    return {hd_mid() + eye.x / SQUARE, hd_mid() + eye.z / SQUARE};
}

// Of the two corners off the line a square is folded along, the one across that line from the eye
u8 far_corner(const scene::Square& square, const Eye& eye) {
    const double across = eye.column - square.number % MAP_W;
    const double down = eye.row - square.number / MAP_W;
    if (square.has_other_fold) return across + down < 1 ? 3 : 0;
    return across > down ? 2 : 1;
}

HdWorldPlace corner_of(const HdSquare& square, int corner) {
    const int column = square.number % hd_side() + (corner & 1);
    const int row = square.number / hd_side() + (corner >> 1);
    return {(column - hd_mid()) * SQUARE, (double)square.height[corner], (row - hd_mid()) * SQUARE};
}

HdSquare made_from(const scene::Square& square, const Eye& eye) {
    HdSquare made = {(s16)square.number, far_corner(square, eye), {}};
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        const terrain::Cell at = {(s32)(square.number % MAP_W) + (corner & 1), (s32)(square.number / MAP_W) + (corner >> 1)};
        made.height[corner] = (s16)ground_corner_point::height(terrain::corner(at));
    }
    return made;
}

} // namespace

HdWorldPlace hd_eye_of(const SceneCamera& camera) {
    const Undone undone = undo(camera);
    const auto along = [&](int axis) {
        return -(undone.m[axis][0] * camera.m[0][3] + undone.m[axis][1] * camera.m[1][3] + undone.m[axis][2] * camera.m[2][3]);
    };
    return {along(0), along(1), along(2)};
}

// Along any line of sight each square is more squares away from the eye's than the one before it, counted along the columns
// and the rows. So in that order none covers one that is nearer, whatever the heights are
std::shared_ptr<const HdSquares> hd_squares_of(const scene::Scene& scene) {
    const Eye eye = eye_of(scene.camera);
    const int eye_column = (int)std::floor(eye.column), eye_row = (int)std::floor(eye.row);
    const auto squares_away = [&](const HdSquare& square) {
        return std::abs(square.number % hd_side() - eye_column) + std::abs(square.number / hd_side() - eye_row);
    };
    const auto made = std::make_shared<HdSquares>();
    made->all.reserve(scene.squares.size());
    for (const scene::Square& square : scene.squares) made->all.push_back(made_from(square, eye));
    std::stable_sort(made->all.begin(), made->all.end(), [&](const HdSquare& one, const HdSquare& other) { return squares_away(one) > squares_away(other); });
    return made;
}

HdSeen hd_seen_by(const SceneCamera& camera, const HdWorldPlace& place) {
    constexpr double TOO_NEAR = 1e-6;          // to divide by
    double row[3];
    for (int k = 0; k < 3; k++) row[k] = camera.m[k][0] * place.x + camera.m[k][1] * place.y + camera.m[k][2] * place.z + camera.m[k][3];
    const double w = std::fabs(row[2]) < TOO_NEAR ? TOO_NEAR : row[2];
    return {row[0] / w, row[1] / w, w};
}

float hd_ground_height(float x, float z) {
    const float column = std::clamp(hd_mid() + x / (float)SQUARE, 0.f, hd_side() - 0.01f), row = std::clamp(hd_mid() + z / (float)SQUARE, 0.f, hd_side() - 0.01f);
    const int first_column = (int)column, first_row = (int)row;
    const terrain::Heights of = terrain::heights_of({first_column, first_row});
    const float along_x = column - (float)first_column, along_z = row - (float)first_row;
    const float at_first_row = (float)of.first * (1 - along_x) + (float)of.far_x * along_x;
    const float at_far_row = (float)of.far_z * (1 - along_x) + (float)of.last * along_x;
    return at_first_row * (1 - along_z) + at_far_row * along_z;
}

HdWorldPlace hd_middle_of(const HdSquare& square) {
    const HdWorldPlace one = corner_of(square, 0), other = corner_of(square, LAST_CORNER);
    return {(one.x + other.x) / 2, (one.y + other.y) / 2, (one.z + other.z) / 2};
}

void hd_squares_draw(const HdSquares& squares, HdStretch stretch, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state) {
    GpuDrawState square_state = state;
    for (size_t i = stretch.from; i < stretch.until; i++) {
        const HdSquare& square = squares.all[i];
        if (!hd_ground_has(square.number)) continue; // a picture of its own: still drawn where the game writes it (hd_src_square)
        square_state.hd_tile = square.number;
        VertexF corners[CORNERS] = {};
        for (int corner = 0; corner <= LAST_CORNER; corner++) {
            const HdSeen seen = seen_at(corner_of(square, corner));
            corners[corner].x = (float)seen.x + ox;
            corners[corner].y = (float)seen.y + oy;
            corners[corner].w = (float)seen.w;
            corners[corner].u = (u8)corner;    // Renderer::hd_square() knows them by it
        }
        for (const int own : {(int)square.far_corner, LAST_CORNER - square.far_corner}) {
            const int shared = own == 0 || own == LAST_CORNER ? 1 : 0;
            const VertexF triangle[3] = {corners[shared], corners[LAST_CORNER - shared], corners[own]};
            const bool is_behind = triangle[0].w <= 0 && triangle[1].w <= 0 && triangle[2].w <= 0;
            if (!is_behind) g_renderer->hd_square(triangle, square_state);
        }
    }
}
