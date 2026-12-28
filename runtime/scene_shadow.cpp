// scene_shadow.cpp - soft round shadows on the ground (scene_shadow.h)
#include "scene_shadow.h"
#include "shots.h"
#include <cmath>
#include <functional>

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

// A disc whose every corner lies on the ground. `spot`: where the corner is that far from the middle, 1 at the edge, on one of
// its rays
void add_disc(Shapes& shapes, const std::function<V3(float far_, float angle)>& spot) {
    constexpr Rgb TAKEN_AWAY = {52, 58, 40};       // of what is there, where it is darkest
    constexpr float ABOVE = 3;                     // it lies that high over the ground
    constexpr int SIDES = 24;
    constexpr struct { float far_, dark; } RINGS[] = {{0, 1}, {.16f, 1}, {.62f, .655f}, {1, 0}};
    const auto corner = [&](size_t ring, int side) {
        const V3 at = spot(RINGS[ring].far_, (float)(side % SIDES) * effect_shapes::TAU / SIDES);
        return V3{at.x, effect_shapes::ground_under(at.x, at.z) + ABOVE, at.z};
    };
    const auto colour = [&](size_t ring) { const float dark = RINGS[ring].dark; return Rgb{TAKEN_AWAY.r * dark, TAKEN_AWAY.g * dark, TAKEN_AWAY.b * dark}; };
    shapes.begin(Blend::TAKEN_AWAY);
    for (size_t ring = 0; ring + 1 < std::size(RINGS); ring++) {
        for (int side = 0; side < SIDES; side++) {
            const V3 in = corner(ring, side), in_next = corner(ring, side + 1), out = corner(ring + 1, side), out_next = corner(ring + 1, side + 1);
            shapes.add(in, colour(ring), out, colour(ring + 1), out_next, colour(ring + 1));
            if (ring) shapes.add(in, colour(ring), out_next, colour(ring + 1), in_next, colour(ring));
        }
    }
}

// The game takes so much from what is under a shadow, less the higher the thing is, down to nothing
bool is_too_high(float height) {
    constexpr float DARKEST = 40, FULL_UP_TO = 200, ONE_LESS_EVERY = 64;
    return height < 0 || DARKEST - (height - FULL_UP_TO) / ONE_LESS_EVERY < 0;
}

} // namespace

void add_shade(Shapes& shapes, V3 at, float along_x, float along_z) {
    add_disc(shapes, [&](float far_, float angle) { return V3{at.x + along_x * far_ * std::cos(angle), at.y, at.z + along_z * far_ * std::sin(angle)}; });
}

// The game's picture of a shadow faces the camera, and so does the port's: it is laid on the ground so that from there it is
// seen just as round, a little away from the light
void add_shadow(const Who& who, const shots::Vector& place, float size, const Watcher& watcher, Drawing& drawing) {
    constexpr float RADIUS = .6f, AWAY_FROM_LIGHT = .14f;   // of the size, of the radius
    const float ground = effect_shapes::ground_under((float)place.x, (float)place.z), radius = RADIUS * size;
    if (is_too_high(-(float)place.y - ground)) return;
    const V3 away = effect_shapes::unit({-effect_shapes::LIGHT.x, 0, -effect_shapes::LIGHT.z}) * (AWAY_FROM_LIGHT * radius);
    const V3 middle = V3{(float)place.x, ground, (float)place.z} + away;
    if (watcher.eye.y <= ground + radius) return;           // from so low it is a line
    const Watcher::Card card = watcher.card_at(middle);
    Shapes shapes(watcher);
    add_disc(shapes, [&](float far_, float angle) {
        const V3 on_card = middle + card.right * (radius * far_ * std::cos(angle)) + card.up * (radius * far_ * std::sin(angle));
        const V3 line = on_card - watcher.eye;               // the ray from the eye through it, down to the ground
        return watcher.eye + line * ((ground - watcher.eye.y) / line.y);
    });
    u32 part = who.part;
    for (Triangles& triangles : shapes.all) drawing.on_ground({who.at, part++}, std::move(triangles));
}

} // namespace scene
