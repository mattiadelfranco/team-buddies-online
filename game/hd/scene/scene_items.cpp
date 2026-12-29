// scene_items.cpp - things that lie on the ground to be picked up (scene_items.h)
#include "scene_items.h"
#include "game/hd/effects/effect_shapes.h"
#include "game/battle/memory/game_records.h"
#include "game/hd/models/hd_solid.h"
#include "scene_model_drawing.h"
#include "scene_named_picture.h"
#include "scene_shadow.h"
#include <cmath>

extern u64 g_dbg_frames;                     // next_frame.cpp: vblanks

namespace scene {
namespace {

using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher, effect_shapes::hex, effect_shapes::mix;
using shots::Vector, shots::vector_at;

u32 mesh_of(u32 the_item) {
    const u32 its_figure = thing::skeleton(the_item), its_model = its_figure ? figure::model(its_figure) : 0;
    return its_model ? model::mesh(its_model) : 0;
}

V3 place_of(u32 the_item) {
    const Vector place = vector_at(the_item + thing::POSITION);
    return {(float)place.x, -(float)place.y, (float)place.z};
}

// ---------------------------------------------------------------- a weapon
int weapon_it_is(u32 the_item) {
    const u32 its_toy = item::type(the_item);
    return toy::kind(its_toy) == toy::WEAPON ? (int)toy::number(its_toy) : NO_WEAPON;
}

// It turns round its own middle, not round the point its model is made from. Its first part's place in the model is then
// added as the camera sees it, so that a weapon is always as far to that side of the picture (ENG 800A1960)
Place turning_on_itself(const Place& place, u32 its_mesh, const SceneCamera& camera) {
    const Vector middle = vector_at(its_mesh + mesh::MIDDLE), of_first = vector_at(mesh_part::middle.at(mesh::parts(its_mesh), 0));
    const Place round_middle = place * place_at({-middle.x, -middle.y, -middle.z});
    return moved(round_middle, as_seen(camera, {(double)of_first.x, (double)of_first.y, (double)of_first.z}));
}

// ---------------------------------------------------------------- a power-up
// Which of the port's solids stands for it, NONE: the port has none
constexpr int NONE = -1;
int solid_of(u32 the_item) {
    using namespace hd;
    constexpr int SOLIDS[toy::LAST_POWERUP - toy::FIRST_POWERUP + 1] = {
        HEART, AMMO, SPEED_UP, GUN_FRENZY, PUMPED_UP, AMMO_CACHE, SHIELD, JET_PACK, ROCKET_BOOTS, ROUND, BASE_REPAIR,
        TELEPORTER, GUN_FRENZY, SUPER_VISION, NONE, NONE, NONE, BIG_SLAP, NONE, NONE, NONE, RANDOM};
    const u32 row = toy::row(item::type(the_item));
    if (row == toy::BELL) return BANANA_SKIN + (item::flags(the_item) & item::BELL_COLOUR) / (item::BELL_COLOUR & -item::BELL_COLOUR);
    return row >= toy::FIRST_POWERUP && row <= toy::LAST_POWERUP ? SOLIDS[row - toy::FIRST_POWERUP] : NONE;
}

// It goes round before whoever looks, slower while its front is seen
double turned_to(const Watcher& watcher, V3 at) {
    constexpr u64 ONCE_IN = 400;                   // vblanks
    constexpr double WHOLE_TURN = 2 * 3.14159265358979323846, SLOWER = .7;
    const double round = (double)(g_dbg_frames % ONCE_IN) * WHOLE_TURN / ONCE_IN;
    return std::atan2(watcher.eye.x - at.x, at.z - watcher.eye.z) + round - SLOWER * std::sin(round);
}

// The port's solid, or the game's picture of it
void add_power_up(u32 the_item, int solid, const Watcher& watcher, Drawing& drawing) {
    constexpr float SIZE = 122, HIGH = 128;        // half of its height, and how high its middle is
    constexpr float HALF_PICTURE = 128;
    constexpr u32 AS_IT_IS = 0x808080;             // the picture's own colours
    const V3 middle = place_of(the_item) + V3{0, HIGH, 0};
    if (solid != NONE) {
        const Place place = place_upright({middle.x, -middle.y, middle.z}, turned_to(watcher, middle));
        drawing.power_up({the_item, 0}, enlarged(place, SIZE), solid);
        return;
    }
    const PictureOnCard picture = {toy::icon(item::type(the_item)), middle, HALF_PICTURE, AS_IT_IS, false, 0};
    drawing.pictured({the_item, 0}, {middle.x, -middle.y, middle.z}, picture_on(watcher.card_at(middle), picture));
}

// ---------------------------------------------------------------- what shows that it can be picked up
Rgb halo_of(int solid) {
    using namespace hd;
    if (solid == HEART || solid == BASE_REPAIR) return hex(0xff9fb0);
    if (solid == SHIELD || solid == TELEPORTER || solid == SUPER_VISION) return hex(0x9fe4ff);
    return hex(0xffe27a);
}
constexpr unsigned HALO_OF_WEAPON = 0xffe9a0;
constexpr float HALO_ROUND_WEAPON = 310, HALO_ROUND_POWER_UP = 240;

// A ring that lies on the ground round it with a soft light inside, and swells and sinks
void add_halo(Shapes& shapes, V3 at, Rgb colour, float size) {
    constexpr u64 ONCE_IN = 100;                   // vblanks
    constexpr float APART = .004f, RING_WIDE = 17; // so that those beside each other do not swell together
    constexpr Rgb WHITE = {255, 255, 255};
    const float turn = (float)(g_dbg_frames % ONCE_IN) * effect_shapes::TAU / ONCE_IN, swollen = .5f + .5f * std::sin(turn + (at.x + at.z) * APART);
    const float ring = size * (.95f + .05f * swollen);
    effect_shapes::add_ground_mark(shapes, at, {ring, colour, .34f + .12f * swollen, ring, RING_WIDE, mix(colour, WHITE, .45f), .88f + .12f * swollen});
}

void add_what_is_under_power_up(Shapes& shapes, V3 at, Rgb colour) {
    constexpr float AWAY_FROM_LIGHT_X = 30, AWAY_FROM_LIGHT_Z = -6, WIDE = 158, DEEP = 140;   // of its shade
    add_halo(shapes, at, colour, HALO_ROUND_POWER_UP);
    add_shade(shapes, at + V3{AWAY_FROM_LIGHT_X, 0, AWAY_FROM_LIGHT_Z}, WIDE, DEEP);
}

} // namespace

std::vector<PlacedPart> parts_of_item(u32 the_item, const SceneCamera& camera) {
    const u32 kind = toy::kind(item::type(the_item)), its_mesh = mesh_of(the_item);
    if (kind == toy::POWERUP || !its_mesh) return {};
    const Place place = place_turned(thing::turned.at(the_item, 0), vector_at(the_item + thing::POSITION));
    return parts_at_rest(the_item, its_mesh, kind == toy::WEAPON ? turning_on_itself(place, its_mesh, camera) : place, {});
}

void add_items(const Scene& scene, Drawing& drawing) {
    const Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_TOY || thing.is_only_shadow) continue;
        Shapes on_ground(watcher);
        if (toy::kind(item::type(thing.at)) == toy::POWERUP) {
            const int solid = solid_of(thing.at);
            add_power_up(thing.at, solid, watcher, drawing);
            add_what_is_under_power_up(on_ground, place_of(thing.at), halo_of(solid));
        } else {
            for (const PlacedPart& part : parts_of_item(thing.at, scene.camera)) add_part(part, weapon_it_is(thing.at), drawing);
            const bool lies_there = thing::skeleton(thing.at) && !(item::state(thing.at) & item::IN_AIR);
            if (lies_there) add_halo(on_ground, place_of(thing.at), hex(HALO_OF_WEAPON), HALO_ROUND_WEAPON);
        }
        constexpr u32 ON_GROUND = 64;              // numbers that none of its parts has
        u32 part = ON_GROUND;
        for (Triangles& triangles : on_ground.all) drawing.on_ground({thing.at, part++}, std::move(triangles));
    }
}

} // namespace scene
