// scene_crate_box.cpp - see scene_crate_box.h
#include "scene_crate_box.h"
#include "game/hd/models/level_picture.h"
#include "game/renderer/texpack.h"
#include "scene_painted_solid.h"
#include <cstdlib>
#include <map>
#include <tuple>

namespace scene {
namespace {

using maths::Vector;

Vector operator*(const Vector& v, s32 times) { return {v.x * times, v.y * times, v.z * times}; }
Vector operator+(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
s32 along(const Vector& direction, const Vector& sizes) { return std::abs(direction.x * sizes.x + direction.y * sizes.y + direction.z * sizes.z); }
std::array<float, 3> as_floats(const Vector& v) { return {(float)v.x, (float)v.y, (float)v.z}; }

// ---------------------------------------------------------------- what is on its sides
constexpr float DRAWING = 64;                  // units across and down the drawing of a crate (hd_picture_shapes)

constexpr LevelPictureName NAMES[] = {         // in the order of HdCrate
    0x4ac9a33f90d74922, 0xe1a008c09e15ef2b, 0xd5a732f8184303f1, 0x92a177ea25cf4aa8, 0x2b113cb625e64966, 0xd288b2aeaf8632f7};

u32 painting_of(HdCrate which, Paintings& paintings) {
    const u32 drawing = (u32)hd_crate_picture(which);
    return paintings.named({Paintings::DRAWN, drawing}, [&] {
        if (const auto picture = level_picture(NAMES[(size_t)which])) return painting_of_picture(picture, DRAWING, DRAWING, {});
        Painting painting;
        painting.shapes = hd_picture_shapes((int)drawing);
        return painting;
    });
}

// ---------------------------------------------------------------- its sides
// One of them as it is seen from outside: which way it faces, and which ways the drawing runs to the right and down. The game
// turns the drawing of some sides over when the box is a pile
struct Side {
    Vector out, right, down;
    bool pile_turns_right, pile_turns_down;
};
constexpr Side SIDES[] = {
    {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}, false, false},
    {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}, false, false},
    {{0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, true, false},
    {{-1, 0, 0}, {0, 0, -1}, {0, 1, 0}, true, false},
    {{0, -1, 0}, {1, 0, 0}, {0, 0, -1}, false, true},
};
constexpr Side BOTTOM = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}, false, false};

// One drawing covers a whole side, however many crates show there
PaintedFace face_of(const Side& side, const CrateBox& box, u32 painting) {
    const Vector halves = box.crates * (box.crate_side / 2);
    const Vector out = side.out * along(side.out, halves), right = side.right * along(side.right, halves), down = side.down * along(side.down, halves);
    const bool is_mirrored = box.is_pile && side.pile_turns_right, is_upside_down = box.is_pile && side.pile_turns_down;
    PaintedFace face;
    face.painting = painting;
    for (u32 which = 0; which < 4; which++) {
        const bool is_right = which & 1, is_low = which >> 1;
        const Vector at = out + right * (is_right ? 1 : -1) + down * (is_low ? 1 : -1);
        const OnPainting on = {is_right != is_mirrored ? DRAWING : 0, is_low != is_upside_down ? DRAWING : 0};
        face.corners.push_back({as_floats(at), as_floats(side.out), on});
    }
    return face;
}

std::unique_ptr<HdSolid> make(const CrateBox& box) {
    Paintings paintings;
    const u32 painting = painting_of(box.which, paintings);
    std::vector<PaintedFace> faces;
    for (const Side& side : SIDES) faces.push_back(face_of(side, box, painting));
    if (!box.is_pile) faces.push_back(face_of(BOTTOM, box, painting));
    return solid_of_faces(std::move(faces), paintings);
}

} // namespace

// There are few different ones: they are all kept, as long as the levels' own pictures are the same
const HdSolid& solid_of_crates(const CrateBox& box) {
    static std::map<std::tuple<HdCrate, s32, s32, s32, s32, bool>, std::unique_ptr<HdSolid>> s_kept;
    static u32 s_generation = 0;
    if (s_generation != texpack::generation()) {
        s_generation = texpack::generation();
        s_kept.clear();
    }
    std::unique_ptr<HdSolid>& kept = s_kept[{box.which, box.crates.x, box.crates.y, box.crates.z, box.crate_side, box.is_pile}];
    if (!kept) kept = make(box);
    return *kept;
}

} // namespace scene
