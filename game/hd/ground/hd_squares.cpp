// hd_squares.cpp - the HD ground of a view, drawn from its scene and not from what the game writes. The shapes of a square are
// those of hd_ground.cpp, those of a pad's picture hd_model.cpp's; here is where its corners are and which square covers which.
#include "hd_squares.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/ground_look.h"
#include "hd_world.h"
#include "game/hd/scene/scene.h"
#include "game/renderer/texpack.h"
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
    const terrain::Cell cell = {(s32)(square.number % MAP_W), (s32)(square.number / MAP_W)};
    HdSquare made = {(s16)square.number, far_corner(square, eye), {}, terrain::picture_of(cell), terrain::light_of(cell)};
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        const terrain::Cell at = {cell.column + (corner & 1), cell.row + (corner >> 1)};
        made.height[corner] = (s16)ground_corner_point::height(terrain::corner(at));
    }
    return made;
}

// ---------------------------------------------------------------- a square as it is drawn
struct SquareDrawn {
    VertexF corners[CORNERS];
    GpuDrawState state;
    enum { GROUND, PICTURE } as;
};

constexpr u8 PAINTED_LIGHT = 240;              // a picture of the port's own as it was painted: Renderer::interp_tri() takes it for that

// The console's own numbers for where a picture and its colours are
u32 page_number(const terrain::SquarePicture& picture) { return picture.page_x / 64 | picture.page_y / 256 << 4; }
u32 palette_number(const terrain::SquarePicture& picture) { return picture.palette_x / 16 | picture.palette_y << 6; }

// Which way the light comes from, along the picture and down it: the square's sides from its first corner tell how it is turned
struct Towards { float across, down; };
Towards light_in(const terrain::SquarePicture& picture) {
    float along_x, along_z;
    hd_ground_glow(along_x, along_z);
    Towards light = {0, 0};
    const auto add_side = [&](int corner, float along) {
        const int across = picture.across[corner] - picture.across[0], down = picture.down[corner] - picture.down[0];
        if (across && !down) light.across = across > 0 ? along : -along;
        if (down && !across) light.down = down > 0 ? along : -along;
    };
    add_side(1, along_x);
    add_side(2, along_z);
    return light;
}

HdTexels texels_of(const terrain::SquarePicture& picture) {
    const auto across = std::minmax_element(picture.across.begin(), picture.across.end());
    const auto down = std::minmax_element(picture.down.begin(), picture.down.end());
    return {(u16)page_number(picture), (u16)palette_number(picture), {*across.first, *down.first, *across.second, *down.second}};
}

// The number of the port's drawing for it, below 0: there is none
int own_picture_of(const HdSquare& square, const HdTexels& texels) {
    const Towards light = light_in(square.picture);
    const int (&box)[4] = texels.box;
    return hd_picture_of(texels.page, texels.palette, box[0], box[1], box[2], box[3], true, light.across, light.down);
}

// The player's folder textures/, or the level's, has a picture for what the game shows there: it wins over the port's drawing
bool is_replaced(const HdSquare& square) {
    if (!texpack::active()) return false;
    const HdTexels texels = texels_of(square.picture);
    return g_renderer->has_texture_picture(texels.page, texels.palette, texels.box);
}

// The port's own drawing of a pad, with the ground under it
void show_own_picture(const HdSquare& square, int own, SquareDrawn& drawn) {
    constexpr u8 IN_PICTURE = 63;
    drawn.state.hd_tile = (s16)(HD_PICTURE + own);
    drawn.state.hd_under = square.number;
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        VertexF& at = drawn.corners[corner];
        at.u = square.picture.across[corner] & IN_PICTURE;
        at.v = square.picture.down[corner] & IN_PICTURE;
        at.r = (u8)corner;                     // GpuDrawState::hd_under knows them by it
        at.g = PAINTED_LIGHT;
    }
}

// The game's picture in the game's light: there is no drawing of the port's for it, or the renderer has another to show in its place
void show_game_picture(const HdSquare& square, SquareDrawn& drawn) {
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        VertexF& at = drawn.corners[corner];
        at.u = square.picture.across[corner];
        at.v = square.picture.down[corner];
        at.r = square.light[corner][0];
        at.g = square.light[corner][1];
        at.b = square.light[corner][2];
    }
}

SquareDrawn square_drawn(const HdSquare& square, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state) {
    SquareDrawn drawn = {{}, state, SquareDrawn::GROUND};
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        const HdSeen seen = seen_at(corner_of(square, corner));
        VertexF& at = drawn.corners[corner];
        at.x = (float)seen.x + ox;
        at.y = (float)seen.y + oy;
        at.w = (float)seen.w;
        at.u = (u8)corner;                     // Renderer::hd_square() knows them by it
    }
    const bool replaced = is_replaced(square);
    if (!replaced && hd_ground_has(square.number)) {
        drawn.state.hd_tile = square.number;
        return drawn;
    }
    drawn.as = SquareDrawn::PICTURE;
    const HdTexels texels = texels_of(square.picture);
    drawn.state.texpage = texels.page;
    drawn.state.clut = texels.palette;
    const int own = replaced ? -1 : own_picture_of(square, texels);
    if (own >= 0) show_own_picture(square, own, drawn);
    else show_game_picture(square, drawn);
    return drawn;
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
    const auto is_ground = [](const HdSquare& square) { return hd_ground_has(square.number); };
    made->pads = (size_t)(std::stable_partition(made->all.begin(), made->all.end(), is_ground) - made->all.begin());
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

std::optional<HdTexels> hd_left_to_game(const HdSquare& square) {
    if (hd_ground_has(square.number) || is_replaced(square)) return std::nullopt;
    const HdTexels texels = texels_of(square.picture);
    return own_picture_of(square, texels) >= 0 ? std::nullopt : std::optional<HdTexels>(texels);
}

void hd_squares_draw(const HdSquares& squares, HdStretch stretch, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state) {
    for (size_t i = stretch.from; i < stretch.until; i++) {
        const HdSquare& square = squares.all[i];
        const SquareDrawn drawn = square_drawn(square, seen_at, ox, oy, state);
        const VertexF (&corners)[CORNERS] = drawn.corners;
        for (const int own : {(int)square.far_corner, LAST_CORNER - square.far_corner}) {
            const int shared = own == 0 || own == LAST_CORNER ? 1 : 0;
            const VertexF triangle[3] = {corners[shared], corners[LAST_CORNER - shared], corners[own]};
            const bool is_behind = triangle[0].w <= 0 && triangle[1].w <= 0 && triangle[2].w <= 0;
            if (is_behind) continue;
            if (drawn.as == SquareDrawn::GROUND) g_renderer->hd_square(triangle, drawn.state);
            else g_renderer->interp_tri(triangle, PF_TEXTURED | PF_GOURAUD, drawn.state);
        }
    }
}
