// vehicles_touch.cpp - the rewrite, family OURS_VEHICLES: what a vehicle that moves does to what it runs into, and what that
// does to it. It rolls units over, throws crates aside, and is pushed out of all that is heavier.
//
// The routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"

namespace vehicles_ours {
using shots::cosine;
using shots::sine;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 BASES_ARE_SAFE = ra(0x8004D8DCu);       // not 0 in the battles where a base can't be lost

// ---- the game's routines used here, with what they take
const u32 ROUTINE_BODY_TURNS = ra(0x80081CDCu);   // (a thing, three angles): its body goes where it is, turned by those
const u32 ROUTINE_SET_TOUCHED = ra(0x80075788u);  // (a thing, another or 0): what it touches now
const u32 ROUTINE_TOUCHES = ra(0x8006D21Cu);      // (kinds of thing, a body, where to list its parts, where the others', which): how many
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);     // (x, z): the angle of that direction
const u32 ROUTINE_PICK_UP = ra(0x800F56C0u);      // (a vehicle, a crate): `pick_up`, 1 it has it now
const u32 ROUTINE_OPEN_CRATE = ra(0x800E6CB4u);   // (a crate, who opened it)
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);    // (which, a place, 0): dust and the like
const u32 ROUTINE_ROLL_OVER = ra(0x800787D4u);    // (what rolls, a unit)
const u32 ROUTINE_PLAY_SOUND = ra(0x800402E0u);   // (a sound's number, a place, how loud)
const u32 ROUTINE_SCENERY_MOVES = ra(0x80091A50u); // (scenery): from now on it takes steps, until it is at rest
const u32 ROUTINE_EDGE_AT = ra(0x80080F24u);      // (a body, an angle): how far its edge is from its middle that way

constexpr u32 LIGHT = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_SEVEN | 1u << KIND_EIGHT;   // what gives way
constexpr u32 HEAVY = 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
constexpr u32 FIXED = 1u << KIND_VEHICLE | 1u << KIND_SCENERY;

// One part of its body in one of another thing's, and which way that one is from there
struct Touch {
    u32 own_part, its_part, thing;
    s32 angle;                                   // from the middle of the other's part to that of its own
    s32 apart;                                   // how fast they move apart along it, below 0 towards each other

    bool comes_closer() const { return apart < 0; }
};

// All that a vehicle's body is in. The lists are on the game's stack while this lives
class Touched {
public:
    Touched(CPU* c, u32 the_vehicle, u32 kinds) : cpu_(c), vehicle_(the_vehicle), room_(c, 2 * TOUCHES_MOST * 4) {
        constexpr u32 EACH_PART = 3;
        count_ = call_game(c, ROUTINE_TOUCHES, {kinds, the_vehicle + vehicle::BODY, own_parts(), its_parts(), EACH_PART});
    }
    u32 count() const { return count_; }
    Touch operator[](u32 index) const {
        const u32 own = mem_read32(own_parts() + 4 * index), other = mem_read32(its_parts() + 4 * index), one = body::thing(other);
        const u32 way_x = (u32)(body::x(own) - body::x(other)), way_z = (u32)(body::z(own) - body::z(other));
        const s32 angle = (s16)call_game(cpu_, ROUTINE_ANGLE_OF, way_x, way_z);
        const Vector ours = vector_at(vehicle_ + vehicle::VELOCITY), its = vector_at(one + vehicle::VELOCITY);
        return {own, other, one, angle, ((ours.x - its.x) * sine(angle) + (ours.z - its.z) * cosine(angle)) >> 12};
    }

private:
    u32 own_parts() const { return room_.address(); }
    u32 its_parts() const { return room_.address() + TOUCHES_MOST * 4; }

    CPU* cpu_;
    u32 vehicle_;
    StackRoom room_;
    u32 count_;
};

// the height of a body's upper end; up is negative
s16 top_of(u32 of_body) {
    const s32 middle = (u16)body::y(of_body);
    switch (body::shape(of_body)) {
    case body::BALL: return (s16)(middle - body::radius(of_body));
    case body::PILLAR: return (s16)(middle - body::pillar_height(of_body) / 2);
    case body::BOX: return (s16)(middle - body::box_height(of_body) / 2);
    }
    return 0;
}

void add_to_force(u32 the_vehicle, s32 x, s32 z) {
    vehicle::force.set(the_vehicle, 0, (s16)(vehicle::force(the_vehicle, 0) + x));
    vehicle::force.set(the_vehicle, 2, (s16)(vehicle::force(the_vehicle, 2) + z));
}

// ---------------------------------------------------------------- what gives way
// Nobody has it, the vehicle does not take it either, and it stands on no pad
bool is_loose(CPU* c, u32 the_vehicle, u32 the_crate) {
    return !crate::holder(the_crate) && !call_game(c, ROUTINE_PICK_UP, the_vehicle, the_crate) && crate::on_pad(the_crate) == crate::NO_PAD;
}

void throw_aside(CPU* c, u32 the_vehicle, const Touch& touch) {
    const Vector from = vector_at(the_vehicle + vehicle::POSITION);
    const u32 away = call_game(c, ROUTINE_ANGLE_OF, (u32)(body::x(touch.its_part) - from.x), (u32)(body::z(touch.its_part) - from.z));
    const s32 pace = (s16)vehicle::pace(the_vehicle);
    call_method(c, touch.thing, THROW, away & 0xFFFF, (u16)pace, (u32)(s16)(-2 * pace));
}

void meet_crate(CPU* c, u32 the_vehicle, const Touch& touch) {
    constexpr u32 HOW_HIGH = 1;                  // of crate::lean
    constexpr u32 ENDS_OPENED = 3, FLATTENED_DUST = 9;
    const u32 the_crate = touch.thing, species = vehicle::species(the_vehicle);
    if (species == vehicle::WALKER) {
        if (is_loose(c, the_vehicle, the_crate)) crate::lean.set(the_crate, HOW_HIGH, 0);   // it steps on it
        return;
    }
    if (!touch.comes_closer()) return;
    if ((crate::flags(the_crate) & crate::COLOURS) == crate::BLACK) {
        call_game(c, ROUTINE_OPEN_CRATE, the_crate, 0);
        call_method(c, the_crate, END, ENDS_OPENED);
        return;
    }
    if (!is_loose(c, the_vehicle, the_crate)) return;
    if (species == vehicle::TRACKS) {
        crate::flags.set(the_crate, crate::flags(the_crate) | crate::OVER);
        call_game(c, ROUTINE_EFFECT_AT, FLATTENED_DUST, the_crate + crate::POSITION, 0);
    } else {
        throw_aside(c, the_vehicle, touch);
    }
}

void meet_unit(CPU* c, u32 the_vehicle, const Touch& touch) {
    constexpr u32 BULKY = 5, BULKY_PLACED = 39;  // types of unit that no vehicle rolls over: they stop it
    const u32 type = unit_type::number(unit::type(touch.thing));
    if (type != BULKY && type != BULKY_PLACED) {
        call_game(c, ROUTINE_ROLL_OVER, the_vehicle, touch.thing);
    } else if (touch.comes_closer()) {
        const s32 pace = (s16)vehicle::pace(the_vehicle), hard = pace < 0 ? -pace : pace;
        add_to_force(the_vehicle, hard * sine(touch.angle) >> 6, hard * cosine(touch.angle) >> 6);
    }
}

void meet_the_light(CPU* c, u32 the_vehicle) {
    const Touched touched(c, the_vehicle, LIGHT);
    for (u32 i = 0; i < touched.count(); i++) {
        const Touch touch = touched[i];
        if (call_method(c, touch.thing, KIND) == KIND_CRATE) meet_crate(c, the_vehicle, touch);
        else meet_unit(c, the_vehicle, touch);
    }
}

// ---------------------------------------------------------------- what does not
void squash(CPU* c, u32 thing) {
    constexpr s16 FLAT = -3840;
    constexpr u32 SQUASHED_SOUND = 3, LOUDNESS = 3000;
    if (!(thing::body_flags(thing) & scenery::SQUASHED)) {
        scenery::bend.set(thing, scenery::STRETCHED, FLAT);
        thing::body_flags.set(thing, thing::body_flags(thing) | scenery::SQUASHED);
        call_game(c, ROUTINE_PLAY_SOUND, SQUASHED_SOUND, thing + thing::POSITION, LOUDNESS);
    }
    scenery::lean.set(thing, scenery::STRETCHED, 0);
    call_game(c, ROUTINE_SCENERY_MOVES, thing);
}

// A house or a tree rocks when it is run into fast enough; where the bases can't be lost, always
void rock(CPU* c, const Touch& touch) {
    constexpr s32 WEAKEST = 3, WITH_SAFE_BASES = 5, FASTEST = 2048;
    const s32 speed = touch.apart >> 9;
    const s32 strength = mem_read32(BASES_ARE_SAFE) ? WITH_SAFE_BASES : (speed < 0 ? -speed : speed);
    if (strength < WEAKEST) return;
    call_game(c, ROUTINE_SCENERY_MOVES, touch.thing);
    scenery::flags.set(touch.thing, scenery::flags(touch.thing) | scenery::SLOPING);
    const auto faster = [&](u32 side, s32 direction) {
        const s32 now = (s16)(scenery::lean(touch.thing, side) + direction * strength / 64);
        scenery::lean.set(touch.thing, side, (s16)(now > FASTEST ? FASTEST : now < -FASTEST ? -FASTEST : now));
    };
    faster(0, sine(touch.angle));
    faster(1, cosine(touch.angle));
}

// It comes down on something: its wheels go back up to where they were a step ago, and it bounces
void bounce_up(u32 the_vehicle) {
    const Vector velocity = vector_at(the_vehicle + vehicle::VELOCITY);
    vehicle::force.set(the_vehicle, 1, (s16)(-2 * velocity.y));
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++)
        shots::copy_place(vehicle::wheel_place(the_vehicle, wheel), vehicle::wheel_last_place(the_vehicle, wheel));
}

// Its wheels move until its body is beside the other's. false: it was already
bool move_out_of(CPU* c, u32 the_vehicle, const Touch& touch) {
    constexpr s32 GAP = 2;                       // left between two bodies
    const s32 x = body::x(touch.own_part) - body::x(touch.its_part), z = body::z(touch.own_part) - body::z(touch.its_part);
    const s32 its_edge = (s32)call_game(c, ROUTINE_EDGE_AT, touch.its_part, (u32)touch.angle);
    const s32 reach = its_edge + (s32)call_game(c, ROUTINE_EDGE_AT, touch.own_part, (u32)touch.angle) + GAP;
    if ((u32)(reach * reach) < (u32)(x * x) + (u32)(z * z)) return false;
    const s32 by_x = (sine(touch.angle) * reach >> 12) - x, by_z = (cosine(touch.angle) * reach >> 12) - z;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const u32 at = vehicle::wheel_place(the_vehicle, wheel);
        const Vector place = vector_at(at);
        write_vector(at, {place.x + by_x, place.y, place.z + by_z});
    }
    return true;
}

// Both are pushed the way they part, as hard as they came together. Only a vehicle that moves takes such a push
void bounce_apart(CPU* c, u32 the_vehicle, const Touch& touch, u32 kind) {
    constexpr s32 AT_LEAST = 64, SHARE = 125;    // of 256
    const Vector way = to_length_one(c, the_vehicle, {body::x(touch.own_part) - body::x(touch.its_part), 0,
                                                       body::z(touch.own_part) - body::z(touch.its_part)});
    const Vector ours = vector_at(the_vehicle + vehicle::VELOCITY), its = vector_at(touch.thing + vehicle::VELOCITY);
    const u32 along = (u32)((s16)(ours.x - its.x) * way.x) + (u32)((s16)(ours.z - its.z) * way.z);
    const s32 speed = (s16)(((s32)(along << 4) >> 16) + AT_LEAST);
    const auto push = [speed](s32 direction) { return (s16)(speed * direction >> 12) * SHARE >> 8; };
    const s32 x = push(way.x), z = push(way.z);
    add_to_force(the_vehicle, -x, -z);
    if (kind == KIND_VEHICLE && vehicle_type::species(vehicle::type(touch.thing)) != vehicle::TURRET) {
        add_to_force(touch.thing, x, z);
        vehicle::moves.set(touch.thing, vehicle::JUST_WOKEN);
    }
}

// Pushed out of one thing, it stops where it was before the step if another part of it runs into something else: the first
// such thing, or the last of all it is in, whichever part of it that touches
void stop_between(CPU* c, u32 the_vehicle, const Touch& first) {
    const Touched touched(c, the_vehicle, FIXED);
    const auto stops_it = [&](u32 i) {
        const Touch touch = touched[i];
        const bool is_another = touch.comes_closer() && touch.its_part != first.its_part;
        return is_another && (touch.own_part != first.own_part || i + 1 == touched.count());
    };
    bool stopped = false;
    for (u32 i = 0; i < touched.count() && !stopped; i++) stopped = stops_it(i);
    if (!stopped) return;
    for (u32 wheel = 0; wheel < vehicle::wheels(the_vehicle); wheel++) {
        const u32 at = vehicle::wheel_place(the_vehicle, wheel), its_speed = vehicle::wheel_speed(the_vehicle, wheel);
        const Vector place = vector_at(at), last = vector_at(vehicle::wheel_last_place(the_vehicle, wheel));
        write_vector(its_speed, {0, vector_at(its_speed).y, 0});
        write_vector(at, {last.x, place.y, last.z});
    }
}

// The first heavy thing that it runs into; the boss treads all flat instead
void meet_the_heavy(CPU* c, u32 the_vehicle) {
    const Touched touched(c, the_vehicle, HEAVY);
    if (vehicle::number(the_vehicle) == BOSS) {
        for (u32 i = 0; i < touched.count(); i++) squash(c, touched[i].thing);
        return;
    }
    Touch touch{};
    for (u32 i = 0; i < touched.count() && !touch.comes_closer(); i++) touch = touched[i];
    if (!touch.comes_closer()) return;

    const u32 kind = call_method(c, touch.thing, KIND);
    if (kind != KIND_CRATE || crate::on_pad(touch.thing) != crate::NO_PAD) {
        if (top_of(touch.its_part) >= vehicle::lowest(the_vehicle)) return bounce_up(the_vehicle);
        if (kind == KIND_VEHICLE && top_of(touch.own_part) >= vehicle::lowest(touch.thing)) return;   // that one bounces, off this one
        if (!move_out_of(c, the_vehicle, touch)) return;
        bounce_apart(c, the_vehicle, touch, kind);
        if (kind == KIND_SCENERY) rock(c, touch);
    }
    call_game(c, ROUTINE_SET_TOUCHED, the_vehicle, touch.thing);
    stop_between(c, the_vehicle, touch);
    vehicle::moves.set(the_vehicle, vehicle::JUST_WOKEN);
    call_method(c, the_vehicle, FIND_TURN);
}

}  // namespace

// GAME 800F9F00 (STAY_OFF_THINGS): a vehicle against all it has run into in this step. in: the vehicle
void stay_off_things(CPU* c) {
    const u32 the_vehicle = c->r[4], angles = the_vehicle + vehicle::ANGLES;
    const s32 looks_at = (s16)call_game(c, ROUTINE_ANGLE_OF, (u32)vehicle::turn(the_vehicle, 6), (u32)vehicle::turn(the_vehicle, 8));
    write_vector(angles, {0, -looks_at, 0});     // its body stands upright, however it leans
    call_game(c, ROUTINE_BODY_TURNS, the_vehicle, angles);
    call_game(c, ROUTINE_SET_TOUCHED, the_vehicle, 0);
    meet_the_light(c, the_vehicle);
    meet_the_heavy(c, the_vehicle);
}

}  // namespace vehicles_ours
