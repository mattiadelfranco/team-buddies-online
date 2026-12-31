// turret_kit.cpp - a turret built from crates is carried and placed by hand (turret_kit.h).
// A pile whose recipe gives a turret (a custom level's "crates"; none of the game's own recipes does) would leave it
// standing on the pad. Built by a player it comes out packed instead: the kit, a crate already in the hands of the Buddy who
// broke the pile (hands that hold something break no pile). The game's own controls carry it, put it down and lift it, and it
// stacks with no other crate. Broken anywhere, by anyone, it is the turret. The computer's Buddies build theirs in place, but
// take a kit they find as any crate: broken on their pad, it is theirs. With no room for one more crate the turret stands on
// the pad.
// Where a turret stands: on the ground, clear of crates, vehicles and the map's own things (free_place). The
// computer's go around the pad, never on it, so the pad stays free for its next piles.
// A turret from a crate fights for the team that broke the crate: the game gives a team only to the ones placed on the
// map, and one without shoots at everybody, its builder first.
// The kit is a crate of the game's list; its flags say what is in it (crate::HAS_TURRET).
#include "turret_kit.h"
#include "game/battle/crates/crates.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/scenery.h"
#include "game/battle/memory/lists.h"
#include "game/battle/memory/pad_table.h"
#include "game/battle/memory/places_routines.h"
#include "vehicles.h"
#include <cstdlib>
#include <initializer_list>

namespace turret_kits {
namespace {

using shots::Vector;

constexpr s32 HALF_A_TURRET = 131;              // of its width

// ---------------------------------------------------------------- the kit
// In the hands of who built it. false: they are not free, or there is no room for one more crate
bool make_kit(CPU* c, u32 pile_kind, u32 who) {
    if (unit::carries(who) || unit::vehicle(who)) return false;
    const u32 place = crates::take_place(c);
    if (!place) return false;
    const u32 kit = crates::begin(c, place, true);
    crate::flags.set(kit, crate::HAS_TURRET | (pile_kind + 1) << crate::BLACK_GIVES_SHIFT);
    unit::carries.set(who, kit);                // from here on as the game gives a new Buddy its crate
    crates::picked_up(c, kit, who);
    lists::start_to_watch(who, kit);
    return true;
}

// ---------------------------------------------------------------- what is in the way of a turret
s32 distance(s32 a, s32 b) { return std::abs(a - b); }

// Would a turret at x, z stand in it? A thing that is no box is as wide as its radius says
bool is_touched_by(u32 one, s32 x, s32 z) {
    const u32 its_body = one + thing::BODY;
    const bool is_box = body::shape(its_body) == body::BOX;
    const s32 half_width = is_box ? body::box_width(its_body) / 2 : body::radius(its_body);
    const s32 half_depth = is_box ? body::box_depth(its_body) / 2 : body::radius(its_body);
    return distance(thing::x(one), x) < HALF_A_TURRET + half_width && distance(thing::z(one), z) < HALF_A_TURRET + half_depth;
}

bool lies_there(u32 a_crate) { return crate::sides(a_crate) != crate::NO_CRATE && !(crate::state(a_crate) & crate::CARRIED); }

// No crate but the one that is opened, no vehicle and nothing of the scenery
bool is_clear(u32 opened, s32 x, s32 z) {
    bool clear = true;
    const auto look_at = [&](u32 one) { clear = clear && !is_touched_by(one, x, z); };
    for (u32 i = 0; i < CRATE_COUNT; i++) {
        const u32 one = CRATE_UNITS + i * crate::SIZE;
        if (one != opened && lies_there(one)) look_at(one);
    }
    vehicles_ours::each(look_at);
    scenery_ours::for_each(look_at);
    return clear;
}

s32 middle_x(u32 a_pad) { return pad::x(a_pad) + pad::width(a_pad) / 2; }
s32 middle_z(u32 a_pad) { return pad::z(a_pad) + pad::depth(a_pad) / 2; }

bool is_on_pad(u32 a_pad, s32 x, s32 z) {
    return distance(middle_x(a_pad), x) < pad::width(a_pad) / 2 + HALF_A_TURRET &&
           distance(middle_z(a_pad), z) < pad::depth(a_pad) / 2 + HALF_A_TURRET;
}

bool is_on_a_pad(s32 x, s32 z) {
    for (u32 i = 0; i < pads_in_battle(); i++)
        if (is_on_pad(pad_at(i), x, z)) return true;
    return false;
}

// Ground or water where a unit can go
bool is_plain(s32 x, s32 z) {
    constexpr u32 PLAIN_KINDS = 3;              // the first ones
    const s32 half_x = (s32)MAP_HX, half_z = (s32)MAP_HZ;
    const bool is_on_map = x >= -half_x && x < half_x && z >= -half_z && z < half_z;
    return is_on_map && terrain::kind_at({x, 0, z}) < PLAIN_KINDS;
}

bool are_corners_plain(s32 x, s32 z) {
    return is_plain(x - HALF_A_TURRET, z - HALF_A_TURRET) && is_plain(x + HALF_A_TURRET, z - HALF_A_TURRET) &&
           is_plain(x - HALF_A_TURRET, z + HALF_A_TURRET) && is_plain(x + HALF_A_TURRET, z + HALF_A_TURRET);
}

// All the way from x, z to a place so far from there
bool is_way_plain(s32 x, s32 z, s32 far_x, s32 far_z) {
    constexpr s32 LOOKS = 16;
    for (s32 i = 1; i <= LOOKS; i++)
        if (!is_plain(x + far_x * i / LOOKS, z + far_z * i / LOOKS)) return false;
    return true;
}

// ---------------------------------------------------------------- where it stands
Vector on_ground(s32 x, s32 z) { return {x, terrain::height_at(x, z), z}; }

// The first good place of eight around x, z. None lies straight or at 45 degrees from there, where the ways to a base run.
// Good: plain ground all the way from x, z, about as high, clear and on no pad
std::optional<Vector> place_around(u32 opened, s32 x, s32 z, s32 step) {
    constexpr s32 MOST_UP_OR_DOWN = 128;
    constexpr struct { s32 x, z; } STEPS_AWAY[] = {{5, 2}, {-5, 2}, {-2, -5}, {2, 5}, {5, -2}, {-2, 5}, {-5, -2}, {2, -5}};
    const s32 height = terrain::height_at(x, z);
    for (const auto& steps : STEPS_AWAY) {
        const s32 far_x = steps.x * step, far_z = steps.z * step, there_x = x + far_x, there_z = z + far_z;
        const bool is_free = is_way_plain(x, z, far_x, far_z) && are_corners_plain(there_x, there_z) &&
                             !is_on_a_pad(there_x, there_z) && is_clear(opened, there_x, there_z);
        if (!is_free) continue;
        const Vector place = on_ground(there_x, there_z);
        if (distance(place.y, height) <= MOST_UP_OR_DOWN) return place;
    }
    return std::nullopt;
}

std::optional<Vector> place_around(u32 opened, s32 x, s32 z, std::initializer_list<s32> steps) {
    for (const s32 step : steps)
        if (const std::optional<Vector> place = place_around(opened, x, z, step)) return place;
    return std::nullopt;
}

u32 turrets_of(u32 team_number) {
    u32 count = 0;
    vehicles_ours::each([&](u32 one) {
        if (vehicle_type::species(vehicle::type(one)) == vehicle::TURRET && (u16)turret::team(one) == team_number) count++;
    });
    return count;
}

} // namespace

bool is_turret(u32 a_toy) {
    constexpr u32 FIRST_TURRET = 30, LAST_TURRET = 45;       // of the vehicles
    return a_toy && toy::kind(a_toy) == toy::VEHICLE && toy::number(a_toy) >= FIRST_TURRET && toy::number(a_toy) <= LAST_TURRET;
}

// Enough to guard a base, and four teams leave room for the other vehicles
bool has_room(u32 a_team) {
    constexpr u32 MOST_OF_A_TEAM = 3;
    return turrets_of(team::number(a_team)) < MOST_OF_A_TEAM;
}

bool is_kit(u32 a_crate) { return (crate::flags(a_crate) & crate::HAS_TURRET) != 0; }

void open_as_black(u32 a_kit) { crate::flags.set(a_kit, crate::flags(a_kit) | crate::BLACK); }

u32 pile_of(u32 a_kit) { return ((crate::flags(a_kit) & crate::BLACK_GIVES) >> crate::BLACK_GIVES_SHIFT) - 1; }

bool pack(CPU* c, u32 a_crate, u32 pile_kind, u32 who) {
    if (!who || unit::control(who) != unit::BY_PLAYER || crate::flags(a_crate) & crate::BLACK) return false;
    return make_kit(c, pile_kind, who);
}

std::optional<Vector> free_place(u32 a_crate, u32 who) {
    const s32 x = crate::x(a_crate), z = crate::z(a_crate);
    if (who && unit::control(who) != unit::BY_PLAYER) {
        if (!has_room(unit::team(who))) return std::nullopt;
        const u32 its_pad = team::pad(unit::team(who));
        if (its_pad && is_on_pad(its_pad, x, z)) return place_around(a_crate, middle_x(its_pad), middle_z(its_pad), {256, 352});
    }
    if (is_clear(a_crate, x, z)) return on_ground(x, z);
    const std::optional<Vector> place = place_around(a_crate, x, z, {80, 128, 176});
    return place ? *place : shots::vector_at(a_crate + crate::POSITION);     // nowhere: up where the crate was
}

void fights_for(u32 a_vehicle, u32 who) {
    if (!a_vehicle || !who || vehicle_type::species(vehicle::type(a_vehicle)) != vehicle::TURRET) return;
    turret::team.set(a_vehicle, (s16)team::number(unit::team(who)));
}

} // namespace turret_kits

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void turret_team(CPU* c) { turret_kits::fights_for(c->r[2], c->r[18]); }     // inside ENG 80073640: the vehicle, who opened the crate
