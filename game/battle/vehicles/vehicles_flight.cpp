// vehicles_flight.cpp - the rewrite, family OURS_VEHICLES: the species that fly, the aeroplane and the helicopter: how each
// begins and ends, and what its driver's wishes (vehicle::controls) do to it on the ground and in the air.
//
// On the ground both are vehicles on four wheels. In the air forces move them instead, and they turn by leaning: what the
// pad asks for is an angle to lean aside or forwards at, and they turn the more the more they lean aside.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"
#include <algorithm>
#include <cstdlib>

namespace vehicles_ours {
using shots::along;
using shots::cosine;
using shots::ONE;
using shots::scaled;
using shots::sine;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 AEROPLANE_ROUTINES = ra(0x800C6ED4u), HELICOPTER_ROUTINES = ra(0x800C731Cu);
const u32 GRAVITY = ra(0x800BE800u);              // s16, what it adds to a velocity in a step
const u32 MIDDLE_OF_AEROPLANE = ra(0x800C6EC4u);  // the way from its place to the middle of its body, a position

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE_FOUR_WHEELS = ra(0x800FBA64u); // (a record, a number, a place): `make_four_wheels`
const u32 ROUTINE_END_FOUR_WHEELS = ra(0x800FBAC8u); // (a vehicle, 0): `end_four_wheels`
const u32 ROUTINE_STEER_FOUR_WHEELS = ra(0x800FBB1Cu); // (a vehicle): `steer_four_wheels`
const u32 ROUTINE_TURN_RADIUS = ra(0x800FBE34u);  // (a vehicle): `turn_radius_of_wheels`
const u32 ROUTINE_STAY_ON_MAP = ra(0x800F98ECu);  // (a vehicle): `stay_on_map`
const u32 ROUTINE_FLY_AEROPLANE = ra(0x800FC988u), ROUTINE_FLY_HELICOPTER = ra(0x800FFD38u); // (a vehicle): `fly_...`
const u32 ROUTINE_COME_BACK = ra(0x800FD66Cu), ROUTINE_COME_BACK_SLOWLY = ra(0x80100CF0u); // (a vehicle): `come_back...`
const u32 ROUTINE_STOP_TURNING = ra(0x800FD308u); // (a vehicle): `stop_turning_in_air`; 8010098C is the same
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_UNIT_LENGTH = ra(0x80022C7Cu);  // (three numbers, where to): the same direction, 4096 long
const u32 ROUTINE_ROOT = ra(0x80023180u);         // (a number): its square root
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu); // (a place): the ground's height there

s32 gravity() { return (s16)mem_read16(GRAVITY); }
Vector velocity_of(u32 the_vehicle) { return vector_at(the_vehicle + vehicle::VELOCITY); }
bool wishes(u32 the_vehicle, u32 for_what) { return vehicle::controls(the_vehicle) & for_what; }
bool has_flag(u32 the_vehicle, u16 flag) { return vehicle::flags(the_vehicle) & flag; }
void set_flag(u32 the_vehicle, u16 flag) { vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) | flag); }
void clear_flag(u32 the_vehicle, u16 flag) { vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) & ~flag); }

// one of the three axes of its model, as it is turned: across it, down through it, along it
enum Axis : u32 { ACROSS = 0, DOWN = 1, AHEAD = 2 };
Vector axis_of(u32 the_vehicle, Axis which) {
    return {vehicle::turn(the_vehicle, which), vehicle::turn(the_vehicle, 3 + which), vehicle::turn(the_vehicle, 6 + which)};
}

// ---------------------------------------------------------------- forces
// One more, so strong along a direction
void push(u32 the_vehicle, const Vector& direction, s32 strength) {
    const Vector force = shots::get(vehicle::force, the_vehicle), more = scaled(direction, (s16)strength);
    shots::set(vehicle::force, the_vehicle, {force.x + more.x, force.y + more.y, force.z + more.z});
}
void lift(u32 the_vehicle, s32 upwards) { vehicle::force.set(the_vehicle, 1, (s16)(vehicle::force(the_vehicle, 1) - upwards)); }

// the air holds it back, the more the faster it is
void hold_back(u32 the_vehicle, u32 type) { push(the_vehicle, velocity_of(the_vehicle), -vehicle_type::drag(type)); }

// and its wings keep it from going along an axis square to them: a share of that speed, of 4096
void hold_wings(u32 the_vehicle, const Vector& axis, const Vector& against) {
    constexpr s32 HELD = 1000;
    push(the_vehicle, against, -(s16)((s16)along(velocity_of(the_vehicle), axis) * HELD >> 12));
}
void hold_wings(u32 the_vehicle) { hold_wings(the_vehicle, axis_of(the_vehicle, DOWN), axis_of(the_vehicle, DOWN)); }

bool is_below_top(u32 the_vehicle, u32 type) { return thing::y(the_vehicle) > -vehicle_type::highest(type); }

// Above the top of its flight it stops climbing, and is not turned upwards any more
void stay_below_top(u32 the_vehicle, u32 type, s32 lean_aside, s32& lean_forwards) {
    constexpr s32 PUSH = 200;
    if (thing::y(the_vehicle) >= -vehicle_type::highest(type)) return;
    const s32 climbs = -velocity_of(the_vehicle).y;
    if (climbs > 0 && vehicle::force(the_vehicle, 1) < climbs / 2 - gravity()) lift(the_vehicle, -PUSH);
    if (!lean_aside && lean_forwards > 0) lean_forwards = 0;
}

// ---------------------------------------------------------------- leaning
// An angle of 4096 to a round as one from -2047 to 2048
s32 either_way(s32 angle) {
    const s32 round = angle & (ONE - 1);
    return round > ONE / 2 ? round - ONE : round;
}

// how fast its lean changes at most, and by how much that speed does in a step: as it leans, or as it comes back
struct Pace { s16 most, by; };
Pace pace(const Field<s16>& most, const Field<s16>& by, u32 type) { return {most(type), by(type)}; }

// How much faster or slower it is to lean over in this step, to come to an angle that is so far away and stop there.
// A speed is in 64ths of the angle it changes in a step
s32 change_of_speed(s32 speed, s32 to_go, const Pace& its_pace) {
    constexpr s32 CLOSE = 12;
    const s32 arrives = (s16)(64 * to_go - speed), faster = to_go < 0 ? (s16)-its_pace.by : its_pace.by;
    if (std::abs(to_go) < CLOSE) return arrives;
    if (speed * to_go < 0) return faster;
    const auto is_past = [to_go](s32 angle, s32 end) { return to_go < 0 ? angle < end : angle > end; };
    const s32 slower = (s16)(-(speed * speed) / (2 * to_go) >> 6), stops_within = speed * speed / (2 * (its_pace.by / 2)) >> 6;
    if (std::abs(to_go) < stops_within) return is_past(speed + slower, 64 * to_go) ? arrives : slower;
    if (std::abs(speed) >> 6 >= its_pace.most) return 0;
    return is_past((speed + faster) >> 6, to_go) ? slower : faster;
}

s32 force_of_turning(s32 speed) { return speed * 201 >> 11; }

// how fast it leans over is changed so that it comes to an angle
void lean(u32 the_vehicle, const Field<s16>& speed, u32 around, s32 to_go, const Pace& its_pace) {
    speed.set(the_vehicle, (s16)(speed(the_vehicle) + change_of_speed(speed(the_vehicle), to_go, its_pace)));
    vehicle::turning_force.set(the_vehicle, around, (s16)force_of_turning(speed(the_vehicle)));
}
constexpr u32 AROUND_SIDE = 0, AROUND_UPRIGHT = 1, AROUND_LENGTH = 2;    // which of the turning forces

Pace pace_forwards(u32 type, bool comes_back) {
    return comes_back ? pace(vehicle_type::most_pitching_back, vehicle_type::pitching_back, type)
                      : pace(vehicle_type::most_pitching, vehicle_type::pitching, type);
}
Pace pace_aside(u32 type, bool comes_back) {
    return comes_back ? pace(vehicle_type::most_rolling_back, vehicle_type::rolling_back, type)
                      : pace(vehicle_type::most_rolling, vehicle_type::rolling, type);
}

void turn_as_it_leans(u32 the_vehicle, s32 lean_aside, s32 how_much) {
    vehicle::turning_force.set(the_vehicle, AROUND_UPRIGHT, (s16)force_of_turning((s16)(lean_aside * how_much >> 6)));
}

void straighten_front(u32 the_vehicle, u32 type) {
    vehicle::front_turned.set(the_vehicle, (u16)nearer_to_0((s16)vehicle::front_turned(the_vehicle), vehicle_type::steering_back(type)));
}

// ---------------------------------------------------------------- the parts of fly_aeroplane()
// so much of what gravity adds, of 4096, rounded up
s32 share_of_gravity(s32 share) { return -(-gravity() * share >> 12); }

// how much its wings lift it when its driver pulls up
s32 pull_up(u32 the_vehicle) {
    constexpr s32 LIFT = 128;                    // of its engine's work, in 64ths
    return share_of_gravity((s16)(LIFT * vehicle::engine_effort(the_vehicle) >> 6));
}

void lift_aeroplane(u32 the_vehicle, bool leans_aside) {
    constexpr s32 LIFTS_WHOLLY_FROM = 1000;      // its engine's work
    const s32 effort = vehicle::engine_effort(the_vehicle);
    if (vehicle::off_map(the_vehicle)) lift(the_vehicle, 2 * gravity());
    else if (wishes(the_vehicle, vehicle::PAD_BACK) && !leans_aside) lift(the_vehicle, pull_up(the_vehicle));
    else if (!wishes(the_vehicle, vehicle::PAD_AHEAD)) lift(the_vehicle, effort < LIFTS_WHOLLY_FROM ? share_of_gravity(effort) : gravity());
}

// Too slow it stalls, until its engine drives it again. How far forwards it is to lean: up is above 0
s32 lean_forwards_wanted(u32 the_vehicle, u32 type) {
    constexpr s32 STALLS_BELOW = 2000;           // its engine's work
    const s32 effort = vehicle::engine_effort(the_vehicle);
    if (effort < STALLS_BELOW && !has_flag(the_vehicle, vehicle::STALLS)) {
        set_flag(the_vehicle, vehicle::STALLS);
        return 0;
    }
    if (wishes(the_vehicle, vehicle::PAD_AHEAD)) return -vehicle_type::pitch(type);
    if (!wishes(the_vehicle, vehicle::PAD_BACK)) return 0;
    if (effort > STALLS_BELOW) clear_flag(the_vehicle, vehicle::STALLS);
    return vehicle_type::pitch(type);
}

s32 lean_aside_wanted(u32 the_vehicle, s32 how_far) {
    if (wishes(the_vehicle, vehicle::PAD_RIGHT)) return how_far;
    return wishes(the_vehicle, vehicle::PAD_LEFT) ? -how_far : 0;
}

// What it had of speed over the ground is now that way where it looks
void go_where_it_looks(CPU* c, u32 the_vehicle) {
    const StackRoom room(c, position::SIZE);
    const Vector velocity = velocity_of(the_vehicle), ahead = axis_of(the_vehicle, AHEAD), force = shots::get(vehicle::force, the_vehicle);
    const s32 speed = (s32)call_game(c, ROUTINE_ROOT, (u32)(velocity.x * velocity.x + velocity.z * velocity.z));
    write_vector(room.address(), {ahead.x, 0, ahead.z});
    call_game(c, ROUTINE_UNIT_LENGTH, room.address(), room.address());
    shots::set(vehicle::force, the_vehicle, {force.x - velocity.x, force.y, force.z - velocity.z});
    push(the_vehicle, vector_at(room.address()), speed);
}

// ---------------------------------------------------------------- the parts of fly_helicopter()
void drive_helicopter(u32 the_vehicle, u32 type) {
    const s32 climb = gravity() * vehicle_type::climb(type) >> 6;
    if (wishes(the_vehicle, vehicle::HAND_BRAKE)) {          // held, the pad moves it up and down
        if (vehicle::driving_speed(the_vehicle) > 0) push(the_vehicle, axis_of(the_vehicle, AHEAD), -vehicle_type::braking(type));
        if (wishes(the_vehicle, vehicle::PAD_AHEAD) && is_below_top(the_vehicle, type)) lift(the_vehicle, climb);
        else if (wishes(the_vehicle, vehicle::PAD_BACK)) lift(the_vehicle, -climb);
    } else if (wishes(the_vehicle, vehicle::GO) && whole_speed(the_vehicle) < vehicle_type::speed(type)) {
        push(the_vehicle, axis_of(the_vehicle, AHEAD), vehicle_type::acceleration(type));
    } else if (wishes(the_vehicle, vehicle::PAD_BACK) && whole_speed(the_vehicle) > -vehicle_type::reverse_speed(type)) {
        const s32 looks_at = vehicle::facing(the_vehicle);
        push(the_vehicle, {sine(looks_at), 0, cosine(looks_at)}, -vehicle_type::reverse_acceleration(type));
    }
}

void hold_helicopter(u32 the_vehicle) {
    constexpr s32 HELD_ASIDE = 125;              // of the speed it goes aside at, in 1024ths
    const bool rises = has_flag(the_vehicle, vehicle::RISES);
    const Vector down = axis_of(the_vehicle, DOWN), across = axis_of(the_vehicle, ACROSS);
    const bool only_goes_back = (vehicle::controls(the_vehicle) & (vehicle::GO | vehicle::PAD_BACK | vehicle::HAND_BRAKE)) == vehicle::PAD_BACK;
    if (rises) hold_wings(the_vehicle, down, {0, down.y, 0});
    else if (!only_goes_back) hold_wings(the_vehicle);
    push(the_vehicle, across, -((s16)along(velocity_of(the_vehicle), across) * HELD_ASIDE >> 10));
}

// With no one in it, it comes down, unless it is beyond the edge of the map
void carry_helicopter(u32 the_vehicle, u32 type) {
    constexpr s32 COMES_DOWN_AT = 3000;
    if (vehicle::driver(the_vehicle) || vehicle::off_map(the_vehicle)) {
        if (is_below_top(the_vehicle, type)) lift(the_vehicle, gravity());
    } else if (velocity_of(the_vehicle).y < COMES_DOWN_AT) {
        vehicle::force.set(the_vehicle, 1, 0);
    } else {
        lift(the_vehicle, gravity());
    }
}

// With the hand brake on it does not turn but goes aside, unless it does so fast already.
// The way there is turned by where it looks twice: a mistake of the game's, kept
void go_aside(u32 the_vehicle, u32 type) {
    const Vector way = shots::turned_around({ONE, 0, 0}, vehicle::facing(the_vehicle));      // level, however it leans
    const s32 speed = (s16)along(velocity_of(the_vehicle), axis_of(the_vehicle, ACROSS)) >> 5, most = vehicle_type::speed(type), by = vehicle_type::acceleration(type);
    if (vehicle::lean_aside(the_vehicle) > 0 && speed < most) push(the_vehicle, way, by);
    else if (speed > -most) push(the_vehicle, way, -by);
}

// ---------------------------------------------------------------- what more than one routine does
u32 make_flying(CPU* c, u32 its_routines) {
    constexpr u16 RADIUS = 380;
    constexpr s16 WHEELS_BELOW = -319;
    const u32 the_vehicle = c->r[4], its_body = the_vehicle + vehicle::BODY;
    call_game(c, ROUTINE_MAKE_FOUR_WHEELS, the_vehicle, c->r[5], c->r[6]);
    vehicle::routines.set(the_vehicle, its_routines);
    vehicle::wheels_out.set(the_vehicle, ONE);
    vehicle::propeller_turned.set(the_vehicle, 0);
    vehicle::propeller_speed.set(the_vehicle, 0);
    shots::set(vehicle::from_middle, the_vehicle, {0, WHEELS_BELOW, 0});
    flying::rolls_by.set(the_vehicle, 0);
    flying::pitches_by.set(the_vehicle, 0);
    make_round(its_body, body::BALL, RADIUS);
    body::thing.set(its_body, the_vehicle);
    set_grip(the_vehicle, {3000, 800, 4000, 300});
    return the_vehicle;
}

// on the ground it drives, in the air it flies
void drive_or_fly(CPU* c, u32 the_vehicle, u32 routine_to_fly) {
    if (!vehicle::wheels_down(the_vehicle)) {
        call_game(c, routine_to_fly, the_vehicle);
        return;
    }
    flying::rolls_by.set(the_vehicle, 0);
    flying::pitches_by.set(the_vehicle, 0);
    call_game(c, ROUTINE_STEER_FOUR_WHEELS, the_vehicle);
}

// Its wheels are drawn in while it is high
void move_wheels_in_or_out(CPU* c, u32 the_vehicle) {
    constexpr s32 HIGH = 500, BY = 300;
    const s32 height = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, the_vehicle + vehicle::POSITION) - thing::y(the_vehicle);
    const s32 out = vehicle::wheels_out(the_vehicle) + (height > HIGH ? -BY : BY);
    vehicle::wheels_out.set(the_vehicle, (s16)std::clamp(out, 0, ONE));
}
void turn_propeller(u32 the_vehicle) {
    vehicle::propeller_turned.set(the_vehicle, vehicle::propeller_turned(the_vehicle) + (u16)vehicle::propeller_speed(the_vehicle));
}

// Beyond the edge of the map it turns by itself, the shorter way round, until it looks at the middle again
u32 wish_to_turn_back(u32 the_vehicle) {
    constexpr s32 EAST = 1024, WEST = 3072, NORTH = 0, SOUTH = 2048;     // as angles: towards the most x, the least x ...
    constexpr s32 GOOD_ENOUGH = 850, RIGHT_BEHIND = ONE / 2;
    const u32 side = vehicle::off_map(the_vehicle);
    const s32 back = side == vehicle::BEYOND_LEAST_X ? EAST : side == vehicle::BEYOND_MOST_X ? WEST : side == vehicle::BEYOND_LEAST_Z ? NORTH : SOUTH;
    const s32 past = either_way(vehicle::facing(the_vehicle) - back);
    if (side < vehicle::BEYOND_LEAST_X || side > vehicle::BEYOND_MOST_Z || (past >= -GOOD_ENOUGH && past <= GOOD_ENOUGH)) return 0;
    if (past == RIGHT_BEHIND) return side == vehicle::BEYOND_MOST_Z ? vehicle::PAD_RIGHT : 0;    // the others fly straight on
    return past > 0 ? vehicle::PAD_LEFT : vehicle::PAD_RIGHT;
}

}  // namespace

// ------------------------------------------------------------------ an aeroplane
// GAME 800FC720. in: the record, its number, a place. out: the record
u32 make_aeroplane(CPU* c) {
    const u32 the_vehicle = make_flying(c, AEROPLANE_ROUTINES);
    call_game(c, ROUTINE_BODY_MIDDLE, the_vehicle + vehicle::BODY, MIDDLE_OF_AEROPLANE);
    return the_vehicle;
}

// GAME 800FC7F8 (END). in: the vehicle, shots::FREE_ITS_PLACE or 0
void end_aeroplane(CPU* c) { end_as(c, AEROPLANE_ROUTINES, ROUTINE_END_FOUR_WHEELS); }

// GAME 800FC84C (STEERS): fast enough, it leaves the ground when its driver pulls up. in: the vehicle
void steer_aeroplane(CPU* c) {
    constexpr s32 LEAVES_GROUND_ABOVE = 1000;
    const u32 the_vehicle = c->r[4];
    const bool can_leave = vehicle::driving_speed(the_vehicle) > LEAVES_GROUND_ABOVE && vehicle::wheels_down(the_vehicle);
    if (can_leave && wishes(the_vehicle, vehicle::PAD_BACK)) lift(the_vehicle, pull_up(the_vehicle));
    drive_or_fly(c, the_vehicle, ROUTINE_FLY_AEROPLANE);
}

// GAME 800FC988: one that is in the air. in: the vehicle
void fly_aeroplane(CPU* c) {
    constexpr s32 NOSE_DOWN = -600;              // as it stalls
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle);
    if (vehicle::off_map(the_vehicle)) call_game(c, ROUTINE_COME_BACK, the_vehicle);
    if (wishes(the_vehicle, vehicle::GO) && whole_speed(the_vehicle) < vehicle_type::speed(type)) {
        push(the_vehicle, axis_of(the_vehicle, AHEAD), vehicle_type::acceleration(type));
        clear_flag(the_vehicle, vehicle::STALLS);
    }
    hold_back(the_vehicle, type);
    hold_wings(the_vehicle);

    s32 forwards = lean_forwards_wanted(the_vehicle, type), aside = 0;
    if (has_flag(the_vehicle, vehicle::STALLS)) {
        forwards = NOSE_DOWN;
    } else {
        const bool turns_sharply = wishes(the_vehicle, vehicle::HAND_BRAKE);
        aside = lean_aside_wanted(the_vehicle, turns_sharply ? vehicle_type::roll_sharply(type) : vehicle_type::roll(type));
        if (is_below_top(the_vehicle, type)) lift_aeroplane(the_vehicle, aside);
    }
    straighten_front(the_vehicle, type);
    if (vehicle::driving_speed(the_vehicle) > 0) go_where_it_looks(c, the_vehicle);
    stay_below_top(the_vehicle, type, aside, forwards);
    call_game(c, ROUTINE_STOP_TURNING, the_vehicle);

    // straight again it goes at another pace, once it has begun to
    const s32 leans_aside = either_way(vehicle::lean_aside(the_vehicle)), leans_forwards = either_way(vehicle::lean_forwards(the_vehicle));
    const bool rolls_back = !aside && flying::rolls_by(the_vehicle) * leans_aside < 0;
    const bool pitches_back = !forwards && flying::pitches_by(the_vehicle) * leans_forwards < 0;
    lean(the_vehicle, flying::rolls_by, AROUND_LENGTH, aside - leans_aside, pace_aside(type, rolls_back));
    turn_as_it_leans(the_vehicle, leans_aside, vehicle_type::turns_by_roll(type));
    lean(the_vehicle, flying::pitches_by, AROUND_SIDE, forwards - leans_forwards, pace_forwards(type, pitches_back));
}

// GAME 800FD204 (PLACE_PARTS). in: the vehicle
void move_parts_of_aeroplane(CPU* c) {
    constexpr s16 FASTER_BY = 16, SLOWER_BY = 4, FASTEST = 600;
    const u32 the_vehicle = c->r[4];
    if (!vehicle::off_map(the_vehicle)) move_wheels_in_or_out(c, the_vehicle);
    const s32 speed = vehicle::propeller_speed(the_vehicle) + (wishes(the_vehicle, vehicle::GO) ? FASTER_BY : -SLOWER_BY);
    vehicle::propeller_speed.set(the_vehicle, (s16)std::clamp(speed, 0, (s32)FASTEST));
    turn_propeller(the_vehicle);
}

// GAME 800FD66C: what one beyond the edge of the map does to come back, whatever its driver asks for. in: the vehicle
void come_back(CPU* c) {
    vehicle::controls.set(c->r[4], wish_to_turn_back(c->r[4]) | vehicle::GO | vehicle::HAND_BRAKE);
}

// ------------------------------------------------------------------ a helicopter
// GAME 800FFAEC. in: the record, its number, a place. out: the record
u32 make_helicopter(CPU* c) {
    const u32 the_vehicle = make_flying(c, HELICOPTER_ROUTINES);
    call_game(c, ROUTINE_BODY_MIDDLE, the_vehicle + vehicle::BODY, vehicle::type(the_vehicle) + vehicle_type::BOX_MIDDLE);
    return the_vehicle;
}

// GAME 800FFBA0 (END). in: the vehicle, shots::FREE_ITS_PLACE or 0
void end_helicopter(CPU* c) { end_as(c, HELICOPTER_ROUTINES, ROUTINE_END_FOUR_WHEELS); }

// GAME 800FFBF4 (STEERS): from the ground it rises by itself, for as long as its driver only asks it to go ahead or until it
// is high enough. in: the vehicle
void steer_helicopter(CPU* c) {
    constexpr s32 HIGH_ENOUGH = 1000;
    constexpr u32 UPWARDS = vehicle::HAND_BRAKE | vehicle::PAD_AHEAD;
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle), controls = vehicle::controls(the_vehicle);
    if (vehicle::wheels_down(the_vehicle) && (controls & vehicle::TAKE_OFF || (controls & UPWARDS) == UPWARDS)) set_flag(the_vehicle, vehicle::RISES);
    if (has_flag(the_vehicle, vehicle::RISES)) {
        const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, the_vehicle + vehicle::POSITION), height = thing::y(the_vehicle);
        const bool is_high = !(controls & vehicle::GO) && height < ground - HIGH_ENOUGH;
        if (is_high || height < -vehicle_type::highest(type)) clear_flag(the_vehicle, vehicle::RISES);
        lift(the_vehicle, gravity() * vehicle_type::climb(type) >> 6);
    }
    drive_or_fly(c, the_vehicle, ROUTINE_FLY_HELICOPTER);
}

// GAME 800FFD38: one that is in the air. in: the vehicle
void fly_helicopter(CPU* c) {
    constexpr s32 LEAST_EFFORT = 500;            // its engine never counts for less
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle);
    s32 turns_by_roll = vehicle_type::turns_by_roll(type);
    if (vehicle::off_map(the_vehicle)) {
        turns_by_roll *= 2;
        call_game(c, ROUTINE_COME_BACK_SLOWLY, the_vehicle);
    }
    if (!has_flag(the_vehicle, vehicle::RISES)) drive_helicopter(the_vehicle, type);
    hold_back(the_vehicle, type);
    hold_helicopter(the_vehicle);

    // the slower it goes the less it leans aside, and turns as fast all the same
    const u32 controls = vehicle::controls(the_vehicle);
    const bool hand_brake = controls & vehicle::HAND_BRAKE;
    const s32 effort = std::max<s32>(vehicle::engine_effort(the_vehicle), LEAST_EFFORT);
    const s32 aside = (s16)(lean_aside_wanted(the_vehicle, vehicle_type::roll(type)) * effort >> 12);
    s32 forwards = 0;
    if (controls & vehicle::PAD_AHEAD && !hand_brake) forwards = -vehicle_type::pitch(type);
    else if (controls & vehicle::PAD_BACK && !hand_brake) forwards = vehicle_type::pitch(type);
    turns_by_roll = (s16)((turns_by_roll << 12) / effort);

    straighten_front(the_vehicle, type);
    carry_helicopter(the_vehicle, type);
    stay_below_top(the_vehicle, type, aside, forwards);
    call_game(c, ROUTINE_STOP_TURNING, the_vehicle);

    const s32 leans_aside = either_way(vehicle::lean_aside(the_vehicle)), leans_forwards = either_way(vehicle::lean_forwards(the_vehicle));
    lean(the_vehicle, flying::rolls_by, AROUND_LENGTH, aside - leans_aside, pace_aside(type, !aside));
    if (!hand_brake) turn_as_it_leans(the_vehicle, leans_aside, turns_by_roll);
    else if (aside) go_aside(the_vehicle, type);
    lean(the_vehicle, flying::pitches_by, AROUND_SIDE, forwards - leans_forwards, pace_forwards(type, !forwards));
}

// GAME 801008F4 (PLACE_PARTS). in: the vehicle
void move_parts_of_helicopter(CPU* c) {
    constexpr s16 ALWAYS_AT = 600;
    const u32 the_vehicle = c->r[4];
    move_wheels_in_or_out(c, the_vehicle);
    vehicle::propeller_speed.set(the_vehicle, ALWAYS_AT);
    turn_propeller(the_vehicle);
}

// GAME 80100CF0: what one beyond the edge of the map does to come back. in: the vehicle
void come_back_slowly(CPU* c) {
    vehicle::controls.set(c->r[4], wish_to_turn_back(c->r[4]) | vehicle::GO | vehicle::PAD_BACK);
}

// ------------------------------------------------------------------ both, each with a routine of the game's own that does the same
// GAME 800FD308 and 8010098C: its wheels keep nothing of a turn around its middle. in: the vehicle
void stop_turning_in_air(CPU* c) {
    const u32 the_vehicle = c->r[4];
    take_turning(c, the_vehicle, {axis_of(the_vehicle, ACROSS), axis_of(the_vehicle, DOWN), axis_of(the_vehicle, AHEAD)});
}

// GAME 800FD574 and 80100BF8 (STAY_ON_MAP): in the air nothing stops it at the edge of the map, but it is known which side it
// is past. in: the vehicle
void look_for_edge(CPU* c) {
    const u32 the_vehicle = c->r[4];
    if (vehicle::wheels_down(the_vehicle)) {
        call_game(c, ROUTINE_STAY_ON_MAP, the_vehicle);
        return;
    }
    const Edges edges = edges_for_wheels();
    u32 side = 0;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle) && !side; wheel++) {
        const Vector place = vector_at(vehicle::wheel_place(the_vehicle, wheel));
        if (place.x < edges.least_x) side = vehicle::BEYOND_LEAST_X;
        else if (place.x > edges.most_x) side = vehicle::BEYOND_MOST_X;
        else if (place.z < edges.least_z) side = vehicle::BEYOND_LEAST_Z;
        else if (place.z > edges.most_z) side = vehicle::BEYOND_MOST_Z;
    }
    vehicle::off_map.set(the_vehicle, side);
}

// GAME 800FD724 and 80100DA8 (TURN_RADIUS): from how fast it goes and how far it turns in a step. in: the vehicle
void turn_radius_in_air(CPU* c) {
    const u32 the_vehicle = c->r[4], type = vehicle::type(the_vehicle);
    if (vehicle::wheels_down(the_vehicle)) {
        call_game(c, ROUTINE_TURN_RADIUS, the_vehicle);
        return;
    }
    const s32 chord = chord_of(c, vehicle_type::roll(type) * vehicle_type::turns_by_roll(type) >> 12);
    vehicle::turning_radius.set(the_vehicle, chord > 0 ? (s16)((s16)vehicle::pace(the_vehicle) / chord << SPEED_SHIFT) : 0);
}

// GAME 800F5BD4: how much faster or slower one that leans over is to do so in this step, to come to an angle and stop there.
// in: anything, how fast it does now (in 64ths), how far it has to go, by how much that speed can change; on the stack, how
// fast at most. out: the change
u32 speed_to_lean(CPU* c) {
    return (u32)change_of_speed((s16)c->r[5], (s16)c->r[6], {(s16)mem_read16(c->r[29] + 16), (s16)c->r[7]});
}

}  // namespace vehicles_ours
