// vehicles_hover.cpp - the rewrite, family OURS_VEHICLES: the species that glide over the ground, the hovercraft and the
// flying saucer: how each begins and ends, and what its driver's wishes (vehicle::controls) do to it.
//
// The points one stands on are pushed along like wheels, but it turns by itself and slides on the way it went.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"
#include <algorithm>

namespace vehicles_ours {
using shots::ONE;
using shots::vector_at;

namespace {

const u32 HOVER_ROUTINES = ra(0x800C709Cu), SAUCER_ROUTINES = ra(0x800C6FB4u);

// ---- the game's routines used here, with what they take
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu); // (a place): the ground's height there

// ---------------------------------------------------------------- the parts of steer_hover()
s32 drive_of_hover(u32 the_vehicle, u32 type) {
    const u32 wishes = vehicle::controls(the_vehicle);
    if (wishes & vehicle::GO)
        return whole_speed(the_vehicle) < vehicle_type::speed(type) ? vehicle_type::acceleration(type) : -vehicle_type::braking(type);
    return wishes & vehicle::GO_BACK ? drive_back(the_vehicle, type) : drive_with_no_wish(the_vehicle, type);
}

// The pad turns it faster and faster; without it, or with the brake on, it turns less and less
s16 turning_of_hover(u32 the_vehicle, u32 type) {
    const u32 wishes = vehicle::controls(the_vehicle);
    const s32 now = hovering::turns_by(the_vehicle), most = vehicle_type::hover_most_turn(type), by = vehicle_type::hover_turning(type);
    if (!(wishes & vehicle::HAND_BRAKE)) {
        if (wishes & vehicle::PAD_LEFT) return std::max((s16)(now - by), (s16)-most);
        if (wishes & vehicle::PAD_RIGHT) return std::min((s16)(now + by), (s16)most);
    }
    return (s16)nearer_to_0(now, vehicle_type::hover_turning_back(type));
}

}  // namespace

// ------------------------------------------------------------------ a hovercraft
u32 make_hover(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    make_moving(c, the_vehicle, number, place);
    vehicle::routines.set(the_vehicle, HOVER_ROUTINES);
    hovering::turns_by.set(the_vehicle, 0);
    set_grip(the_vehicle, {500, 500, NEVER_SLIDES, NEVER_SLIDES});
    return the_vehicle;
}

// END
void end_hover(CPU* c, u32 the_vehicle, bool free_its_place) { end_as(c, the_vehicle, HOVER_ROUTINES, end_moving, free_its_place); }

// STEERS
void steer_hover(u32 the_vehicle) {
    constexpr s32 FORCE_OF_TURNING = 201;        // in 32nds
    const u32 type = vehicle::type(the_vehicle);
    const s32 drive = drive_of_hover(the_vehicle, type);
    const s16 turns_by = turning_of_hover(the_vehicle, type);
    set_drive(the_vehicle, drive, drive);
    stop_turning(the_vehicle);
    vehicle::turning_force.set(the_vehicle, 1, (s16)(turns_by * FORCE_OF_TURNING >> 5));
    hovering::turns_by.set(the_vehicle, turns_by);
}

// What its wheels, all but the last in its middle, have of a turn around that middle is taken from them: how fast it
// turns is up to its driver alone.
void stop_turning(u32 the_vehicle) { take_turning(the_vehicle, {{0, ONE, 0}}); }

// ------------------------------------------------------------------ a flying saucer
u32 make_saucer(CPU* c, u32 the_vehicle, u32 number, u32 place) {
    const u32 its_body = the_vehicle + vehicle::BODY;
    make_hover(c, the_vehicle, number, place);
    const u32 type = vehicle::type(the_vehicle);
    vehicle::routines.set(the_vehicle, SAUCER_ROUTINES);
    make_round(its_body, body::BALL, (u16)(vehicle_type::box(type, 0) / 2));
    call_game(c, ROUTINE_BODY_MIDDLE, its_body, type + vehicle_type::BOX_MIDDLE);
    body::thing.set(its_body, the_vehicle);
    return the_vehicle;
}

// END
void end_saucer(CPU* c, u32 the_vehicle, bool free_its_place) { end_as(c, the_vehicle, SAUCER_ROUTINES, end_hover, free_its_place); }

// STEERS: it stays level, whatever moved its wheels.
void steer_saucer(u32 the_vehicle) {
    constexpr u32 IN_THE_MIDDLE = 4;             // the wheel that is there
    const u32 type = vehicle::type(the_vehicle);
    const s32 height = vector_at(vehicle::wheel_place(the_vehicle, IN_THE_MIDDLE)).y;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++)
        mem_write16(vehicle::wheel_place(the_vehicle, wheel) + 2, (u16)(height + vector_at(vehicle_type::wheel_at(type, wheel)).y));
    steer_hover(the_vehicle);
}

// STAY_ON_GROUND: it floats: pulled to its height over the ground, the slower the faster it gets there.
void float_over_ground(CPU* c, u32 the_vehicle) {
    constexpr u32 WHEELS = 5;
    constexpr s32 FLOATS_AT = 500, PULL = 4, HELD_BACK = 137;    // the last in 512ths of its velocity
    for (u32 wheel = 0; wheel < WHEELS; wheel++)
        vehicle::wheel_flags.set(the_vehicle, wheel, vehicle::wheel_flags(the_vehicle, wheel) | vehicle::ON_GROUND);
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, the_vehicle + vehicle::POSITION);
    const s32 too_high = ground - thing::y(the_vehicle) - FLOATS_AT, rises = vector_at(the_vehicle + vehicle::VELOCITY).y;
    vehicle::force.set(the_vehicle, 1, (s16)(vehicle::force(the_vehicle, 1) + too_high * PULL - (rises * HELD_BACK >> 9)));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
u32 make_saucer(CPU* c) { return make_saucer(c, c->r[4], c->r[5], c->r[6]); }     // GAME 800FD818
void end_saucer(CPU* c) { end_saucer(c, c->r[4], shots::frees_place(c->r[5])); }  // GAME 800FD8A0
void steer_saucer(CPU* c) { steer_saucer(c->r[4]); }                              // GAME 800FD8F4
void float_over_ground(CPU* c) { float_over_ground(c, c->r[4]); }                 // GAME 800FDA00
u32 make_hover(CPU* c) { return make_hover(c, c->r[4], c->r[5], c->r[6]); }       // GAME 800FDAB8
void end_hover(CPU* c) { end_hover(c, c->r[4], shots::frees_place(c->r[5])); }    // GAME 800FDB08
void steer_hover(CPU* c) { steer_hover(c->r[4]); }                                // GAME 800FDB5C
void stop_turning(CPU* c) { stop_turning(c->r[4]); }                              // GAME 800FDDD0
void steer_walker(CPU* c) { steer_hover(c->r[4]); }                               // GAME 800FE214
void walker_stays_on_ground(CPU* c) { stay_on_ground(c, c->r[4]); }               // GAME 800FE234

}  // namespace vehicles_ours
