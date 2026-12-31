// scene_crates.cpp - crates, piles and parachutes (scene_crates.h)
#include "scene_crates.h"
#include "game/battle/crates/crates.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/models/figures.h"
#include "game/battle/vehicles/turret_kit.h"
#include "game/recompiled/region.h"
#include "scene_crate_box.h"
#include "scene_model_drawing.h"
#include "scene_shadow.h"

namespace scene {
namespace {

using shots::Vector, shots::vector_at;

constexpr s32 CRATE_SIDE = 256;                    // of a crate, in the game's units
constexpr s32 BLACK_SIDE = 2 * CRATE_SIDE;

// ---------------------------------------------------------------- a crate, a pile
// The last maps of the story, which are on the space stations, have crates of their own colours
HdCrate drawing_of(u32 the_crate) {
    constexpr u32 FIRST_IN_SPACE = 29, LAST_IN_SPACE = 31;
    const u32 map = setup::map(ra(0x8004B394u)), colour = crate::flags(the_crate) & crate::COLOURS;
    const bool is_in_space = map >= FIRST_IN_SPACE && map <= LAST_IN_SPACE;
    if (colour == crate::BLACK) return is_in_space ? HdCrate::BLACK_IN_SPACE : HdCrate::BLACK;
    if (colour == crate::BLUE) return is_in_space ? HdCrate::BLUE_IN_SPACE : HdCrate::BLUE;
    return is_in_space ? HdCrate::RED_IN_SPACE : HdCrate::RED;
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

void add_pile(u32 the_crate, Drawing& drawing) {
    const Vector crates = sides_of_pile(the_crate), foot = vector_at(the_crate + crate::POSITION);
    const Vector middle = {foot.x, foot.y - crates.y * CRATE_SIDE / 2, foot.z};
    drawing.solid({the_crate, THE_BOX}, place_at(middle), solid_of_crates({drawing_of(the_crate), crates, CRATE_SIDE, true}));
}

void add_single(u32 the_crate, Drawing& drawing) {
    const s32 side = crate::flags(the_crate) & crate::BLACK ? BLACK_SIDE : CRATE_SIDE;
    drawing.solid({the_crate, THE_BOX}, place_of_single(the_crate), solid_of_crates({drawing_of(the_crate), {1, 1, 1}, side, false}));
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

void add_box(u32 the_crate, Drawing& drawing) {
    if (crate::sides(the_crate) == crate::SINGLE) add_single(the_crate, drawing);
    else add_pile(the_crate, drawing);
}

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

void add_crates(const Scene& scene, Drawing& drawing) {
    constexpr float SHADOW = 250, SHADOW_OF_BLACK = 500;
    constexpr u32 ITS_SHADOW = 64;                 // a number that none of its parts has
    const effect_shapes::Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_CRATE) continue;
        if (has_box(thing.at)) add_box(thing.at, drawing);
        for (const PlacedPart& part : parts_of_crate(thing.at)) add_part(part, NO_WEAPON, drawing);
        if (!has_shadow(thing.at)) continue;
        const float size = crate::flags(thing.at) & crate::BLACK ? SHADOW_OF_BLACK : SHADOW;
        add_shadow({thing.at, ITS_SHADOW}, vector_at(thing.at + crate::POSITION), size, watcher, drawing);
    }
}

} // namespace scene
