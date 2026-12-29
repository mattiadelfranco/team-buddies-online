// vehicles_life.cpp - the rewrite, family OURS_VEHICLES: how a vehicle begins and ends, the step of all of them, and what
// the rest of the game asks about them.
//
// The list has a place for each vehicle and each turret, empty or manned; how many: vehicles_most() (places_routines.h). What a new
// one is comes from its number, which names a type; the type's species says which of the game's routines it gets. Each
// species begins with make() below and adds what only it has.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/physics/bodies.h"
#include "vehicles.h"

namespace vehicles_ours {
namespace {

const u32 VEHICLE_ROUTINES = ra(0x800C6634u);     // those all species share; each has a table of its own over it
const u32 WEAPONS = ra(0x801198D8u);              // the list of the battle's weapons
const u32 WEAPON_TYPES = ra(0x8011A528u);         // for each number -> the weapon's type
const u32 MODEL_PLACES = ra(0x800C0A6Cu);         // -> for each number of a vehicle its place in MODELS, s16, NOT_LOADED none
const u32 MODELS = ra(0x800BE0E4u);               // -> the models of the battle
constexpr s32 NOT_LOADED = -1;

// ---- the game's routines used here, with what they take
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);   // (a list): the number of the place, which is then in use
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);   // (a list, the number of a place)
const u32 ROUTINE_MAKE_THING = ra(0x800757DCu);   // (a record, whether the battle is to know of it)
const u32 ROUTINE_END_THING = ra(0x800769ECu);    // (a record, flags): with the weapon it has manned
const u32 ROUTINE_THING_LEAVES = ra(0x80075964u); // (a record): off the ground's square, and no one points at it any more
const u32 ROUTINE_THING_FORGETS = ra(0x80076954u); // (a record, a thing that is no more)
const u32 ROUTINE_NOT_TOUCHED = ra(0x80081BE0u);  // (a record): takes it out of what others touch
const u32 ROUTINE_TYPE = ra(0x800F5D58u);         // (a vehicle's number, 0): its type
const u32 ROUTINE_NEW_DRAWN = ra(0x800ADA68u);    // (): what is to be drawn for a thing
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);  // (an animated figure)
const u32 ROUTINE_SET_MODEL = ra(0x800ADAD8u);    // (what is drawn, a ThingKind, the number)
const u32 ROUTINE_PLACE_SEATS = ra(0x800F3BC8u);  // (a vehicle): where its seats are in the world
const u32 ROUTINE_SET_BOX = ra(0x8007EBD0u);      // (a body, how wide, high and long: three s16)
const u32 ROUTINE_SET_MIDDLE = ra(0x8007E978u);   // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_NEW_WEAPON = ra(0x80105BE0u);   // (the size of its record): a place for one
const u32 ROUTINE_MAKE_WEAPON = ra(0x8010474Cu);  // (a record, whether the battle is to know of it): the weapon
const u32 ROUTINE_GIVE_WEAPON = ra(0x80105C20u);  // (a weapon, who has it from now on)
const u32 ROUTINE_WEAPON_BECOMES = ra(0x80104A7Cu); // (a weapon, its type, whether without ammunition)

// What makes a vehicle of each species: (a record, the number, a place), -> the record
struct Species { u32 species, make; };
const Species SPECIES[] = {
    {1, ra(0x800FC0A0u)},                         // on tracks
    {2, ra(0x800FBA64u)},                         // on four wheels
    {3, ra(0x800FBE84u)},                         // a motorbike
    {4, ra(0x800FDFECu)},                         // it walks
    {5, ra(0x800FDAB8u)},                         // a hovercraft
    {6, ra(0x800FC720u)},                         // an aeroplane
    {7, ra(0x800FD818u)},                         // a flying saucer
    {8, ra(0x800FF084u)},                         // a turret
    {9, ra(0x800FFAECu)},                         // a helicopter
    {11, ra(0x80100E68u)},                        // the boss
    {12, ra(0x800FF084u)},                        // a turret of a mission
};

constexpr s32 ONE = 4096;
void set_straight(const Fields<s16>& matrix, u32 record) {
    for (u32 i = 0; i < 9; i++) matrix.set(record, i, i % 4 == 0 ? ONE : 0);
}

// ---- the parts of make()
// what a vehicle has because the game keeps units and vehicles alike in part of their records
void begin_as_a_unit(u32 the_vehicle) {
    vehicle::ammo.set(the_vehicle, 100);
    vehicle::half_192.set(the_vehicle, 0xFFFF);
    vehicle::weapon_manned.set(the_vehicle, 0);
    vehicle::effect_flags.set(the_vehicle, 0);
    vehicle::takes_nothing.set(the_vehicle, 0);
    vehicle::unseen_steps.set(the_vehicle, 0);
    vehicle::tunnel.set(the_vehicle, 0);
    set_straight(vehicle::body_turn, the_vehicle);
    set_straight(vehicle::aim_tilt, the_vehicle);
}

void begin_empty(u32 the_vehicle) {
    vehicle::riders.set(the_vehicle, 0);
    vehicle::driver.set(the_vehicle, 0);
    vehicle::gunner.set(the_vehicle, 0);
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        vehicle::seats.set(the_vehicle, seat, 0);
        vehicle::seat_facing.set(the_vehicle, seat, 0);
    }
    vehicle::flags.set(the_vehicle, 0);
}

void stand_at(u32 the_vehicle, u32 place) {
    set_straight(vehicle::turn, the_vehicle);
    clear_position(the_vehicle + vehicle::ANGLES);
    copy_place(the_vehicle + vehicle::POSITION, place);
    copy_place(the_vehicle + vehicle::LAST_PLACE, place);
    clear_position(the_vehicle + vehicle::VELOCITY);
    vehicle::facing_waves.set(the_vehicle, 0);
    vehicle::tilt_waves.set(the_vehicle, 0);
    vehicle::pace.set(the_vehicle, 0);
}

// The engine starts without a sound; how loud it is comes with how fast it goes
void start_engine(u32 the_vehicle) {
    constexpr s32 QUIET = 10;
    const s32 number = vehicle_type::engine_sound(vehicle::type(the_vehicle));
    const u32 sound = number < 0 ? 0 : sounds::play_of_vehicle((u32)number, the_vehicle + vehicle::POSITION, QUIET);
    vehicle::engine_sound.set(the_vehicle, sound);
    if (!sound) return;
    vehicle::engine_pitch.set(the_vehicle, (u16)played_sound::pitch(sound));
    played_sound::loudness.set(sound, 0);
}

// A weapon of its own, unless its type has none there or the battle has no place left for one
void give_weapon(CPU* c, u32 the_vehicle, const Field<u32>& which, s32 number) {
    if (number < 0) return;
    if (game_list::places(WEAPONS) == game_list::used(WEAPONS)) return;
    which.set(the_vehicle, new_weapon(c, the_vehicle, (u32)number));
}

// On some vehicles the gunner, or who rides along, looks backwards
void turn_seats(u32 the_vehicle, u32 number) {
    constexpr u16 BACKWARDS = 2048;
    switch (number) {
    case 14:
    case 16:
        vehicle::seat_facing.set(the_vehicle, (u32)(s32)vehicle_type::gunner_seat(vehicle::type(the_vehicle)), BACKWARDS);
        break;
    case 22:
        vehicle::seat_facing.set(the_vehicle, 1, BACKWARDS);
        break;
    case 13:
        vehicle::seat_facing.set(the_vehicle, 1, BACKWARDS);
        vehicle::seat_facing.set(the_vehicle, 2, BACKWARDS);
        break;
    default:
        break;
    }
}

void give_shape(CPU* c, u32 the_vehicle) {
    const u32 its_body = the_vehicle + vehicle::BODY, type = vehicle::type(the_vehicle);
    body::shape.set(its_body, body::BOX);
    call_game(c, ROUTINE_SET_BOX, its_body, vehicle_type::box.at(type, 0));
    call_game(c, ROUTINE_SET_MIDDLE, its_body, type + vehicle_type::BOX_MIDDLE);
    body::thing.set(its_body, the_vehicle);
}

void begin_the_rest(u32 the_vehicle) {
    vehicle::own_colour.set(the_vehicle, 0);
    vehicle::colour.set(the_vehicle, 0);
    vehicle::off_map.set(the_vehicle, 0);
    vehicle::gun_returns.set(the_vehicle, 0);
    vehicle::last_centred.set(the_vehicle, vehicle::NOT_CENTRED);
    vehicle::turning_sound.set(the_vehicle, 0);
    vehicle::recoil_steps.set(the_vehicle, 0);
    vehicle::recoil_size.set(the_vehicle, 0);
    for (u32 i = 0; i < 3; i++) vehicle::recoil.set(the_vehicle, i, 0);
    vehicle::kick.set(the_vehicle, 0);
    vehicle::which_weapon.set(the_vehicle, 0);
    vehicle::gunner_ready.set(the_vehicle, 0);
    vehicle::grounded_steps.set(the_vehicle, 0);
    vehicle::life.set(the_vehicle, (s16)vehicle_type::life(vehicle::type(the_vehicle)));
}

// ---- the parts of end()
void stop_drawing(CPU* c, u32 the_vehicle) {
    const u32 drawn = vehicle::model(the_vehicle);
    if (!drawn) return;
    const u32 its_figure = drawn_thing::figure(drawn);
    drawn_thing::mesh.set(drawn, 0);
    if (its_figure) {
        call_game(c, ROUTINE_FREE_FIGURE, its_figure);
        drawn_thing::figure.set(drawn, 0);
    }
    call_game(c, ROUTINE_FREE_DRAWN, drawn);
    vehicle::model.set(the_vehicle, 0);
}
void end_weapon(CPU* c, u32 its_weapon) {
    if (its_weapon) call_method(c, its_weapon, END, shots::END_FOR_GOOD);
}

// How far a vehicle is from a place, squared, as seen from above. map_sub16: a large map is wider than 16 bits
u32 distance_squared(u32 place, u32 the_vehicle) {
    const s32 along_x = (s16)map_sub16((u16)position::x(place), (u16)thing::x(the_vehicle));
    const s32 along_z = (s16)map_sub16((u16)position::z(place), (u16)thing::z(the_vehicle));
    return (u32)(along_x * along_x) + (u32)(along_z * along_z);
}

// The nearest to a place of those that `counts` says yes to, 0 none
template <class Counts> u32 nearest_of(u32 place, Counts&& counts) {
    u32 found = 0, least = 0xFFFFFFFF;
    each([&](u32 one) {
        if (!counts(one)) return;
        const u32 distance = distance_squared(place, one);
        if (distance >= least) return;
        least = distance;
        found = one;
    });
    return found;
}

u32 count_seats(u32 the_vehicle, bool taken) {
    const u32 seats = vehicle_type::seats(vehicle::type(the_vehicle));
    u32 count = 0;
    for (u32 seat = 0; seat < seats; seat++) count += (vehicle::seats(the_vehicle, seat) != 0) == taken;
    return count;
}

}

s32 seat_of(u32 the_vehicle, u32 the_unit) {
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++)
        if (vehicle::seats(the_vehicle, seat) == the_unit) return (s32)seat;
    return NO_SEAT;
}

// ------------------------------------------------------------------ how it begins
// GAME 800F2768: takes a place for a new vehicle. out: its record, 0 when the battle has no place left
u32 take_place(CPU* c) {
    if (game_list::used(LIST) >= vehicles_most()) return 0;
    const s32 place = (s16)call_game(c, ROUTINE_TAKE_PLACE, LIST);
    const u32 the_vehicle = record_of((u32)place);
    vehicle::list_place.set(the_vehicle, (s16)place);
    return the_vehicle;
}

// GAME 800F23F4: a new vehicle in the battle. There is none when its model is not loaded, or when the port says that the
// battle is full (vehicles_full, places_routines.h).
// in: its number, -> a place. out: the vehicle, or 0
u32 create(CPU* c) {
    const u32 number = c->r[4], place = c->r[5], models = mem_read32(MODEL_PLACES);
    if (!models || vehicles_full()) return 0;
    const s32 its_model = (s16)mem_read16(models + 2 * number);
    if (its_model == NOT_LOADED || !mem_read32(MODELS + 4 * (u32)its_model)) return 0;
    const u32 species = vehicle_type::species(call_game(c, ROUTINE_TYPE, number & 0xFFFF, 0));
    for (const Species& one : SPECIES)
        if (one.species == species) return call_game(c, one.make, call_game(c, ra(0x800F2768u)), number, place);
    return 0;
}

// GAME 800F2B34: what every vehicle begins with, of whatever species.
// in: the record of a place, the vehicle's number, -> where it is to stand. out: the record
u32 make(CPU* c) {
    const u32 the_vehicle = c->r[4], number = c->r[5], place = c->r[6], short_number = number & 0xFFFF;
    call_game(c, ROUTINE_MAKE_THING, the_vehicle, 1);
    begin_as_a_unit(the_vehicle);
    vehicle::routines.set(the_vehicle, VEHICLE_ROUTINES);

    const u32 type = call_game(c, ROUTINE_TYPE, short_number, 0);
    vehicle::type.set(the_vehicle, type);
    vehicle::number.set(the_vehicle, vehicle_type::number(type));
    vehicle::species.set(the_vehicle, vehicle_type::species(type));

    const u32 drawn = call_game(c, ROUTINE_NEW_DRAWN);
    drawn_thing::mesh.set(drawn, 0);
    drawn_thing::figure.set(drawn, 0);
    call_game(c, ROUTINE_SET_MODEL, drawn, KIND_VEHICLE, short_number);
    vehicle::model.set(the_vehicle, drawn);

    begin_empty(the_vehicle);
    stand_at(the_vehicle, place);
    call_game(c, ROUTINE_PLACE_SEATS, the_vehicle);
    start_engine(the_vehicle);

    vehicle::weapon.set(the_vehicle, 0);
    vehicle::second_weapon.set(the_vehicle, 0);
    give_weapon(c, the_vehicle, vehicle::weapon, vehicle_type::weapon(type));
    give_weapon(c, the_vehicle, vehicle::second_weapon, vehicle_type::second_weapon(type));
    vehicle::weapon_manned.set(the_vehicle, vehicle::weapon(the_vehicle));

    turn_seats(the_vehicle, number);
    constexpr u32 CRATES_CLEARED = 3;                    // the game clears three of the eight places
    vehicle::crates.set(the_vehicle, 0);
    for (u32 i = 0; i < CRATES_CLEARED; i++) vehicle::crate_at.set(the_vehicle, i, 0);
    vehicle::weapon_facing.set(the_vehicle, 0);
    vehicle::propeller_turned.set(the_vehicle, 0);
    vehicle::propeller_speed.set(the_vehicle, 0);
    give_shape(c, the_vehicle);
    begin_the_rest(the_vehicle);
    return the_vehicle;
}

// ------------------------------------------------------------------ how it ends
// GAME 800F2740: a vehicle's place is free from now on. in: the vehicle
void give_place_back(CPU* c) {
    call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)vehicle::list_place(c->r[4]));
}

// GAME 800F2F80: the end of a vehicle, with its weapons, its sounds and what is drawn for it.
// in: the vehicle, shots::FREE_ITS_PLACE or 0
void end(CPU* c) {
    const u32 the_vehicle = c->r[4], flags = c->r[5], number = vehicle::number(the_vehicle);
    vehicle::routines.set(the_vehicle, VEHICLE_ROUTINES);
    stop_drawing(c, the_vehicle);
    end_weapon(c, vehicle::weapon(the_vehicle));
    end_weapon(c, vehicle::second_weapon(the_vehicle));
    if (number == BOMBER || number == BOSS) {
        end_weapon(c, mem_read32(BOSS_WEAPON_AT));
        mem_write32(BOSS_WEAPON_AT, 0);
    }
    if (const u32 sound = vehicle::engine_sound(the_vehicle)) sounds::stop(sound);
    if (const u32 sound = vehicle::turning_sound(the_vehicle)) sounds::stop(sound);
    call_game(c, ROUTINE_NOT_TOUCHED, the_vehicle);
    call_game(c, ROUTINE_THING_LEAVES, the_vehicle);
    call_game(c, ROUTINE_END_THING, the_vehicle, 0);
    if (flags & shots::FREE_ITS_PLACE) call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)vehicle::list_place(the_vehicle));
}

// GAME 800F31A8 (LEAVE_BATTLE): it leaves the battle, but its record stays. in: the vehicle
void leave_battle(CPU* c) {
    call_game(c, ROUTINE_THING_LEAVES, c->r[4]);
}

// GAME 800F30F8 (FORGET): something is no more; whoever was in the vehicle leaves their seat empty.
// in: the vehicle, the thing
void forget(CPU* c) {
    const u32 the_vehicle = c->r[4], gone = c->r[5];
    const s32 seat = seat_of(the_vehicle, gone);
    if (seat == NO_SEAT) {
        call_game(c, ROUTINE_THING_FORGETS, the_vehicle, gone);
        return;
    }
    if (vehicle::gunner(the_vehicle) == gone) vehicle::gunner.set(the_vehicle, 0);
    if (vehicle::driver(the_vehicle) == gone) vehicle::driver.set(the_vehicle, 0);
    vehicle::seats.set(the_vehicle, (u32)seat, 0);
}

// ------------------------------------------------------------------ what all of them answer
// GAME 800F5B4C (KIND). out: what sort of record it is
u32 tell_kind(CPU*) { return KIND_VEHICLE; }

// GAME 800F5B54. out: what the computer takes it for
u32 tell_sort(CPU*) { return thing::VEHICLE; }

// GAME 800F5BBC, 800F5BC4, 800F5BCC, 800F5D50, 800FBE48, 800FC5A8, 800FDFDC and 800FDFE4: what stands in a species' table for a
// routine that others have
void does_nothing(CPU*) {}

// ------------------------------------------------------------------ the step of all
// GAME 800F25EC: a step of every vehicle in the battle. One that is no more frees its place.
void step_all(CPU* c) {
    each([&](u32 one) { call_method(c, one, BEFORE_STEPS); });
    each([&](u32 one) {
        if (!call_method(c, one, STEP) && one) call_method(c, one, END, shots::END_FOR_GOOD);
    });
}

// ------------------------------------------------------------------ what the game asks
// GAME 800F27D0. in: -> a place, a vehicle that does not count or 0. out: the nearest vehicle, 0 none
u32 nearest(CPU* c) {
    const u32 place = c->r[4], but = c->r[5];
    return nearest_of(place, [&](u32 one) { return one != but; });
}

// GAME 800F28A8: the nearest vehicle of some species that someone could get into.
// in: -> a place, the species (a bit each), a vehicle that does not count or 0, whether those with someone in them count.
// out: the vehicle, 0 none
u32 nearest_of_species(CPU* c) {
    const u32 place = c->r[4], species = c->r[5], but = c->r[6], manned_too = c->r[7];
    return nearest_of(place, [&](u32 one) {
        const u32 its_species = 1u << (vehicle::species(one) & 31);
        if (one == but || !(species & its_species)) return false;
        if (vehicle::riders(one) && !manned_too) return false;
        return its_species != 1u << vehicle::TURRET || !vehicle::unmanned(one);
    });
}

// GAME 800F29EC. in: a vehicle's number. out: 1 when the battle has one of those
u32 is_there_one(CPU* c) {
    const u32 number = c->r[4];
    bool found = false;
    each([&](u32 one) { found |= vehicle::number(one) == number; });
    return found;
}

// GAME 800F3170. in: a vehicle, a unit. out: the seat it has, NO_SEAT none
u32 which_seat(CPU* c) {
    return (u32)seat_of(c->r[4], c->r[5]);
}

// GAME 800F57C4. in: a vehicle, a crate. out: which of the crates it has picked up that is, -1 none
u32 which_crate(CPU* c) {
    const u32 the_vehicle = c->r[4], crate = c->r[5], crates = vehicle::crates(the_vehicle);
    for (u32 i = 0; i < crates; i++)
        if (vehicle::crate_at(the_vehicle, i) == crate) return i;
    return 0xFFFFFFFF;
}

// GAME 800F5A38. in: a vehicle. out: how many of its seats someone sits in
u32 taken_seats(CPU* c) {
    return count_seats(c->r[4], true);
}

// GAME 800F5B70. in: a vehicle. out: how many are empty
u32 empty_seats(CPU* c) {
    return count_seats(c->r[4], false);
}

// GAME 800F5A84 (HIDDEN_FROM): whether a unit cannot see the vehicle. Who rides it can, and the driver's own team; the
// crates it carries give an invisible one away, unless only its own looks count.
// in: the vehicle, who looks or 0, whether only its own looks count. out: 1 it cannot be seen
u32 hidden_from(CPU* c) {
    const u32 the_vehicle = c->r[4], who = c->r[5], only_looks = c->r[6], driver = vehicle::driver(the_vehicle);
    if (who && unit::vehicle(who) == the_vehicle) return 0;
    if (driver && who && unit::team(driver) == unit::team(who)) return 0;
    if (only_looks) return bodies::is_invisible_to(the_vehicle, who);
    if (vehicle::crates(the_vehicle)) return 0;
    return bodies::is_invisible_to(the_vehicle, who);
}

// GAME 800F5B5C. in: a vehicle. out: how much of its speed is left after a step on the ground, of 4096
u32 friction(CPU* c) {
    return vehicle_type::friction(vehicle::type(c->r[4]));
}

u32 new_weapon(CPU* c, u32 the_vehicle, u32 number) {
    const u32 its_weapon = call_game(c, ROUTINE_MAKE_WEAPON, call_game(c, ROUTINE_NEW_WEAPON, weapon::SIZE), 1);
    call_game(c, ROUTINE_GIVE_WEAPON, its_weapon, the_vehicle);
    call_game(c, ROUTINE_WEAPON_BECOMES, its_weapon, mem_read32(WEAPON_TYPES + 4 * number), 0);
    const u32 its_type = weapon::type(its_weapon);        // a vehicle makes no move to shoot
    weapon_type::flags.set(its_type, weapon_type::flags(its_type) & ~weapon_type::WAITS_FOR_MOVE);
    return its_weapon;
}

void end_as(CPU* c, u32 its_routines, u32 routine) {
    const u32 ROUTINE_GIVE_PLACE_BACK = ra(0x800F2740u);     // (a vehicle): `give_place_back`
    const u32 the_vehicle = c->r[4], flags = c->r[5];
    vehicle::routines.set(the_vehicle, its_routines);
    call_game(c, routine, the_vehicle, 0);
    if (flags & shots::FREE_ITS_PLACE) call_game(c, ROUTINE_GIVE_PLACE_BACK, the_vehicle);
}

}
