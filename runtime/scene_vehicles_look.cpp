// scene_vehicles_look.cpp - how vehicles and turrets look in the port's drawing of a view (add_vehicles, scene_vehicles.h).
#include "effect_shapes.h"
#include "game_records.h"
#include "scene.h"
#include "scene_buddies.h"
#include "scene_face_look.h"
#include "scene_mesh_look.h"
#include "scene_model_drawing.h"
#include "scene_shadow.h"
#include "scene_vehicles.h"
#include "vehicle_set.h"
#include <cmath>
#include <iterator>

namespace scene {
namespace {

using namespace effect_shapes;

// ---------------------------------------------------------------- the propeller
// Three blades and a hub, flat. Turning slowly it is solid, with thin blades and the line of the models around it; turning fast
// its blades are wide smears of green that let through what is behind them
constexpr int BLADES = 3, HUB_SIDES = 16;
constexpr float HUB = .16f;                      // how wide it is, of the propeller's reach

class PropellerShapes {
public:
    PropellerShapes(Shapes& shapes, const Propeller& propeller) : shapes_(shapes), propeller_(propeller) {}

    void add_slow() {
        const Rgb LINE = hex(0x0e0d0d), DARK_HALF = hex(0x84a414), LIT_HALF = hex(0xa8d024), RIM = hex(0x465e08), CAP = hex(0x64840c);
        const float line = shapes_.watcher.lines(at(0, 0), hd_ink()) / (float)propeller_.reach;
        shapes_.begin(Blend::PLAIN);
        add_blades(line, LINE, LINE);
        add_blades(0, DARK_HALF, LIT_HALF);
        add_hub(HUB + line, LINE);
        add_hub(HUB, RIM);
        add_hub(HUB * .6f, CAP);
    }

    void add_fast() {
        const Rgb NEAR_HUB = hex(0xe0f870), NEAR_TIP = hex(0xb0d848), HUB_COLOUR = hex(0xd0ec5c);
        constexpr float FIRST = -20 * PI / 180, HUB_COVERS = .70f;
        static constexpr struct { float out, half_width, covers; } ALONG[] = {{.12f, .11f, .80f}, {.35f, .19f, .78f}, {.62f, .28f, .62f}, {.84f, .32f, .40f}, {.97f, .27f, 0}};
        static constexpr struct { float side, covers; } ACROSS[] = {{-1, 0}, {-.45f, .85f}, {0, 1}, {.45f, .85f}, {1, 0}};
        std::vector<SoftCorner> blades, hub;
        for (int blade = 0; blade < BLADES; blade++) {
            SoftNet net(std::size(ALONG), std::size(ACROSS));
            for (size_t row = 0; row < std::size(ALONG); row++) for (size_t column = 0; column < std::size(ACROSS); column++) {
                const Rgb colour = mix(NEAR_HUB, NEAR_TIP, (float)row / (float)(std::size(ALONG) - 1));
                net.at(row, column) = {on_blade(FIRST, blade, ALONG[row].out, ACROSS[column].side * ALONG[row].half_width),
                                       layer(colour, ACROSS[column].covers * ALONG[row].covers)};
            }
            const std::vector<SoftCorner> corners = net.triangles();
            blades.insert(blades.end(), corners.begin(), corners.end());
        }
        for (int side = 0; side < HUB_SIDES; side++)
            for (const V3& place : {at(0, 0), on_hub(HUB, side), on_hub(HUB, side + 1)}) hub.push_back({place, layer(HUB_COLOUR, HUB_COVERS)});
        shapes_.add_soft(blades);
        shapes_.add_soft(hub);
    }
private:
    // A point of its plane, by shares of its reach
    V3 at(float across, float down) const {
        const double x = across * propeller_.reach, y = down * propeller_.reach;
        const double (&m)[3][4] = propeller_.place.m;
        const auto along = [&](u32 row) { return (float)(m[row][0] * x + m[row][1] * y + m[row][3]); };
        return {along(0), -along(1), along(2)};
    }
    V3 on_blade(float first, int blade, float out, float aside) const {
        const float turn = first + (float)blade * TAU / BLADES;
        return at(out * std::cos(turn) - aside * std::sin(turn), out * std::sin(turn) + aside * std::cos(turn));
    }
    V3 on_hub(float wide, int side) const {
        const float turn = (float)side * TAU / HUB_SIDES;
        return at(wide * std::cos(turn), wide * std::sin(turn));
    }

    // grown: by so much on every side but the hub's
    void add_blades(float grown, Rgb one_half, Rgb other_half) {
        constexpr float FIRST = -78 * PI / 180;
        static constexpr struct { float out, half_width; } ALONG[] = {{.10f, .08f}, {.30f, .115f}, {.60f, .135f}, {.82f, .12f}, {.93f, .08f}, {.97f, .03f}};
        constexpr size_t TIP = std::size(ALONG) - 1;
        for (int blade = 0; blade < BLADES; blade++) for (size_t row = 0; row < TIP; row++) for (const float side : {-1.f, 1.f}) {
            const float from = ALONG[row].out, to = ALONG[row + 1].out + (row + 1 == TIP ? grown : 0);
            const V3 inner = on_blade(FIRST, blade, from, 0), outer = on_blade(FIRST, blade, to, 0);
            const V3 inner_edge = on_blade(FIRST, blade, from, side * (ALONG[row].half_width + grown));
            const V3 outer_edge = on_blade(FIRST, blade, to, side * (ALONG[row + 1].half_width + grown));
            const Rgb colour = side < 0 ? one_half : other_half;
            shapes_.add(inner, outer, outer_edge, colour);
            shapes_.add(inner, outer_edge, inner_edge, colour);
        }
    }
    void add_hub(float wide, Rgb colour) {
        for (int side = 0; side < HUB_SIDES; side++) shapes_.add(at(0, 0), on_hub(wide, side), on_hub(wide, side + 1), colour);
    }

    Shapes& shapes_;
    const Propeller& propeller_;
};

// What is no part of a vehicle's model has numbers that none of those has
enum NoPart : u32 { OF_PROPELLER = 64, OF_SHADOW = 128 };

void add_propeller(Drawing& drawing, const Watcher& watcher, const Propeller& propeller) {
    Shapes shapes(watcher);
    PropellerShapes look(shapes, propeller);
    if (propeller.is_fast) look.add_fast();
    else look.add_slow();
    const auto middle = [&](u32 row) { return (float)propeller.place.m[row][3]; };
    u32 part = OF_PROPELLER;
    for (Triangles& triangles : shapes.all) drawing.see_through({propeller.vehicle, part++}, {middle(0), middle(1), middle(2)}, std::move(triangles));
}

// ---------------------------------------------------------------- the shadow
void add_shadow_of_seen(Drawing& drawing, const Watcher& watcher, u32 one) {
    constexpr float REACH = 250;
    const float darkness = shadow_of_vehicle(one);
    if (darkness <= 0) return;
    const shots::Vector at = shots::vector_at(one + vehicle::BODY + body::POSITION);
    Shapes shapes(watcher);
    add_shade(shapes, {(float)at.x, -(float)at.y, (float)at.z}, REACH, REACH, darkness);
    u32 part = OF_SHADOW;
    for (Triangles& triangles : shapes.all) drawing.on_ground({one, part++}, std::move(triangles));
}

// ---------------------------------------------------------------- the model
// A vehicle of a weapon set can have colours of its own
MeshStyle style_of(u32 one) {
    MeshStyle style;
    style.has_edges = true;
    if (const VehicleLook* its_own = vehicle_look(one)) style.paint = {its_own->hull, its_own->panel};
    return style;
}

Tint tint_of(const Look& look) {
    Tint tint;
    hd_team_of_palette(look.picture_palette, tint.cloth, tint.band);
    tint.is_white = is_of_one_colour(look);      // it is hit
    return tint;
}

// The model its weapon set brings for the part, or the port's own, or else the disc's shape
void add_solid_part(Drawing& drawing, const PlacedPart& part, const MeshStyle& style) {
    const Tint tint = tint_of(part.look);
    const int of_its_set = hd_arm_of_vehicle(hd_mesh_hash(part.polygons), part.who.at);
    if (of_its_set != PortModel::NONE) drawing.port_model(part.who, part.place, of_its_set, tint);
    else if (!add_port_model(part, NO_WEAPON, tint, drawing)) add_mesh(drawing, part, style);
}

// One that is half seen is so as a whole: nothing within it shows
void add_part(const Scene& scene, Drawing& drawing, PlacedPart part, const MeshStyle& style) {
    if (!part.look.is_see_through) return add_solid_part(drawing, part, style);
    part.look.is_see_through = false;
    Drawing whole(scene.camera);
    add_solid_part(whole, part, style);
    const auto middle = [&](u32 row) { return (float)part.place.m[row][3]; };
    drawing.half_seen({middle(0), middle(1), middle(2)}, std::move(whole));
}

void add_vehicle(const Scene& scene, Drawing& drawing, u32 one) {
    const MeshStyle style = style_of(one);
    for (const PlacedPart& part : parts_of_vehicle(one)) {
        const bool is_rider = part.who.at != one;
        if (is_rider) add_body_of(part.who.at, part, drawing);
        else add_part(scene, drawing, part, style);
    }
}

} // namespace

void add_vehicles(const Scene& scene, Drawing& drawing) {
    constexpr float WIDTH_OF_UNSEEN = 500;
    const Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_VEHICLE) continue;
        const u32 one = thing.at;
        if (thing.is_only_shadow) {
            add_shadow({one, OF_SHADOW}, shots::vector_at(one + thing::POSITION), WIDTH_OF_UNSEEN, watcher, drawing, Shade::FAINT);
            continue;
        }
        add_shadow_of_seen(drawing, watcher, one);
        add_vehicle(scene, drawing, one);
        if (const Propeller propeller = propeller_of(one); propeller.vehicle) add_propeller(drawing, watcher, propeller);
    }
}

} // namespace scene
