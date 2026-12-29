// vehicles_drive.cpp - the rewrite, family OURS_VEHICLES: the species that drive on the ground, on four wheels, on two and on
// tracks: how each begins and ends, and what its driver's wishes (vehicle::controls) do to its wheels.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/maths/calculations.h"
#include "vehicles.h"

namespace vehicles_ours {
using shots::cosine;
using shots::ONE;
using shots::Vector;
using shots::vector_at;

namespace {

const u32 FOUR_WHEELS_ROUTINES = ra(0x800C6C24u), TWO_WHEELS_ROUTINES = ra(0x800C6D04u), TRACKED_ROUTINES = ra(0x800C6DE4u);

// ---- the game's routines used here, with what they take

// ---------------------------------------------------------------- the parts of steer_four_wheels()
// Its engine and its brake. At its top speed neither does anything
s32 drive_of_wheels(u32 the_vehicle, u32 type) {
    const u32 wishes = vehicle::controls(the_vehicle);
    const s32 speed = vehicle::driving_speed(the_vehicle);
    const s32 most = vehicle_type::speed(type) << SPEED_SHIFT, most_back = -(vehicle_type::reverse_speed(type) << SPEED_SHIFT);
    if (wishes & vehicle::GO) {
        if (speed >= most) return 0;
        return speed < 0 ? vehicle_type::braking(type) : vehicle_type::acceleration(type);
    }
    if (wishes & vehicle::GO_BACK) {
        if (speed <= most_back) return 0;
        return speed < 0 ? -vehicle_type::reverse_acceleration(type) : -vehicle_type::braking(type);
    }
    return drive_with_no_wish(the_vehicle, type);
}

// How far its front wheels are turned from where it looks: the pad turns them, without it they go straight again
s32 angle_of_front(u32 the_vehicle, u32 type) {
    const u32 wishes = vehicle::controls(the_vehicle);
    const s32 now = (s16)vehicle::front_turned(the_vehicle), most = vehicle_type::most_steering(type), by = vehicle_type::steering(type);
    if (wishes & vehicle::PAD_RIGHT) {
        const s32 next = (s16)(now + by);
        return next > most ? most : next;
    }
    if (wishes & vehicle::PAD_LEFT) {
        const s32 next = (s16)(now - by);
        return next < -most ? -most : next;
    }
    return nearer_to_0(now, vehicle_type::steering_back(type));
}

// This one can't be driven on the ground: unless a wheel of it is where it is too steep, it comes to a stop at once
void hold_back(u32 the_vehicle) {
    constexpr s32 ALMOST_ALL = 4020;             // of its velocity, of 4096
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++)
        if (vehicle::wheel_flags(the_vehicle, wheel) & vehicle::ON_STEEP) return;
    const Vector velocity = vector_at(the_vehicle + vehicle::VELOCITY);
    const Vector against = shots::scaled(velocity, -ALMOST_ALL), force = shots::get(vehicle::force, the_vehicle);
    shots::set(vehicle::force, the_vehicle, {force.x + against.x, force.y + against.y, force.z + against.z});
}

// ---------------------------------------------------------------- the parts of steer_tracks()
s32 drive_of_tracks(u32 the_vehicle, u32 type) {
    const u32 wishes = vehicle::controls(the_vehicle);
    const bool goes_back = vehicle::driving_speed(the_vehicle) < 0;
    if (wishes & vehicle::GO) {
        if (whole_speed(the_vehicle) >= vehicle_type::speed(type)) return -vehicle_type::braking(type);
        return goes_back ? vehicle_type::braking(type) : vehicle_type::acceleration(type);
    }
    return wishes & vehicle::GO_BACK ? drive_back(the_vehicle, type) : drive_with_no_wish(the_vehicle, type);
}

// A track goes round as fast as the ground passes under its two wheels
void turn_track(u32 the_vehicle, u32 side) {
    const Vector ahead = {vehicle::turn(the_vehicle, 2), vehicle::turn(the_vehicle, 5), vehicle::turn(the_vehicle, 8)};
    const Vector front = vector_at(vehicle::wheel_speed(the_vehicle, side)), back = vector_at(vehicle::wheel_speed(the_vehicle, side + 2));
    const s32 passes = (s32)((u32)(((front.x + back.x) >> 1) * ahead.x) + (u32)(((front.y + back.y) >> 1) * ahead.y) +
                             (u32)(((front.z + back.z) >> 1) * ahead.z)) >> (12 + SPEED_SHIFT);
    tracked::at.set(the_vehicle, side, (s16)(tracked::at(the_vehicle, side) + passes));
    tracked::speed.set(the_vehicle, side, (s16)(passes << SPEED_SHIFT));
}

}  // namespace

// ------------------------------------------------------------------ what more than one species does
s32 drive_with_no_wish(u32 the_vehicle, u32 type) {
    const s32 speed = vehicle::driving_speed(the_vehicle), slowing = vehicle_type::slowing(type);
    if (whole_speed(the_vehicle) > vehicle_type::speed(type)) return -vehicle_type::braking(type);
    if (whole_speed(the_vehicle) < -vehicle_type::reverse_speed(type)) return vehicle_type::braking(type);
    if (speed >= slowing) return -slowing;
    return speed <= -slowing ? slowing : -speed;             // it stops
}

s32 drive_back(u32 the_vehicle, u32 type) {
    if (vehicle::driving_speed(the_vehicle) >= 0) return -vehicle_type::braking(type);
    return whole_speed(the_vehicle) > -vehicle_type::reverse_speed(type) ? -vehicle_type::reverse_acceleration(type) : vehicle_type::braking(type);
}

void set_drive(u32 the_vehicle, s32 left, s32 right) {
    for (u32 wheel = 0; wheel < 4; wheel++) vehicle::wheel_drive.set(the_vehicle, wheel, (s16)(wheel % 2 ? right : left));
}

s32 chord_of(s32 angle) { return (s16)maths::square_root(2 * (ONE - cosine(angle))); }

void set_grip(u32 the_vehicle, const Grip& grip) {
    vehicle::grip.set(the_vehicle, grip.holds);
    vehicle::grip_sliding.set(the_vehicle, grip.holds_sliding);
    vehicle::slides_from.set(the_vehicle, grip.slides_from);
    vehicle::slides_until.set(the_vehicle, grip.slides_until);
}

// ------------------------------------------------------------------ on four wheels
u32 make_four_wheels(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    constexpr s16 BEHIND_MIDDLE = -235;
    make_moving(c, the_vehicle, number, place);
    vehicle::routines.set(the_vehicle, FOUR_WHEELS_ROUTINES);
    vehicle::front_turned.set(the_vehicle, 0);
    shots::set(vehicle::from_middle, the_vehicle, {0, 0, BEHIND_MIDDLE});
    set_grip(the_vehicle, {3000, 500, 3000, 200});
    return the_vehicle;
}

// END
void end_four_wheels(CPU* c, u32 the_vehicle, bool free_its_place) { end_as(c, the_vehicle, FOUR_WHEELS_ROUTINES, end_moving, free_its_place); }

// STEERS
void steer_four_wheels(u32 the_vehicle) {
    constexpr u32 NOT_DRIVEN = 76;               // its number: a helicopter that has come down
    const u32 type = vehicle::type(the_vehicle);
    s32 drive = drive_of_wheels(the_vehicle, type), front = angle_of_front(the_vehicle, type);
    if (vehicle::number(the_vehicle) == NOT_DRIVEN) {
        hold_back(the_vehicle);
        drive = front = 0;
    }
    vehicle::front_turned.set(the_vehicle, (u16)front);
    set_drive(the_vehicle, drive, drive);
    vehicle::wheel_angle.set(the_vehicle, 0, (u16)front);
    vehicle::wheel_angle.set(the_vehicle, 1, (u16)front);
}

// TURN_RADIUS
void turn_radius_of_wheels(u32 the_vehicle) {
    vehicle::turning_radius.set(the_vehicle, vehicle_type::turn_radius(vehicle::type(the_vehicle)));
}

// ------------------------------------------------------------------ on two wheels, one before the other
u32 make_two_wheels(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    make_four_wheels(c, the_vehicle, number, place);
    vehicle::routines.set(the_vehicle, TWO_WHEELS_ROUTINES);
    set_grip(the_vehicle, {3000, 1500, 6000, 400});
    return the_vehicle;
}

// END
void end_two_wheels(CPU* c, u32 the_vehicle, bool free_its_place) { end_as(c, the_vehicle, TWO_WHEELS_ROUTINES, end_four_wheels, free_its_place); }

// STEERS: only the first of its wheels turns.
void steer_two_wheels(u32 the_vehicle) {
    steer_four_wheels(the_vehicle);
    vehicle::wheel_angle.set(the_vehicle, 0, vehicle::front_turned(the_vehicle));
    vehicle::wheel_angle.set(the_vehicle, 1, 0);
}

// FIND_AXES: its turn, from its two wheels: it never leans aside.
void find_axes_of_two_wheels(u32 the_vehicle) {
    const Vector front = vector_at(vehicle::wheel_place(the_vehicle, 0)), back = vector_at(vehicle::wheel_place(the_vehicle, 1));
    const Vector to_the_front = {front.x - back.x, front.y - back.y, front.z - back.z};
    const Vector across = to_length_one({to_the_front.z, 0, -to_the_front.x});
    const Vector ahead = to_length_one(to_the_front);
    set_axes(the_vehicle, across, square_to_both(ahead, across), ahead);
}

// ------------------------------------------------------------------ on tracks
u32 make_tracked(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    constexpr u32 DRAWS_THEM_IN = 81;            // the number of the weapon that BOMBER has beside its own
    make_moving(c, the_vehicle, number, place);
    vehicle::routines.set(the_vehicle, TRACKED_ROUTINES);
    set_grip(the_vehicle, {3000, 800, 4000, 300});
    for (u32 side = 0; side < 2; side++) {
        tracked::at.set(the_vehicle, side, 0);
        tracked::speed.set(the_vehicle, side, 0);
    }
    if (number == BOMBER) mem_write32(BOSS_WEAPON_AT, new_weapon(c, the_vehicle, DRAWS_THEM_IN));
    return the_vehicle;
}

// END
void end_tracked(CPU* c, u32 the_vehicle, bool free_its_place) { end_as(c, the_vehicle, TRACKED_ROUTINES, end_moving, free_its_place); }

// STEERS: it turns by driving one track harder than the other, so on the spot too.
void steer_tracks(u32 the_vehicle) {
    const u32 type = vehicle::type(the_vehicle), wishes = vehicle::controls(the_vehicle);
    const s32 drive = drive_of_tracks(the_vehicle, type);
    s32 harder_left = 0;
    if (!(wishes & vehicle::HAND_BRAKE) && wishes & (vehicle::PAD_RIGHT | vehicle::PAD_LEFT)) {
        const s32 turning = (s16)(vehicle_type::acceleration(type) * vehicle_type::track_turning(type) >> 6);
        harder_left = wishes & vehicle::PAD_RIGHT ? turning : -turning;
    }
    set_drive(the_vehicle, drive + harder_left, drive - harder_left);
    for (u32 side = 0; side < 2; side++) turn_track(the_vehicle, side);
}

// TURN_RADIUS: from how fast it goes and how far it turns in a step.
void turn_radius_of_tracks(u32 the_vehicle) {
    const s32 chord = chord_of(vehicle_type::steering(vehicle::type(the_vehicle)));
    vehicle::turning_radius.set(the_vehicle, chord > 0 ? (s16)(vehicle::driving_speed(the_vehicle) / chord) : 0);
}

// SOUND_OF_ENGINE: it works as hard as its tracks go fast.
void sound_of_tracks(u32 the_vehicle) {
    if (!vehicle::engine_sound(the_vehicle)) return;
    const auto how_fast = [the_vehicle](u32 side) { const s32 speed = tracked::speed(the_vehicle, side); return speed < 0 ? -speed : speed; };
    const s32 speed = (s16)((how_fast(0) + how_fast(1)) / 2);
    const s32 effort = (s16)((speed << 6) / vehicle_type::speed(vehicle::type(the_vehicle)));
    play_engine(the_vehicle, effort > ONE ? ONE : effort);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
u32 make_four_wheels(CPU* c) { return make_four_wheels(c, c->r[4], c->r[5], c->r[6]); }     // GAME 800FBA64
void end_four_wheels(CPU* c) { end_four_wheels(c, c->r[4], shots::frees_place(c->r[5])); }  // GAME 800FBAC8
void steer_four_wheels(CPU* c) { steer_four_wheels(c->r[4]); }                              // GAME 800FBB1C
void turn_radius_of_wheels(CPU* c) { turn_radius_of_wheels(c->r[4]); }                      // GAME 800FBE34
u32 make_two_wheels(CPU* c) { return make_two_wheels(c, c->r[4], c->r[5], c->r[6]); }       // GAME 800FBE84
void end_two_wheels(CPU* c) { end_two_wheels(c, c->r[4], shots::frees_place(c->r[5])); }    // GAME 800FBED8
void steer_two_wheels(CPU* c) { steer_two_wheels(c->r[4]); }                                // GAME 800FBF2C
void find_axes_of_two_wheels(CPU* c) { find_axes_of_two_wheels(c->r[4]); }                  // GAME 800FBF5C
u32 make_tracked(CPU* c) { return make_tracked(c, c->r[4], c->r[5], c->r[6]); }             // GAME 800FC0A0
void end_tracked(CPU* c) { end_tracked(c, c->r[4], shots::frees_place(c->r[5])); }          // GAME 800FC174
void steer_tracks(CPU* c) { steer_tracks(c->r[4]); }                                        // GAME 800FC1C8
void turn_radius_of_tracks(CPU* c) { turn_radius_of_tracks(c->r[4]); }                      // GAME 800FC520
void sound_of_tracks(CPU* c) { sound_of_tracks(c->r[4]); }                                  // GAME 800FC5B0

}  // namespace vehicles_ours
