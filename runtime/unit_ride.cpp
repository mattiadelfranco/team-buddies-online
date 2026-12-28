// unit_ride.cpp - the rewrite's units family: a unit and the vehicles. Which one it could get into from where it
// stands, getting in, getting out.
//
// A vehicle has up to nine seats, the first the driver's. A unit in one is no thing of its own any more: it has no
// shape to bump into, does not move, and the vehicle's code carries it along.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_NEW_MARK = ra(0x80084314u);        // () -> a free place for a mark on the screen, 0 none
const u32 ROUTINE_MARK_SEAT = ra(0x8008DF68u);       // (the mark, vehicle, unit, seat): shows the player where they can get in
const u32 ROUTINE_SEAT_TAKEN = ra(0x800F3914u);      // (vehicle, unit, seat): the vehicle's part of getting in
const u32 ROUTINE_SEAT_LEFT = ra(0x800F3AF4u);       // (vehicle, unit): and of getting out
const u32 ROUTINE_DROP_CRATES = ra(0x800F5808u);     // (vehicle): it lets go of the crates it has picked up
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_GIVE_WEAPON = ra(0x80077C00u);     // (unit, the weapon's number, 0, 1: the one it has just goes)

const u32 VEHICLES = ra(0x8011736Cu);           // the list of those in the battle (game_list)
const u32 VEHICLES_AT = ra(0x80117EF4u);             // -> the record of the first place
const u32 TEAMS = ra(0x800BDFBCu);                   // how many teams play; a unit with a higher number is on no one's side
const u32 PLAYER = TEAMS + 4;                        // -> what the game knows of this machine's player: first -> their Buddy
const u32 MARKED_UNIT = ra(0x800B28ECu);             // -> the unit the mark on a seat was last made for

// ---------------------------------------------------------------- the game's numbers
constexpr u32 NOT_FOR_RIDING = 81;                  // the vehicle no one gets into
constexpr u32 SEALED = 74;                           // the vehicle that shows nothing of who is in it
constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39; // the types of unit too big for any vehicle
constexpr s32 NEAR_ENOUGH = 2000;                    // how far a vehicle may be to be looked at,
constexpr u32 SEAT_IN_REACH = 1400;                  // and how far its seat to be got into
constexpr u16 WIDE = 113, HIGH = 512;                // a unit's shape on foot, a pillar
constexpr s32 ABOVE_VEHICLE = 10;                    // getting out it stands so far above the vehicle

// ---------------------------------------------------------------- looking for a seat
struct Seat {
    u32 vehicle;                                     // 0 none
    s32 number;
    u32 distance_squared;
};
constexpr Seat NO_SEAT_FOUND = {0, unit::NO_SEAT, 0xFFFFFFFF};

// The console takes a difference of two places as 16 bits; map_sub16 keeps it right on the larger maps
u32 distance_squared(u32 place, u32 other_place) {
    return length_squared({(s16)map_sub16((u16)position::x(place), (u16)position::x(other_place)),
                           (s16)map_sub16((u16)position::y(place), (u16)position::y(other_place)),
                           (s16)map_sub16((u16)position::z(place), (u16)position::z(other_place))});
}

u32 place_of(u32 one) { return thing::x.at(one); }

// With a rider of another team in it a vehicle is taken, unless one of the two is on no one's side
bool holds_an_enemy(u32 the_vehicle, u32 buddy) {
    const u32 own_team = team::number(unit::team(buddy)), teams = mem_read32(TEAMS);
    if (own_team >= teams) return false;
    const u32 seats = vehicle_type::seats(vehicle::type(the_vehicle));
    for (u32 seat = 0; seat < seats; seat++) {
        const u32 rider = vehicle::riders(the_vehicle, seat);
        if (!rider) continue;
        const u32 its_team = team::number(unit::team(rider));
        if (its_team != own_team && its_team < teams) return true;
    }
    return false;
}

bool can_be_got_into(u32 the_vehicle, u32 buddy) {
    return !(vehicle::flags(the_vehicle) & vehicle::WRECKED) && vehicle_type::number(vehicle::type(the_vehicle)) != NOT_FOR_RIDING &&
           !holds_an_enemy(the_vehicle, buddy);
}

// The nearest free seat of a vehicle, if it is nearer than the best so far
void look_at_seats(u32 the_vehicle, u32 buddy, Seat& best) {
    const u32 seats = vehicle_type::seats(vehicle::type(the_vehicle));
    for (u32 seat = 0; seat < seats; seat++) {
        if (vehicle::riders(the_vehicle, seat)) continue;
        const u32 distance = distance_squared(vehicle::seat_place(the_vehicle, seat), place_of(buddy));
        if (distance < best.distance_squared) best = {the_vehicle, (s32)seat, distance};
    }
}

// The vehicle the unit bumps into comes before any other, however far its seat is; else the nearest seat around
Seat nearest_seat(CPU* c, u32 buddy) {
    Seat best = NO_SEAT_FOUND;
    const u32 touched = unit::touched(buddy);
    if (touched && kind_of(c, touched) == KIND_VEHICLE && can_be_got_into(touched, buddy)) look_at_seats(touched, buddy, best);
    if (best.vehicle) return best;

    const u32 first_vehicle = mem_read32(VEHICLES_AT);
    for (u32 place = game_list::first(VEHICLES); place != game_list::END; place = game_list::next(VEHICLES, place)) {
        const u32 one = first_vehicle + place * vehicle::SIZE;
        const s32 distance = (s32)distance_squared(place_of(one), place_of(buddy));   // with its sign, as the game compares it
        if (distance < NEAR_ENOUGH * NEAR_ENOUGH && can_be_got_into(one, buddy)) look_at_seats(one, buddy, best);
    }
    return best.distance_squared < SEAT_IN_REACH * SEAT_IN_REACH ? best : NO_SEAT_FOUND;
}

// Shows the player the seat their Buddy could take, once for each seat
void mark_for_player(CPU* c, u32 buddy, const Seat& seat) {
    if (mem_read32(mem_read32(PLAYER)) != buddy) return;
    const bool marked_for_it = mem_read32(MARKED_UNIT) == buddy;
    if (marked_for_it && unit::near_vehicle(buddy) == seat.vehicle && unit::near_seat(buddy) == seat.number) return;
    const u32 mark = call_game(c, ROUTINE_NEW_MARK);
    c->r[6] = buddy;
    c->r[7] = (u32)seat.number;
    call_game(c, ROUTINE_MARK_SEAT, mark, seat.vehicle);
    if (!marked_for_it) mem_write32(MARKED_UNIT, buddy);
}

// The computer knows whether it wants to drive or to ride along. If such a seat is free it is that one, however near
// another is.
void take_seat_wanted(u32 buddy, u32 the_vehicle) {
    const s32 wanted = unit::seat_wanted(buddy);
    if (wanted < 0 || unit::control(buddy) != unit::BY_COMPUTER) return;
    const bool to_drive = wanted == 0;
    const u32 first = to_drive ? 0 : 1, end = to_drive ? 1 : vehicle_type::seats(vehicle::type(the_vehicle));
    for (u32 seat = first; seat < end; seat++) {
        if (vehicle::riders(the_vehicle, seat)) continue;
        unit::near_seat.set(buddy, (s8)seat);
        return;
    }
}

// ---------------------------------------------------------------- getting in
void get_into(CPU* c, u32 buddy, u32 the_vehicle, u32 seat) {
    const u32 type = unit_type::number(unit::type(buddy)) & 0xFFFF;
    if (type == SUPERBUDDY || type == OTHER_SUPERBUDDY) return;

    clear_vector(unit::speed_x.at(buddy));
    clear_vector(unit::thrown_x.at(buddy));
    c->r[6] = seat;
    call_game(c, ROUTINE_SEAT_TAKEN, the_vehicle, buddy);
    unit::body_flags.set(buddy, unit::body_flags(buddy) & ~(unit::ON_FOOT | unit::IN_AIR));

    u32 hidden = 0;
    if (vehicle::species(the_vehicle) != vehicle::TWO_WHEELS) hidden |= unit::LEGS_SHOWN | unit::ARMS_SHOWN;
    if (vehicle::number(the_vehicle) == SEALED) hidden |= unit::HEAD_SHOWN;
    unit::state_flags.set(buddy, unit::state_flags(buddy) & ~hidden);

    body::shape.set(buddy + unit::BODY, body::NONE);
    unit::vehicle.set(buddy, the_vehicle);
    call_game(c, ROUTINE_TIE, buddy, the_vehicle);
}

// ---------------------------------------------------------------- getting out
// An original defect: for a vehicle without a shape there is no height to start from, and the unit ends up near 0,
// wherever the ground is.
s32 top_of(u32 the_vehicle) {
    const u32 its_body = the_vehicle + thing::BODY;
    switch (body::shape(its_body)) {
    case body::BALL:   return body::y(its_body) - body::radius(its_body);
    case body::PILLAR: return body::y(its_body) - body::pillar_height(its_body) / 2;
    case body::BOX:    return body::y(its_body) - body::box_height(its_body) / 2;
    default:           return 0;
    }
}

void stand_up(u32 buddy) {
    const u32 its_body = buddy + unit::BODY;
    body::shape.set(its_body, body::PILLAR);
    body::radius.set(its_body, WIDE);
    body::radius_squared.set(its_body, WIDE * WIDE);
    body::pillar_height.set(its_body, HIGH);
    clear_vector(unit::speed_x.at(buddy));
    clear_vector(unit::thrown_x.at(buddy));
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::ALL_SHOWN);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::ON_FOOT);
}

s16 kept_between(s32 value, s32 least, s32 most) {
    if (value > most - 1) value = most - 1;
    if ((s16)value < least + 1) value = least + 1;
    return (s16)value;
}

void keep_on_map(u32 buddy) {
    unit::x.set(buddy, kept_between(unit::x(buddy), position::x(MAP_LEAST), position::x(MAP_MOST)));
    unit::z.set(buddy, kept_between(unit::z(buddy), position::z(MAP_LEAST), position::z(MAP_MOST)));
}

// The driver of a vehicle that has crates only drops those; getting out takes another press
void get_out(CPU* c, u32 buddy) {
    const u32 the_vehicle = unit::vehicle(buddy);
    if (vehicle::driver(the_vehicle) == buddy && vehicle::crates(the_vehicle)) {
        call_game(c, ROUTINE_DROP_CRATES, the_vehicle);
        return;
    }
    unit::y.set(buddy, (s16)(top_of(the_vehicle) - ABOVE_VEHICLE));
    call_game(c, ROUTINE_UNTIE, buddy, the_vehicle);
    call_game(c, ROUTINE_SEAT_LEFT, unit::vehicle(buddy), buddy);
    unit::vehicle.set(buddy, 0);
    stand_up(buddy);
    call_own(c, buddy, own_routine::HOP);
    keep_on_map(buddy);
    const bool only_vehicle_hid_it = unit::effect_flags(buddy) & unit::OUT_OF_SIGHT && !unit_type::sneaks(unit::type(buddy));
    if (only_vehicle_hid_it) call_game(c, ROUTINE_SHOW_AGAIN, buddy);
    unit::near_vehicle.set(buddy, 0);
}

// ---------------------------------------------------------------- what a unit comes with
void give_own_weapon(CPU* c, u32 buddy) {
    const s32 number = unit_type::own_weapon(unit::type(buddy));
    if (number == unit_type::NOTHING) return;
    c->r[6] = 0;
    c->r[7] = 1;
    call_game(c, ROUTINE_GIVE_WEAPON, buddy, (u8)number);
}

void give_own_vehicle(CPU* c, u32 buddy) {
    if (unit_type::own_vehicle(unit::type(buddy)) == unit_type::NOTHING) return;
    if (const u32 before = unit::vehicle(buddy)) {
        constexpr u32 AT_ONCE = 3;
        get_out(c, buddy);
        call_own(c, before, own_routine::END, AT_ONCE);
    }
    const s32 number = unit_type::own_vehicle(unit::type(buddy));
    get_into(c, buddy, call_game(c, ROUTINE_NEW_VEHICLE, (u32)number, place_of(buddy)), 0);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80057690 (unit): notes the vehicle and the seat it could get into from here, and shows the player theirs
bool unit_look_for_seat(CPU* c) {
    const u32 buddy = c->r[4];
    const Seat seat = nearest_seat(c, buddy);
    if (seat.vehicle) mark_for_player(c, buddy, seat);
    unit::near_vehicle.set(buddy, seat.vehicle);
    unit::near_seat.set(buddy, (s8)seat.number);
    if (seat.vehicle) take_seat_wanted(buddy, seat.vehicle);
    return true;
}

// ENG 80057CC0 (unit, vehicle, seat)
bool unit_get_in(CPU* c) {
    get_into(c, c->r[4], c->r[5], c->r[6]);
    return true;
}

// ENG 80057D94 (unit)
bool unit_get_out(CPU* c) {
    get_out(c, c->r[4]);
    return true;
}

// ENG 8005B490 (unit): gives a new unit the weapon and the vehicle its type comes with
bool unit_equip(CPU* c) {
    const u32 buddy = c->r[4];
    give_own_weapon(c, buddy);
    give_own_vehicle(c, buddy);
    return true;
}
