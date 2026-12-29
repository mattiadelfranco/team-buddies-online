// types_models.cpp - the rewrite, family OURS_TYPES: what a type of vehicle learns from its model, once that is read: where
// its seats are, which parts of it are tracks, wheels and a gun, and how large it is. The model says it by the names of its
// parts: "hole_1" is the first seat, "track_2" the second track. Where its wheels touch the ground no model says: a table
// does, by the vehicle's number.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory.
#include "types.h"
#include "models.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace types {
using shots::Vector;
namespace {

const u32 MODEL_PLACES_AT = ra(0x800C0A6Cu);       // -> for each number of a vehicle its place in MODELS, s16
const u32 MODELS = ra(0x800BE0E4u);                // -> the models of the battle
const u32 PROPELLER_PICTURE = ra(0x8011A3B8u), FLAT_PROPELLER_PICTURE = ra(0x8011A3B0u);

const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);  // (its name, 1) -> it, 0 it is not loaded
const u32 ROUTINE_PALETTE = ra(0x800413A4u);       // (a picture) -> its colours
const u32 NAME_OF_PROPELLER = ra(0x800C69ACu), NAME_OF_FLAT_PROPELLER = ra(0x800C69B4u);   // "PROP1" and "PROP2"

// ---------------------------------------------------------------- the parts
// How far something goes to each side
struct Extent {
    Vector low{32767, 32767, 32767}, high{-32768, -32768, -32768};

    void take_in(const Vector& lowest, const Vector& highest) {
        low = {std::min(low.x, lowest.x), std::min(low.y, lowest.y), std::min(low.z, lowest.z)};
        high = {std::max(high.x, highest.x), std::max(high.y, highest.y), std::max(high.z, highest.z)};
    }
    // Some parts were drawn lying on their side
    void take_in(u32 part) {
        const Vector foot = shots::get(mesh_part::low_corner, part), top = shots::get(mesh_part::high_corner, part);
        if (mesh_part::half_50(part)) take_in({foot.x, top.y, foot.z}, {top.x, foot.y, top.z});
        else take_in({foot.z, -foot.x, foot.y}, {top.z, -top.x, top.y});
    }
    Vector size() const { return {std::abs(high.x - low.x), std::abs(high.y - low.y), std::abs(high.z - low.z)}; }
    Vector middle() const { return {(low.x + high.x) >> 1, (low.y + high.y) >> 1, (low.z + high.z) >> 1}; }
};

std::string name_of(u32 part) {
    std::string name;
    for (u32 at = part + mesh_part::NAME; at < part + mesh_part::SIZE && mem_read8(at); at++) name += (char)mem_read8(at);
    return name;
}
bool begins(const std::string& name, const char* with) { return name.compare(0, strlen(with), with) == 0; }
// the number after "hole_", "track_" ... from 1 on: as a place in a row, from 0 on
u32 place_in_name(const std::string& name) { return (u32)atoi(name.c_str() + name.find('_') + 1) - 1; }

// Where a part is, with the two bytes after it. Half by half: a type has the place of its gun at an odd half
void copy_position(u32 to, u32 part) {
    constexpr u32 BYTES = 8;
    const u32 from = mesh_part::middle.at(part, 0);
    for (u32 at = 0; at < BYTES; at += 2) mem_write16(to + at, mem_read16(from + at));
}

// What is looked for in a model besides what goes into the type
struct Found {
    Extent body, gun;
    std::vector<u32> muzzles, second_muzzles;      // the parts that are the ends of its guns' barrels
    u32 seats = 0;
};

void set_seat(u32 type, u32 seat, u32 part) {
    constexpr s32 LOWER = 200;                     // who sits there does, than the part is
    const u32 at = vehicle_type::seat_at(type, seat);
    copy_position(at, part);
    mem_write16(at + 2, (u16)(mem_read16(at + 2) + LOWER));
}

constexpr u32 THE_BOSS = 81;                       // its gun is its neck

void look_at_part(u32 type, u32 number, u32 part, u32 place, Found& found) {
    const std::string name = name_of(part);
    if (begins(name, "hole_1_T")) vehicle_type::gunner_seat.set(type, 0);
    else if (begins(name, "hole_2_T")) vehicle_type::gunner_seat.set(type, 1);
    if (begins(name, "hole")) {
        set_seat(type, place_in_name(name), part);
        found.seats++;
    } else if (begins(name, "track")) {
        const u32 track = place_in_name(name);
        vehicle_type::track_parts.set(type, track, (s16)place);
        vehicle_type::track_pictures.set(type, track, mesh_part::picture_begins(part));
        found.body.take_in(part);
    } else if (begins(name, "wheel")) {
        vehicle_type::wheel_parts.set(type, place_in_name(name), (s16)place);
        found.body.take_in(part);
    } else if (begins(name, "turret") || begins(name, "cannon") || (begins(name, "neck") && number == THE_BOSS)) {
        vehicle_type::gun_part.set(type, (s16)place);
        copy_position(type + vehicle_type::GUN_AT, part);
        found.gun.take_in(part);
    } else if (begins(name, "handles")) {
        vehicle_type::handles_part.set(type, (s16)place);
        found.body.take_in(part);
    } else if (begins(name, "exit_p")) found.muzzles.push_back(part);
    else if (begins(name, "exit_s")) found.second_muzzles.push_back(part);
}

// From here on the ends of its barrels are where they are from where the gun is fixed, which turns with them
void put_on_gun(u32 type, const std::vector<u32>& muzzles) {
    const Vector gun = shots::vector_at(type + vehicle_type::GUN_AT);
    for (const u32 part : muzzles) {
        const Vector at = shots::get(mesh_part::middle, part);
        shots::set(mesh_part::middle, part, {at.x - gun.x, at.y - gun.y, at.z - gun.z});
    }
}

void set_guns(u32 type, u32 like, const Found& found) {
    constexpr u32 SECOND_GUN_TURNS[] = {13, 48, 51, 52, 56, 58, 59, 65, 66, 67, 80, 81};
    const bool turns = vehicle_type::gun_part(type) >= 0, second_turns = is_in(SECOND_GUN_TURNS, like);
    vehicle_type::weapon_turns.set(type, turns);
    vehicle_type::second_weapon_turns.set(type, second_turns);
    if (turns) put_on_gun(type, found.muzzles);
    if (second_turns) put_on_gun(type, found.second_muzzles);
}

// ---------------------------------------------------------------- its shape, and the circle it turns in
void set_shape(u32 type, const Found& found) {
    shots::set(vehicle_type::box, type, found.body.size());
    shots::set(vehicle_type::box_middle, type, found.body.middle());
    const Vector gun = found.gun.size();
    shots::set(vehicle_type::gun_box, type, {gun.y, gun.y, gun.z});   // its width is not taken: the game reads the height twice
    shots::set(vehicle_type::gun_middle, type, found.gun.middle());
}

void set_turn_radius(u32 type) {
    constexpr s32 LENGTH = 500;                    // of any vehicle, between its front wheels and those at the back
    const s32 steering = vehicle_type::most_steering(type);
    vehicle_type::half_172.set(type, LENGTH);
    vehicle_type::turn_radius.set(type, steering ? (s16)(shots::cosine(steering) * LENGTH / shots::sine(steering)) : 0);
}

// ---------------------------------------------------------------- where its wheels touch the ground
struct Wheel { s16 x, z; u16 marks; };
using Wheels = std::vector<Wheel>;

// a wheel at each corner and one in the middle, so far from it
Wheels at_corners(s16 front_x, s16 front_z, s16 back_x, s16 back_z) {
    using namespace vehicle_type;
    return {{(s16)-front_x, front_z, IN_FRONT | ON_ONE_SIDE}, {front_x, front_z, IN_FRONT | ON_OTHER_SIDE},
            {(s16)-back_x, back_z, AT_BACK | ON_ONE_SIDE}, {back_x, back_z, AT_BACK | ON_OTHER_SIDE}, {0, 0, 0}};
}
Wheels at_corners(s16 x, s16 z) { return at_corners(x, z, x, (s16)-z); }
Wheels one_behind_the_other(s16 front_z) { return {{0, front_z, vehicle_type::IN_FRONT}, {0, -250, vehicle_type::AT_BACK}}; }

Wheels wheels_of(u32 number) {
    if (number == 1) return one_behind_the_other(180);
    if (is_in({2u, 15u, 24u}, number)) return one_behind_the_other(250);
    if (is_in({0u, 3u, 6u, 11u, 17u, 18u, 80u}, number) || (number >= 46 && number <= 54)) return at_corners(320, 290);
    if (number == 14 || number == 16) return at_corners(180, 250);
    if (number == 26) return at_corners(240, 290);
    if (number == 9 || number == 75) return at_corners(100, 400, 300, -290);
    const bool none = (number >= 30 && number <= 45) || number == 79 || number == 82;   // it floats, or stays where it is
    return none ? Wheels{} : at_corners(340, 290);
}

void set_wheels(u32 type, u32 number) {
    const Wheels wheels = wheels_of(number);
    vehicle_type::wheels.set(type, (u16)wheels.size());
    for (u32 i = 0; i < wheels.size(); i++) {
        const u32 at = vehicle_type::wheel_at(type, i);
        shots::write_vector(at, {wheels[i].x, 0, wheels[i].z});
        mem_write16(at + 6, wheels[i].marks);
    }
}

// ---------------------------------------------------------------- all of it
// The part that is the vehicle's body: the first one with something to draw. The ROCKET's model begins with its seat, which
// is only a place: its corners are still at the ends of what 16 bits hold. The game's own took that one all the same, and who
// touched the rocket was looked a place for beside it without end.
u32 body_part(u32 its_mesh) {
    constexpr s32 NOWHERE = 32767;
    const auto is_drawn = [](u32 part) { return std::abs(mesh_part::low_corner(part, 0)) < NOWHERE; };
    const u32 first = mesh::parts(its_mesh), count = (u32)mesh::part_count(its_mesh);
    for (u32 place = 0; place < count; place++)
        if (const u32 part = first + place * mesh_part::SIZE; is_drawn(part)) return part;
    return first;
}

void learn_from_model(u32 type, u32 number, u32 its_mesh) {
    Found found;
    const s32 count = mesh::part_count(its_mesh);
    vehicle_type::gunner_seat.set(type, -1);
    found.body.take_in(body_part(its_mesh));
    for (s32 place = 0; place < count; place++) look_at_part(type, number, mesh::parts(its_mesh) + (u32)place * mesh_part::SIZE, (u32)place, found);
    vehicle_type::half_120.set(type, 0);
    vehicle_type::seats.set(type, (u16)found.seats);
    if (vehicle_type::gunner_seat(type) < 0) vehicle_type::gunner_seat.set(type, 0);
    set_guns(type, vehicle_like(number), found);
    set_turn_radius(type);
    set_shape(type, found);
    set_wheels(type, vehicle_type::number(type));
}

void load_propeller(CPU* c, u32 name, u32 to) {
    if (const u32 picture = call_game(c, ROUTINE_FIND_PICTURE, name, 1)) models::set_picture_place(to, picture, call_game(c, ROUTINE_PALETTE, picture));
}

} // namespace

void finish_vehicles() {
    for (u32 number = 0; number < vehicle_count(); number++) {
        const u32 type = vehicle_type_of(number);
        if (!type || !vehicle_type::model(type)) continue;
        const s32 place = (s16)mem_read16(mem_read32(MODEL_PLACES_AT) + 2 * number);
        const u32 its_model = mem_read32(MODELS + 4 * (u32)place);
        if (its_model && mesh::part_count(model::mesh(its_model))) learn_from_model(type, number, model::mesh(its_model));
    }
}

// GAME 800F6870 (): the pictures of a propeller that turns, from ahead and from above
void find_propellers(CPU* c) {
    load_propeller(c, NAME_OF_PROPELLER, PROPELLER_PICTURE);
    load_propeller(c, NAME_OF_FLAT_PROPELLER, FLAT_PROPELLER_PICTURE);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/types.inc)
void finish_vehicles(CPU*) { finish_vehicles(); }     // GAME 800F5D78

} // namespace types
