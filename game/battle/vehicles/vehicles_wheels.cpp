// vehicles_wheels.cpp - the rewrite, family OURS_VEHICLES: how a vehicle that moves begins and ends, its step, and its wheels.
//
// Such a vehicle is as many as six wheels, or points where it stands or hovers, held together by springs. What its driver
// asks for ends up as a drive of each wheel and an angle it points at (each species' STEERS). Then forces act on each wheel:
// gravity, what turns the whole vehicle, the drive, and what keeps a wheel from moving aside. The wheels move, the ground
// stops them, and the vehicle's place and turn are found again from where they are.
//
// Up is negative, as everywhere in the game. A wheel's velocity is in 64ths of the map's unit.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"

namespace vehicles_ours {
using shots::along;
using shots::copy_place;
using shots::cosine;
using shots::ONE;
using shots::scaled;
using shots::sine;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 MOVING_ROUTINES = ra(0x800C6B44u);      // the table of a vehicle that moves; its species then has its own
const u32 GRAVITY = ra(0x800BE800u);              // what it adds to a velocity in a step
const u32 MILLISECONDS = ra(0x800BDF9Cu);         // the battle's clock

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE = ra(0x800F2B34u);         // (a record, a number, a place): `make`, the same for all vehicles
const u32 ROUTINE_END = ra(0x800F2F80u);          // (a vehicle, 0): `end`
const u32 ROUTINE_STEP = ra(0x800F31C8u);         // (a vehicle): `step`, 0 it is no more
const u32 ROUTINE_FALL_ASLEEP = ra(0x800F9774u);  // (a vehicle): one that has stood still for a while does not move any more
const u32 ROUTINE_UNTANGLE = ra(0x800FB6C8u);     // (a vehicle): one whose wheels got past each other stands straight again
const u32 ROUTINE_PLACE_SEATS = ra(0x800F3BC8u);  // (a vehicle)
const u32 ROUTINE_PLACE_RIDERS = ra(0x800F41ECu); // (a vehicle)
const u32 ROUTINE_STEP_GUN = ra(0x800F4A90u);     // (a vehicle)
const u32 ROUTINE_STEP_SOUNDS = ra(0x800F5880u);  // (a vehicle)
const u32 ROUTINE_TRAIL_OF_WHEELS = ra(0x800FAB40u); // (a vehicle): what its wheels throw up
const u32 ROUTINE_ON_SQUARE = ra(0x80075994u);    // (a thing, 0): notes which square of ground it is on now
const u32 ROUTINE_OFF_SQUARE = ra(0x80075A48u);   // (a thing): the same for one beyond the edge of the map
const u32 ROUTINE_ROOT = ra(0x80023180u);         // (a number): its square root
const u32 ROUTINE_UNIT_LENGTH = ra(0x80022C7Cu);  // (three numbers, where to): the same direction, 4096 long
const u32 ROUTINE_MATRIX = ra(0x800B1190u);       // (three angles, where the matrix goes)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu); // (a place): the ground's height there
const u32 ROUTINE_GROUND_NORMAL = ra(0x800A9794u); // (x, z, where to): the direction square to the ground
const u32 ROUTINE_TOO_STEEP = ra(0x800A9858u);    // (x, z): 1 where no one can stand
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_BODY_SIDES = ra(0x8007EBD0u);   // (a body, how wide, high and long: three s16)
const u32 ROUTINE_BODY_TURNS = ra(0x80081CDCu);   // (a thing, three angles): its body goes where it is, turned by those

// ---- three numbers at a time, each kept to 16 bits as the game keeps them
Vector plus(const Vector& a, const Vector& b) { return {(s16)(a.x + b.x), (s16)(a.y + b.y), (s16)(a.z + b.z)}; }
Vector minus(const Vector& a, const Vector& b) { return {(s16)(a.x - b.x), (s16)(a.y - b.y), (s16)(a.z - b.z)}; }
Vector way_between(const Vector& from, const Vector& to) {
    return {shots::apart(to.x, from.x), shots::apart(to.y, from.y), shots::apart(to.z, from.z)};
}
s32 length(CPU* c, const Vector& v) { return (s32)call_game(c, ROUTINE_ROOT, (u32)(v.x * v.x + v.y * v.y + v.z * v.z)); }

Vector to_unit_length(CPU* c, const Vector& v) {
    const StackRoom room(c, 2 * 8);
    const u32 written_at = room.address() + 8;
    write_vector(room.address(), v);
    call_game(c, ROUTINE_UNIT_LENGTH, room.address(), written_at);
    return vector_at(written_at);
}
Vector normal_of_ground(CPU* c, const Vector& place) {
    const StackRoom room(c, 8);
    call_game(c, ROUTINE_GROUND_NORMAL, (u32)place.x, (u32)place.z, room.address());
    return vector_at(room.address());
}
bool too_steep(CPU* c, const Vector& place) { return call_game(c, ROUTINE_TOO_STEEP, (u32)place.x, (u32)place.z); }

// one of the three axes of a vehicle's model, as its turn has it: across it, down through it, along it
enum Axis : u32 { ACROSS = 0, ALONG = 2 };
Vector axis_of(u32 the_vehicle, Axis which) {
    return {vehicle::turn(the_vehicle, which), vehicle::turn(the_vehicle, 3 + which), vehicle::turn(the_vehicle, 6 + which)};
}
Vector turned(u32 the_vehicle, const Vector& v) { return shots::turned(vehicle::turn, the_vehicle, v, {0, 0, 0}); }

bool has_flag(u32 the_vehicle, u32 wheel, u16 flag) { return vehicle::wheel_flags(the_vehicle, wheel) & flag; }
void set_flag(u32 the_vehicle, u32 wheel, u16 flag, bool on) {
    const u16 flags = vehicle::wheel_flags(the_vehicle, wheel);
    vehicle::wheel_flags.set(the_vehicle, wheel, on ? flags | flag : flags & ~flag);
}

// ---------------------------------------------------------------- the parts of make_moving()
// how far each wheel is from each other in its model: the springs keep them so
void measure_gaps(CPU* c, u32 the_vehicle, u32 type) {
    const auto wheel = [type](u32 which) { return vector_at(vehicle_type::wheel_at(type, which)); };
    for (u32 i = 0; i < vehicle::MOST_WHEELS; i++)
        for (u32 j = 0; j < vehicle::MOST_WHEELS; j++)
            vehicle::wheel_gap.set(the_vehicle, vehicle::MOST_WHEELS * i + j, (s16)length(c, way_between(wheel(j), wheel(i))));
}

void place_wheels(u32 the_vehicle, u32 type, const Vector& place) {
    for (u32 wheel = 0; wheel < vehicle::MOST_WHEELS; wheel++) {
        clear_position(vehicle::wheel_speed(the_vehicle, wheel));
        write_vector(vehicle::wheel_place(the_vehicle, wheel), plus(place, vector_at(vehicle_type::wheel_at(type, wheel))));
        vehicle::wheel_drive.set(the_vehicle, wheel, 0);
        vehicle::wheel_angle.set(the_vehicle, wheel, 0);
        vehicle::wheel_flags.set(the_vehicle, wheel, 0);
    }
}

void stand_straight_and_still(u32 the_vehicle) {
    for (const u32 at : {vehicle::force.at(the_vehicle, 0), the_vehicle + vehicle::ANGLES, the_vehicle + vehicle::VELOCITY,
                         vehicle::spare_words.at(the_vehicle, 0), vehicle::turning_force.at(the_vehicle, 0),
                         the_vehicle + vehicle::LEANS})
        clear_position(at);
    for (u32 i = 0; i < 9; i++) vehicle::turn.set(the_vehicle, i, i % 4 ? 0 : ONE);
}

void make_box(CPU* c, u32 the_vehicle, u32 type) {
    const u32 its_body = the_vehicle + vehicle::BODY;
    const StackRoom sides(c, 8);
    body::shape.set(its_body, body::BOX);
    write_vector(sides.address(), shots::get(vehicle_type::box, type));
    call_game(c, ROUTINE_BODY_SIDES, its_body, sides.address());
    call_game(c, ROUTINE_BODY_MIDDLE, its_body, type + vehicle_type::BOX_MIDDLE);
    body::thing.set(its_body, the_vehicle);
    call_game(c, ROUTINE_BODY_TURNS, the_vehicle, the_vehicle + vehicle::ANGLES);
}

// a gun that shoots one by one pushes the vehicle back the most
void set_kick(u32 the_vehicle) {
    constexpr u16 ONE_SHOT = 680, FOUR_SHOTS = 520;
    const u32 gun = vehicle::weapon(the_vehicle), burst = gun ? weapon_type::burst(weapon::type(gun)) : 0;
    if (burst == 1) vehicle::kick.set(the_vehicle, ONE_SHOT);
    if (burst == 4) vehicle::kick.set(the_vehicle, FOUR_SHOTS);
}

// ---------------------------------------------------------------- the parts of step_moving()
void work_the_engine(u32 the_vehicle) {
    const s32 going = vehicle::driving_speed(the_vehicle), fastest = vehicle_type::speed(vehicle::type(the_vehicle));
    const s16 effort = (s16)((going < 0 ? -going : going) * 64 / fastest);
    vehicle::engine_effort.set(the_vehicle, effort > ONE ? ONE : effort);
}

void see_if_it_stands(u32 the_vehicle) {
    bool stands = false;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) stands |= has_flag(the_vehicle, wheel, vehicle::ON_GROUND);
    const u16 flags = vehicle::flags(the_vehicle);
    vehicle::flags.set(the_vehicle, stands ? flags | vehicle::STANDS : flags & ~vehicle::STANDS);
    vehicle::grounded_steps.set(the_vehicle, stands ? vehicle::grounded_steps(the_vehicle) + 1 : 0);
}

// What its driver's buttons ask of it. The stick counts only when it is pushed all the way.
// An aeroplane has no other way to go than its button, and a helicopter in the air none but its stick
void read_controls(u32 the_vehicle) {
    constexpr s32 ALL_THE_WAY = 126;
    const u32 driver = vehicle::driver(the_vehicle);
    vehicle::controls.set(the_vehicle, 0);
    if (!driver) return;
    const u16 held = unit::buttons_held(driver);
    if (held & unit::LOOK_ABOUT) return;
    const s32 aside = unit::pad_x(driver), ahead = unit::pad_z(driver), species = vehicle::species(the_vehicle);
    u32 asked = 0;
    if (held & unit::DRIVE_BUTTON) asked |= vehicle::GO;
    if (ahead > ALL_THE_WAY) asked |= vehicle::PAD_AHEAD;
    if (ahead < -ALL_THE_WAY) asked |= vehicle::PAD_BACK;
    if (aside < -ALL_THE_WAY) asked |= vehicle::PAD_LEFT;
    if (aside > ALL_THE_WAY) asked |= vehicle::PAD_RIGHT;
    if (held & unit::KEEP_FACING) asked |= vehicle::HAND_BRAKE;
    const bool pad_ahead = asked & vehicle::PAD_AHEAD;
    if (species == vehicle::HELICOPTER) {
        if (unit::buttons_pressed(driver) & unit::DRIVE_BUTTON) asked |= vehicle::TAKE_OFF;
        if (vehicle::wheels_down(the_vehicle)) asked = pad_ahead ? asked | vehicle::GO : asked & ~vehicle::GO;
    } else if (species != vehicle::PLANE && pad_ahead) {
        asked |= vehicle::GO;
    }
    if (asked & vehicle::PAD_BACK) asked |= vehicle::GO_BACK;
    vehicle::controls.set(the_vehicle, asked);
}

// the height of the lower side of its body
u16 lower_side_of(u32 its_body) {
    const u16 middle = (u16)body::y(its_body);
    switch (body::shape(its_body)) {
    case body::BALL: return (u16)(middle + body::radius(its_body));
    case body::PILLAR: return (u16)(middle + (body::pillar_height(its_body) >> 1));
    case body::BOX: return (u16)(middle + (body::box_height(its_body) >> 1));
    case body::NONE: return middle;
    default: return 0;
    }
}

void remember_last_step(u32 the_vehicle) {
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++)
        copy_place(vehicle::wheel_last_place(the_vehicle, wheel), vehicle::wheel_place(the_vehicle, wheel));
    copy_place(the_vehicle + vehicle::LAST_PLACE, the_vehicle + vehicle::POSITION);
    vehicle::lowest.set(the_vehicle, lower_side_of(the_vehicle + vehicle::BODY));
}

void move(CPU* c, u32 the_vehicle) {
    if (!vehicle::moves(the_vehicle)) return;
    const auto do_its = [&](Method method) { call_method(c, the_vehicle, method); };
    const auto is_on_map = [the_vehicle] { return !vehicle::off_map(the_vehicle); };
    remember_last_step(the_vehicle);
    if (vehicle::flags(the_vehicle) & vehicle::TIMED) vehicle::controls.set(the_vehicle, 0);
    do_its(STEERS);
    do_its(MOVE_WHEELS);
    if (is_on_map()) do_its(STAY_ON_GROUND);
    do_its(STAY_ON_MAP);
    do_its(FIND_TURN);
    if (is_on_map()) do_its(STAY_OFF_THINGS);
    call_game(c, ROUTINE_TRAIL_OF_WHEELS, the_vehicle);
    do_its(TURN_RADIUS);
    write_vector(the_vehicle + vehicle::POSITION, shots::turned(vehicle::turn, the_vehicle, shots::get(vehicle::from_middle, the_vehicle),
                                                                shots::get(vehicle::middle, the_vehicle)));
}

void note_its_square(CPU* c, u32 the_vehicle) {
    if (!vehicle::off_map(the_vehicle)) {
        call_game(c, ROUTINE_ON_SQUARE, the_vehicle, 0);
        return;
    }
    call_game(c, ROUTINE_OFF_SQUARE, the_vehicle);
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++)
        if (const u32 rider = vehicle::seats(the_vehicle, seat)) call_game(c, ROUTINE_OFF_SQUARE, rider);
}

// ---------------------------------------------------------------- the parts of move_wheels()
// One that leans too far is pushed back
void straighten(u32 the_vehicle) {
    constexpr s32 TOO_FAR = 700, BACK_BY = 200;
    const auto against = [](s32 lean) { return lean > TOO_FAR ? -BACK_BY : lean < -TOO_FAR ? BACK_BY : 0; };
    const Fields<s16>& turning = vehicle::turning_force;
    turning.set(the_vehicle, 2, (s16)(turning(the_vehicle, 2) + against(vehicle::lean_aside(the_vehicle))));
    turning.set(the_vehicle, 0, (s16)(turning(the_vehicle, 0) + against(vehicle::lean_forwards(the_vehicle))));
}

// The force that turning the whole vehicle around an axis is for one of its wheels
Vector force_of_turn(const Vector& axis, const Vector& from_middle, s32 strength) {
    const Vector way = square_to_both(axis, from_middle);
    return {way.x * strength >> 6, way.y * strength >> 6, way.z * strength >> 6};
}

// all that moves a wheel wherever it is
Vector force_everywhere(u32 the_vehicle, const Vector& place) {
    constexpr Vector UPRIGHT = {0, ONE, 0};
    const Vector from_middle = minus(place, shots::get(vehicle::middle, the_vehicle));
    const s32 facing = vehicle::facing(the_vehicle);
    Vector force = shots::get(vehicle::force, the_vehicle);
    const auto turn_around = [&](const Vector& axis, s32 strength) {
        if (strength) force = plus(force, force_of_turn(axis, from_middle, strength));
    };
    turn_around(UPRIGHT, vehicle::turning_force(the_vehicle, 1));
    turn_around(axis_of(the_vehicle, ACROSS), vehicle::turning_force(the_vehicle, 0));
    turn_around(axis_of(the_vehicle, ALONG), vehicle::turning_force(the_vehicle, 2));
    turn_around({cosine(facing), 0, -sine(facing)}, vehicle::tipping_force(the_vehicle));
    return force;
}

// Whether it slides after moving aside so fast. The back wheels do too when the driver pulls the hand brake
bool slides_now(u32 the_vehicle, u32 wheel, s32 aside) {
    const s32 fast = aside < 0 ? -aside : aside;
    const u32 species = vehicle::species(the_vehicle);
    if ((species == vehicle::FOUR_WHEELS || species == vehicle::TWO_WHEELS) && vehicle::controls(the_vehicle) & vehicle::HAND_BRAKE &&
        vector_at(vehicle_type::wheel_at(vehicle::type(the_vehicle), wheel)).z < 0)
        set_flag(the_vehicle, wheel, vehicle::SLIDES, true);
    if (has_flag(the_vehicle, wheel, vehicle::SLIDES)) {
        if (fast <= vehicle::slides_until(the_vehicle)) set_flag(the_vehicle, wheel, vehicle::SLIDES, false);
        return true;
    }
    if (fast < vehicle::slides_from(the_vehicle)) return false;
    set_flag(the_vehicle, wheel, vehicle::SLIDES, true);
    return false;
}

// the drive along the way the wheel points; uphill the engine makes up for the slope
s32 drive_of(u32 the_vehicle, u32 wheel, const Vector& ahead) {
    const s32 drive = vehicle::wheel_drive(the_vehicle, wheel);
    const bool helps = drive * ahead.y < 0 && vehicle::controls(the_vehicle) & (vehicle::GO | vehicle::GO_BACK);
    return helps ? (s16)(drive - ((s32)mem_read32(GRAVITY) * ahead.y >> 12)) : drive;
}

void throw_up_dust(CPU* c, u32 place) {
    constexpr u32 DUST = 16;
    if (mem_read32(BATTLE_CLOCK) & 1) effect_over(c, DUST, place);
}

// what the ground adds to that for a wheel that is on it
Vector force_on_ground(CPU* c, u32 the_vehicle, u32 wheel, const Vector& place, Vector force) {
    const Vector normal = normal_of_ground(c, place);
    const s32 points_at = vehicle::wheel_angle(the_vehicle, wheel);
    const Vector ahead = turned(the_vehicle, {sine(points_at), 0, cosine(points_at)}), aside = square_to_both(normal, ahead);
    const s32 moves_aside = (s16)along(vector_at(vehicle::wheel_speed(the_vehicle, wheel)), aside);
    const s32 grip = slides_now(the_vehicle, wheel, moves_aside) ? vehicle::grip_sliding(the_vehicle) : vehicle::grip(the_vehicle);
    force = plus(force, scaled(aside, (s16)-(s16)(moves_aside * grip >> 12)));

    const u16 lost = vehicle::species(the_vehicle) == vehicle::PLANE ? vehicle::SLIDES : vehicle::SLIDES | vehicle::ON_STEEP;
    if (has_flag(the_vehicle, wheel, lost)) {
        throw_up_dust(c, vehicle::wheel_place(the_vehicle, wheel));
        return force;
    }
    return plus(force, scaled(ahead, drive_of(the_vehicle, wheel, ahead)));
}

// Springs between every two wheels, which also slow them down as they come closer or part
void pull_together(CPU* c, u32 the_vehicle, Vector (&forces)[vehicle::MOST_WHEELS], u32 wheels) {
    constexpr s32 STRENGTH = 16, SLOWS_BY = 25;          // of a unit of length; of 256
    const auto place = [the_vehicle](u32 wheel) { return vector_at(vehicle::wheel_place(the_vehicle, wheel)); };
    const auto speed = [the_vehicle](u32 wheel) { return vector_at(vehicle::wheel_speed(the_vehicle, wheel)); };
    for (u32 i = 0; i + 1 < wheels; i++)
        for (u32 j = i + 1; j < wheels; j++) {
            const Vector way = minus(place(i), place(j)), direction = to_unit_length(c, way);
            const s32 too_long = length(c, way) - vehicle::wheel_gap(the_vehicle, vehicle::MOST_WHEELS * i + j);
            const s32 parting = (s16)along(minus(speed(i), speed(j)), direction);
            const s16 pull = (s16)((s16)(-too_long * STRENGTH) - (parting * SLOWS_BY >> 8));
            forces[i] = plus(forces[i], scaled(direction, pull));
            forces[j] = plus(forces[j], scaled(direction, (s16)-pull));
        }
}

// ---------------------------------------------------------------- the parts of stay_on_ground()
// What is left of the velocity of a wheel that has come into the ground, `into` it so fast. One that walks stops dead
// where it can stand
Vector stopped_by_ground(CPU* c, u32 the_vehicle, u32 wheel, const Vector& place, const Vector& speed, const Vector& normal, s32 into) {
    const u32 species = vehicle::species(the_vehicle);
    const bool steep = too_steep(c, place), walks = species == vehicle::WALKER || species == vehicle::BOSS;
    set_flag(the_vehicle, wheel, vehicle::ON_STEEP, steep);
    if (steep) vehicle::last_on_slope.set(the_vehicle, mem_read32(MILLISECONDS));
    if (walks && !steep) return {speed.x, 0, speed.z};
    return plus(speed, scaled(normal, (s16)-into));
}

}  // namespace

// ------------------------------------------------------------------ how it begins and ends
// GAME 800F75DC: makes a vehicle that moves, on its wheels and at rest. in: the record, its number, a place.
// out: the record
u32 make_moving(CPU* c) {
    constexpr s16 HOLDS = 3000, HOLDS_SLIDING = 800, SLIDES_FROM = 4000, SLIDES_UNTIL = 300;
    const u32 the_vehicle = c->r[4], place = c->r[6];
    call_game(c, ROUTINE_MAKE, the_vehicle, c->r[5], place);
    const u32 type = vehicle::type(the_vehicle), wheels = vehicle_type::wheels(type);
    vehicle::routines.set(the_vehicle, MOVING_ROUTINES);
    vehicle::wheels.set(the_vehicle, (u16)wheels);
    vehicle::share_of_wheel.set(the_vehicle, (u16)(ONE / wheels));
    vehicle::wheels_down.set(the_vehicle, (u16)wheels);
    measure_gaps(c, the_vehicle, type);
    place_wheels(the_vehicle, type, vector_at(place));
    stand_straight_and_still(the_vehicle);
    copy_place(vehicle::middle.at(the_vehicle, 0), place);
    write_vector(vehicle::from_middle.at(the_vehicle, 0), {0, 0, 0});
    vehicle::moves.set(the_vehicle, vehicle::JUST_WOKEN);
    vehicle::driving_speed.set(the_vehicle, 0);
    vehicle::off_map.set(the_vehicle, 0);
    vehicle::tipping_force.set(the_vehicle, 0);
    make_box(c, the_vehicle, type);
    vehicle::grip.set(the_vehicle, HOLDS);
    vehicle::grip_sliding.set(the_vehicle, HOLDS_SLIDING);
    vehicle::slides_from.set(the_vehicle, SLIDES_FROM);
    vehicle::slides_until.set(the_vehicle, SLIDES_UNTIL);
    set_kick(the_vehicle);
    return the_vehicle;
}

// GAME 800F77F8 (END). in: the vehicle, shots::FREE_ITS_PLACE or 0
void end_moving(CPU* c) { end_as(c, MOVING_ROUTINES, ROUTINE_END); }

// ------------------------------------------------------------------ its step
// GAME 800F784C (STEP). in: the vehicle. out: 0 when it is no more
u32 step_moving(CPU* c) {
    const u32 the_vehicle = c->r[4];
    if (!call_game(c, ROUTINE_STEP, the_vehicle)) return 0;
    work_the_engine(the_vehicle);
    see_if_it_stands(the_vehicle);
    read_controls(the_vehicle);
    call_game(c, ROUTINE_FALL_ASLEEP, the_vehicle);
    call_game(c, ROUTINE_UNTANGLE, the_vehicle);
    move(c, the_vehicle);
    call_game(c, ROUTINE_PLACE_SEATS, the_vehicle);
    call_method(c, the_vehicle, PLACE_PARTS);
    call_game(c, ROUTINE_PLACE_RIDERS, the_vehicle);
    call_method(c, the_vehicle, TURN_GUN);
    call_game(c, ROUTINE_STEP_GUN, the_vehicle);
    call_game(c, ROUTINE_STEP_SOUNDS, the_vehicle);
    note_its_square(c, the_vehicle);
    return 1;
}

// GAME 800F7E60 (TURN_GUN): what its gunner aims with is turned as the vehicle is, and if that weapon turns on its mount
// also to where the gunner looks. in: the vehicle
void turn_gun(CPU* c) {
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle), manned = vehicle::weapon_manned(the_vehicle);
    const bool turns = (manned == vehicle::weapon(the_vehicle) && vehicle_type::weapon_turns(type)) ||
                       (manned == vehicle::second_weapon(the_vehicle) && vehicle_type::second_weapon_turns(type));
    const Fields<s16>& gun = vehicle::body_turn;
    if (turns) {
        const StackRoom angles(c, 8);
        write_vector(angles.address(), {0, vehicle::weapon_facing(the_vehicle), 0});
        call_game(c, ROUTINE_MATRIX, angles.address(), gun.at(the_vehicle, 0));
        for (u32 column = 0; column < 3; column++) {
            const Vector now = turned(the_vehicle, {gun(the_vehicle, column), gun(the_vehicle, 3 + column), gun(the_vehicle, 6 + column)});
            gun.set(the_vehicle, column, (s16)now.x);
            gun.set(the_vehicle, 3 + column, (s16)now.y);
            gun.set(the_vehicle, 6 + column, (s16)now.z);
        }
    } else {
        for (u32 i = 0; i < 9; i++) gun.set(the_vehicle, i, vehicle::turn(the_vehicle, i));
    }
    for (u32 i = 0; i < 9; i++) vehicle::aim_tilt.set(the_vehicle, i, i % 4 ? 0 : ONE);
}

// ------------------------------------------------------------------ its wheels
// GAME 800F8190 (MOVE_WHEELS): what acts on each wheel, and how far that takes it. in: the vehicle
void move_wheels(CPU* c) {
    const u32 the_vehicle = c->r[4], species = vehicle::species(the_vehicle), wheels = vehicle::wheels(the_vehicle);
    const bool flies = species == vehicle::PLANE && !vehicle::wheels_down(the_vehicle);
    if (!flies) straighten(the_vehicle);
    if (species != vehicle::SAUCER) vehicle::force.set(the_vehicle, 1, (s16)(vehicle::force(the_vehicle, 1) + mem_read16(GRAVITY)));

    Vector forces[vehicle::MOST_WHEELS];
    for (u32 wheel = 0; wheel < wheels; wheel++) {
        const Vector place = vector_at(vehicle::wheel_place(the_vehicle, wheel));
        forces[wheel] = force_everywhere(the_vehicle, place);
        if (has_flag(the_vehicle, wheel, vehicle::ON_GROUND)) forces[wheel] = force_on_ground(c, the_vehicle, wheel, place, forces[wheel]);
    }
    pull_together(c, the_vehicle, forces, wheels);

    clear_position(vehicle::force.at(the_vehicle, 0));
    clear_position(vehicle::turning_force.at(the_vehicle, 0));
    vehicle::tipping_force.set(the_vehicle, 0);
    for (u32 wheel = 0; wheel < wheels; wheel++) {
        const u32 its_speed = vehicle::wheel_speed(the_vehicle, wheel), its_place = vehicle::wheel_place(the_vehicle, wheel);
        const Vector speed = plus(vector_at(its_speed), forces[wheel]);
        write_vector(its_speed, speed);
        write_vector(its_place, plus(vector_at(its_place), {speed.x >> 6, speed.y >> 6, speed.z >> 6}));
    }
}

// GAME 800FB28C (BEFORE_STEPS). in: the vehicle
void before_steps(CPU* c) { vehicle::word_776.set(c->r[4], 0); }

// GAME 800F8C48 (STAY_ON_GROUND): a wheel that is under the ground comes back up to it, and does not go deeper. in: the vehicle
void stay_on_ground(CPU* c) {
    const u32 the_vehicle = c->r[4];
    vehicle::wheels_down.set(the_vehicle, 0);
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const u32 its_place = vehicle::wheel_place(the_vehicle, wheel), its_speed = vehicle::wheel_speed(the_vehicle, wheel);
        const Vector place = vector_at(its_place), speed = vector_at(its_speed);
        const s32 deep = place.y - (s32)call_game(c, ROUTINE_GROUND_HEIGHT, its_place);
        set_flag(the_vehicle, wheel, vehicle::ON_GROUND, deep > 0);
        if (deep <= 0) continue;
        vehicle::wheels_down.set(the_vehicle, vehicle::wheels_down(the_vehicle) + 1);
        const Vector normal = normal_of_ground(c, place);
        const s32 into = along(speed, normal);
        if (into < 0) write_vector(its_speed, stopped_by_ground(c, the_vehicle, wheel, place, speed, normal, into));
        write_vector(its_place, plus(place, scaled(normal, (s16)-(s16)(deep * normal.y >> 12))));
    }
}

}  // namespace vehicles_ours
