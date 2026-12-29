// scene_next_crate.cpp - the crates a pad waits for (scene_next_crate.h; ENG 8009C6F4)
#include "scene_next_crate.h"
#include "game/battle/crates/crates.h"
#include "game/hd/effects/effect_shapes.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <array>

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

const u32 TEAM_COLOURS = ra(0x80053F1Cu);      // a word for each colour a team plays with: red, green and blue, red lowest
constexpr u32 AXES = 3;                        // along x, up and along z
constexpr float SQUARE = crates::SQUARE;

// One square of the box that the pile will fill, and which of its sides are on the outside of that box
struct Missing {
    V3 corner;                                 // the lowest one of x, y and z
    std::array<bool, AXES> is_first, is_last;
};

std::vector<Missing> missing_crates(u32 the_pad, const crates::Box& box) {
    std::vector<Missing> missing;
    const float x = pad::x(the_pad), z = pad::z(the_pad), ground = effect_shapes::ground_under(x, z);
    for (u32 across = 0; across < box.wide; across++)
        for (u32 layer = box.high; layer-- > 0;)
            for (u32 along = 0; along < box.deep; along++) {
                if (pad::places(the_pad, crates::square_number(across, layer, along))) continue;
                missing.push_back({V3{x + (float)across * SQUARE, ground + (float)layer * SQUARE, z + (float)along * SQUARE},
                                   {across == 0, layer == 0, along == 0},
                                   {across + 1 == box.wide, layer + 1 == box.high, along + 1 == box.deep}});
            }
    return missing;
}

V3 along_axis(u32 axis, float length) { return {axis == 0 ? length : 0, axis == 1 ? length : 0, axis == 2 ? length : 0}; }

// The sides of it that are on the outside of the box and face the watcher, in the team's colour, with a pale line along the
// box's edges
void add_sides(Shapes& shapes, const Missing& one, Rgb colour) {
    constexpr float COVERS = .42f, LINE_COVERS = .60f, LINE_WIDE = 1.1f;   // wide: in lines of a picture of 240
    constexpr float IN_SHADE = .80f, MORE_IN_LIGHT = .25f;
    const V3 middle = one.corner + V3{SQUARE, SQUARE, SQUARE} * .5f;
    const Rgb pale = effect_shapes::mix(colour, {255, 255, 255}, .45f);
    const float line = shapes.watcher.lines(middle, LINE_WIDE) / SQUARE;
    for (u32 axis = 0; axis < AXES; axis++) {
        for (const bool is_last : {false, true}) {
            if (!(is_last ? one.is_last : one.is_first)[axis]) continue;
            const V3 out = along_axis(axis, is_last ? 1.f : -1.f), from = one.corner + along_axis(axis, is_last ? SQUARE : 0);
            if (dot(out, shapes.watcher.eye - from) <= 0) continue;
            const u32 first = (axis + 1) % AXES, second = (axis + 2) % AXES;
            const auto add = [&](float first_from, float second_from, float first_to, float second_to, Rgb look, float covers) {
                const auto corner = [&](float u, float v) {
                    return effect_shapes::SoftCorner{from + along_axis(first, SQUARE * u) + along_axis(second, SQUARE * v), effect_shapes::layer(look, covers)};
                };
                shapes.add_soft({corner(first_from, second_from), corner(first_to, second_from), corner(first_to, second_to),
                                 corner(first_from, second_from), corner(first_to, second_to), corner(first_from, second_to)});
            };
            const float light = IN_SHADE + MORE_IN_LIGHT * std::max(0.f, dot(out, effect_shapes::LIGHT));
            add(0, 0, 1, 1, effect_shapes::bright(colour, light), COVERS);
            if (one.is_first[first]) add(0, 0, line, 1, pale, LINE_COVERS);
            if (one.is_last[first]) add(1 - line, 0, 1, 1, pale, LINE_COVERS);
            if (one.is_first[second]) add(0, 0, 1, line, pale, LINE_COVERS);
            if (one.is_last[second]) add(0, 1 - line, 1, 1, pale, LINE_COVERS);
        }
    }
}

} // namespace

void add_next_crates(const Scene& scene, Drawing& drawing) {
    const u32 its_team = scene.unit ? unit::team(scene.unit) : 0, its_pad = its_team ? team::pad(its_team) : 0;
    if (!its_pad || pad::off(its_pad)) return;
    const u32 builder = pad::team(its_pad);    // another team than its own where all share one pad
    const u32 colour = mem_read32(TEAM_COLOURS + 4 * team::colour(builder));
    const Watcher watcher(scene.camera);
    u32 part = 0;
    for (const Missing& one : missing_crates(its_pad, crates::box_of_order(team::build_item(builder)))) {
        Shapes shapes(watcher);
        add_sides(shapes, one, {(float)(colour & 0xFF), (float)(colour >> 8 & 0xFF), (float)(colour >> 16 & 0xFF)});
        const V3 middle = one.corner + V3{SQUARE, SQUARE, SQUARE} * .5f;
        const float place[3] = {middle.x, -middle.y, middle.z};
        for (Triangles& triangles : shapes.all) drawing.see_through({its_pad, part++}, place, std::move(triangles));
    }
}

} // namespace scene
