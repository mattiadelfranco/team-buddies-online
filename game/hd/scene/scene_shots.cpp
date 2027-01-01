// scene_shots.cpp - the shots of a view (scene_shots.h)
#include "scene_shots.h"
#include "game/hd/effects/effect_shapes.h"
#include "game/battle/map/ground.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/team_table.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/hd_solid.h"
#include "scene_model_drawing.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

extern u64 g_dbg_frames;                     // next_frame.cpp: vblanks

namespace scene {
namespace {

using shots::Vector, shots::vector_at;

// The types of shots that are lines of light even though they have a model
bool is_dart(u32 the_shot) {
    constexpr u32 DARTS[] = {18, 22, 41, 63};
    const u32 its_type = shot::type(the_shot);     // 0: it is a blow
    return its_type && std::find(std::begin(DARTS), std::end(DARTS), shots::known_as(its_type, ShotAspect::DRAWN_AS)) != std::end(DARTS);
}

u32 mesh_of(u32 the_shot) {
    const u32 its_figure = shot::model(the_shot), its_model = its_figure ? figure::model(its_figure) : 0;
    return its_model ? model::mesh(its_model) : 0;
}

// ---------------------------------------------------------------- rockets, grenades and shells
// The port has solids of its own for them, told by the name of the game's model
struct Solid { const char* model; int which; double size; };   // size: half of its length
constexpr Solid SOLIDS[] = {
    {"P_BAZOOKA_SHEL", hd::ROCKET, 150}, {"P_MED_ROCKET", hd::ROCKET, 130}, {"P_SMALL_ROCKET", hd::ROCKET, 100},
    {"P_GRENADE", hd::GRENADE, 85}, {"P_MED_SHELL", hd::BULLET, 150}, {"P_SMALL_SHELL", hd::BULLET, 110},
};

const Solid* solid_of(u32 the_shot) {
    const u32 its_figure = shot::model(the_shot), its_model = its_figure ? figure::model(its_figure) : 0;
    if (!its_model || is_dart(the_shot)) return nullptr;   // a dart is its light alone, whatever model it has
    const auto has_name = [&](const Solid& solid) {
        const std::string name = solid.model;
        for (u32 i = 0; i < name.size(); i++)
            if ((char)mem_read8(its_model + model::NAME + i) != name[i]) return false;
        return true;
    };
    const Solid* const found = std::find_if(std::begin(SOLIDS), std::end(SOLIDS), has_name);
    return found == std::end(SOLIDS) ? nullptr : found;
}

Direction way_of(u32 the_shot) {
    const Vector heading = vector_at(shot::heading.at(the_shot, 0));
    const double length = std::hypot(heading.x, heading.y, heading.z);
    if (length <= 1) return {0, -1, 0};            // it does not move: upright
    return {heading.x / length, heading.y / length, heading.z / length};
}

// A grenade turns over as it flies, once in so many vblanks: its top goes round in the plane of its way and the height
Direction turning_over(const Direction& way) {
    constexpr u64 ONCE_IN = 60;
    constexpr double WHOLE_TURN = 2 * 3.14159265358979323846;
    const double angle = (double)(g_dbg_frames % ONCE_IN) * WHOLE_TURN / ONCE_IN, flat = std::hypot(way.x, way.z);
    if (flat == 0) return way;
    const Direction over = {way.x * way.y / flat, -flat, way.z * way.y / flat};   // at a right angle to its way, upwards
    const double sine = std::sin(angle), cosine = std::cos(angle);
    return {way.x * cosine + over.x * sine, way.y * cosine + over.y * sine, way.z * cosine + over.z * sine};
}

void add_solid(u32 the_shot, const Solid& solid, Drawing& drawing) {
    const Vector place = vector_at(shot::place.at(the_shot, 0));
    const Direction way = way_of(the_shot), top = solid.which == hd::GRENADE ? turning_over(way) : way;
    drawing.power_up({the_shot, 0}, enlarged(place_pointing({(double)place.x, (double)place.y, (double)place.z}, top), solid.size), solid.which);
}

// ---------------------------------------------------------------- what the longbow, the snowball, the paint gun and the mine machine shoot
// The disc has no model for these: tools/shapes/models/arms.py. The vehicles' weapons that shoot the same show their own
struct FromHand { u32 type, shape; };
constexpr FromHand FROM_HAND[] = {{28, 0xA0B00001}, {34, 0xA0B00002}, {38, 0xA0B00003}, {24, 0xA0B00005}};

int model_from_hand(u32 the_shot) {                // PortModel::NONE: it is none of them
    const u32 its_type = shot::type(the_shot);     // 0: it is a blow
    if (!its_type || shot::spares(the_shot)) return PortModel::NONE;   // who fired it rides
    const u32 number = shots::known_as(its_type, ShotAspect::DRAWN_AS);
    const auto found = std::find_if(std::begin(FROM_HAND), std::end(FROM_HAND), [&](const FromHand& one) { return one.type == number; });
    return found == std::end(FROM_HAND) ? PortModel::NONE : hd_arm_of(found->shape, 0);
}

void add_from_hand(u32 the_shot, int model, Drawing& drawing) {
    const Vector place = vector_at(shot::place.at(the_shot, 0));
    drawing.port_model({the_shot, 0}, place_pointing({(double)place.x, (double)place.y, (double)place.z}, way_of(the_shot)), model, {});
}

// ---------------------------------------------------------------- land mines
// Flat on the ground, with a rim of their side's colour. The lamp of one that can go off blinks
bool is_mine(u32 the_shot) {
    const u32 its_type = shot::type(the_shot);     // 0: it is a blow
    return its_type && shot_type::kind(its_type) == shot_type::MINE;
}

// Square to the ground around it
Direction up_from_ground(const Vector& place) {
    constexpr s32 NEAR = 48;
    const auto rise = [](s32 x_from, s32 z_from, s32 x_to, s32 z_to) { return (double)(terrain::height_at(x_to, z_to) - terrain::height_at(x_from, z_from)) / (2 * NEAR); };
    const double x = rise(place.x - NEAR, place.z, place.x + NEAR, place.z), z = rise(place.x, place.z - NEAR, place.x, place.z + NEAR), length = std::hypot(x, 1, z);
    return {x / length, -1 / length, z / length};
}

void add_mine(u32 mine, Drawing& drawing) {
    constexpr u32 DARK = 0xA0B00006, LIT = 0xA0B00008;
    constexpr u64 BLINKS_ONCE_IN = 50, LIT_FOR = 12;   // vblanks
    const bool is_lit = shots::is_armed(mine) && g_dbg_frames % BLINKS_ONCE_IN < LIT_FOR;
    const int model = hd_arm_of(is_lit ? LIT : DARK, 0);
    if (model < 0) return;                         // hd/shapes_arms.dat is not there
    const Vector place = vector_at(shot::place.at(mine, 0));
    Tint tint;
    if (const s16 side = shot::side(mine); side != shot::NO_SIDE) {
        const u8 (&own)[2][3] = hd_buddy_team((int)team::colour(team_at((u32)side)));
        std::copy(own[0], own[0] + 3, tint.cloth);
        std::copy(own[1], own[1] + 3, tint.band);
    }
    const Direction up = shot::steps_lain(mine) ? up_from_ground(place) : Direction{0, -1, 0};
    drawing.port_model({mine, 0}, place_pointing({(double)place.x, (double)place.y, (double)place.z}, up), model, tint);
}

// ---------------------------------------------------------------- missiles and bombs
// The port's models of them (tools/shapes/models/shots.py) are painted in the colour of the weapon they come from
Tint painted_for(u32 the_shot) {
    constexpr float PAINTS[][3] = {{206, 34, 26}, {34, 58, 176}, {112, 196, 206}, {186, 28, 186}, {84, 22, 132}, {112, 18, 18}};   // by shot_type::palettes_on
    const u32 its_type = shot::type(the_shot);
    const u32 which = its_type ? (u32)shot_type::palettes_on(its_type) : 0;
    Tint tint;
    if (which < std::size(PAINTS)) std::copy(std::begin(PAINTS[which]), std::end(PAINTS[which]), tint.cloth);
    return tint;
}

// ---------------------------------------------------------------- lines of light
using effect_shapes::Rgb, effect_shapes::Shapes, effect_shapes::V3, effect_shapes::Watcher;

V3 above(const Vector& place) { return {(float)place.x, -(float)place.y, (float)place.z}; }

// A dart, by its type: how wide it is and its colour
struct Dart { u32 type; float wide; Rgb colour; };
constexpr Dart DARTS_LOOK[] = {{18, 99, {0x40, 0xFF, 0x40}}, {63, 157.5f, {0x40, 0xFF, 0x40}}, {22, 54, {0xFF, 0x60, 0x20}}, {41, 67.5f, {0xFF, 0xE0, 0x30}}};

// A streak with a white heart, widest near its front: kites with round shoulders, one in the other
void add_dart(Shapes& shapes, const Dart& dart, V3 back, V3 front) {
    constexpr int SIDES = 16;
    constexpr float HEAVIEST = .82f;               // of its length, from the back: where it is widest
    constexpr float FRONT_SHOULDER = 1, BACK_SHOULDER = 1.7f;
    constexpr struct { float far_, lit; } RINGS[] = {{0, .9f}, {.30f, .9f}, {.55f, .62f}, {.80f, .24f}, {1.10f, 0}};
    const V3 length = front - back;
    if (len(length) < 1) return;
    const V3 side = effect_shapes::unit(cross(length, shapes.watcher.eye - back)) * dart.wide, middle = back + length * HEAVIEST;
    const auto corner = [&](int turn, float far_) {
        const float angle = (float)turn * effect_shapes::TAU / SIDES, along = std::cos(angle), across = std::sin(angle);
        const float shoulder = std::pow(std::fabs(across), along > 0 ? FRONT_SHOULDER : BACK_SHOULDER);
        return middle + length * ((along > 0 ? 1 - HEAVIEST : HEAVIEST) * along * far_) + side * (std::copysign(shoulder, across) * far_);
    };
    shapes.begin(Blend::ADDED);
    for (size_t ring = 0; ring + 1 < std::size(RINGS); ring++) {
        const float from = RINGS[ring].far_, to = RINGS[ring + 1].far_;
        const Rgb in = ring ? effect_shapes::bright(dart.colour, RINGS[ring].lit) : Rgb{255, 255, 255}, out = effect_shapes::bright(dart.colour, RINGS[ring + 1].lit);
        for (int turn = 0; turn < SIDES; turn++) {
            shapes.add(corner(turn, from), in, corner(turn, to), out, corner(turn + 1, to), out);
            if (ring) shapes.add(corner(turn, from), in, corner(turn + 1, to), out, corner(turn + 1, from), in);
        }
    }
}

// A thin dark red line from where the shot is to where it was, and there it is gone
void add_tracer(Shapes& shapes, V3 now, V3 before) {
    constexpr float HALF_WIDE = .9f, COVERS = .95f;   // in lines of a picture of 240
    const Rgb red = effect_shapes::hex(0xb01408);
    if (len(before - now) < 1) return;
    const V3 side = effect_shapes::unit(cross(before - now, shapes.watcher.eye - now)) * shapes.watcher.lines(now, HALF_WIDE);
    for (const float edge : {-1.f, 1.f})
        shapes.add_soft({{now, effect_shapes::layer(red, COVERS)}, {now + side * edge, effect_shapes::layer(red, 0)}, {before, effect_shapes::layer(red, 0)}});
}

void add_line(u32 the_shot, const Watcher& watcher, Drawing& drawing) {
    const LineOfLight line = line_of_shot(the_shot);
    if (line.kind == LineOfLight::NONE) return;
    Shapes shapes(watcher);
    if (line.kind == LineOfLight::TRACER) add_tracer(shapes, above(line.from), above(line.to));
    else {
        const u32 type = shots::known_as(shot::type(the_shot), ShotAspect::DRAWN_AS);
        const auto look = std::find_if(std::begin(DARTS_LOOK), std::end(DARTS_LOOK), [&](const Dart& dart) { return dart.type == type; });
        if (look != std::end(DARTS_LOOK)) add_dart(shapes, *look, above(line.from), above(line.to));
    }
    const float middle[3] = {(float)line.from.x, (float)line.from.y, (float)line.from.z};
    u32 part = 0;
    for (Triangles& triangles : shapes.all) drawing.see_through({the_shot, part++}, middle, std::move(triangles));
}

} // namespace

std::vector<PlacedPart> parts_of_shot(u32 the_shot) {
    if (is_dart(the_shot)) return {};
    const Place place = place_turned(shot::turned.at(the_shot, 0), vector_at(shot::place.at(the_shot, 0)));
    const u32 its_type = shot::type(the_shot);
    Dress dress;
    dress.rows_on = its_type ? shot_type::palettes_on(its_type) : 0;
    return parts_at_rest(the_shot, mesh_of(the_shot), place, dress);
}

LineOfLight line_of_shot(u32 the_shot) {
    constexpr s32 DART_SHARE = 16;                 // of a step's way, so much to each side
    const Vector place = vector_at(shot::place.at(the_shot, 0));
    if (is_dart(the_shot)) {
        const Vector heading = vector_at(shot::heading.at(the_shot, 0));
        const Vector half = {heading.x / DART_SHARE, heading.y / DART_SHARE, heading.z / DART_SHARE};
        return {LineOfLight::DART, {place.x - half.x, place.y - half.y, place.z - half.z}, {place.x + half.x, place.y + half.y, place.z + half.z}};
    }
    if (mesh_of(the_shot)) return {LineOfLight::NONE, place, place};
    return {LineOfLight::TRACER, place, vector_at(shot::last_place.at(the_shot, 0))};
}

void add_shots(const Scene& scene, Drawing& drawing) {
    const Watcher watcher(scene.camera);
    for (const Thing& thing : scene.things) {
        if (thing.kind != KIND_SHOT || thing.is_only_shadow) continue;
        if (is_mine(thing.at)) {
            add_mine(thing.at, drawing);
            continue;
        }
        // the port's solids stand for the shots they are named after, unless the battle's set of weapons brings its own
        const std::vector<PlacedPart> parts = parts_of_shot(thing.at);
        const int fired_by = (int)shot::weapon(thing.at);
        const bool is_of_set = std::any_of(parts.begin(), parts.end(), [&](const PlacedPart& part) { return port_model_of(part, fired_by).is_of_set; });
        if (const int model = is_of_set ? PortModel::NONE : model_from_hand(thing.at); model != PortModel::NONE) {
            add_from_hand(thing.at, model, drawing);
            continue;
        }
        const Solid* const solid = is_of_set ? nullptr : solid_of(thing.at);
        if (solid) add_solid(thing.at, *solid, drawing);
        else for (const PlacedPart& part : parts) add_part(part, fired_by, drawing, painted_for(thing.at));
        add_line(thing.at, watcher, drawing);
    }
}

} // namespace scene
