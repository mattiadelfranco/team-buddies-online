// scene_scenery_effects.cpp - what is drawn at a thing of the scenery besides its model (scene_scenery_effects.h)
//
// In here up is more, as in all the effects' shapes (effect_shapes.h).
#include "scene_scenery_effects.h"
#include "game/hd/effects/effect_drawings.h"
#include "game/battle/memory/game_records.h"
#include "game/hd/ground/hd_world.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>
#include <cmath>

namespace scene {
namespace {

using namespace effect_drawings;
using effect_shapes::PI, effect_shapes::TAU, effect_shapes::LIGHT, effect_shapes::Watcher;
using effect_shapes::bright, effect_shapes::cross, effect_shapes::dot, effect_shapes::len, effect_shapes::mix, effect_shapes::smooth, effect_shapes::unit;

const u32 TEAM_COLOURS = ra(0x800BCAA8u);          // a word for each colour, red lowest
const u32 TURNS = ra(0x800C0464u);                 // how many the battle has had: the clock of the cloth
const u32 BATTLE_CLOCK = ra(0x800C048Cu);          // in steps: the clock of the light

enum Part : u32 { CLOTH = 1000, ICE = 1100, RISING_LIGHT = 1200 };   // numbers that no part of a model has

V3 upwards(double x, double y, double z) { return {(float)x, (float)-y, (float)z}; }
V3 place_of_thing(u32 one) {
    const shots::Vector at = shots::vector_at(one + thing::POSITION);
    return upwards(at.x, at.y, at.z);
}
V3 column(const Place& place, u32 which) { return upwards(place.m[0][which], place.m[1][which], place.m[2][which]); }

// Hands over what `draw` puts in the shapes, as a part of the thing that lies about `middle`
template <class Draw> void add(Drawing& drawing, const Who& who, V3 middle, const Draw& draw) {
    const Watcher watcher(drawing.camera());
    Shapes shapes(watcher);
    draw(shapes);
    u32 part = who.part;
    for (Triangles& triangles : shapes.all)
        if (!triangles.corners.empty()) drawing.see_through({who.at, part++}, {middle.x, -middle.y, middle.z}, std::move(triangles));
}

// ---------------------------------------------------------------- the cloth of a flag
// It hangs from the pole, and the pole's own axes say how: x up it, y away from it
struct Flag {
    V3 foot, up, away, aside;
    float height;                                  // of its lower edge
    float clock;
    Rgb colour;
};

// How the game waves it: seven pieces long and two high, each turned about the pole by a sine of its own
constexpr float LONG = 7, HIGH = 2, PIECE_LENGTH = 50, PIECE_HEIGHT = 140, FROM_POLE = 60;
V3 on_cloth(const Flag& flag, float along, float up) {
    constexpr float FULL_TURN = 4096, SPEED = 128, SPEED_UP = 60, MOST_TURNED = PI / 8;
    const float phase = (flag.clock + 2 * along) * SPEED + (flag.clock + up) * SPEED_UP;
    const float turned = std::sin(phase * TAU / FULL_TURN) * MOST_TURNED;
    const V3 way = flag.away * std::cos(turned) + flag.aside * std::sin(turned);
    return flag.foot + flag.up * (flag.height + PIECE_HEIGHT * up) + way * (FROM_POLE + PIECE_LENGTH * along);
}

void add_cloth(Shapes& shapes, const Flag& flag) {
    constexpr int COLUMNS = 20, ROWS = 6;          // the port's is finer than the game's
    const V3 eye = shapes.watcher.eye;
    struct Knot { V3 at; Rgb colour; } knots[COLUMNS + 1][ROWS + 1];
    for (int column = 0; column <= COLUMNS; column++) for (int row = 0; row <= ROWS; row++) {
        constexpr float NEAR_BY = .1f;
        const float along = LONG * (float)column / COLUMNS, up = HIGH * (float)row / ROWS;
        const V3 at = on_cloth(flag, along, up);
        V3 normal = unit(cross(on_cloth(flag, along + NEAR_BY, up) - on_cloth(flag, along - NEAR_BY, up),
                               on_cloth(flag, along, up + NEAR_BY) - on_cloth(flag, along, up - NEAR_BY)));
        if (dot(normal, eye - at) < 0) normal = normal * -1;   // of the side that is seen
        const float light = .5f + .5f * dot(normal, LIGHT);
        const Rgb dark = {flag.colour.r * .58f, flag.colour.g * .58f, flag.colour.b * .62f};
        knots[column][row] = {at, mix(dark, bright(flag.colour, 1.12f), smooth(.18f, .88f, light))};
    }

    shapes.begin(Blend::PLAIN);
    const Rgb INK = {13, 13, 14};
    const float width = shapes.watcher.lines(knots[COLUMNS / 2][ROWS / 2].at, hd_ink());
    const auto add_line = [&](const Knot& from, const Knot& to) {
        const V3 along = unit(to.at - from.at) * width, aside = unit(cross(to.at - from.at, eye - from.at)) * width;
        const V3 begins = from.at - along, ends = to.at + along;
        shapes.add(begins - aside, begins + aside, ends + aside, INK);
        shapes.add(begins - aside, ends + aside, ends - aside, INK);
    };
    for (int column = 0; column < COLUMNS; column++) for (const int edge : {0, ROWS}) add_line(knots[column][edge], knots[column + 1][edge]);
    for (int row = 0; row < ROWS; row++) for (const int edge : {0, COLUMNS}) add_line(knots[edge][row], knots[edge][row + 1]);

    // its far end first, or last: where it folds over itself the near part is over the other
    const bool end_is_far = len(eye - knots[COLUMNS][ROWS / 2].at) > len(eye - knots[0][ROWS / 2].at);
    for (int step = 0; step < COLUMNS; step++) for (int row = 0; row < ROWS; row++) {
        const int column = end_is_far ? COLUMNS - 1 - step : step;
        const Knot &low = knots[column][row], &low_next = knots[column + 1][row];
        const Knot &high = knots[column][row + 1], &high_next = knots[column + 1][row + 1];
        shapes.add(low.at, low.colour, low_next.at, low_next.colour, high_next.at, high_next.colour);
        shapes.add(low.at, low.colour, high_next.at, high_next.colour, high.at, high.colour);
    }
}

// The cloth is as high on the pole as the base has life left
void add_flag(u32 one, const Place& pole, Drawing& drawing) {
    constexpr float HIGHEST = 650, PAINT = .86f;   // PAINT: of the game's colour, which it lights itself
    const u32 its_base = scenery::base(one), stands_there = its_base ? pad::base_thing(its_base) : 0;
    if (!stands_there) return;
    const float life = thing::life(stands_there), left = life > 0 ? std::max(0.f, life - (float)thing::hurt(stands_there)) / life : 0;
    const u32 colour = mem_read32(TEAM_COLOURS + 4 * (u32)scenery::own_colour(one));
    constexpr u32 CLOCK_REPEATS = 1024;            // turns after which the wave is as it was: the sine keeps its small steps
    const Flag flag = {column(pole, 3), column(pole, 0), unit(column(pole, 1)), column(pole, 2), HIGHEST * left,
                       (float)(mem_read32(TURNS) % CLOCK_REPEATS),
                       {(float)(colour & 255) * PAINT, (float)(colour >> 8 & 255) * PAINT, (float)(colour >> 16 & 255) * PAINT}};
    add(drawing, {one, CLOTH}, on_cloth(flag, LONG / 2, HIGH / 2), [&](Shapes& shapes) { add_cloth(shapes, flag); });
}

// ---------------------------------------------------------------- ice, light
// The game's is a cube of three blocks a side, seen through
void add_ice(u32 one, Drawing& drawing) {
    constexpr float SIDE = 768, SIZE = 223, TALL = .92f;   // as add_ice_block takes them for a block as large as that
    const V3 foot = place_of_thing(one);
    add(drawing, {one, ICE}, foot + V3{0, SIDE / 2, 0}, [&](Shapes& shapes) { add_ice_block(shapes, foot, SIZE, TALL); });
}

// A level ring that grows bright and dim again as it goes up
void add_rising_light(u32 one, Drawing& drawing) {
    constexpr u32 PER_STEP = 32, ROUND = 512;
    constexpr float INNER = 750, OUTER = 1200, RISES = 4;
    const u32 since = mem_read32(BATTLE_CLOCK) * PER_STEP % ROUND;
    const float lit = (float)std::min(since, ROUND - 1 - since);
    const V3 at = place_of_thing(one) + V3{0, RISES * (float)since, 0};
    add(drawing, {one, RISING_LIGHT}, at, [&](Shapes& shapes) { add_light_band(shapes, at, FLAT, {INNER, OUTER, {lit, lit, lit}, false}); });
}

} // namespace

void add_scenery_effects(u32 one, const std::vector<PlacedPart>& parts, Drawing& drawing) {
    const u32 flags = scenery::flags(one);
    if (flags & scenery::BASE_SIGN) {
        if (!parts.empty()) add_flag(one, parts.back().place, drawing);
    } else if (flags & scenery::CHARGER && !(flags & scenery::HANGAR)) add_rising_light(one, drawing);
    if (flags & scenery::BODY_OF_PARTS) add_ice(one, drawing);
}

} // namespace scene
