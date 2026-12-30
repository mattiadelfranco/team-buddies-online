// scene_aim.cpp - see scene_aim.h. The game decides these marks in ENG 800A5898, which draws a view, and draws them with ENG 8009F798
// (the sight, round a target and in binoculars), 800A069C (life) and 8009CE94 (the bands)
#include "scene_aim.h"
#include "game/battle/buddies/unit_sight.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/physics/physics.h"
#include "game/hd/effects/aim_drawings.h"
#include "game/hd/effects/effect_drawings.h"
#include "game/recompiled/region.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cmath>
#include <map>

extern u64 g_dbg_frames;                           // next_frame.cpp: vblanks

namespace scene {
namespace {

using aim_drawings::Ring, aim_drawings::Side;
using effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher, effect_shapes::TAU;
using physics::InSight;

const u32 SETUP = ra(0x8004B394u);                 // how the match was set up (setup)
constexpr float MARK_HIGH = 36;                    // lines, of the marks on the picture; their drawings are a little inside

// ---------------------------------------------------------------- whose a target is
bool same_team(u32 one, u32 other) { return unit::team(one) == unit::team(other); }

bool is_own_base(u32 viewer, u32 one) {
    const u32 its_team = unit::team(viewer), its_pad = its_team ? team::pad(its_team) : 0;
    return its_pad && pad::base_thing(its_pad) == one;
}

Side side_of(u32 viewer, const InSight& target) {
    switch (target.kind) {
    case KIND_UNIT: return same_team(viewer, target.thing) ? Side::OWN : Side::OTHERS;
    case KIND_CRATE: return Side::NOBODYS;
    case KIND_VEHICLE: {
        const u32 driver = vehicle::driver(target.thing);
        return !driver ? Side::NOBODYS : same_team(viewer, driver) ? Side::OWN : Side::OTHERS;
    }
    default: return is_own_base(viewer, target.thing) ? Side::OWN : Side::OTHERS;
    }
}

// ---------------------------------------------------------------- the ring round a target
// How large a target is for the ring, and where its middle is
struct Measured {
    V3 middle;
    float half_wide, half_high;
    float hides_within;                            // so near to its middle nothing behind it is seen
};

Measured measured(u32 thing) {
    constexpr float LONG_SIDE = .6f, BOTH_SIDES = .275f, WITHOUT_SHAPE = 128;   // of a box, which is seldom seen from its side
    const u32 its_body = thing + thing::BODY;
    const V3 middle = {(float)thing::x(thing), -(float)body::y(its_body), (float)thing::z(thing)};
    const float radius = body::radius(its_body);
    switch (body::shape(its_body)) {
    case body::BALL: return {middle, radius, radius, radius};
    case body::PILLAR: return {middle, radius, (float)body::pillar_height(its_body) / 2, radius};
    case body::BOX: {
        const float width = body::box_width(its_body), depth = body::box_depth(its_body);
        return {middle, std::max(width, depth) * LONG_SIDE, (float)body::box_height(its_body) / 2, (width + depth) * BOTH_SIDES};
    }
    default: {
        const float wide = std::max((float)body::box_width(its_body), radius) * LONG_SIDE;
        return {middle, wide, WITHOUT_SHAPE, wide};
    }
    }
}

// From the eye, more than a quarter of a ring on the ground round it is behind it
bool hides_ring(const Measured& target, V3 eye, float ring) {
    constexpr int PLACES = 32, A_QUARTER = PLACES / 4;
    constexpr float SHORTEST_STEP = 8;
    const V3 foot = target.middle - V3{0, target.half_high, 0};
    const float high = 2 * target.half_high, step = std::max(SHORTEST_STEP, target.hides_within / 4);
    int hidden = 0;
    for (int i = 0; i < PLACES; i++) {
        const float angle = (float)i * TAU / PLACES;
        const V3 from = foot + V3{std::cos(angle), 0, std::sin(angle)} * ring, way = effect_shapes::unit(eye - from);
        for (float gone = 0; way.y * gone < high && gone < 3 * ring; gone += step) {
            const V3 at = from + way * gone - foot;
            if (at.x * at.x + at.z * at.z >= target.hides_within * target.hides_within) continue;
            hidden++;
            break;
        }
    }
    return hidden > A_QUARTER;
}

// Whether the ring is drawn over the target and not round its foot. It is settled when that becomes the target, or the ring would
// jump up and down as the camera moves: what was settled is kept as long as it is the target of that unit
bool ring_is_over(u32 viewer, u32 target, const Measured& its_size, V3 eye, float ring) {
    constexpr u64 KEPT = 30;                       // vblanks
    constexpr float MIDDLE_OF_RING = .9f;
    struct Settled { bool is_over; u64 last_asked; };
    static std::map<std::pair<u32, u32>, Settled> settled;
    for (auto one = settled.begin(); one != settled.end();) {
        const bool is_old = g_dbg_frames < one->second.last_asked || g_dbg_frames - one->second.last_asked > KEPT;
        one = is_old ? settled.erase(one) : std::next(one);
    }
    const auto [known, is_new] = settled.try_emplace({viewer, target}, Settled{});
    if (is_new) known->second.is_over = hides_ring(its_size, eye, ring * MIDDLE_OF_RING);
    known->second.last_asked = g_dbg_frames;
    return known->second.is_over;
}

// As large as the game's, which comes and goes while the target is locked on: from its middle, in dots down
float ring_on_picture_size(bool is_locked) {
    constexpr float HIGH = 32, HIGH_LOCKED = 33, COMES_AND_GOES = 5.7f;
    constexpr u32 ONCE_IN = 128;                   // vblanks
    const float high = is_locked ? HIGH_LOCKED + COMES_AND_GOES * std::sin(effect_drawings::share_of_time(ONCE_IN) * TAU) : HIGH;
    return high / 2;
}

ThingKind kind_in_view(const Scene& scene, u32 thing) {
    const auto found = std::find_if(scene.things.begin(), scene.things.end(), [&](const Thing& one) { return one.at == thing; });
    return found == scene.things.end() ? KIND_SCENERY : found->kind;   // its ring is not in the picture either
}

// A turret is higher than its body: what hangs over that is inside it, and would only show through its open top
bool hides_pointer(u32 target, ThingKind kind) { return kind == KIND_VEHICLE && vehicle::species(target) == vehicle::TURRET; }

void add_ring(const Scene& scene, const Watcher& watcher, Drawing& drawing) {
    enum Part : u32 { ON_GROUND = 1200, POINTER };   // of the target: numbers that nothing else drawn of it has
    constexpr float OF_ITS_WIDTH = 1.55f, ROOM = 90, SMALLEST = 200, LARGEST = 450;
    const u32 target = unit::target(scene.unit);
    if (!target || unit::state(scene.unit) & unit::FACES_FREELY) return;
    const ThingKind kind = kind_in_view(scene, target);
    const Measured its_size = measured(target);
    Ring ring;
    ring.size = std::clamp(its_size.half_wide * OF_ITS_WIDTH + ROOM, SMALLEST, LARGEST);
    ring.side = side_of(scene.unit, {target, kind});
    ring.is_locked = unit::buttons_held(scene.unit) & unit::KEEP_FACING;
    const V3 middle = its_size.middle;
    if (ring_is_over(scene.unit, target, its_size, watcher.eye, ring.size)) {
        const OnPicture seen = on_picture(scene.camera, middle.x, -middle.y, middle.z);
        if (seen.ahead <= 0) return;
        ring.size = ring_on_picture_size(ring.is_locked);
        drawing.on_picture(aim_drawings::ring_on_picture((float)seen.x, (float)seen.y, ring, watcher));
        return;
    }
    Shapes ground(watcher);
    aim_drawings::add_ring_on_ground(ground, middle, ring);
    for (Triangles& triangles : ground.all) drawing.on_ground({target, ON_GROUND}, std::move(triangles));
    if (!ring.is_locked || hides_pointer(target, kind)) return;
    const V3 top = middle + V3{0, its_size.half_high, 0};
    Shapes pointer(watcher);
    aim_drawings::add_pointer(pointer, top, ring);
    const float place[3] = {top.x, -top.y, top.z};
    for (Triangles& triangles : pointer.all) drawing.see_through({target, POINTER}, place, std::move(triangles));
}

// ---------------------------------------------------------------- marks on the picture itself
// x: its middle; top: its first row
void add_mark(Drawing& drawing, const mark_drawings::Strips& mark, float x, float top) {
    const float across = MARK_HIGH / mark_drawings::A_ROW * (float)drawing.camera().wide;
    std::vector<PictureCorner> triangles;
    triangles.reserve(mark.size() * 6);
    for (const mark_drawings::Strip& strip : mark) {
        const auto corner = [&](float aside, float down) { return PictureCorner{x + aside * across, top + down * MARK_HIGH, {strip.r, strip.g, strip.b}}; };
        const PictureCorner left_top = corner(strip.left, strip.top), right_top = corner(strip.right, strip.top);
        const PictureCorner left_bottom = corner(strip.left, strip.bottom), right_bottom = corner(strip.right, strip.bottom);
        triangles.insert(triangles.end(), {left_top, right_top, left_bottom, right_top, right_bottom, left_bottom});
    }
    drawing.on_picture(std::move(triangles));
}

// What its player sees through binoculars: the nearest to the middle, or nothing. It is what an order would be about, so it is
// looked for as the rules do, from where they have the camera
InSight in_binoculars(const Scene& scene) {
    constexpr u32 KINDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
    const SceneCamera camera = camera_of(view::picture(scene.view), view::camera(scene.view), 0);
    const auto seen_at = [&](const shots::Vector& place) {
        const OnPicture seen = on_picture(camera, place.x, place.y, place.z);
        return physics::FromMiddle{(s32)(seen.x - camera.middle[0]), (s32)(seen.y - camera.middle[1]), seen.ahead > 0};
    };
    return physics::thing_in_middle(KINDS, shots::vector_at(view::camera(scene.view) + camera::FOCUS), seen_at);
}

void add_corners(const Scene& scene, const InSight& target, Drawing& drawing) {
    OnPicture at = {scene.camera.middle[0], scene.camera.middle[1], 1};
    if (target.thing) {
        const u32 its_body = target.thing + thing::BODY;
        at = on_picture(scene.camera, thing::x(target.thing), (physics::top_of(its_body) + physics::bottom_of(its_body)) / 2, thing::z(target.thing));
    } else if (physics::a_zone_was_in_sight()) return;   // the game means this one, but never forgets it
    if (at.ahead <= 0) return;
    const Side side = target.thing ? side_of(scene.unit, target) : Side::NOTHING;
    add_mark(drawing, aim_drawings::corners(side), (float)at.x, (float)at.y - MARK_HIGH / 2);
}

// ---------------------------------------------------------------- the life of whom a medic or a mechanic can heal
// The kind that a type of unit heals, in a set of kinds: none for most
u32 kind_healed_by(u32 type) {
    constexpr u32 MEDIC = 3, OTHER_MEDIC = 41, MECHANIC = 31, OTHER_MECHANIC = 38;
    switch (type) {
    case MEDIC: case OTHER_MEDIC: return 1u << KIND_UNIT;
    case MECHANIC: case OTHER_MECHANIC: return 1u << KIND_VEHICLE;
    default: return 0;
    }
}

bool can_be_healed(u32 healer, u32 one, ThingKind kind) {
    if (kind == KIND_VEHICLE) {
        const u32 driver = vehicle::driver(one);
        return (driver && same_team(driver, healer)) || !bodies::is_invisible_to(one, healer);
    }
    const bool is_hidden = !same_team(one, healer) && !unit::carries(one) && bodies::is_invisible_to(one, healer);
    const bool is_captive = unit::held_by(one) && setup::has(SETUP, battle_trait::CAPTIVES);
    return unit::team(one) && !is_hidden && !is_captive && !(unit::state_flags(one) & unit::DYING) &&
           unit_type::number(unit::type(one)) != unit_type::BUDDY_GHOST;
}

// As a unit finds a target (ENG 8005A480), straight ahead
u32 ahead_of_healer(u32 healer, ThingKind kind) {
    constexpr u32 REACH = 3584;
    constexpr s32 MOST_SECTORS = 25, HALF_ANGLE = 341;
    const unit_sight::Sight sight = unit_sight::sight_of(healer, physics::radius_of(healer + thing::BODY), REACH, 0, HALF_ANGLE);
    const std::vector<u32> sectors = physics::sectors_within(shots::vector_at(healer + thing::POSITION), (s32)REACH, MOST_SECTORS);
    u32 best = 0;
    s32 best_distance = unit_sight::OUT_OF_SIGHT;
    for (size_t i = sectors.size(); i > 0; i--)
        physics::for_each_in(sectors[i - 1], 1u << kind, [&](u32 one) {
            if (one == healer || !can_be_healed(healer, one, kind)) return;
            const s32 distance = unit_sight::distance_to(sight, one);
            if (distance < best_distance) best = one, best_distance = distance;
        });
    return best;
}

int colour_of_life(const InSight& whose) {
    const u32 its_unit = whose.kind == KIND_VEHICLE ? vehicle::driver(whose.thing) : whose.thing;
    const u32 its_team = its_unit ? unit::team(its_unit) : 0;
    return its_team && team::number(its_team) < FIRST_GROUP ? (int)team::colour(its_team) : team_colours::NOBODY;
}

void add_life(const Scene& scene, const InSight& whose, Drawing& drawing) {
    constexpr s32 NEAREST = 16, FARTHEST = 8191;   // of its nearest part before the battle's own camera
    constexpr float ASIDE = 4, MORE_ASIDE = 4, UP = 32, MORE_UP = 8;   // the second ones of a vehicle
    const u32 one = whose.thing, its_skeleton = thing::skeleton(one);
    const s32 life = thing::life(one);
    if (life <= 0 || !its_skeleton) return;
    const bool is_vehicle = whose.kind == KIND_VEHICLE;
    const u32 rides = is_vehicle ? 0 : unit::vehicle(one);
    const OnPicture top = on_picture(scene.camera, thing::x(one), physics::top_of((rides ? rides : one) + thing::BODY), thing::z(one));
    const double nearest = top.ahead - scene.camera.behind - mesh::radius(model::mesh(figure::model(its_skeleton)));
    if (top.ahead <= 0 || nearest < NEAREST || nearest > FARTHEST) return;
    const float x = (float)top.x + ASIDE * (float)scene.camera.wide + (is_vehicle ? MORE_ASIDE : 0);
    const float y = (float)top.y - UP - (is_vehicle ? MORE_UP : 0);
    add_mark(drawing, aim_drawings::life_bar((float)(life - thing::hurt(one)) / (float)life, colour_of_life(whose)), x, y - MARK_HIGH / 2);
}

void add_life_ahead(const Scene& scene, Drawing& drawing) {
    const u32 healed = kind_healed_by(unit_type::number(unit::type(scene.unit)));
    if (!healed) return;
    const ThingKind kind = healed == 1u << KIND_UNIT ? KIND_UNIT : KIND_VEHICLE;
    if (const u32 one = ahead_of_healer(scene.unit, kind)) add_life(scene, {one, kind}, drawing);
}

// ---------------------------------------------------------------- the bands
// The camera shows a place or its unit's face: nothing the player does
bool camera_shows_something(const Scene& scene) {
    const u32 mode = camera::mode(view::camera(scene.view));
    return mode == camera::LOOKS_AT_PLACE || mode == camera::LOOKS_AT_FACE;
}

void add_bands(const Scene& scene, Drawing& drawing) {
    constexpr s32 PART_OF_HEIGHT = 16;
    const u32 its_picture = view::picture(scene.view);
    const float wide = view_picture::shown_wide(its_picture), high = view_picture::shown_high(its_picture);
    const float band = (float)(view_picture::shown_high(its_picture) / PART_OF_HEIGHT);
    std::vector<PictureCorner> corners;
    for (const float top : {0.f, high - band}) {
        const auto corner = [&](float x, float y) { return PictureCorner{x, y, {0, 0, 0}}; };
        const PictureCorner right_top = corner(wide, top), left_bottom = corner(0, top + band);
        corners.insert(corners.end(), {corner(0, top), right_top, left_bottom, right_top, corner(wide, top + band), left_bottom});
    }
    drawing.on_picture(std::move(corners));
}

} // namespace

void add_aim(const Scene& scene, Drawing& drawing) {
    if (scene.unit) {
        if (!camera_shows_something(scene)) add_ring(scene, Watcher(scene.camera), drawing);
        if (camera::flags(view::camera(scene.view)) & camera::LOOKS_ABOUT) {
            const InSight target = in_binoculars(scene);
            add_corners(scene, target, drawing);
            const bool is_healed = kind_healed_by(unit_type::number(unit::type(scene.unit))) >> target.kind & 1;
            if (target.thing && is_healed) add_life(scene, target, drawing);
        }
        add_life_ahead(scene, drawing);
    }
    if (camera_shows_something(scene)) add_bands(scene, drawing);
}

} // namespace scene
