// hd_squares.cpp - the HD ground of a view, drawn from its scene and not from what the game writes. The shapes of a square are
// those of hd_ground.cpp, those of a pad's picture hd_model.cpp's; here is where its corners are and which square covers which.
#include "hd_squares.h"
#include "hd_blended_edge.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/ground_look.h"
#include "hd_tiles.h"
#include "hd_world.h"
#include "game/hd/models/picture_part.h"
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
    enum { GROUND, OWN_PICTURE, GAME_PICTURE } as;
    std::shared_ptr<const HdPicture> game_picture;   // of the last of these, and where on it the corners are
    std::array<HdPictured::Place, CORNERS> on_it;
    bool is_blended;                                 // it blends with the ground beside: that is painted under it, and seen where it ends
};

constexpr u8 PAINTED_LIGHT = 240;              // a picture of the port's own as it was painted: Renderer::interp_tri() takes it for that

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

// What a square shows of the picture with all that lies on the ground
PicturePart part_of(const terrain::SquarePicture& picture) {
    const auto [left, right] = std::minmax_element(picture.across.begin(), picture.across.end());
    const auto [top, bottom] = std::minmax_element(picture.down.begin(), picture.down.end());
    const HdTileNumber piece = hd_tile_of(picture);
    const int first_across = piece.across * HD_TILE + *left % HD_TILE, first_down = (int)piece.down * HD_TILE + *top % HD_TILE;
    return {thing_pictures::find("TILES"), piece.colours, first_across, first_down, first_across + *right - *left, first_down + *bottom - *top};
}

// The number of the port's drawing for it, below 0: there is none
int own_picture_of(const HdSquare& square, const PicturePart& part) {
    const bool is_whole = part.right - part.left == HD_TILE - 1 && part.bottom - part.top == HD_TILE - 1;
    if (!is_whole) return -1;
    const Towards light = light_in(square.picture);
    return hd_pad_picture_of(hd_pad_look(hd_tile_of(square.picture)), light.across, light.down);
}

// The port's own drawing of a pad, with the ground under it
void show_own_picture(const HdSquare& square, int own, SquareDrawn& drawn) {
    drawn.as = SquareDrawn::OWN_PICTURE;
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

// The game's picture in the game's light, or the one that the player or the level has in its place
void show_game_picture(const HdSquare& square, const PicturePart& part, SquareDrawn& drawn) {
    drawn.as = SquareDrawn::GAME_PICTURE;
    drawn.game_picture = kept_cut_out(part);
    const u8 left = *std::min_element(square.picture.across.begin(), square.picture.across.end());
    const u8 top = *std::min_element(square.picture.down.begin(), square.picture.down.end());
    const float wide = (float)(part.right - part.left + 1), high = (float)(part.bottom - part.top + 1);
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        drawn.on_it[corner] = {(float)(square.picture.across[corner] - left) / wide, (float)(square.picture.down[corner] - top) / high};
        VertexF& at = drawn.corners[corner];
        at.r = square.light[corner][0];
        at.g = square.light[corner][1];
        at.b = square.light[corner][2];
    }
}

// Whether the square so many columns and rows from it shows something else than a picture of the level's own. Beyond the map: no
bool shows_another(const HdSquare& square, int across, int down) {
    const terrain::Cell cell = {square.number % hd_side() + across, square.number / hd_side() + down};
    if (cell.column < 0 || cell.row < 0 || cell.column >= hd_side() || cell.row >= hd_side()) return false;
    return !has_picture_instead(part_of(terrain::picture_of(cell)));
}

bool is_beside_others(const HdSquare& square) {
    for (int down = -1; down <= 1; down++)
        for (int across = -1; across <= 1; across++)
            if (shows_another(square, across, down)) return true;
    return false;
}

SquareDrawn square_drawn(const HdSquare& square, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state) {
    SquareDrawn drawn = {{}, state, SquareDrawn::GROUND, nullptr, {}, false};
    for (int corner = 0; corner <= LAST_CORNER; corner++) {
        const HdSeen seen = seen_at(corner_of(square, corner));
        VertexF& at = drawn.corners[corner];
        at.x = (float)seen.x + ox;
        at.y = (float)seen.y + oy;
        at.w = (float)seen.w;
        at.u = (u8)corner;                     // Renderer::hd_square() knows them by it
    }
    // The player's folder textures/, or the level's, has a picture for what the game shows there: it wins over the port's drawing
    const PicturePart part = part_of(square.picture);
    const bool is_replaced = has_picture_instead(part);
    if (!is_replaced && hd_ground_has(square.number)) {
        drawn.state.hd_tile = square.number;
        return drawn;
    }
    const int own = is_replaced ? -1 : own_picture_of(square, part);
    if (own >= 0) show_own_picture(square, own, drawn);
    else show_game_picture(square, part, drawn);
    drawn.is_blended = is_replaced && hd_ground_has(square.number) && blends_with_ground(part) && is_beside_others(square);
    return drawn;
}

// Of a half of the square, given by its own corner, the part that the picture covers
void show_covered_part(const HdSquare& square, const SquareDrawn& drawn, int own, const HdSeenAt& seen_at, float ox, float oy) {
    const HdHalfSquare half = {square.number % hd_side(), square.number / hd_side(), own};
    const std::vector<HdInSquare> covered = hd_covered_part(half, [&](int across, int down) { return shows_another(square, across, down); });
    const int beside = own ^ 1, below = own ^ 2;
    const HdWorldPlace corner = corner_of(square, own), to_side = corner_of(square, beside), to_row = corner_of(square, below);
    std::vector<HdVertex> seen;
    HdPictured shown = {drawn.game_picture, {}};
    for (const HdInSquare& place : covered) {
        const float along = own & 1 ? 1 - place.along : place.along, down = own >> 1 ? 1 - place.down : place.down;
        const auto between = [&](auto at_corner, auto at_side, auto at_row) {
            return at_corner + (at_side - at_corner) * along + (at_row - at_corner) * down;
        };
        const HdSeen at = seen_at({between(corner.x, to_side.x, to_row.x), between(corner.y, to_side.y, to_row.y), between(corner.z, to_side.z, to_row.z)});
        const auto light = [&](int channel) {
            return (u8)between((float)square.light[own][channel], (float)square.light[beside][channel], (float)square.light[below][channel]);
        };
        seen.push_back({(float)at.x + ox, (float)at.y + oy, (float)at.w, light(0), light(1), light(2)});
        shown.corners.push_back({between(drawn.on_it[own].across, drawn.on_it[beside].across, drawn.on_it[below].across),
                                 between(drawn.on_it[own].down, drawn.on_it[beside].down, drawn.on_it[below].down)});
    }
    if (std::any_of(seen.begin(), seen.end(), [](const HdVertex& at) { return at.w > 0; })) g_renderer->hd_pictured(seen.data(), shown, 0, 0, drawn.state);
}

// The ground that is painted under a picture which blends with it
SquareDrawn ground_under(const HdSquare& square, SquareDrawn drawn) {
    drawn.as = SquareDrawn::GROUND;
    drawn.state.hd_tile = square.number;
    return drawn;
}

// Three of its corners
void show_triangle(const SquareDrawn& drawn, const std::array<int, 3>& of) {
    const VertexF corners[3] = {drawn.corners[of[0]], drawn.corners[of[1]], drawn.corners[of[2]]};
    const bool is_behind = corners[0].w <= 0 && corners[1].w <= 0 && corners[2].w <= 0;
    if (is_behind) return;
    if (drawn.as == SquareDrawn::GROUND) g_renderer->hd_square(corners, drawn.state);
    if (drawn.as == SquareDrawn::OWN_PICTURE) g_renderer->hd_own_picture(corners, drawn.state);
    if (drawn.as != SquareDrawn::GAME_PICTURE) return;
    HdVertex seen[3];
    for (int i = 0; i < 3; i++) seen[i] = {corners[i].x, corners[i].y, corners[i].w, corners[i].r, corners[i].g, corners[i].b};
    g_renderer->hd_pictured(seen, {drawn.game_picture, {drawn.on_it[of[0]], drawn.on_it[of[1]], drawn.on_it[of[2]]}}, 0, 0, drawn.state);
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

HdWorldPlace hd_middle_of(const HdSquare& square) {
    const HdWorldPlace one = corner_of(square, 0), other = corner_of(square, LAST_CORNER);
    return {(one.x + other.x) / 2, (one.y + other.y) / 2, (one.z + other.z) / 2};
}

void hd_squares_draw(const HdSquares& squares, HdStretch stretch, const HdSeenAt& seen_at, float ox, float oy, const GpuDrawState& state) {
    for (size_t i = stretch.from; i < stretch.until; i++) {
        const HdSquare& square = squares.all[i];
        const SquareDrawn drawn = square_drawn(square, seen_at, ox, oy, state);
        for (const int own : {(int)square.far_corner, LAST_CORNER - square.far_corner}) {
            const int shared = own == 0 || own == LAST_CORNER ? 1 : 0;
            const std::array<int, 3> half = {shared, LAST_CORNER - shared, own};
            show_triangle(drawn.is_blended ? ground_under(square, drawn) : drawn, half);
            if (drawn.is_blended) show_covered_part(square, drawn, own, seen_at, ox, oy);
        }
    }
}
