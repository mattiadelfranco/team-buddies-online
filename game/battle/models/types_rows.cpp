// types_rows.cpp - the rewrite, family OURS_TYPES: a type of vehicle, of weapon or of shot from its row of numbers on the
// disc. A weapon set may put numbers of its own in the place of some (weapon_set.cpp, vehicle_set.cpp).
//
// A row says most of what a type is. The rest the game's authors wrote in the code, by the number of the vehicle, weapon
// or shot; here that stands in tables.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory.
#include "types.h"
#include "game/battle/vehicles/vehicle_set.h"
#include <algorithm>

namespace types {
namespace {

const u32 ROUTINE_FIND_TOY = ra(0x80074584u);      // (toy::kind, which of that kind) -> the toy, 0 none
const u32 ROUTINE_VOICE = ra(0x8003F408u);         // (a type of shot) -> shot_type::voice

// ---------------------------------------------------------------- vehicles
// Speeds are in 64ths in a row, angles in 4096ths
u16 of_64(u32 value) { return (u16)(value >> 6); }
u16 of_4096(u32 value) { return (u16)(value >> 12); }

struct Copied { const Field<u32>& from; const Field<s16>& to; };
struct CopiedWhole { const Field<u32>& from; const Field<u16>& to; };

void copy_numbers(u32 type, u32 row) {
    namespace r = vehicle_row;
    namespace t = vehicle_type;
    static const Copied SPEEDS[] = {
        {r::speed, t::speed}, {r::reverse_speed, t::reverse_speed}, {r::reverse_acceleration, t::reverse_acceleration},
        {r::acceleration, t::acceleration}, {r::slowing, t::slowing}, {r::hover_turning, t::hover_turning}};
    static const Copied ANGLES[] = {
        {r::steering, t::steering}, {r::steering_back, t::steering_back}, {r::hover_most_turn, t::hover_most_turn},
        {r::most_rolling, t::most_rolling}, {r::most_rolling_back, t::most_rolling_back},
        {r::most_pitching, t::most_pitching}, {r::most_pitching_back, t::most_pitching_back}};
    static const Copied AS_THEY_ARE[] = {
        {r::weapon, t::weapon}, {r::second_weapon, t::second_weapon}, {r::third_weapon, t::third_weapon},
        {r::most_steering, t::most_steering}, {r::roll, t::roll}, {r::pitch, t::pitch}, {r::turns_by_roll, t::turns_by_roll},
        {r::highest, t::highest}, {r::climb, t::climb}, {r::drag, t::drag}, {r::rolling, t::rolling},
        {r::rolling_back, t::rolling_back}, {r::pitching, t::pitching}, {r::pitching_back, t::pitching_back}};
    static const CopiedWhole ALWAYS_POSITIVE[] = {
        {r::life, t::life}, {r::friction, t::friction}, {r::burns_from, t::burns_from}, {r::ram_force, t::ram_force},
        {r::blast_radius, t::blast_radius}, {r::most_crates, t::most_crates}, {r::half_332, t::half_332}, {r::half_380, t::half_380}};
    for (const Copied& one : SPEEDS) one.to.set(type, (s16)of_64(one.from(row)));
    for (const Copied& one : ANGLES) one.to.set(type, (s16)of_4096(one.from(row)));
    for (const Copied& one : AS_THEY_ARE) one.to.set(type, (s16)one.from(row));
    for (const CopiedWhole& one : ALWAYS_POSITIVE) one.to.set(type, (u16)one.from(row));
    t::half_326.set(type, of_4096(r::half_326(row)));
    t::braking.set(type, (s16)of_64(0 - r::braking(row)));
    t::roll_sharply.set(type, (s16)of_4096(r::roll(row) * r::roll_sharply(row)));
    t::sneaks.set(type, r::sneaks(row));
}

// What follows from those numbers and the species
void work_out_turning(u32 type) {
    using namespace vehicle_type;
    constexpr s32 TRACKS_TURN = 1143;
    if (const s32 gain = acceleration(type)) track_turning.set(type, (s16)(steering(type) * TRACKS_TURN / gain));
    const bool stops_at_once = vehicle_type::species(type) == vehicle::WALKER || vehicle_type::species(type) == vehicle::BOSS;
    hover_turning_back.set(type, (s16)((stops_at_once ? 3 : 1) * hover_turning(type)));
}

void work_out_the_rest(u32 type) {
    using namespace vehicle_type;
    constexpr u16 STEP_OF_THE_GUN = 80;
    const bool floats = vehicle_type::species(type) == vehicle::HOVERCRAFT || vehicle_type::species(type) == vehicle::SAUCER;
    half_176.set(type, floats ? 6000 : 3000);
    turn_step.set(type, STEP_OF_THE_GUN);
    if (vehicle_type::species(type) == vehicle::PLANE) run_up.set(type, (s16)(speed(type) * speed(type) / acceleration(type) * 8));
}

// It has no part that moves until its model is read (types_models.cpp)
void clear_parts(u32 type) {
    constexpr s16 NONE = -1;
    for (u32 i = 0; i < vehicle_type::track_parts.count; i++) vehicle_type::track_parts.set(type, i, NONE);
    for (u32 i = 0; i < vehicle_type::wheel_parts.count; i++) vehicle_type::wheel_parts.set(type, i, NONE);
    vehicle_type::gun_part.set(type, NONE);
    vehicle_type::model.set(type, 0);
}

// ---- where who sits in a seat cannot look, where something of the vehicle is in the way (vehicle_type::SeatLook)
constexpr s32 ROUND = 4096, QUARTER = ROUND / 4, HALF = ROUND / 2, EIGHTH = ROUND / 8;
struct ClosedSeat {
    u32 vehicles[7];                               // 0: no more of them
    u32 seat;
    vehicle_type::SeatLook look;
};
const ClosedSeat CLOSED_SEATS[] = {
    {{6, 47}, 1, {EIGHTH, 3 * EIGHTH, 0}},
    {{22}, 1, {QUARTER, 5 * EIGHTH, 0}},
    {{60}, 0, {QUARTER, 5 * EIGHTH, 0}},
    {{60}, 1, {5 * EIGHTH, QUARTER, HALF}},
    {{14, 16}, 1, {7 * EIGHTH, EIGHTH, HALF}},
    {{13, 19, 63, 64, 65, 66, 67}, 0, {QUARTER, 3 * QUARTER, 0}},
    {{13, 19, 63, 64, 65, 66, 67}, 1, {5 * EIGHTH, EIGHTH, HALF}},
    {{13, 19, 63, 64, 65, 66, 67}, 2, {7 * EIGHTH, 3 * EIGHTH, HALF}},
    {{12, 70, 71, 72}, 0, {QUARTER, 3 * QUARTER, 0}},
    {{80}, 1, {7 * EIGHTH, EIGHTH, 0}},
};

void set_seat_looks(u32 type, u32 number) {
    const auto set = [&](u32 seat, const vehicle_type::SeatLook& look) {
        const u32 at = vehicle_type::seat_look_at(type, seat);
        mem_write16(at, (u16)look.closed_from);
        mem_write16(at + 2, (u16)look.closed_to);
        mem_write16(at + 4, (u16)look.rest);
    };
    for (u32 seat = 0; seat < vehicle_type::SEAT_LOOKS; seat++) set(seat, {0, 0, 0});
    for (const ClosedSeat& one : CLOSED_SEATS)
        if (number && is_in(one.vehicles, number)) set(one.seat, one.look);
}

// ---- how its engine sounds: how high and how loud as it stands, and at its fastest
struct Engine { s16 sound, slow_pitch, fast_pitch, slow_loudness, fast_loudness; };
struct EngineOf { u32 species, number; Engine engine; };
constexpr u32 ANY = ~0u;
const EngineOf ENGINES[] = {                       // the first that fits
    {vehicle::TRACKS, ANY, {11, 1024, 1300, 0, 2700}},
    {vehicle::FOUR_WHEELS, vehicle::FLINGS_CRATES, {17, 1024, 1200, 1024, 3000}},
    {vehicle::FOUR_WHEELS, 29, {16, 1024, 1200, 1024, 4096}},
    {vehicle::FOUR_WHEELS, ANY, {2, 1024, 1200, 1024, 4096}},
    {vehicle::TWO_WHEELS, 1, {1, 1024, 1200, 0, 2048}},
    {vehicle::TWO_WHEELS, ANY, {6, 1024, 1400, 1024, 4096}},
    {vehicle::HOVERCRAFT, ANY, {3, 1024, 1300, 0, 4096}},
    {vehicle::PLANE, vehicle_type::BOMBER, {0, 900, 1200, 1024, 2048}},
    {vehicle::PLANE, 10, {5, 900, 1200, 500, 1500}},
    {vehicle::PLANE, 8, {0, 900, 1200, 1024, 3000}},
    {vehicle::PLANE, ANY, {4, 900, 1200, 1024, 3000}},
    {vehicle::SAUCER, ANY, {8, 1024, 1024, 512, 512}},
    {vehicle::HELICOPTER, 76, {15, 1024, 1200, 2000, 4096}},
    {vehicle::HELICOPTER, ANY, {4, 1024, 1200, 2048, 4096}},
    {12, ANY, {21, 1024, 1024, 1024, 1024}},
};

void set_engine(u32 type, u32 species, u32 number) {
    constexpr s16 SILENT = -1;
    const auto fits = [&](const EngineOf& one) { return one.species == species && (one.number == ANY || one.number == number); };
    const auto found = std::find_if(std::begin(ENGINES), std::end(ENGINES), fits);
    if (found == std::end(ENGINES)) return vehicle_type::engine_sound.set(type, SILENT);
    const Engine& engine = found->engine;
    vehicle_type::engine_sound.set(type, engine.sound);
    vehicle_type::engine_pitch.set(type, 0, engine.slow_pitch);
    vehicle_type::engine_pitch.set(type, 1, engine.fast_pitch);
    vehicle_type::engine_loudness.set(type, 0, engine.slow_loudness);
    vehicle_type::engine_loudness.set(type, 1, engine.fast_loudness);
}

// ---- where its propeller is
struct PropellerOf { u32 number; s16 up, ahead; bool lies; };
const PropellerOf PROPELLERS[] = {{8, -160, 550, false}, {vehicle_type::BOMBER, -160, 550, false}, {10, -160, -370, false}, {76, -400, 0, true}};

void set_propeller(u32 type, u32 number) {
    for (const PropellerOf& one : PROPELLERS) {
        if (one.number != number) continue;
        vehicle_type::propeller.set(type, 0, 0);
        vehicle_type::propeller.set(type, 1, one.up);
        vehicle_type::propeller.set(type, 2, one.ahead);
        vehicle_type::propeller_lies.set(type, one.lies);
    }
}

// ---------------------------------------------------------------- weapons and shots
const u32 LONG_SOUNDS[] = {8, 9, 10, 14, 19, 37, 42, 45, 46, 60, 66, 69, 77, 82, 87};
const u32 BETTER_WEAPONS[] = {38, 50, 51, 52, 53, 54, 55, 57, 59, 60, 61, 63, 65, 66, 68, 69, 70, 72, 73, 74, 76, 77, 78, 79, 80};
const u32 SHOTS_WITH_UNKNOWN_200[] = {4, 8, 9, 13, 24, 25, 28, 29, 31, 34, 38, 43, 45, 46, 69, 71};

constexpr u32 PUSH_UNIT = 64;                      // recoil and push are in 64ths of what they are in a type

} // namespace

u16 weapon_marks_by_number(u32 number) {
    return (is_in(BETTER_WEAPONS, number) ? weapon_type::BETTER : 0) | (is_in(LONG_SOUNDS, number) ? weapon_type::LONG_SOUND : 0);
}

void fill_vehicle(CPU* c, u32 number, u32 disc_row) {
    const u32 type = vehicle_type_of(number), row = vehicle_row_of(number, disc_row);
    const u32 like = vehicle_like(number);         // what the code knows it as
    const u32 species = vehicle_row::species(row);
    vehicle_type::number.set(type, like);
    vehicle_type::species.set(type, species);
    vehicle_type::toy.set(type, call_game(c, ROUTINE_FIND_TOY, toy::VEHICLE, vehicle_toy(like)));
    copy_numbers(type, row);
    work_out_turning(type);
    clear_parts(type);
    set_seat_looks(type, like);
    const VehicleKind engine = vehicle_engine_of({species, like});
    set_engine(type, engine.species, engine.number);
    work_out_the_rest(type);
    set_propeller(type, like);
}

void fill_weapon(u32 number, u32 disc_row) {
    namespace r = weapon_row;
    namespace t = weapon_type;
    const u32 type = weapon_type_of(number), row = weapon_set_weapon_row(number, disc_row);
    weapon::number.set(type, (u16)number);
    t::folder.set(type, (u16)r::folder(row));
    t::ammunition.set(type, (u16)r::ammunition(row));
    t::ammo_a_shot.set(type, (u16)r::ammo_a_shot(row));
    t::between_shots.set(type, (u16)r::between_shots(row));
    t::between_bursts.set(type, (u16)r::between_bursts(row));
    t::spread.set(type, (s16)r::spread(row));
    t::burst.set(type, (u16)r::burst(row));
    t::reach.set(type, (u16)r::reach(row));
    t::shot_speed.set(type, (u16)r::shot_speed(row));
    t::tilt.set(type, r::tilt(row));
    t::shot_number.set(type, r::shot_number(row));
    t::lock_least.set(type, r::lock_least(row));
    t::lock_most.set(type, r::lock_most(row));
    t::aim_up.set(type, r::aim_up(row));
    t::aim_round.set(type, r::aim_round(row));
    t::aim_step.set(type, r::aim_step(row));
    t::targets.set(type, (u16)r::targets(row));
    t::shots_at_once.set(type, (u16)r::shots_at_once(row));
    t::recoil.set(type, (s16)(r::recoil(row) * PUSH_UNIT));
    t::value.set(type, (u16)r::value(row));
    t::best_distance.set(type, r::best_distance(row));
    u16 marks = weapon_marks_by_number(number);
    if (r::spread(row)) marks |= t::SPREADS;
    if (r::unknown_02(row)) marks |= t::UNKNOWN_02;
    if (r::lock_most(row)) marks |= t::FROM_THE_MUZZLE;
    if (r::waits_for_move(row)) marks |= t::WAITS_FOR_MOVE;
    t::flags.set(type, weapon_set_marks(number, marks));
}

void fill_shot(CPU* c, u32 number, u32 disc_row, u32 disc_kind) {
    namespace r = shot_row;
    namespace t = shot_type;
    const ShotRow of_set = weapon_set_shot_row(number, {disc_row, disc_kind});
    const u32 type = shot_type_of(number), row = of_set.row, kind = mem_read32(of_set.kind);
    t::number.set(type, number);
    t::kind.set(type, (u8)kind);
    t::damage.set(type, (u8)r::damage(row));
    t::top_speed.set(type, (u16)r::top_speed(row));
    t::speed_gain.set(type, (u16)r::speed_gain(row));
    t::drag.set(type, (u16)r::drag(row));
    t::gravity.set(type, (u16)r::gravity(row));
    t::lightness.set(type, (s16)r::lightness(row));
    t::speed_loss.set(type, (u16)r::speed_loss(row));
    t::bend.set(type, (u16)r::bend(row));
    t::range.set(type, (u16)r::range(row));
    t::reach.set(type, (u16)r::reach(row));
    t::bounce.set(type, (u16)r::bounce(row));
    t::fuse.set(type, (u16)r::fuse(row));
    t::has_fuse.set(type, r::fuse(row) >= 0);
    t::seek_distance.set(type, (u16)r::seek_distance(row));
    t::seek_cone.set(type, (u16)r::seek_cone(row));
    t::choose_every.set(type, (u16)r::choose_every(row));
    t::beam.set(type, r::beam(row) == 1);
    t::seeks_aside.set(type, r::seeks_aside(row) == 1);
    t::temperature.set(type, (s16)r::temperature(row));
    t::keeps_level.set(type, r::keeps_level(row) == 1);
    t::push.set(type, (u16)(r::push(row) * PUSH_UNIT));
    t::child.set(type, r::child(row));
    t::children.set(type, r::children(row));
    t::looks.set(type, (s16)r::looks(row));
    t::half_60.set(type, (u16)r::half_60(row));
    t::palettes_on.set(type, (s32)r::word_76(row));
    const bool ends_on_touch = kind != t::FUSED && kind != t::FUSED_TOO;
    const u32 by_number = is_in(SHOTS_WITH_UNKNOWN_200, number) ? t::UNKNOWN_200 : 0;
    t::flags.set(type, r::flags(row) | (ends_on_touch ? t::ENDS_ON_TOUCH : 0) | by_number);
    t::voice.set(type, (u16)call_game(c, ROUTINE_VOICE, type));
}

// GAME 800F6E58 (a vehicle's number, its row)
void vehicle_from_row(CPU* c) { fill_vehicle(c, c->r[4] & 0xFFFFu, c->r[5]); }
// GAME 801044B4 (a weapon's number, its row)
void weapon_from_row(CPU* c) { fill_weapon(c->r[4], c->r[5]); }
// GAME 80107588 (a shot's number, its row, where its kind is)
void shot_from_row(CPU* c) { fill_shot(c, c->r[4], c->r[5], c->r[6]); }

} // namespace types
