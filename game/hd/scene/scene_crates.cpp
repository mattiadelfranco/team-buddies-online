// scene_crates.cpp - crates, piles, parachutes and the things that lie on the ground (scene_crates.h)
#include "scene_crates.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include <cstdlib>
#include <initializer_list>

namespace scene {
namespace {

using shots::Vector, shots::vector_at;

Vector operator*(const Vector& v, s32 times) { return {v.x * times, v.y * times, v.z * times}; }
Vector operator+(const Vector& a, const Vector& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector operator-(const Vector& a, const Vector& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
s32 crates_along(const Vector& direction, const Vector& crates) { return std::abs(direction.x * crates.x + direction.y * crates.y + direction.z * crates.z); }

constexpr s32 CRATE_SIDE = 256;                    // of a crate, in the game's units
constexpr s32 BLACK_SIDE = 2 * CRATE_SIDE;

// ---------------------------------------------------------------- a box
// One of its sides as it is seen from outside: which way it faces, and which ways its picture runs to the right and down.
// The game turns the picture of some sides over when the box is a pile.
struct Side {
    Vector out, right, down;
    bool pile_turns_right, pile_turns_down;
};
constexpr Side ROUND_THE_BOX[] = {
    {{0, 0, -1}, {1, 0, 0}, {0, 1, 0}, false, false},
    {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}, false, false},
    {{0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, true, false},
    {{-1, 0, 0}, {0, 0, -1}, {0, 1, 0}, true, false},
};
constexpr Side TOP = {{0, -1, 0}, {1, 0, 0}, {0, 0, -1}, false, true};
constexpr Side BOTTOM = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}, false, false};

// The point of the picture at one of the lines between the `count` crates in a row, which show one picture together
u8 picture_line(s32 line, s32 count, bool is_turned) {
    constexpr s32 PICTURE_END = 63;                // the last of its 64 points
    const s32 from_start = is_turned ? count - line : line;
    return (u8)((PICTURE_END * from_start + count / 2) / count);
}

// `crates`: how many the box has along x, y and z; its middle is where its axes begin
void add_side(Mesh& mesh, const Side& side, const Vector& crates, s32 crate_side, bool is_pile) {
    const s32 columns = crates_along(side.right, crates), rows = crates_along(side.down, crates), deep = crates_along(side.out, crates);
    const Vector first = side.out * (deep * crate_side / 2) - side.right * (columns * crate_side / 2) - side.down * (rows * crate_side / 2);
    for (s32 row = 0; row < rows; row++) {
        for (s32 column = 0; column < columns; column++) {
            MeshFace face = {};
            face.corner_count = 4;
            face.has_picture = true;
            for (u32 which = 0; which < 4; which++) {
                const s32 across = column + (s32)(which & 1), down = row + (s32)(which >> 1);
                face.corners[which] = (u32)mesh.corners.size();
                face.picture[which] = {picture_line(across, columns, is_pile && side.pile_turns_right),
                                       picture_line(down, rows, is_pile && side.pile_turns_down)};
                mesh.corners.push_back({first + side.right * (across * crate_side) + side.down * (down * crate_side), side.out * 4096});
            }
            mesh.faces.push_back(face);
        }
    }
}

Mesh box_of(const Vector& crates, s32 crate_side, bool is_pile) {
    Mesh mesh;
    for (const Side& side : ROUND_THE_BOX) add_side(mesh, side, crates, crate_side, is_pile);
    add_side(mesh, TOP, crates, crate_side, is_pile);
    if (!is_pile) add_side(mesh, BOTTOM, crates, crate_side, is_pile);     // a pile always stands on the ground
    return mesh;
}

// ---------------------------------------------------------------- a crate, a pile
Look look_of(u32 the_crate) {
    constexpr u32 AS_PAINTED = 0x808080;
    const u32 its_look = crate::look(the_crate);
    return {picture_place::page(its_look), picture_place::palette(its_look), (u8)picture_place::x(its_look), (u8)picture_place::y(its_look),
            AS_PAINTED, false};
}

// Its middle is half a crate over where it stands. One that is out of shape leans that way, and is higher or lower; one that
// is turned does not
Place place_of_single(u32 the_crate) {
    constexpr double LEAN_ONE = 4096, LEAN_TO_MIDDLE = 32;
    const bool is_turned = crate::tilt_x(the_crate) || crate::facing(the_crate) || crate::tilt_z(the_crate);
    const Vector position = vector_at(the_crate + crate::POSITION);
    Place place = is_turned ? place_turned(crate::turn.at(the_crate, 0), position) : place_at(position);
    for (u32 axis = 0; axis < 3; axis++) {
        const double lean = crate::lean(the_crate, axis);
        place.m[axis][3] -= lean / LEAN_TO_MIDDLE;
        if (!is_turned) place.m[axis][1] = lean / LEAN_ONE;
    }
    return place;
}

Vector sides_of_pile(u32 the_crate) {
    const u32 sides = crate::sides(the_crate);
    return {(s32)(sides & 3), (s32)(sides >> 2 & 3), (s32)(sides >> 4 & 3)};
}

constexpr u32 THE_BOX = 0, THE_PARACHUTE = 1;      // Who::part: of the box, and of the first part of the parachute

PlacedMesh pile_of(u32 the_crate) {
    const Vector crates = sides_of_pile(the_crate), foot = vector_at(the_crate + crate::POSITION);
    const Vector middle = {foot.x, foot.y - crates.y * CRATE_SIDE / 2, foot.z};
    return {{the_crate, THE_BOX}, place_at(middle), box_of(crates, CRATE_SIDE, true), look_of(the_crate)};
}

PlacedMesh single_of(u32 the_crate) {
    const s32 side = crate::flags(the_crate) & crate::BLACK ? BLACK_SIDE : CRATE_SIDE;
    return {{the_crate, THE_BOX}, place_of_single(the_crate), box_of({1, 1, 1}, side, false), look_of(the_crate)};
}

// ---------------------------------------------------------------- the parachute
// It hangs over the crate and swings with it; a black crate has a larger one, higher up
std::vector<PlacedPart> parachute_of(u32 the_crate) {
    const u32 PARACHUTE_FIGURE = ra(0x80119C14u);      // -> the figure of them all
    constexpr s32 OVER_CRATE = 768, OVER_BLACK = 1024;
    constexpr double BLACK_SIZE = 1.5;
    const bool is_black = crate::flags(the_crate) & crate::BLACK;
    const s32 height = crate::y(the_crate) - (is_black ? OVER_BLACK : OVER_CRATE);
    Place place = place_by_angles(vector_at(the_crate + crate::ANGLES), {crate::landing_x(the_crate), height, crate::landing_z(the_crate)});
    if (is_black) place = enlarged(place, BLACK_SIZE);
    std::vector<PlacedPart> parts = parts_at_rest(the_crate, model::mesh(figure::model(mem_read32(PARACHUTE_FIGURE))), place, {});
    for (PlacedPart& part : parts) part.who.part += THE_PARACHUTE;
    return parts;
}

void add(std::vector<PlacedMesh>& meshes, const std::vector<PlacedMesh>& more) { meshes.insert(meshes.end(), more.begin(), more.end()); }

u32 mesh_of_figure(u32 one) {
    const u32 its_figure = thing::skeleton(one), its_model = its_figure ? figure::model(its_figure) : 0;
    return its_model ? model::mesh(its_model) : 0;
}

// ---------------------------------------------------------------- a weapon on the ground
// It turns round its own middle, not round the point its model is made from. Its first part's place in the model is then
// added as the camera sees it, so that a weapon is always as far to that side of the picture (ENG 800A1960)
Place turning_on_itself(const Place& place, u32 its_mesh, const SceneCamera& camera) {
    const Vector middle = vector_at(its_mesh + mesh::MIDDLE), of_first = vector_at(mesh_part::middle.at(mesh::parts(its_mesh), 0));
    const Place round_middle = place * place_at({-middle.x, -middle.y, -middle.z});
    return moved(round_middle, as_seen(camera, {(double)of_first.x, (double)of_first.y, (double)of_first.z}));
}

} // namespace

std::vector<PlacedMesh> meshes_of_crate(u32 the_crate) {
    if (crate::sides(the_crate) != crate::SINGLE) return {pile_of(the_crate)};
    std::vector<PlacedMesh> meshes;
    if (crate::flags(the_crate) & crate::BALL) {
        const Place place = place_turned(crate::turn.at(the_crate, 0), vector_at(the_crate + crate::POSITION));
        meshes = with_meshes(parts_at_rest(the_crate, mesh_of_figure(the_crate), place, {}));
    } else {
        meshes.push_back(single_of(the_crate));
    }
    if (crate::flags(the_crate) & crate::PARACHUTE) add(meshes, with_meshes(parachute_of(the_crate)));
    return meshes;
}

std::vector<PlacedPart> parts_of_item(u32 the_item, const SceneCamera& camera) {
    const u32 kind = toy::kind(item::type(the_item)), its_mesh = mesh_of_figure(the_item);
    if (kind == toy::POWERUP || !its_mesh) return {};
    const Place place = place_turned(thing::turned.at(the_item, 0), vector_at(the_item + thing::POSITION));
    return parts_at_rest(the_item, its_mesh, kind == toy::WEAPON ? turning_on_itself(place, its_mesh, camera) : place, {});
}

} // namespace scene
