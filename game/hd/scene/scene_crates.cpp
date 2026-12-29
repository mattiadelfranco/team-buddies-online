// scene_crates.cpp - crates, piles and parachutes (scene_crates.h)
#include "scene_crates.h"
#include "game/battle/crates/crates.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/models/figures.h"
#include "game/battle/vehicles/turret_kit.h"
#include "game/recompiled/region.h"
#include "scene_mesh_look.h"
#include "scene_model_drawing.h"
#include "scene_shadow.h"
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
// The crates' picture has a row of colours for the red ones, the black ones and the blue ones, and then the same three again for the
// last maps of the story
u32 row_of(u32 colour) {
    constexpr u32 FIRST_OF_OTHERS = 29, LAST_OF_OTHERS = 31, ROW_OF_OTHERS = 3;
    const u32 map = setup::map(ra(0x8004B394u));
    const u32 first = map >= FIRST_OF_OTHERS && map <= LAST_OF_OTHERS ? ROW_OF_OTHERS : 0;
    return first + (colour == crate::BLACK ? 1 : colour == crate::BLUE ? 2 : 0);
}

Look look_of(u32 the_crate) {
    constexpr u32 AS_PAINTED = 0x808080;
    const thing_pictures::Number picture_of_all = thing_pictures::find("UNICRATE");
    return {picture_of_all, thing_pictures::picture(picture_of_all).first_row + row_of(crate::flags(the_crate) & crate::COLOURS), 0, AS_PAINTED, false};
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

u32 mesh_of_figure(u32 one) {
    const u32 its_figure = thing::skeleton(one), its_model = its_figure ? figure::model(its_figure) : 0;
    return its_model ? model::mesh(its_model) : 0;
}

// ---------------------------------------------------------------- a turret packed to be carried (turret_kit.h)
// The turret itself, about as large as a crate
std::vector<PlacedPart> packed_turret_of(u32 the_crate) {
    constexpr double PACKED_SIZE = 0.6;
    const u32 its_toy = crates::toy_of_pile(turret_kits::pile_of(the_crate), false);
    const u32 its_model = figures::model_of(model_kind::VEHICLE, toy::number(its_toy));
    if (!its_model) return {};
    const Place place = place_turned(crate::turn.at(the_crate, 0), vector_at(the_crate + crate::POSITION));
    return parts_at_rest(the_crate, model::mesh(its_model), enlarged(place, PACKED_SIZE), {});
}

// ---------------------------------------------------------------- its shadow
// One that stands on the ground has none (ENG 80099794)
bool has_shadow(u32 the_crate) {
    if (crate::sides(the_crate) != crate::SINGLE) return false;
    const u32 is_off_the_ground = crate::LOOSE | crate::CARRIED | crate::IN_VEHICLE;
    return crate::state(the_crate) & is_off_the_ground || crate::flags(the_crate) & crate::PARACHUTE;
}

bool is_ball(u32 the_crate) { return crate::sides(the_crate) == crate::SINGLE && crate::flags(the_crate) & crate::BALL; }

bool has_box(u32 the_crate) { return !is_ball(the_crate) && !turret_kits::is_kit(the_crate); }

PlacedMesh box_of_crate(u32 the_crate) { return crate::sides(the_crate) == crate::SINGLE ? single_of(the_crate) : pile_of(the_crate); }

// What of it has a model of its own: the Bomb Ball, a packed turret, the parachute
std::vector<PlacedPart> parts_of_crate(u32 the_crate) {
    if (crate::sides(the_crate) != crate::SINGLE) return {};
    std::vector<PlacedPart> parts;
    if (is_ball(the_crate)) parts = parts_at_rest(the_crate, mesh_of_figure(the_crate), place_turned(crate::turn.at(the_crate, 0), vector_at(the_crate + crate::POSITION)), {});
    if (turret_kits::is_kit(the_crate)) parts = packed_turret_of(the_crate);
    if (crate::flags(the_crate) & crate::PARACHUTE) {
        const std::vector<PlacedPart> parachute = parachute_of(the_crate);
        parts.insert(parts.end(), parachute.begin(), parachute.end());
    }
    return parts;
}

} // namespace

std::vector<PlacedMesh> meshes_of_crate(u32 the_crate) {
    std::vector<PlacedMesh> meshes = with_meshes(parts_of_crate(the_crate));
    if (has_box(the_crate)) meshes.push_back(box_of_crate(the_crate));
    return meshes;
}

void add_crates(const Scene& scene, Drawing& drawing) {
    constexpr float SHADOW = 250, SHADOW_OF_BLACK = 500;
    constexpr u32 ITS_SHADOW = 64;                 // a number that none of its parts has
    const effect_shapes::Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_CRATE) continue;
        if (has_box(thing.at)) add_mesh(drawing, box_of_crate(thing.at), {});
        for (const PlacedPart& part : parts_of_crate(thing.at)) add_part(part, NO_WEAPON, drawing);
        if (!has_shadow(thing.at)) continue;
        const float size = crate::flags(thing.at) & crate::BLACK ? SHADOW_OF_BLACK : SHADOW;
        add_shadow({thing.at, ITS_SHADOW}, vector_at(thing.at + crate::POSITION), size, watcher, drawing);
    }
}

} // namespace scene
