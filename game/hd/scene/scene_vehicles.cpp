// scene_vehicles.cpp - what is drawn of vehicles and turrets (scene_vehicles.h), as the game's own drawing has it (ENG 80099F04 and
// what that calls for each species: 8009D848, 8009D3D8, 8009E7E0; the propeller 8009C3B8, who rides a walker 8009D700).
//
// A vehicle's model is a row of parts that stand where they are at rest. Some of them turn or fold for themselves: which ones,
// its type says; how far, its record. A walker and the boss have legs: there each part has a frame of its own in the record.
#include "scene_vehicles.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"
#include "game/battle/camera/view_camera.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace scene {
namespace {

constexpr double ONE = 4096;                     // the game's matrices count in this,
constexpr double TURN = 4096;                    // and so do its angles, to a whole turn
constexpr u32 AXES = 3, MOVE = 3;
const u32 COLOUR_TABLES = ra(0x8004A690u);        // colour_table
const u32 BATTLE_TIME = ra(0x800C0490u);          // how long the battle has lasted, in thousandths of a second

Place turned_by(double angle, u32 from_axis, u32 to_axis) {
    const double radians = angle * 2 * 3.14159265358979323846 / TURN;
    Place turn = place_at({0, 0, 0});
    turn.m[from_axis][from_axis] = turn.m[to_axis][to_axis] = std::cos(radians);
    turn.m[from_axis][to_axis] = -std::sin(radians);
    turn.m[to_axis][from_axis] = std::sin(radians);
    return turn;
}
Place turned_sideways(double angle) { return turned_by(angle, 2, 0); }    // around the axis that points up
Place turned_up(double angle) { return turned_by(angle, 1, 2); }          // around the one across
Place turned_over(double angle) { return turned_by(angle, 0, 1); }        // around the one lengthwise

// A part turns around where it is fixed, which stays
Place turned_where_it_is(const Place& turn, const Place& part) {
    Place turned = part;
    for (u32 row = 0; row < AXES; row++) {
        for (u32 column = 0; column < AXES; column++) {
            turned.m[row][column] = 0;
            for (u32 k = 0; k < AXES; k++) turned.m[row][column] += turn.m[row][k] * part.m[k][column];
        }
    }
    return turned;
}

Direction direction(const Fields<s16>& way, u32 record) { return {(double)way(record, 0), (double)way(record, 1), (double)way(record, 2)}; }

// Where the whole vehicle is. It shakes before it blows up
Place place_of(u32 one) {
    return moved(place_turned(thing::turned.at(one, 0), shots::vector_at(one + thing::POSITION)), direction(vehicle::shaken, one));
}

bool is_one_of(u32 part, const Fields<s16>& parts, u32 type, std::initializer_list<u32> which) {
    for (const u32 number : which)
        if ((s32)part == parts(type, number)) return true;
    return false;
}

// ---------------------------------------------------------------- the parts that move for themselves
// The species whose model is a ship with two pairs of flaps, each a mirror of the other: the second of each pair is only there
// with someone on board
constexpr u32 FLAPPING = 12;
enum FlapPart : u32 { LEFT_FLAP = 2, LEFT_FLAP_MANNED = 3, RIGHT_FLAP = 4, RIGHT_FLAP_MANNED = 5 };

// How far a part is turned from how it is at rest, 0 not
s32 own_turn(u32 one, u32 part) {
    const u32 type = vehicle::type(one);
    const s32 heading = (s16)thing::heading(one), steered = (s16)vehicle::front_turned(one);
    switch (vehicle::species(one)) {
    case FLAPPING:
        if (part == LEFT_FLAP || part == LEFT_FLAP_MANNED) return heading;
        if (part == RIGHT_FLAP || part == RIGHT_FLAP_MANNED) return -heading;
        return 0;
    case vehicle::TURRET:
        if (part == 0) return -heading;          // its foot stays as it was put there; all else turns with it
        break;
    case vehicle::TWO_WHEELS:
        if (is_one_of(part, vehicle_type::wheel_parts, type, {0}) || (s32)part == vehicle_type::handles_part(type)) return steered;
        break;
    case vehicle::FOUR_WHEELS:
        if (is_one_of(part, vehicle_type::wheel_parts, type, {0, 1})) return steered;
        break;
    }
    return (s32)part == vehicle_type::gun_part(type) ? (s16)vehicle::weapon_facing(one) : 0;
}

bool turns_upwards(u32 one, u32 part) {
    const u32 species = vehicle::species(one);
    return species == FLAPPING || (species == vehicle::TURRET && (s32)part == vehicle_type::gun_part(vehicle::type(one)));
}

// The wheels of one that flies grow out of it and shrink into it
bool is_wheel_of_flier(u32 one, u32 part) {
    const u32 species = vehicle::species(one);
    return (species == vehicle::PLANE || species == vehicle::HELICOPTER) &&
           is_one_of(part, vehicle_type::wheel_parts, vehicle::type(one), {0, 1, 2});
}

Place place_in_vehicle(u32 one, u32 part, u32 record) {
    Place place = place_of_bone(record + mesh_part::AT_REST);
    if (is_wheel_of_flier(one, part) && vehicle::wheels_out(one) < ONE) {
        const double size = vehicle::wheels_out(one) / ONE;
        place = turned_where_it_is({{{size, 0, 0, 0}, {0, size, 0, 0}, {0, 0, size, 0}}}, place);
    }
    if (const s32 angle = own_turn(one, part))
        place = turned_where_it_is(turns_upwards(one, part) ? turned_up(angle) : turned_sideways(angle), place);
    if ((s32)part == vehicle_type::gun_part(vehicle::type(one))) place = moved(place, direction(vehicle::recoil, one));
    return place;
}

// The picture of a track runs with it, round and round over the same few dots
u8 track_picture_x(u32 one, u32 track) {
    constexpr s32 SLOWER = 20;                   // the track's own count goes so much faster
    constexpr s32 DOTS = 8;
    const s32 run = tracked::at(one, track) / SLOWER;
    return (u8)(vehicle_type::track_pictures(vehicle::type(one), track) + (DOTS - 1 - (run & (DOTS - 1))));
}

// ---------------------------------------------------------------- how it looks
bool is_hiding(u32 one) {
    constexpr u16 ALL_BUT_GONE = 118;            // steps unseen
    return (vehicle::effect_flags(one) & unit::OUT_OF_SIGHT) || vehicle::unseen_steps(one) >= ALL_BUT_GONE;
}

// The disc that the blades of this one's propeller make is a part of its model
bool is_disc_of_blades(u32 one, u32 part) {
    constexpr u32 MICROLITE = 10, DISC = 5;
    return vehicle::number(one) == MICROLITE && part == DISC;
}

// ---------------------------------------------------------------- the species
struct Drawn {                                   // a vehicle, and what is gathered of it
    u32 one, its_mesh;
    Place place;
    std::vector<PlacedPart> parts;

    explicit Drawn(u32 a_vehicle)
        : one(a_vehicle), its_mesh(model::mesh_at(figure::model(vehicle::model(a_vehicle)), 0)), place(place_of(a_vehicle)) {}
    u32 count() const { return (u32)mesh::part_count(its_mesh); }
    u32 record(u32 part) const { return mesh::parts(its_mesh) + mesh_part::SIZE * part; }
    // A flash colours a part once: of one that is drawn more than once, only the first. What it colours is not seen through
    PlacedPart& add(u32 part, const Place& in_vehicle, bool is_see_through, s32 palettes_on = 0) {
        const bool is_first = std::none_of(parts.begin(), parts.end(), [&](const PlacedPart& other) { return other.who.part == part; });
        const u32 flash = is_first ? thing::flash(one) : 0;
        parts.push_back(placed_part({one, part}, record(part), place * in_vehicle, {palettes_on, flash}));
        if (is_see_through && !flash) parts.back().look.is_see_through = true;
        return parts.back();
    }
};

void add_most_species(Drawn& drawn) {
    const u32 one = drawn.one, species = vehicle::species(one);
    const bool hides = is_hiding(one);
    for (u32 part = 0; part < drawn.count(); part++) {
        if (species == FLAPPING && !vehicle::driver(one) && (part == LEFT_FLAP_MANNED || part == RIGHT_FLAP_MANNED)) continue;
        PlacedPart& added = drawn.add(part, place_in_vehicle(one, part, drawn.record(part)), hides || is_disc_of_blades(one, part), (s16)thing::colour(one));
        for (u32 track = 0; species == vehicle::TRACKS && track < vehicle_type::track_parts.count; track++)
            if ((s32)part == vehicle_type::track_parts(vehicle::type(one), track)) added.look.picture_x = track_picture_x(one, track);
    }
}

// The head of who rides a walker comes out of its first part, looking the other way up from how that part's axes lie
void add_rider(Drawn& drawn) {
    constexpr double ABOVE = 100;
    const u32 rider = vehicle::driver(drawn.one);
    if (!rider) return;
    Place in_vehicle = place_of_bone(vehicle::leg_frame(drawn.one, 0));
    for (u32 row = 0; row < AXES; row++)
        for (const u32 column : {1u, 2u}) in_vehicle.m[row][column] *= -1;
    in_vehicle.m[2][MOVE] += ABOVE;
    constexpr u32 HEAD = 0, NO_FLASH = 0;        // a flash of its walker leaves it as it is
    const u32 head = mesh::parts(model::mesh_at(figure::model(thing::skeleton(rider)), 0)) + mesh_part::SIZE * HEAD;
    drawn.parts.push_back(placed_part({rider, HEAD}, head, drawn.place * in_vehicle, {(s16)thing::colour(rider), NO_FLASH}));
    // One who is colder than the place has a palette of its own, which the cold has changed
    constexpr s32 DEGREE = 64;
    if (thing::warmth(rider) < bodies::usual_temperature() * DEGREE)
        drawn.parts.back().look.picture_palette = colour_table::code(COLOUR_TABLES + colour_table::SIZE * unit::palette(rider));
}

void add_walker(Drawn& drawn) {
    constexpr u32 SMEAR = 9;                     // the part that shows where the legs have just been
    const u32 one = drawn.one;
    if (walker::foot_is_out(one))
        for (u32 steps_ago = walker::MOST_LAST_POSES; steps_ago-- > 0;)
            drawn.add(SMEAR, place_of_bone(walker::last_pose(one, steps_ago)), true);
    for (u32 part = 0; part < drawn.count(); part++) {
        const s32 getting_up = walker::getting_up(one);
        if (part == SMEAR && getting_up < 0) continue;
        drawn.add(part, place_of_bone(vehicle::leg_frame(one, part)), part == SMEAR && getting_up > 0);
    }
    add_rider(drawn);
}

// Its body is not there while it stands empty, until it begins to draw its crew in: then it is seen through for a while
void add_boss(Drawn& drawn) {
    constexpr u32 BODY = 0, UNSEEN_FOR = 400;    // milliseconds
    const u32 one = drawn.one;
    for (u32 part = 0; part < drawn.count(); part++) {
        const bool is_empty_body = part == BODY && !boss::has_crew(one);
        const u32 draws_for = boss::crew_waits(one) > 0 ? 0 : mem_read32(BATTLE_TIME) - boss::draws_since(one);
        if (is_empty_body && draws_for <= UNSEEN_FOR) continue;
        drawn.add(part, place_of_bone(one + boss::LEG_FRAMES + bone::SIZE * part), is_empty_body);
    }
}

} // namespace

std::vector<PlacedPart> parts_of_vehicle(u32 one) {
    Drawn drawn(one);
    switch (vehicle::species(one)) {
    case vehicle::WALKER: add_walker(drawn); break;
    case vehicle::BOSS: add_boss(drawn); break;
    default: add_most_species(drawn);
    }
    std::vector<PlacedPart>& parts = drawn.parts;
    parts.erase(std::remove_if(parts.begin(), parts.end(), [](const PlacedPart& part) { return !mem_read32(part.polygons); }), parts.end());
    return std::move(parts);
}

Propeller propeller_of(u32 one) {
    constexpr double SMALL = 300, LARGE = 600;   // a plane's and a helicopter's
    constexpr s16 FAST = 500;                    // how far it turns in a step
    const u32 species = vehicle::species(one), number = vehicle::number(one), type = vehicle::type(one);
    if (species == vehicle::WALKER || species == vehicle::BOSS) return {};
    bool has_one = false;
    for (const u32 with_propeller : {8u, 10u, 74u, 76u}) has_one |= number == with_propeller;
    if (!has_one) return {};
    Propeller propeller;
    propeller.vehicle = one;
    Direction middle = direction(vehicle_type::propeller, type);
    middle.x = 0;                                // whatever its type says: it is in the middle of its vehicle
    const s16 turned = (s16)vehicle::propeller_turned(one);
    const bool lies_flat = vehicle_type::propeller_lies(type) != 0;
    const double QUARTER = TURN / 4;
    const Place turn = lies_flat ? turned_sideways(turned) * turned_up(-QUARTER) : turned_over(turned);
    propeller.place = place_of(one) * moved(turn, middle);
    propeller.reach = lies_flat ? LARGE : SMALL;
    propeller.is_fast = vehicle::propeller_speed(one) >= FAST;
    return propeller;
}

VehicleShadow shadow_of_vehicle(u32 one, bool is_only_shadow) {
    constexpr double REACH = 250, FULL = 128;    // the game's colours count to this
    constexpr s32 DARKEST = 40, OF_HIDDEN = 12;
    constexpr s32 NEAR = 100, HIGH = 200;        // how high its underside is
    const u32 its_body = one + vehicle::BODY;
    const shots::Vector where = shots::vector_at(is_only_shadow ? one + thing::POSITION : its_body + body::POSITION);
    if (!is_only_shadow && vehicle::off_map(one)) return {};
    const s32 ground = view_ours::height_under(where);
    s32 darkness = OF_HIDDEN;
    if (!is_only_shadow) {
        const s32 height = ground - physics::bottom_of(its_body);
        if (height < 0) return {};
        darkness = DARKEST;
        if (height > HIGH) darkness -= (height - HIGH) / 64;
        else if (height < NEAR) darkness -= (NEAR - height) / 2;
        if (darkness < 0) return {};
    }
    return {true, (double)where.x, (double)ground, (double)where.z, REACH, darkness / FULL};
}

} // namespace scene
