// crates_move.cpp - the rewrite of the crates (crates.h), sixth part: how a crate moves, and what it runs into.
//
// At each step of the battle a crate falls and slides by its own speed, as every thing does. What follows depends on what
// it is doing: it hangs over the head of a unit that carries it, is drawn along behind a vehicle, swings down under its
// parachute, or flies, and then it lands on what is below it or bounces off. One that comes to rest on the ground looks
// for its place on a pad and gets the shape of a crate again. Whatever it does, it leans and springs back like jelly.
//
// The port's changes to the game's own routines that are part of these: maps larger than the game's (map_size.inc), and
// on a custom level's pads of 3 x 3 squares, piles three squares wide, which a crate can come down on (big_pad.cpp).
#include "crates.h"
#include "psx.h"
#include <algorithm>
#include <cstdlib>

using namespace crates;

namespace {
const u32 PLACE_AHEAD = ra(0x8011A318u);          // the place in front of the last unit that carried a crate

const s32 ONE = 4096;                             // what stands for 1 in a sine, a rotation, a lean
const u32 FULL_TURN = 4096;
const u32 HALF_TURN = 2048;
const s16 BOUNCE_SPEED = -6400;                   // upwards
const s16 BOUNCE_PUSH = 20;
const s16 HALF_SQUARE = SQUARE / 2;

// The kinds of things to look for, a bit for each ThingKind.
const u32 IN_A_FALLING_CRATES_WAY = 1 << KIND_UNIT | 1 << KIND_CRATE | 1 << KIND_VEHICLE | 1 << KIND_SCENERY;
const u32 IN_A_CARRIED_CRATES_WAY = 1 << KIND_UNIT | 1 << KIND_CRATE | 1 << KIND_SCENERY;
const u32 IN_A_LANDED_CRATES_WAY = 1 << KIND_VEHICLE | 1 << KIND_SCENERY;

// Routines of the game that are called from here.
const u32 ENG_THING_MOVES = ra(0x80075AC8u);      // (thing): its step by its own speed: it slides, falls, comes to the ground
const u32 ENG_ON_SQUARE = ra(0x80075994u);        // (thing, 0): notes which square of ground it is on now
const u32 ENG_LAUNCH_ENDS = ra(0x80076970u);      // (thing): it is on its feet again after unit::LAUNCHED
const u32 ENG_GROUND_HEIGHT = ra(0x800A91BCu);    // (a place): the ground's height there
const u32 ENG_ANGLE_OF = ra(0x80022E5Cu);         // (along x, along z): the angle of that direction
const u32 ENG_THINGS_MET = ra(0x8006CA58u);       // (kinds, body, where to write them): the things it touches: how many
const u32 ENG_THINGS_AT = ra(0x8006DAACu);        // (kinds, place, where to write them, which not)
const u32 ENG_BODY_MEETS = ra(0x8006D21Cu);       // (kinds, body, two rooms to work in, 3): what is in its way, 0 none
const u32 ENG_BODY_REACH = ra(0x80080F24u);       // (body, angle): how far it reaches from its middle
const u32 ENG_BODY_MOVE = ra(0x80080EF4u);        // (body, position): its middle is there now
const u32 ENG_BODY_TURN = ra(0x80081318u);        // (body, angles)
const u32 ENG_BODY_OFFSET = ra(0x8007E978u);      // (body, vector): body::OFFSET
const u32 ENG_EFFECT_AT = ra(0x80084868u);        // (which, place, 0)
const u32 EFFECT_LOOSE_CRATE_OPENS = 13;
const u32 EXE_INVERSE_ROOT = ra(0x80022BACu);     // (number, where to write a factor, and a shift): 4096 / its square root
const u32 EXE_ROOT = ra(0x80023180u);             // (number): its square root
const u32 GAME_PLACE_AMONG_CRATES = ra(0x800F57C4u);   // (vehicle, crate): which of the crates it has taken along, -1 none
const u32 SYS_SOUND = ra(0x800402E0u);            // (sound, place, loudness)
const u32 SOUND_BOUNCES = 4;
const u32 SOUND_LANDS = 5;
const u32 SOUND_BLACK_LANDS = 29;
const u32 FULL_LOUDNESS = 4095;

struct Vector {
    s16 x, y, z;
};
Vector read_vector(u32 at) { return {position::x(at), position::y(at), position::z(at)}; }

void sound_at(CPU* c, u32 sound, u32 crate) { call_game(c, SYS_SOUND, sound, crate + crate::POSITION, FULL_LOUDNESS); }

u32 kind_of(CPU* c, u32 thing) { return call_method(c, thing, METHOD_KIND); }

// The console keeps the low 32 bits of a product.
s32 product(s32 a, s32 b) { return (s32)((u32)a * (u32)b); }

void set_state(u32 crate, u32 more, u32 less) { crate::state.set(crate, (crate::state(crate) | more) & ~less); }
void set_flags(u32 crate, u32 more, u32 less) { crate::flags.set(crate, (crate::flags(crate) | more) & ~less); }

// The game writes the angles as two words: the unused two bytes after the third are cleared as well.
void stand_upright(u32 crate) {
    mem_write32(crate + crate::ANGLES, 0);
    mem_write32(crate + crate::ANGLES + 4, 0);
}

// In flight a crate is a ball.
void shape_as_ball(u32 crate) {
    const u32 radius = 128;
    const u32 body = crate + crate::BODY;
    body::shape.set(body, body::BALL);
    body::radius.set(body, radius);
    body::radius_squared.set(body, radius * radius);
}

void shape_as_pillar(CPU* c, u32 crate, u32 radius, u32 height) {
    const u32 body = crate + crate::BODY;
    const StackRoom stack(c, 32);
    const u32 vector = stack.at(16);
    body::shape.set(body, body::PILLAR);
    body::radius.set(body, (u16)radius);
    body::radius_squared.set(body, radius * radius);
    body::pillar_height.set(body, (u16)height);
    position::x.set(vector, 0);
    position::y.set(vector, (s16)(-(s32)height / 2));
    mem_write32(vector + 4, 0);
    call_game(c, ENG_BODY_OFFSET, body, vector);
}

void keep_on_map(u32 crate) {
    const s32 most_x = (s32)MAP_HX - SQUARE;
    const s32 most_z = (s32)MAP_HZ - SQUARE;
    crate::x.set(crate, (s16)std::clamp((s32)crate::x(crate), -most_x, most_x));
    crate::z.set(crate, (s16)std::clamp((s32)crate::z(crate), -most_z, most_z));
}

// To the middle of the square of ground it is on; on a big pad, of the pad's own square.
void to_middle_of_square(u32 crate) {
    u32 x = (u32)((crate::x(crate) & -SQUARE) + HALF_SQUARE);
    u32 z = (u32)((crate::z(crate) & -SQUARE) + HALF_SQUARE);
    big_pad_settle(crate + crate::POSITION, x, z);
    crate::x.set(crate, (s16)x);
    crate::z.set(crate, (s16)z);
}

// ------------------------------------------------------------------ taken along by a vehicle

// The place behind a vehicle where the first of its crates is hung.
Vector hook_of(u32 vehicle) {
    const s32 gap = 128;
    const s32 behind = (s16)(-vehicle_type::length(vehicle::type(vehicle)) / 2 - gap);
    s32 at[3];
    for (u32 way = 0; way < 3; way++) {
        const s32 way_behind = vehicle::turn(vehicle, 3 * way + 2) * behind >> 12;
        at[way] = std::clamp(vehicle::stands_at(vehicle, way) + way_behind, -32768, 32767);
    }
    return {(s16)at[0], (s16)at[1], (s16)at[2]};
}

// One way of the crate's speed: a part of it is lost, and it is drawn to what is ahead as by a spring.
s16 drawn_speed(s16 speed, s32 too_far, s32 direction) {
    const s32 kept = 425;                         // of 512
    const s16 pulled = (s16)(speed - (product(too_far, direction) >> 15));
    return (s16)(pulled * kept >> 9);
}

// The crate is drawn towards what is ahead of it in the row, to stay as far from it as crates in a row are.
void draw_along(CPU* c, u32 crate, Vector ahead) {
    const s32 distance_in_row = 300;
    const s16 x = (s16)(crate::x(crate) - ahead.x);
    const s16 y = (s16)(crate::y(crate) - ahead.y);
    const s16 z = (s16)(crate::z(crate) - ahead.z);
    // z before x and the sign turned round: the angle from x on, not from z on, since its side goes ahead, not its front
    crate::facing.set(crate, (s16)-(s32)call_game(c, ENG_ANGLE_OF, (u32)(s32)z, (u32)(s32)x));

    const StackRoom stack(c, 32);
    const u32 factor_at = stack.at(16);
    const u32 shift_at = stack.at(20);
    const u32 distance_squared = (u32)(x * x) + (u32)(y * y) + (u32)(z * z);
    call_game(c, EXE_INVERSE_ROOT, distance_squared, factor_at, shift_at);
    const s32 factor = (s32)mem_read32(factor_at);
    const u32 shift = mem_read32(shift_at) % 32;
    const s32 too_far = (s16)(call_game(c, EXE_ROOT, distance_squared) - distance_in_row);
    crate::speed_x.set(crate, drawn_speed(crate::speed_x(crate), too_far, product(x, factor) >> shift));
    crate::speed_y.set(crate, drawn_speed(crate::speed_y(crate), too_far, product(y, factor) >> shift));
    crate::speed_z.set(crate, drawn_speed(crate::speed_z(crate), too_far, product(z, factor) >> shift));
    crate::x.set(crate, (s16)(crate::x(crate) + crate::speed_x(crate)));
    crate::y.set(crate, (s16)(crate::y(crate) + crate::speed_y(crate)));
    crate::z.set(crate, (s16)(crate::z(crate) + crate::speed_z(crate)));
}

void stay_above_ground(CPU* c, u32 crate) {
    const s32 ground = (s32)call_game(c, ENG_GROUND_HEIGHT, crate + crate::POSITION);
    if (ground < crate::y(crate)) crate::y.set(crate, (s16)ground);
}

// A crate that has come up beside the vehicle is put back behind the line of its hook.
void stay_behind(u32 crate, u32 vehicle, Vector hook) {
    const s32 gap = 10;
    const Direction ahead = direction_at((u32)unit::facing(vehicle));
    const s32 from_hook_x = (s16)(crate::x(crate) - hook.x);
    const s32 from_hook_z = (s16)(crate::z(crate) - hook.z);
    const s32 behind = (-from_hook_x * ahead.sine - from_hook_z * ahead.cosine) >> 12;
    if (behind >= 0) return;
    const s32 back = behind - gap;
    crate::speed_x.set(crate, (s16)(-ahead.sine >> 7));
    crate::speed_z.set(crate, (s16)(-ahead.cosine >> 7));
    crate::x.set(crate, (s16)(crate::x(crate) - (-(back * ahead.sine) >> 12)));
    crate::z.set(crate, (s16)(crate::z(crate) - (-(back * ahead.cosine) >> 12)));
}

// The routine that tells whether two bodies touch, for each two shapes. Shape 2 is one that crates never have.
bool bodies_touch(CPU* c, u32 first, u32 other) {
    const u32 shapes = 4;
    const u32 ball_and_ball = ra(0x8007CC2Cu);
    const u32 ball_and_pillar = ra(0x8007F7BCu);
    const u32 ball_and_two = ra(0x8007D0C8u);
    const u32 ball_and_box = ra(0x8007FA10u);
    const u32 pillar_and_pillar = ra(0x8007CCD0u);
    const u32 pillar_and_two = ra(0x8007FCB8u);
    const u32 pillar_and_box = ra(0x8007DFC0u);
    const u32 two_and_box = ra(0x8007D318u);
    const u32 box_and_box = ra(0x8007E664u);
    const u32 routines[shapes][shapes] = {
        {ball_and_ball, ball_and_pillar, ball_and_two, ball_and_box},
        {ball_and_pillar, pillar_and_pillar, pillar_and_two, pillar_and_box},
        {ball_and_two, pillar_and_two, 0, two_and_box},
        {ball_and_box, pillar_and_box, two_and_box, box_and_box}};
    const u32 shape = body::shape(first);
    const u32 other_shape = body::shape(other);
    if (shape >= shapes || other_shape >= shapes) return false;
    const u32 routine = routines[shape][other_shape];
    return routine && call_game(c, routine, first, other);
}

// The crate stops when it moves into another one of the row.
void stop_at(CPU* c, u32 crate, u32 other) {
    const u32 body = crate + crate::BODY;
    const u32 other_body = other + crate::BODY;
    const s32 way_x = body::x(body) - body::x(other_body);
    const s32 way_z = body::z(body) - body::z(other_body);
    const Direction away = direction_at(call_game(c, ENG_ANGLE_OF, (u32)way_x, (u32)way_z));
    const s32 speed_x = crate::speed_x(crate) - crate::speed_x(other);
    const s32 speed_z = crate::speed_z(crate) - crate::speed_z(other);
    const bool comes_nearer = (s32)((u32)product(speed_x, away.sine) + (u32)product(speed_z, away.cosine)) < 0;
    if (!comes_nearer || !bodies_touch(c, body, other_body)) return;
    crate::speed_x.set(crate, 0);
    crate::speed_z.set(crate, 0);
}

// The crates of a row have a shape only while they are compared with each other.
void stop_at_others_of_row(CPU* c, u32 crate, u32 place) {
    const u32 vehicle = crate::vehicle(crate);
    for (u32 other_place = 0; other_place < vehicle::crates(vehicle); other_place++) {
        if (other_place == place) continue;
        const u32 other = vehicle::crate_at(vehicle, other_place);
        body::shape.set(other + crate::BODY, body::PILLAR);
        stop_at(c, crate, other);
        body::shape.set(other + crate::BODY, body::NONE);
    }
}

void follow_vehicle(CPU* c, u32 crate) {
    const u32 vehicle = crate::vehicle(crate);
    const u32 place = call_game(c, GAME_PLACE_AMONG_CRATES, vehicle, crate);
    const Vector hook = hook_of(vehicle);
    // a crate that is not in the row, place -1, follows what lies two words before the row, as in the game
    const Vector ahead = place ? read_vector(vehicle::crate_at(vehicle, place - 1) + crate::POSITION) : hook;
    draw_along(c, crate, ahead);
    stay_above_ground(c, crate);
    body::shape.set(crate + crate::BODY, body::PILLAR);
    stay_behind(crate, vehicle, hook);
    stop_at_others_of_row(c, crate, place);
    body::shape.set(crate + crate::BODY, body::NONE);
    keep_on_map(crate);
}

// ------------------------------------------------------------------ under its parachute

void swing_down(CPU* c, u32 crate) {
    const u16 swing_a_step = 80;                  // of FULL_TURN
    const s32 calms_down_from = 1200;             // above the ground
    const u16 calms_down_by = 10;                 // a step
    const u32 angle = crate::swing_angle(crate);
    const Direction swings_to = direction_at(angle);
    const s32 swing = crate::swing(crate);
    crate::y.set(crate, (s16)(crate::y(crate) + (crate::speed_y(crate) >> 6)));
    crate::tilt_x.set(crate, (s16)(swing * swings_to.sine >> 12));
    crate::tilt_z.set(crate, (s16)(swing * swings_to.cosine >> 12));
    crate::swing_angle.set(crate, (u16)(angle + swing_a_step));
    // it hangs at the end of its lines: where it is tilted to, it is
    const s32 aside_x = 3 * direction_at((u32)crate::tilt_z(crate)).sine >> 4;
    const s32 aside_z = 3 * direction_at((u32)crate::tilt_x(crate)).sine >> 4;
    crate::x.set(crate, (s16)(crate::landing_x(crate) - aside_x));
    crate::z.set(crate, (s16)(crate::landing_z(crate) + aside_z));

    const s32 ground = (s32)call_game(c, ENG_GROUND_HEIGHT, crate + crate::POSITION);
    if (crate::y(crate) - ground > -calms_down_from) {
        const u16 less = (u16)(swing - calms_down_by);
        crate::swing.set(crate, less);
        if (less < calms_down_by) {               // the parachute is gone, and the crate falls the rest of the way
            set_flags(crate, 0, crate::PARACHUTE);
            set_state(crate, crate::LOOSE, 0);
            stand_upright(crate);
            crate::x.set(crate, crate::landing_x(crate));
            crate::z.set(crate, crate::landing_z(crate));
            shape_as_ball(crate);
        }
    }
    set_state(crate, crate::MOVED, 0);
}

// ------------------------------------------------------------------ in a unit's hands

// Where something stands in front of the unit, at the place the crate would be, it holds the crate up over its head.
void look_ahead_of_holder(CPU* c, u32 crate) {
    const s32 distance = 185;                     // of 2048, times 4096
    const s16 higher = 300;
    const u32 holder = crate::holder(crate);
    const Direction ahead = direction_at((u32)unit::facing(holder));
    const StackRoom stack(c, 160);
    mem_write32(PLACE_AHEAD, mem_read32(holder + crate::POSITION));
    mem_write32(PLACE_AHEAD + 4, mem_read32(holder + crate::POSITION + 4));
    position::x.set(PLACE_AHEAD, (s16)(position::x(PLACE_AHEAD) + (ahead.sine * distance >> 11)));
    position::y.set(PLACE_AHEAD, (s16)(position::y(PLACE_AHEAD) - higher));
    position::z.set(PLACE_AHEAD, (s16)(position::z(PLACE_AHEAD) + (ahead.cosine * distance >> 11)));
    const bool full = call_game(c, ENG_THINGS_AT, IN_A_CARRIED_CRATES_WAY, PLACE_AHEAD, stack.at(16), crate);
    unit::holds_up.set(crate::holder(crate), full);
}

// ------------------------------------------------------------------ it flies into something

// Off the top of what it came down on.
void fly_up_from(u32 crate, u32 other) {
    const s32 gap = 266;
    crate::y.set(crate, (s16)(top_of(other + crate::BODY) - gap));
    shape_as_ball(crate);
}

void bounce_off_crate(CPU* c, u32 crate, u32 other) {
    crate::speed_y.set(crate, BOUNCE_SPEED);
    sound_at(c, SOUND_BOUNCES, crate);
    if (!crate::push(crate)) {
        crate::push.set(crate, BOUNCE_PUSH);
        thing::heading.set(crate, (u16)(random_number(c) % FULL_TURN));
    }
    fly_up_from(crate, other);
}

bool near_middle_of(u32 crate, u32 other) {
    const s32 way_x = std::abs(crate::x(crate) - crate::x(other));
    const s32 way_z = std::abs(crate::z(crate) - crate::z(other));
    return way_x < (s32)big_pad_reach(other, 0) && way_z < (s32)big_pad_reach(other, 1);
}

// Onto a crate of a pad: it comes to rest there if there is room, and the pad takes it when it has landed.
void come_down_on_pads_crate(CPU* c, u32 crate, u32 other) {
    const u32 layers = 2;
    const u32 top_layer = box_of(crate::sides(other)).high + crate::pad_y(other);
    crate::speed_y.set(crate, 0);
    if (top_layer >= layers) {
        slide_off_pad(crate);
        return;
    }
    to_middle_of_square(crate);
    if (!near_middle_of(crate, other)) {
        bounce_off_crate(c, crate, other);
        return;
    }
    set_state(crate, crate::LANDS, crate::SPUN);
    call_game(c, ENG_LAUNCH_ENDS, crate);
    crate::push.set(crate, 0);
    set_state(crate, 0, crate::LOOSE);
}

// The angle and the speed it leaves with, off a unit, a vehicle or a piece of scenery.
void turn_back_up(CPU* c, u32 crate, u32 other, u32 kind) {
    const s32 fastest_up = -9600;
    if (kind == KIND_VEHICLE && vehicle::number(other) == vehicle::FLINGS_CRATES) {
        const u32 quarter_turn = 1024;
        crate::speed_y.set(crate, BOUNCE_SPEED);
        thing::heading.set(crate, (u16)((vehicle::gun_angle(other) + quarter_turn) % FULL_TURN));
        return;
    }
    const s32 as_fast_up = std::max(-std::abs((s32)crate::speed_y(crate)), fastest_up);
    const s32 others_speed = crate::speed_y(other);
    crate::speed_y.set(crate, (s16)std::min(as_fast_up, others_speed));
    if (crate::push(crate)) return;
    const u32 way_x = (u32)(crate::x(crate) - thing::x(other));
    const u32 way_z = (u32)(crate::z(crate) - thing::z(other));
    thing::heading.set(crate, (u16)(call_game(c, ENG_ANGLE_OF, way_x, way_z) % FULL_TURN));
}

void bounce_off(CPU* c, u32 crate, u32 other, u32 kind) {
    turn_back_up(c, crate, other, kind);
    crate::push.set(crate, BOUNCE_PUSH);
    set_state(crate, crate::LOOSE, 0);
    sound_at(c, SOUND_BOUNCES, crate);
    fly_up_from(crate, other);
    set_flags(crate, crate::TUMBLES, 0);
}

void come_down_on(CPU* c, u32 crate, u32 other) {
    crate::y.set(crate, (s16)(top_of(other + crate::BODY) - 1));
    const u32 kind = kind_of(c, other);
    if (kind != KIND_CRATE) bounce_off(c, crate, other, kind);
    else if (crate::on_pad(other) == crate::NO_PAD) bounce_off_crate(c, crate, other);
    else come_down_on_pads_crate(c, crate, other);
}

// It flew into the other's side: it is set on top of a crate, and turns back from anything else.
void run_into(CPU* c, u32 crate, u32 other) {
    const u32 body = crate + crate::BODY;
    const u32 other_body = other + crate::BODY;
    if (kind_of(c, other) == KIND_CRATE) {
        crate::y.set(crate, (s16)(top_of(other_body) - 1));
        return;
    }
    const u32 way_x = (u32)(crate::x(crate) - thing::x(other));
    const u32 way_z = (u32)(crate::z(crate) - thing::z(other));
    const Direction away = direction_at(call_game(c, ENG_ANGLE_OF, way_x, way_z));
    const s32 reach = (s32)(call_game(c, ENG_BODY_REACH, other_body, 0) + call_game(c, ENG_BODY_REACH, body, 0));
    crate::x.set(crate, (s16)(thing::x(other) + (product(away.sine, reach) >> 12)));
    crate::z.set(crate, (s16)(thing::z(other) + (product(away.cosine, reach) >> 12)));
    thing::heading.set(crate, (u16)(thing::heading(crate) + HALF_TURN));
}

void fly(CPU* c, u32 crate) {
    const u32 body = crate + crate::BODY;
    const u32 in_its_way = crate::flags(crate) & crate::MEETS_ONLY_CRATES ? 1u << KIND_CRATE : IN_A_FALLING_CRATES_WAY;
    const StackRoom stack(c, 160);
    const u32 things_at = stack.at(16);
    if (call_game(c, ENG_THINGS_MET, in_its_way, body, things_at)) {
        const u32 other = mem_read32(things_at);
        const bool was_above = top_of(other + crate::BODY) >= crate::y_before(crate);
        const bool is_below = top_of(body) < crate::y_before(other);
        if (was_above) come_down_on(c, crate, other);
        else if (is_below) run_into(c, crate, other);
        call_game(c, ENG_BODY_MOVE, body, crate + crate::POSITION);
    }
    keep_on_map(crate);
}

// ------------------------------------------------------------------ it comes to rest

// It goes to the middle of its square. A crate that would stand in a house or a vehicle there is lost.
void settle(CPU* c, u32 crate) {
    const u32 how = 3;
    const StackRoom stack(c, 296);
    to_middle_of_square(crate);
    mem_write32(stack.at(16), how);
    if (!call_game(c, ENG_BODY_MEETS, IN_A_LANDED_CRATES_WAY, crate + crate::BODY, stack.at(152), stack.at(24))) return;
    set_flags(crate, crate::OVER, 0);
    call_game(c, ENG_EFFECT_AT, EFFECT_LOOSE_CRATE_OPENS, crate + crate::POSITION, 0);
}

void shape_at_rest(CPU* c, u32 crate) {
    const u32 body = crate + crate::BODY;
    const u32 two_each_way = 2 | 2 << 2 | 2 << 4;
    call_game(c, ENG_BODY_TURN, body, crate + crate::ANGLES);
    if (crate::flags(crate) & crate::BLACK) {     // black crates are twice as big
        crate::sides.set(crate, two_each_way);
        shape_as_pillar(c, crate, SQUARE, 2 * SQUARE);
    } else if (crate::sides(crate) == crate::SINGLE) {
        shape_as_pillar(c, crate, SQUARE / 2, SQUARE);
    } else {
        shape_as_box(c, crate);
        call_game(c, ENG_BODY_MOVE, body, crate + crate::POSITION);
    }
}

void come_to_rest(CPU* c, u32 crate, bool slid) {
    const s16 squashed = -512;
    crate::lean_speed.set(crate, 1, squashed);
    if (slid) {
        const Direction slid_to = direction_at(thing::heading(crate));
        crate::lean_speed.set(crate, 0, (s16)(crate::lean_speed(crate, 0) - slid_to.sine / 4));
        crate::lean_speed.set(crate, 2, (s16)(crate::lean_speed(crate, 2) - slid_to.cosine / 4));
    }
    stand_upright(crate);
    crate::push.set(crate, 0);
    set_flags(crate, 0, crate::REFUSED | crate::TUMBLES | crate::PARACHUTE);
    u32 layer = 0;
    put_on_pad(c, crate, layer);
    sound_at(c, crate::flags(crate) & crate::BLACK ? SOUND_BLACK_LANDS : SOUND_LANDS, crate);
    if (!(crate::flags(crate) & (crate::REFUSED | crate::MEETS_ONLY_CRATES))) settle(c, crate);
    shape_at_rest(c, crate);
}

// ------------------------------------------------------------------ a step

// One of the three numbers of its lean goes back to where it is at rest, past it, and back again, less each time.
void spring_back(u32 crate, u32 way) {
    const s32 at_rest = way == 1 ? ONE : 0;
    const s32 slowness = 8;
    const s32 still = 32;
    s32 lean = crate::lean(crate, way);
    s32 speed = crate::lean_speed(crate, way);
    const s32 side = lean < at_rest ? 1 : -1;     // the way back
    if (lean != at_rest) speed = (s16)(speed + side * std::max(std::abs(at_rest - lean) / slowness, 1));
    const bool was_at_rest = lean == at_rest;
    lean = (s16)(lean + speed);
    const bool arrived = side > 0 ? lean >= at_rest : lean <= at_rest;
    if (!was_at_rest && arrived) speed /= 2;
    if (std::abs(lean - at_rest) < still && std::abs(speed) < still) {
        lean = at_rest;
        speed = 0;
    }
    crate::lean.set(crate, way, (s16)lean);
    crate::lean_speed.set(crate, way, (s16)speed);
}

void tumble(u32 crate) {
    const s32 over_a_step = 120;
    const s32 round_a_step = 240;
    crate::tilt_x.set(crate, (s16)((u32)(crate::tilt_x(crate) + over_a_step) % FULL_TURN));
    crate::facing.set(crate, (s16)((u32)(crate::facing(crate) + round_a_step) % FULL_TURN));
}

// A crate that gives nothing does not come to the ground: a little above it, falling, it goes with a bang.
void burst_near_ground(CPU* c, u32 crate) {
    const s32 near = 768;
    if (crate::speed_y(crate) < 0) return;
    const s32 height = crate::y(crate);
    const s32 ground = (s32)call_game(c, ENG_GROUND_HEIGHT, crate + crate::POSITION);
    if (height + near >= ground) set_flags(crate, crate::OVER | crate::WITH_A_BANG, 0);
}

void fall_or_fly(CPU* c, u32 crate, bool slid) {
    if (crate::flags(crate) & crate::PARACHUTE) swing_down(c, crate);
    else if (crate::state(crate) & crate::MOVED) fly(c, crate);
    if (!(crate::state(crate) & crate::LANDS)) return;
    hd_fx_landed(crate);                          // as the hook of GAME 800E75A4 does: the HD version's dust
    come_to_rest(c, crate, slid);
}
} // namespace

namespace crates {
void move(CPU* c, u32 crate) {
    const s16 push_off_pad = 10;
    mem_write32(crate + crate::POSITION_BEFORE, mem_read32(crate + crate::POSITION));
    mem_write32(crate + crate::POSITION_BEFORE + 4, mem_read32(crate + crate::POSITION + 4));
    const bool refused = crate::flags(crate) & crate::REFUSED;
    const bool slid = crate::push(crate) != 0;
    if (refused) set_state(crate, crate::LOOSE, 0);
    call_game(c, ENG_THING_MOVES, crate);
    if (crate::flags(crate) & crate::GIVES_NOTHING) burst_near_ground(c, crate);
    if (crate::flags(crate) & crate::TUMBLES) tumble(crate);
    if (crate::flags(crate) & crate::REFUSED) crate::push.set(crate, push_off_pad);
    for (u32 way = 0; way < 3; way++) spring_back(crate, way);

    const u32 state = crate::state(crate);
    if (state & crate::CARRIED) look_ahead_of_holder(c, crate);
    else if (state & crate::IN_VEHICLE) follow_vehicle(c, crate);
    else fall_or_fly(c, crate, slid);
    call_game(c, ENG_ON_SQUARE, crate, 0);
    if (crate::flags(crate) & crate::PUT_ON_PAD) join_neighbours(c, crate);
}
} // namespace crates

// GAME 800E7008: the step of a crate that a vehicle has taken along: it follows, in a row with the others. Takes the crate.
void crate_follow_vehicle(CPU* c) {
    const u32 crate = c->r[4];
    follow_vehicle(c, crate);
}

// GAME 800E75A4: a crate comes to rest where it is. Takes the crate, and whether it slid (its push) as it came down.
void crate_come_to_rest(CPU* c) {
    const u32 crate = c->r[4];
    const bool slid = c->r[5] != 0;
    come_to_rest(c, crate, slid);
}

// GAME 800E78D8: the step of a crate under its parachute. Takes the crate.
void crate_swing_down(CPU* c) {
    const u32 crate = c->r[4];
    swing_down(c, crate);
}

// GAME 800E7A4C: a crate's step. Takes the crate.
void crate_move(CPU* c) {
    const u32 crate = c->r[4];
    move(c, crate);
}

// GAME 800E8EDC: a crate that a vehicle has taken along stops when it moves into another one of the row. Takes the two.
void crate_stop_at(CPU* c) {
    const u32 crate = c->r[4];
    const u32 other = c->r[5];
    stop_at(c, crate, other);
}
