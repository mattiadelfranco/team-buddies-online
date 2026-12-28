// vehicles_seats.cpp - the rewrite, family OURS_VEHICLES: who and what is on board. Units get into seats and out of them,
// are carried along and look where they aim; a vehicle that has room for crates picks them up and drops them.
//
// A vehicle has nine places for a seat at most. Seat 0 is the driver's; one of the seats, often the same, is where the gun
// is, and who sits there turns it by looking around. What comes of that for the gun: vehicles_guns.cpp.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"
#include <algorithm>

namespace vehicles_ours {
using shots::Vector;
using shots::get;
using shots::set;
using shots::turned;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 SETUP = ra(0x8004B394u);                // how the match was set up (setup)
const u32 MESSAGE = ra(0x800C049Cu);              // the text on the screen
const u32 LEG_POINTS = ra(0x80119818u);           // of a walker: a place in each of four parts of its legs
const u32 PICTURE_POINTS = ra(0x8011A390u);       // where on the bomber its two flat pictures are, a position each
const u32 PICTURES_AT = ra(0x8011A3A0u);          // and where in the world
constexpr u32 WALKER = 4;                         // its species

// ---- the game's routines used here, with what they take
const u32 ROUTINE_POINTS_AT = ra(0x80074B30u);    // (a thing, another): the first is told when the second is no more
const u32 ROUTINE_NO_LONGER = ra(0x80074B50u);    // the same two: it need not be told any more
const u32 ROUTINE_TELL_NAME = ra(0x800744E8u);    // (a toy, whether as a hint): shows a player its name, the first time only
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);     // (x, z): the angle of that direction
const u32 ROUTINE_CRATE_INTO = ra(0x800E6B64u);   // (a crate, a vehicle)
const u32 ROUTINE_CRATE_OUT = ra(0x800E6C58u);    // (a crate)
const u32 ROUTINE_WHICH_SEAT = ra(0x800F3170u);   // (a vehicle, a unit): the seat it has
const u32 ROUTINE_PLACE_RIDERS = ra(0x800F41ECu); // (a vehicle): `place_riders`
const u32 ROUTINE_HALF_ROUND = ra(0x800F49A8u);   // (anything, an angle): `half_round`
const u32 ROUTINE_CAN_LOOK = ra(0x800F4A18u);     // (a vehicle, an angle, a seat): `can_look`
const u32 ROUTINE_STEP_GUN = ra(0x800F4A90u);     // (a vehicle): `step_gun`

constexpr s32 ROUND = 4096;                       // a full turn
constexpr u32 ANGLE_MASK = ROUND - 1;

// ---- the parts of seat_taken()
// A player is told the name of what they got into. In two missions the first of a certain vehicle says what it is for
void tell_name(CPU* c, u32 the_vehicle) {
    constexpr u32 AS_HINT = 1;
    struct Mission { u16 map; u32 number, text; };
    constexpr Mission HINT_BELOW = {24, 78, 920}, MESSAGE_ABOVE = {20, 14, 964};
    const u32 toy = vehicle_type::toy(vehicle::type(the_vehicle)), map = setup::map(SETUP), number = vehicle::number(the_vehicle);
    const auto is_first = [&](const Mission& one) { return map == one.map && number == one.number && !toy::name_shown(toy); };
    if (is_first(HINT_BELOW)) {
        mem_write32(HINT_SINCE, mem_read32(BATTLE_CLOCK));
        mem_write32(HINT, text_of_level(HINT_BELOW.text));
    }
    if (is_first(MESSAGE_ABOVE)) {
        call_game(c, ROUTINE_TELL_NAME, toy, AS_HINT);
        mem_write32(MESSAGE, text_of_level(MESSAGE_ABOVE.text));
        return;
    }
    call_game(c, ROUTINE_TELL_NAME, toy, 0);
}

// ---- the parts of seat_left()
// Whoever gets out flashes, and the game never says for how long: it takes what the last routine it called happened to leave
// in the register a2. So that must stay there after seat_left() too.
void call_and_keep_a2(CPU* c, u32 routine, u32 a0, u32 a1 = 0) {
    constexpr u32 A2 = 6, FRAME = 32;                    // stack for what the routine keeps of its caller's
    const CPU before = *c;
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[29] -= FRAME;
    rt_call(c, routine);
    const u32 left_behind = c->r[A2];
    *c = before;
    c->r[A2] = left_behind;
}

// ---- the parts of place_seats()
Vector place_of(u32 the_vehicle) { return vector_at(the_vehicle + vehicle::POSITION); }

// Where a place of its model is in the world. Three numbers: the two bytes after them stay as they are
void place_in_world(u32 the_vehicle, u32 in_model, u32 to) {
    write_vector(to, turned(vehicle::turn, the_vehicle, vector_at(in_model), place_of(the_vehicle)));
}

// The same for a place on a part of its legs, which are turned and placed within the model
void place_on_leg(u32 the_vehicle, u32 part, u32 point, u32 to) {
    constexpr Fields<s16> PART_TURN{0, 9};
    constexpr Fields<s32> PART_PLACE{20, 3};
    const u32 frame = vehicle::leg_frame(the_vehicle, part);
    const Vector moved = {PART_PLACE(frame, 0), PART_PLACE(frame, 1), PART_PLACE(frame, 2)};
    const Vector in_model = turned(PART_TURN, frame, vector_at(LEG_POINTS + point * position::SIZE), moved);
    const Vector way = turned(vehicle::turn, the_vehicle, in_model, {0, 0, 0}), at = place_of(the_vehicle);
    write_vector(to, {way.x + at.x, way.y + at.y, way.z + at.z});
}

void place_legs(u32 the_vehicle) {
    const u32 places = the_vehicle + vehicle::LEG_PLACES;
    place_on_leg(the_vehicle, 0, 0, vehicle::seat_place(the_vehicle, 0));   // a walker with seats overwrites it
    place_on_leg(the_vehicle, 7, 1, places);
    place_on_leg(the_vehicle, 4, 3, places + position::SIZE);
    place_on_leg(the_vehicle, 6, 2, places + 2 * position::SIZE);
}

// ---- the parts of place_riders()
s32 half_round_of(CPU* c, u32 the_vehicle, s32 angle) { return (s32)call_game(c, ROUTINE_HALF_ROUND, the_vehicle, (u32)(s32)(s16)angle); }

// Turns who sits in a seat to a new angle, unless the seat does not let them look there
bool look_at(CPU* c, u32 the_vehicle, u32 seat, s32 angle) {
    const s32 new_angle = (s16)angle;
    if (!call_game(c, ROUTINE_CAN_LOOK, the_vehicle, (u32)new_angle, seat)) return false;
    vehicle::seat_facing.set(the_vehicle, seat, (u16)new_angle);
    return true;
}

// The angle in the world of what a computer's unit is after, 0 when it is after no one
u32 angle_of_goal(CPU* c, u32 rider) {
    const u32 goal = unit::goal_unit(rider);
    if (!goal) return 0;
    const Vector there = vector_at(goal + unit::POSITION), here = vector_at(rider + unit::POSITION);
    return call_game(c, ROUTINE_ANGLE_OF, (u32)shots::apart(there.x, here.x), (u32)shots::apart(there.z, here.z)) & ANGLE_MASK;
}

// A computer's unit turns to what it is after, as fast as its weapon lets it. The shorter way round may lead through the
// angles its seat does not let it look at: then it goes the other way.
void aim_by_computer(CPU* c, u32 the_vehicle, u32 seat, u32 rider) {
    constexpr s32 ALL_BUT_THERE = 10;
    const u32 goal = angle_of_goal(c, rider);
    const u32 facing = vehicle::seat_facing(the_vehicle, seat);
    const u32 facing_in_world = (thing::facing(the_vehicle) + facing) & ANGLE_MASK;
    s32 way = half_round_of(c, the_vehicle, (s32)(goal - facing_in_world));

    const vehicle_type::SeatLook look = vehicle_type::seat_look(vehicle::type(the_vehicle), seat);
    const s32 to_near = (s16)(look.closed_from - (s32)(facing & ANGLE_MASK)), to_far = (s16)(look.closed_to - (s32)(facing & ANGLE_MASK));
    const s32 near_end = half_round_of(c, the_vehicle, to_near), far_end = half_round_of(c, the_vehicle, to_far);
    if (to_near != to_far) {
        if (near_end > 0 && way > near_end) {
            if (far_end > 0 && way > far_end) way = (s16)(way - ROUND);
        } else if (far_end < 0 && way < far_end && near_end < 0 && way < near_end) {
            way = (s16)(way + ROUND);
        }
    }
    const s32 fastest = (s16)weapon_type::aim_step(weapon::type(vehicle::weapon(the_vehicle)));
    look_at(c, the_vehicle, seat, (s32)facing + (way > fastest ? fastest : std::max(way, -fastest)));
    vehicle::gunner_ready.set(the_vehicle, way < ALL_BUT_THERE);
}

// A player turns the gun with the pad; one who drives as well does so only while holding the button that also keeps a
// Buddy on foot looking the same way. That button pressed twice sends the gun back to where it points at rest.
void aim_by_player(CPU* c, u32 the_vehicle, u32 seat, u32 rider) {
    constexpr u32 STEPS_FOR_TWO_PRESSES = 6;
    constexpr s32 FULL_LEFT = -127, FULL_RIGHT = 127;
    if (unit::buttons_pressed(rider) & unit::KEEP_FACING) {
        const u32 now = mem_read32(BATTLE_CLOCK);
        const bool twice = now - vehicle::last_centred(the_vehicle) < STEPS_FOR_TWO_PRESSES;
        if (twice) vehicle::gun_returns.set(the_vehicle, 1);
        vehicle::last_centred.set(the_vehicle, twice ? vehicle::NOT_CENTRED : now);
        return;
    }
    const u32 held = unit::buttons_held(rider);
    if (held & unit::LOOK_ABOUT) return;
    if (!(held & unit::KEEP_FACING) && vehicle::driver(the_vehicle) == rider) return;
    const s32 pad = unit::pad_x(rider), side = pad <= FULL_LEFT ? -1 : pad >= FULL_RIGHT ? 1 : 0;
    if (!side) return;
    const u32 type = vehicle::type(the_vehicle);
    const bool turns = look_at(c, the_vehicle, seat, vehicle::seat_facing(the_vehicle, seat) + side * vehicle_type::turn_step(type));
    if (turns && vehicle_type::gunner_seat(type) == (s32)seat) call_game(c, ROUTINE_SOUND_OF_TURNING, the_vehicle);
    vehicle::gun_returns.set(the_vehicle, 0);
}

// The rider's rotation: the vehicle's, and on top of it the angle they look at from there
void turn_rider(u32 the_vehicle, u32 rider, s32 angle) {
    const s32 sine = shots::sine(angle), cosine = shots::cosine(angle);
    const Vector columns[] = {{cosine, 0, -sine}, {0, shots::ONE, 0}, {sine, 0, cosine}};
    for (u32 i = 0; i < 3; i++) {
        const Vector column = turned(vehicle::turn, the_vehicle, columns[i], {0, 0, 0});
        unit::turned.set(rider, i, (s16)column.x);
        unit::turned.set(rider, 3 + i, (s16)column.y);
        unit::turned.set(rider, 6 + i, (s16)column.z);
    }
}
void turn_with_vehicle(u32 the_vehicle, u32 rider) {
    constexpr u32 WORDS = 5;                             // the nine numbers and the two bytes after them
    for (u32 i = 0; i < WORDS; i++) mem_write32(unit::turned.at(rider, 0) + 4 * i, mem_read32(vehicle::turn.at(the_vehicle, 0) + 4 * i));
}

// Who sits at the vehicle's gun has no use for arms and for a weapon of their own, and a driver without one has no use for
// arms; on a motorbike without a gun, and in any other seat, both are seen
void show_arms(u32 the_vehicle, u32 rider) {
    const u32 its_weapon = unit::in_hand(rider);
    const bool has_gun = vehicle::species(the_vehicle) != vehicle::TWO_WHEELS || vehicle::weapon(the_vehicle);
    const bool at_the_gun = has_gun && vehicle::gunner(the_vehicle) == rider;
    const bool drives = has_gun && vehicle::driver(the_vehicle) == rider;
    if (its_weapon && at_the_gun) shots::clear_flag(weapon::flags, its_weapon, weapon::SHOWN);
    else if (its_weapon) shots::set_flag(weapon::flags, its_weapon, weapon::SHOWN);
    if (at_the_gun || (drives && !its_weapon)) shots::clear_flag(unit::state_flags, rider, unit::ARMS_SHOWN);
    else shots::set_flag(unit::state_flags, rider, unit::ARMS_SHOWN);
}

void place_rider(CPU* c, u32 the_vehicle, u32 seat, u32 rider) {
    const u32 type = vehicle::type(the_vehicle);
    const bool at_the_gun = vehicle_type::gunner_seat(type) == (s32)seat;
    // a driver away from the gun looks ahead, and so does everyone where there is no gun to turn
    if (vehicle_type::gun_part(type) < 0 || (!at_the_gun && vehicle::driver(the_vehicle) == rider)) {
        turn_with_vehicle(the_vehicle, rider);
    } else {
        // the turret itself turns, and who is in it with it
        if (vehicle_type::species(type) == vehicle::TURRET) vehicle::seat_facing.set(the_vehicle, seat, 0);
        else if (unit::control(rider) == unit::BY_COMPUTER) aim_by_computer(c, the_vehicle, seat, rider);
        else aim_by_player(c, the_vehicle, seat, rider);
        turn_rider(the_vehicle, rider, vehicle::seat_facing(the_vehicle, seat));
    }
    show_arms(the_vehicle, rider);

    copy_place(rider + unit::POSITION, vehicle::seat_place(the_vehicle, seat));
    if (at_the_gun) {                                    // its last shot shakes them
        const Vector shaken = turned(vehicle::turn, the_vehicle, get(vehicle::recoil, the_vehicle), {0, 0, 0});
        const Vector at = vector_at(rider + unit::POSITION);
        write_vector(rider + unit::POSITION, {at.x + shaken.x, at.y + shaken.y, at.z + shaken.z});
    }
    constexpr u32 AHEAD_X = 2, AHEAD_Z = 8;              // of its rotation: the direction it looks in
    const s32 ahead_x = (s16)unit::turned(rider, AHEAD_X), ahead_z = (s16)unit::turned(rider, AHEAD_Z);
    thing::facing.set(rider, (u16)call_game(c, ROUTINE_ANGLE_OF, (u32)ahead_x, (u32)ahead_z));
}

}

// ------------------------------------------------------------------ getting in and out
// GAME 800F3914: a unit sits down in a seat; ENG 80057CC0 has the unit's side of it. A driver has the gun too, as long as
// no one else does.
// in: the vehicle, the unit, the seat
void seat_taken(CPU* c) {
    constexpr u32 DRIVERS_SEAT = 0;
    const u32 the_vehicle = c->r[4], rider = c->r[5], seat = c->r[6], type = vehicle::type(the_vehicle);
    call_game(c, ROUTINE_POINTS_AT, the_vehicle, rider);
    vehicle::seats.set(the_vehicle, seat, rider);
    vehicle::riders.set(the_vehicle, vehicle::riders(the_vehicle) + 1);
    if (setup::players(SETUP) == 1 && unit::control(rider) == unit::BY_PLAYER) tell_name(c, the_vehicle);

    if (seat == DRIVERS_SEAT) {
        vehicle::driver.set(the_vehicle, rider);
        shots::set_flag(unit::state_flags, rider, unit::DRIVES);
        if (!vehicle::gunner(the_vehicle)) vehicle::gunner.set(the_vehicle, rider);
        vehicle::grounded_steps.set(the_vehicle, 0);
    } else if ((s32)seat == vehicle_type::gunner_seat(type)) {
        vehicle::gunner.set(the_vehicle, rider);
    }
    vehicle::seat_facing.set(the_vehicle, seat, (u16)vehicle_type::seat_look(type, seat).rest);
    call_game(c, ROUTINE_PLACE_RIDERS, the_vehicle);
    call_game(c, ROUTINE_STEP_GUN, the_vehicle);
}

// GAME 800F3AF4: a unit leaves its seat. When it was the gunner's, the driver has the gun from now on.
// in: the vehicle, the unit
void seat_left(CPU* c) {
    const u32 the_vehicle = c->r[4], rider = c->r[5];
    const u32 seat = call_game(c, ROUTINE_WHICH_SEAT, the_vehicle, rider);
    call_and_keep_a2(c, ROUTINE_NO_LONGER, the_vehicle, rider);
    const bool drove = vehicle::driver(the_vehicle) == rider;
    if (drove) {
        shots::clear_flag(unit::state_flags, rider, unit::DRIVES);
        vehicle::driver.set(the_vehicle, 0);
    }
    if (vehicle::gunner(the_vehicle) == rider) {
        vehicle::gunner.set(the_vehicle, drove ? 0 : vehicle::driver(the_vehicle));
        vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) & ~vehicle::SHOOTS);
    }
    vehicle::riders.set(the_vehicle, vehicle::riders(the_vehicle) - 1);
    vehicle::seats.set(the_vehicle, seat, 0);
    call_and_keep_a2(c, ROUTINE_SHOW_AGAIN, the_vehicle);
}

// ------------------------------------------------------------------ where they are
// GAME 800F3BC8: where in the world a vehicle's seats are, the middle of its shape and what else moves along with it.
// in: the vehicle
void place_seats(CPU* c) {
    constexpr u32 PICTURES = 2;
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle), seats = vehicle_type::seats(type);
    if (vehicle::species(the_vehicle) == WALKER) place_legs(the_vehicle);
    for (u32 seat = 0; seat < seats; seat++)
        place_in_world(the_vehicle, vehicle_type::seat_at(type, seat), vehicle::seat_place(the_vehicle, seat));
    place_in_world(the_vehicle, type + vehicle_type::BOX_MIDDLE, vehicle::stands_at.at(the_vehicle, 0));
    if (vehicle::number(the_vehicle) != BOMBER) return;
    for (u32 i = 0; i < PICTURES; i++)
        place_in_world(the_vehicle, PICTURE_POINTS + i * position::SIZE, PICTURES_AT + i * position::SIZE);
}

// GAME 800F41EC: everyone in a vehicle goes where their seat is and looks where they aim. in: the vehicle
void place_riders(CPU* c) {
    const u32 the_vehicle = c->r[4];
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++)
        if (const u32 rider = vehicle::seats(the_vehicle, seat)) place_rider(c, the_vehicle, seat, rider);
}

// GAME 800F49A8. in: nothing that counts, an angle within a round to either side. out: the same angle, from half a round
// to the left (below 0) to half a round to the right; 0 for one further away
u32 half_round(CPU* c) {
    const s32 angle = (s16)c->r[5];
    if (angle < -ROUND || angle >= ROUND) return 0;
    return (u32)(angle >= ROUND / 2 ? angle - ROUND : angle < -ROUND / 2 ? angle + ROUND : angle);
}

// GAME 800F4A18: whether a seat lets who sits there look at an angle.
// in: the vehicle, the angle, the seat. out: 1 it does
u32 can_look(CPU* c) {
    const s32 angle = (s32)(c->r[5] & ANGLE_MASK);
    const vehicle_type::SeatLook look = vehicle_type::seat_look(vehicle::type(c->r[4]), c->r[6] & 0xFFFF);
    if (look.closed_from == look.closed_to) return 1;
    if (look.closed_from < look.closed_to) return angle < look.closed_from || angle > look.closed_to;
    return angle > look.closed_to && angle < look.closed_from;   // what is closed goes round past 0
}

// ------------------------------------------------------------------ crates
// GAME 800F56C0: a vehicle with a driver and with room for it picks up a crate that lies about: not one on a pad, one that
// falls or one that someone has.
// in: the vehicle, the crate or 0. out: 1 it has it now
u32 pick_up(CPU* c) {
    const u32 the_vehicle = c->r[4], one = c->r[5], had = vehicle::crates(the_vehicle);
    if (!vehicle::driver(the_vehicle) || !one) return 0;
    if (crate::flags(one) & (crate::STAYS | crate::PARACHUTE)) return 0;
    if (had >= vehicle_type::most_crates(vehicle::type(the_vehicle))) return 0;
    if (crate::on_pad(one) != crate::NO_PAD || (crate::state(one) & crate::LOOSE) || crate::holder(one)) return 0;
    call_game(c, ROUTINE_CRATE_INTO, one, the_vehicle);
    if (crate::vehicle(one) != the_vehicle) return 0;
    call_game(c, ROUTINE_POINTS_AT, the_vehicle, one);
    vehicle::crate_at.set(the_vehicle, vehicle::crates(the_vehicle), one);
    vehicle::crates.set(the_vehicle, vehicle::crates(the_vehicle) + 1);
    return 1;
}

// GAME 800F5808: it drops all it has. in: the vehicle
void drop_crates(CPU* c) {
    const u32 the_vehicle = c->r[4];
    for (u32 i = 0; i < vehicle::crates(the_vehicle); i++) {
        const u32 one = vehicle::crate_at(the_vehicle, i);
        call_game(c, ROUTINE_NO_LONGER, the_vehicle, one);
        call_game(c, ROUTINE_CRATE_OUT, one);
        vehicle::crate_at.set(the_vehicle, i, 0);
    }
    vehicle::crates.set(the_vehicle, 0);
}

}
