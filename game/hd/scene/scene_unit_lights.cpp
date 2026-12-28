// scene_unit_lights.cpp - reads which lights a Buddy has and where (scene_unit_lights.h). The game decides the same as it draws:
// ENG 80097B58 the shield and the hands, ENG 80097814 the body. How they look: effect_drawings_units.cpp.
#include "scene_unit_lights.h"
#include "game/hd/effects/effect_drawings.h"
#include "game/battle/memory/game_records.h"
#include "scene_pose.h"
#include "game/battle/weapons/weapons.h"
#include <algorithm>

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

// Numbers that nothing else drawn of a unit has
enum LightPart : u32 { SHIELD_LIGHT = 1200, BODY_LIGHT = 1300, HAND_LIGHT = 1400, SHIELD_FOOT = 1500 };

// The power-up works, and is not in a step in which it blinks: it does so when it is nearly over
bool is_shown(u32 buddy, u32 powerup) {
    constexpr u16 BLINKS = 0x1E;                   // of the steps left: in the last ones only every other step has another bit
    return weapons::has_powerup(buddy, powerup) && powerup_left(buddy, powerup) & ~BLINKS;
}

V3 upwards(double x, double y, double z) { return {(float)x, (float)-y, (float)z}; }   // up is more in the drawings
V3 axis_of(const Place& place, u32 axis) { return upwards(place.m[0][axis], place.m[1][axis], place.m[2][axis]); }
V3 at_in(const Place& place, double along) {       // on its first axis, so far from its middle
    constexpr u32 ALONG = 0, MIDDLE = 3;
    return axis_of(place, MIDDLE) + axis_of(place, ALONG) * (float)along;
}

class Lights {
public:
    Lights(u32 buddy, const Watcher& watcher, Drawing& drawing) : buddy_(buddy), watcher_(watcher), drawing_(drawing) {}

    void add_shield();
    void add_mighty(const Place& body);
    void add_ring(const Place& body);
    void add_hand(const Place& hand, u32 number);
private:
    void add(u32 part, V3 middle, const Shapes& shapes) {
        for (const Triangles& triangles : shapes.all)
            if (!triangles.corners.empty()) drawing_.see_through({buddy_, part++}, {middle.x, -middle.y, middle.z}, triangles);
    }

    // A place that much farther away, seen where `at` is, and how much larger what is there has to be to look as large as at `at`
    struct Behind { V3 at; float larger; };
    Behind behind(V3 at, float by) const {
        const V3 way = at - watcher_.eye;
        const float larger = 1 + by / effect_shapes::len(way);
        return {watcher_.eye + way * larger, larger};
    }

    const u32 buddy_;
    const Watcher& watcher_;
    Drawing& drawing_;
};

// It swells and sinks again and again
void Lights::add_shield() {
    constexpr u32 HALF_WAVE = 16;                  // steps
    constexpr float SIZE = 385, GROWS = 0.96f;     // in a step; the game's picture of it grows by 16, and is flat
    if (!is_shown(buddy_, toy::SHIELD)) return;
    const u32 left = powerup_left(buddy_, toy::SHIELD), step = left % HALF_WAVE;
    const u32 swollen = left & HALF_WAVE ? step : HALF_WAVE - 1 - step;
    const V3 foot = upwards(unit::x(buddy_), unit::y(buddy_), unit::z(buddy_));
    const effect_drawings::Shield shield = {foot, SIZE + GROWS * (float)swollen, thing::flash(buddy_) == 1};
    Shapes shapes(watcher_), ground(watcher_);
    effect_drawings::add_shield(shapes, shield);
    add(SHIELD_LIGHT, shield.at, shapes);
    effect_drawings::add_shield_foot(ground, shield);
    u32 part = SHIELD_FOOT;
    for (Triangles& triangles : ground.all) drawing_.on_ground({buddy_, part++}, std::move(triangles));
}

// The light shines past the body
void Lights::add_mighty(const Place& body) {
    constexpr float SIZE = 325, HALF_A_BODY = 130;
    constexpr Rgb COLOUR = {0x70, 0x50, 0x60};
    constexpr double PLACES[] = {80, 300};         // along its body, from its foot
    if (unit_type::model(unit::type(buddy_)) == unit_type::NOTHING) return;
    Shapes shapes(watcher_);
    for (const double along : PLACES) {
        const V3 at = at_in(body, along);
        const float away = effect_shapes::len(watcher_.eye - at);
        const Behind light = behind(at, HALF_A_BODY);
        const float size = SIZE * away / (away + SIZE);   // so small does the game draw it
        effect_drawings::add_rays(shapes, light.at, size * light.larger, COLOUR);
    }
    add(BODY_LIGHT, at_in(body, PLACES[0]), shapes);
}

// Up and down along the body, brighter towards the middle of its way: yellow for one power-up, blue-green for the other
void Lights::add_ring(const Place& body) {
    constexpr u32 WAY = 512;
    constexpr float RADIUS = 240;
    const bool is_phreak = is_shown(buddy_, toy::PHREAK);
    if (!is_phreak && !is_shown(buddy_, toy::GUN_FRENZY)) return;
    const u32 gone = mem_read32(weapons::BATTLE_CLOCK) * (is_phreak ? 64 : 32);
    const u32 along = gone & WAY ? WAY - 1 - gone % WAY : gone % WAY;
    const float light = (float)std::min(along, WAY - 1 - along);
    const effect_drawings::LightRing ring = {at_in(body, along), axis_of(body, 1) * RADIUS, axis_of(body, 2) * RADIUS,
                                             is_phreak ? Rgb{light, light, 0} : Rgb{0, light, light}};
    Shapes shapes(watcher_);
    effect_drawings::add_ring_of_light(shapes, ring);
    add(BODY_LIGHT, ring.at, shapes);
}

// The light shines past the hand
void Lights::add_hand(const Place& hand, u32 number) {
    constexpr float SIZE = 125, HALF_A_HAND = 60;
    constexpr Rgb COLOUR = {0x40, 0x50, 0x60};
    const Behind light = behind(at_in(hand, 0), HALF_A_HAND);
    Shapes shapes(watcher_);
    effect_drawings::add_glow(shapes, {light.at, SIZE * light.larger, 0, COLOUR, effect_drawings::Sprite::ADDED, 0});
    add(HAND_LIGHT + number, light.at, shapes);
}

} // namespace

void add_lights_of_body(u32 buddy, const Place& body, const Watcher& watcher, Drawing& drawing) {
    Lights lights(buddy, watcher, drawing);
    lights.add_mighty(body);
    lights.add_ring(body);
}

void add_lights_of_buddy(u32 buddy, const std::vector<BuddyPiece>& pieces, const Watcher& watcher, Drawing& drawing) {
    Lights lights(buddy, watcher, drawing);
    lights.add_shield();
    const bool hands_shine = is_shown(buddy, toy::GUN_FRENZY) && !holds_in_hand(buddy);
    for (const BuddyPiece& piece : pieces) {
        if (piece.of != BuddyPiece::ITS_OWN) continue;
        if (piece.number == BODY_BONE) add_lights_of_body(buddy, piece.place, watcher, drawing);
        const bool is_hand = piece.number == RIGHT_FINGERS || piece.number == LEFT_FINGERS;
        if (hands_shine && is_hand) lights.add_hand(piece.place, piece.number);
    }
}

} // namespace scene
