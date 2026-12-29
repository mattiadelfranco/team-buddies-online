// scene_mesh.cpp - see scene_mesh.h
#include "scene_mesh.h"
#include "game/data/level_shapes.h"
#include <map>

namespace scene {
namespace {

const std::map<u32, Mesh>& of_port() {
    static const std::map<u32, Mesh> MESHES = {
#include "pictured_shapes.inc"
    };
    return MESHES;
}

// ---------------------------------------------------------------- a level's
// A shape as its file has it: groups of three corners and faces between corners, one after the other in the order they are drawn in,
// up to a word that is 0. The first word of each tells which it is and has four numbers of 6 bits, from the lowest on: under which
// three of 64 numbers a group's corners are kept from there on, or between which of those kept a face lies
constexpr u32 IS_FACE = 1u << 31, HAS_PICTURE = 1u << 30;
constexpr u32 NUMBERS = 64, NUMBER_BITS = 6, NO_FOURTH = 0;
constexpr u32 number_in(u32 first_word, u32 which) { return first_word >> which * NUMBER_BITS & (NUMBERS - 1); }

constexpr u32 CORNERS = 3, WORDS_OF_CORNERS = 10, WORDS_OF_FACE = 1, WORDS_OF_FACE_WITH_PICTURE = 3;
// Where the numbers of a group's corners are, in halves of a word: the place in the part's own axes, and which way the surface
// faces there, 4096 long
constexpr u32 X_AND_Y[CORNERS] = {2, 4, 6}, Z[CORNERS] = {18, 8, 9};
constexpr u32 NORMAL_X_AND_Y[CORNERS] = {12, 14, 16}, NORMAL_Z[CORNERS] = {19, 10, 11};

s32 half(const u32* record, u32 number) { return (s16)(record[number / 2] >> 16 * (number % 2)); }
u8 byte(const u32* record, u32 number) { return (u8)(record[number / 4] >> 8 * (number % 4)); }

// Which of the mesh's corners each of those numbers stands for, as the records are read one after the other
using KeptCorners = std::array<u32, NUMBERS>;

void add_corners(Mesh& mesh, KeptCorners& kept, const u32* record) {
    const auto vector = [&](u32 x_and_y, u32 z) { return shots::Vector{half(record, x_and_y), half(record, x_and_y + 1), half(record, z)}; };
    for (u32 which = 0; which < CORNERS; which++) {
        kept[number_in(record[0], which)] = (u32)mesh.corners.size();
        mesh.corners.push_back({vector(X_AND_Y[which], Z[which]), vector(NORMAL_X_AND_Y[which], NORMAL_Z[which])});
    }
}

MeshFace face_of(const KeptCorners& kept, const u32* record) {
    constexpr u32 PICTURE = 4;                 // where the points of the picture begin, two bytes each
    MeshFace face = {};
    face.corner_count = number_in(record[0], CORNERS) != NO_FOURTH ? 4 : 3;
    face.has_picture = record[0] & HAS_PICTURE;
    for (u32 which = 0; which < face.corner_count; which++) {
        face.corners[which] = kept[number_in(record[0], which)];
        if (face.has_picture) face.picture[which] = {byte(record, PICTURE + which * 2), byte(record, PICTURE + which * 2 + 1)};
    }
    return face;
}

Mesh read(const std::vector<u32>& words) {
    Mesh mesh;
    KeptCorners kept = {};
    const u32* record = words.data();
    while (const u32 first_word = *record) {
        if (first_word & IS_FACE) {
            mesh.faces.push_back(face_of(kept, record));
            record += first_word & HAS_PICTURE ? WORDS_OF_FACE_WITH_PICTURE : WORDS_OF_FACE;
        } else {
            add_corners(mesh, kept, record);
            record += WORDS_OF_CORNERS;
        }
    }
    return mesh;
}

} // namespace

bool has_mesh(u32 shape) { return level_shapes::words_of(shape) || of_port().count(shape); }

Mesh numbered_mesh(u32 shape) {
    if (const std::vector<u32>* const words = level_shapes::words_of(shape)) return read(*words);
    const auto own = of_port().find(shape);
    return own != of_port().end() ? own->second : Mesh{};
}

} // namespace scene
