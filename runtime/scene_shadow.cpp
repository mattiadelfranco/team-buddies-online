// scene_shadow.cpp - soft round shadows on the ground (scene_shadow.h)
#include "scene_shadow.h"
#include "shots.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

// A disc whose every corner lies on the ground. `spot`: where the corner is that far from the middle, 1 at the edge, on one of
// its rays. darkest: of all a shadow can be
void add_disc(Shapes& shapes, float darkest, const std::function<V3(float far_, float angle)>& spot) {
    constexpr Rgb TAKEN_AWAY = {52, 58, 40};       // of what is there, where it is darkest
    constexpr float ABOVE = 3;                     // it lies that high over the ground
    constexpr int SIDES = 24;
    constexpr struct { float far_, dark; } RINGS[] = {{0, 1}, {.16f, 1}, {.62f, .655f}, {1, 0}};
    const auto corner = [&](size_t ring, int side) {
        const V3 at = spot(RINGS[ring].far_, (float)(side % SIDES) * effect_shapes::TAU / SIDES);
        return V3{at.x, effect_shapes::ground_under(at.x, at.z) + ABOVE, at.z};
    };
    const auto colour = [&](size_t ring) { const float dark = darkest * RINGS[ring].dark; return Rgb{TAKEN_AWAY.r * dark, TAKEN_AWAY.g * dark, TAKEN_AWAY.b * dark}; };
    shapes.begin(Blend::TAKEN_AWAY);
    for (size_t ring = 0; ring + 1 < std::size(RINGS); ring++) {
        for (int side = 0; side < SIDES; side++) {
            const V3 in = corner(ring, side), in_next = corner(ring, side + 1), out = corner(ring + 1, side), out_next = corner(ring + 1, side + 1);
            shapes.add(in, colour(ring), out, colour(ring + 1), out_next, colour(ring + 1));
            if (ring) shapes.add(in, colour(ring), out_next, colour(ring + 1), in_next, colour(ring));
        }
    }
}

constexpr float DARKEST = 40, FAINT = 12;          // what the game takes from the ground under a shadow (ENG 8008EDC0), of 255

// It takes less the higher the thing is, down to nothing
bool is_too_high(float height) {
    constexpr float FULL_UP_TO = 200, ONE_LESS_EVERY = 64;
    return height < 0 || DARKEST - (height - FULL_UP_TO) / ONE_LESS_EVERY < 0;
}

// Where the line of sight from the eye through a point reaches the ground, whose height is known only under a place. It is looked
// for by how high the line is over the ground at the last two places tried, as if the ground between them were one slope;
// `height`: a first guess of the ground's
V3 on_ground_behind(V3 point, V3 eye, float height) {
    constexpr int TIMES = 4;
    constexpr float CLOSE = 1;                     // no one sees less
    const V3 line = point - eye;
    const auto at_height = [&](float y) { return (y - eye.y) / line.y; };          // how far along the line, 1 at the point
    const auto place = [&](float along) { return eye + line * along; };
    const auto ground = [&](float along) { return effect_shapes::ground_under(place(along).x, place(along).z); };
    float before = at_height(height), over_before = height - ground(before);
    float now = at_height(ground(before));
    for (int time = 0; time < TIMES; time++) {
        const float over = place(now).y - ground(now);
        if (std::abs(over) < CLOSE || over == over_before) break;
        const float next = now - over * (now - before) / (over - over_before);
        before = now;
        over_before = over;
        now = next;
    }
    return place(now);
}

// No farther from the middle than that: seen from low down, or over the edge of a hill, a shadow would have no end. One that is
// farther than that was not found on the slope it was looked for on, and the ground is taken to be level
V3 not_far_from(V3 middle, float farthest, V3 found, V3 on_level_ground) {
    const auto apart = [&](V3 place) { return std::hypot(place.x - middle.x, place.z - middle.z); };
    if (apart(found) <= farthest) return found;
    const float share = std::min(1.f, farthest / std::max(apart(on_level_ground), 1.f));
    return middle + (on_level_ground - middle) * share;
}

} // namespace

void add_shade(Shapes& shapes, V3 at, float along_x, float along_z, float darkness) {
    add_disc(shapes, darkness, [&](float far_, float angle) { return V3{at.x + along_x * far_ * std::cos(angle), at.y, at.z + along_z * far_ * std::sin(angle)}; });
}

// The game's picture of a shadow faces the camera, twice as many dots wide as it is high. The port's is laid on the ground so that
// from there it is seen just like that, a little away from the light
void add_shadow(const Who& who, const shots::Vector& place, float size, const Watcher& watcher, Drawing& drawing, Shade shade) {
    constexpr float DOT_WIDE = 3 / 4.f, DOT_HIGH = 8 / 15.f;    // the game's dots in one of the port's: they are not square
    constexpr float RADIUS = .6f, AWAY_FROM_LIGHT = .14f;       // of the game's picture of it, of the radius
    constexpr float DEEPEST = 2;                                // of the radius
    const float ground = effect_shapes::ground_under((float)place.x, (float)place.z);
    const float half_wide = RADIUS * size / DOT_WIDE, half_high = RADIUS * size / 2 / DOT_HIGH;
    if (shade == Shade::FULL && is_too_high(-(float)place.y - ground)) return;
    const V3 away = effect_shapes::unit({-effect_shapes::LIGHT.x, 0, -effect_shapes::LIGHT.z}) * (AWAY_FROM_LIGHT * half_wide);
    const V3 middle = V3{(float)place.x, ground, (float)place.z} + away;
    if (watcher.eye.y <= ground + half_high) return;           // from so low it is a line
    const Watcher::Card card = watcher.card_at(middle);
    Shapes shapes(watcher);
    add_disc(shapes, shade == Shade::FAINT ? FAINT / DARKEST : 1, [&](float far_, float angle) {
        const V3 on_card = middle + card.right * (half_wide * far_ * std::cos(angle)) + card.up * (half_high * far_ * std::sin(angle));
        const V3 on_level_ground = watcher.eye + (on_card - watcher.eye) * ((ground - watcher.eye.y) / (on_card.y - watcher.eye.y));
        return not_far_from(middle, DEEPEST * half_wide, on_ground_behind(on_card, watcher.eye, ground), on_level_ground);
    });
    u32 part = who.part;
    for (Triangles& triangles : shapes.all) drawing.on_ground({who.at, part++}, std::move(triangles));
}

} // namespace scene
