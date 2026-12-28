// vehicles_turret.cpp - the rewrite, family OURS_VEHICLES: turrets. A turret is a vehicle that stands still and has only a
// gun. One with a seat turns as who sits in it wants; one without looks for an enemy by itself, every second or so.
//
// What one mission has the player destroy (GOAL_OF_MISSION) is of the same species, though it does not shoot: a shield of
// light keeps everything out while the scenery that powers it stands.
//
// Its angles are those of any thing: `heading` where it looks, `tilt` how far down.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "vehicles.h"

namespace vehicles_ours {
using shots::ONE;
using shots::StackRoom;
using shots::Vector;
using shots::vector_at;
using shots::write_vector;

namespace {

const u32 TURRET_ROUTINES = ra(0x800C7274u);      // the table of its species
const u32 UNSHIELDED_BOX = ra(0x800C7264u);       // GOAL_OF_MISSION without its shield: its three sides,
const u32 UNSHIELDED_MIDDLE = ra(0x800C726Cu);      // and the way from its place to its middle
const u32 MATCH_IS_OVER = ra(0x80117364u);        // not 0: no turret looks for anyone any more
const u32 TEAMS = ra(0x800BAC58u);                // the teams' records (team)
const u32 GUARDED = ra(0x800BCAD0u);              // -> what the four turrets of number 79 stand around, 0 none

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE = ra(0x800F2B34u);         // (a record, a number, a place): `make`, the same for all vehicles
const u32 ROUTINE_END = ra(0x800F2F80u);          // (a vehicle, 0): `end`
const u32 ROUTINE_FORGET = ra(0x800F30F8u);       // (a vehicle, a thing): `forget`
const u32 ROUTINE_THING_FORGETS = ra(0x80076954u); // (a record, a thing that is no more)
const u32 ROUTINE_IS_HIT = ra(0x800F5288u);       // (a vehicle, what hits it): `is_hit`
const u32 ROUTINE_STEP = ra(0x800F31C8u);         // (a vehicle): `step`, 0 it is no more
const u32 ROUTINE_NEAREST_ENEMY = ra(0x800FED94u); // (a turret, its team or 0): `nearest_enemy`
const u32 ROUTINE_BEGIN_TO_SHOOT = ra(0x800F4D78u); // (a vehicle, its gunner)
const u32 ROUTINE_STOP_SHOOTING = ra(0x800F4DDCu); // (a vehicle, its gunner)
const u32 ROUTINE_PLACE_SEATS = ra(0x800F3BC8u);  // (a vehicle)
const u32 ROUTINE_PLACE_RIDERS = ra(0x800F41ECu); // (a vehicle)
const u32 ROUTINE_STEP_GUN = ra(0x800F4A90u);     // (a vehicle)
const u32 ROUTINE_STEP_SOUNDS = ra(0x800F5880u);  // (a vehicle)
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_NEXT_UNIT = ra(0x800E3D7Cu);       // of all Buddies, round and round
const u32 ROUTINE_FIRST_PLACED = ra(0x800E3960u), ROUTINE_NEXT_PLACED = ra(0x800E3E54u);   // of the units the level placed
const u32 ROUTINE_IS_ENEMY = ra(0x80079874u);     // (a team, a unit): whether it is one of the team's enemies
const u32 ROUTINE_POINTS_AT = ra(0x80074B30u);    // (a thing, another): the first is told when the second is no more
const u32 ROUTINE_NO_LONGER = ra(0x80074B50u);    // the same two: it need not be told any more
const u32 ROUTINE_LINE_MEETS_BODY = ra(0x80080DE0u); // (a body, from, to, 0): whether that line goes through it
const u32 ROUTINE_ROOT = ra(0x80023180u);         // (a number): its square root
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);     // (x, z): the angle of that direction
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (a place): the ground's height there
const u32 ROUTINE_SCENERY_LEFT = ra(0x80093158u); // (a mark): how many things of the scenery with it still stand
const u32 ROUTINE_BODY_MIDDLE = ra(0x8007E978u);  // (a body, the way from its thing's place to its middle)
const u32 ROUTINE_BODY_SIDES = ra(0x8007EBD0u);   // (a body, how wide, high and long: three s16)
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u); // (a thing): its body goes where it is
const u32 ROUTINE_BODY_TURNS = ra(0x80081CDCu);   // (a thing, three angles): the same, turned by those and not by its own
const u32 ROUTINE_MATRIX = ra(0x800B1190u);       // (three angles, where the matrix goes)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);    // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_RING_OF_LIGHT = ra(0x80087474u); // (a small effect, a place, its size, which)
const u32 ROUTINE_ON_SQUARE = ra(0x80075994u);    // (a thing, 0): notes which square of ground it is on now

// vehicles by number
constexpr u32 GUARD = 79;                         // four of them stand around something of the enemy's
constexpr u32 GOAL_OF_MISSION = 82;

constexpr s32 ROUND = 4096, HALF_ROUND = ROUND / 2, ANGLE_MASK = ROUND - 1;
constexpr s32 STEEPEST = ROUND / 8, STEEPEST_UP = ROUND - STEEPEST;   // no gun is tilted further than this

bool is_goal_of_mission(u32 the_turret) { return vehicle_type::number(vehicle::type(the_turret)) == GOAL_OF_MISSION; }
void for_no_gunner(CPU* c, u32 routine, u32 the_turret) { call_game(c, routine, the_turret, 0); }
void stop_shooting(CPU* c, u32 the_turret) { for_no_gunner(c, ROUTINE_STOP_SHOOTING, the_turret); }

// ---- the parts of nearest_enemy()
// The nearest of those that are offered to it. It takes no account of how high they are
struct Nearest {
    u32 from, unit = 0, distance_squared = ~0u;
    explicit Nearest(u32 the_turret) : from(the_turret) {}
    void offer(u32 one) {
        const s32 x = shots::apart(thing::x(one), thing::x(from)), z = shots::apart(thing::z(one), thing::z(from));
        const u32 away = (u32)(x * x) + (u32)(z * z);
        if (away >= distance_squared) return;
        distance_squared = away;
        unit = one;
    }
};

bool is_hidden(CPU* c, u32 one) {
    const u32 its_vehicle = unit::vehicle(one);
    return call_method(c, its_vehicle ? its_vehicle : one, HIDDEN_FROM, 0, 0) != 0;
}
bool is_gone(u32 one) { return unit::state_flags(one) & unit::GONE; }

// Three types of unit in the missions, and whoever sits in the boss, are never shot at
bool is_spared(u32 one) {
    constexpr u32 SPARED[] = {46, 48, 52};             // unit_type::number
    const u32 its_vehicle = unit::vehicle(one), type = unit_type::number(unit::type(one));
    return (its_vehicle && vehicle::number(its_vehicle) == BOSS) || type == SPARED[0] || type == SPARED[1] || type == SPARED[2];
}
// the port: the teams of a custom level can be allies (region_pal.inc, 800FEDFC)
bool on_its_side(u32 its_team, u32 one) {
    const u32 other = unit::team(one);
    return its_team && (other == its_team || (pack_on() && team_ally(its_team, other)));
}

// ---- the parts of step_turret()
// The mission's goal has its shield, a pillar up to the sky, while the scenery that powers that stands
void shape_with_shield(CPU* c, u32 the_turret) {
    constexpr u32 POWERS_SHIELD = 0x8000;                  // the mark of that scenery
    constexpr u32 RADIUS = 750, HEIGHT = 5000, RING = 700, KIND_OF_RING = 2;
    const u32 its_body = the_turret + vehicle::BODY;
    const StackRoom room(c, 8);
    if (!call_game(c, ROUTINE_SCENERY_LEFT, POWERS_SHIELD)) {
        body::shape.set(its_body, body::BOX);
        call_game(c, ROUTINE_BODY_SIDES, its_body, UNSHIELDED_BOX);
        call_game(c, ROUTINE_BODY_MIDDLE, its_body, UNSHIELDED_MIDDLE);
        return;
    }
    body::shape.set(its_body, body::PILLAR);
    body::radius.set(its_body, RADIUS);
    body::radius_squared.set(its_body, RADIUS * RADIUS);
    body::pillar_height.set(its_body, HEIGHT);
    clear_position(room.address());
    call_game(c, ROUTINE_BODY_MIDDLE, its_body, room.address());

    // a ring of light rises in it, from the ground up again and again
    const s16 on_ground = thing::y(the_turret);
    const s32 risen = 4 * (turret::waits(the_turret) & 0xFF);
    thing::y.set(the_turret, (s16)(on_ground - risen));
    call_game(c, ROUTINE_RING_OF_LIGHT, call_game(c, ROUTINE_NEW_SPARK), the_turret + vehicle::POSITION, RING, KIND_OF_RING);
    thing::y.set(the_turret, on_ground);
}

// It shows four colours one after the other while someone is in it. `waits` counts for that and for its slow sway
void step_goal_of_mission(CPU* c, u32 the_turret) {
    constexpr u16 GLOWS_BY = 100;
    shape_with_shield(c, the_turret);
    u32 glow = 0;
    if (const u32 driver = vehicle::driver(the_turret)) {
        const u16 count = (u16)(turret::waits(the_turret) + GLOWS_BY);
        turret::waits.set(the_turret, count);
        glow = (count >> 8) & 3;
        unit::state_flags.set(driver, (unit::state_flags(driver) & ~unit::ARMS_SHOWN) | unit::LEGS_SHOWN);
    }
    vehicle::colour.set(the_turret, (u16)(vehicle::own_colour(the_turret) + glow));
    call_game(c, ROUTINE_BODY_FOLLOWS, the_turret);
    thing::heading.set(the_turret, (u16)((shots::sine(turret::waits(the_turret)) + ONE) >> 4));
    call_game(c, ROUTINE_STEP_SOUNDS, the_turret);
}

// Its body and its base only turn round; the gun, and who sits at it, are tilted too
void turn_and_place(CPU* c, u32 the_turret) {
    call_method(c, the_turret, STEERS);
    for (u32 i = 0; i < 9; i++) vehicle::aim_tilt.set(the_turret, i, i % 4 == 0 ? ONE : 0);
    call_game(c, ROUTINE_MATRIX, vehicle::tilt.at(the_turret), vehicle::body_turn.at(the_turret, 0));
    const StackRoom room(c, 8);
    write_vector(room.address(), {0, thing::heading(the_turret), 0});
    call_game(c, ROUTINE_MATRIX, room.address(), vehicle::turn.at(the_turret, 0));
    call_game(c, ROUTINE_BODY_TURNS, the_turret, room.address());
    for (const u32 routine : {ROUTINE_PLACE_SEATS, ROUTINE_PLACE_RIDERS, ROUTINE_STEP_GUN, ROUTINE_STEP_SOUNDS})
        call_game(c, routine, the_turret);
}

// ---- the parts of steer_turret()
s32 turn_step(u32 the_turret) { return vehicle_type::base_turn_step(vehicle::type(the_turret)); }

// -1 or 1 when the pad is pushed all the way to one side
s32 pushed(s32 pad) {
    constexpr s32 ALL_THE_WAY = 127;
    return pad <= -ALL_THE_WAY ? -1 : pad >= ALL_THE_WAY ? 1 : 0;
}

// The pad turns it to the sides and tilts it. It makes a sound as it turns, not once it is tilted as far as it goes
void turn_by_pad(CPU* c, u32 the_turret, u32 driver) {
    const s32 aside = pushed(unit::pad_x(driver)), up_or_down = pushed(unit::pad_z(driver)), step = turn_step(the_turret);
    if (aside) {
        thing::heading.set(the_turret, (u16)((thing::heading(the_turret) + aside * step) & ANGLE_MASK));
        call_game(c, ROUTINE_SOUND_OF_TURNING, the_turret);
    }
    if (!up_or_down) return;
    const s32 tilt = (vehicle::tilt(the_turret) - up_or_down * step) & ANGLE_MASK;
    const bool too_far = tilt > STEEPEST && tilt < STEEPEST_UP;
    vehicle::tilt.set(the_turret, (s16)(!too_far ? tilt : up_or_down < 0 ? STEEPEST : STEEPEST_UP));
    if (!too_far) call_game(c, ROUTINE_SOUND_OF_TURNING, the_turret);
}

// Whom one with a seat aims at by itself: only a computer's driver has someone. 0 no one
u32 goal_of_driver(CPU* c, u32 the_turret) {
    const u32 driver = vehicle::driver(the_turret);
    if (!driver) return 0;
    if (unit::control(driver) == unit::BY_COMPUTER) return unit::goal_unit(driver);
    if (!(unit::state_flags(driver) & unit::LOOKS_ABOUT)) turn_by_pad(c, the_turret, driver);
    return 0;
}

// It chooses again after 20 to 27 steps, or after 10 to 17 with no one near. A unit in a vehicle is shot at through that
void choose_target(CPU* c, u32 the_turret) {
    constexpr u32 AT_LEAST = 20, AT_LEAST_ALONE = 10, BY_CHANCE = 7;
    if (const u32 before = turret::target(the_turret)) {
        call_game(c, ROUTINE_NO_LONGER, the_turret, before);
        turret::target.set(the_turret, 0);
    }
    const s32 its_team = turret::team(the_turret);
    u32 target = call_game(c, ROUTINE_NEAREST_ENEMY, the_turret, its_team < 0 ? 0 : TEAMS + (u32)its_team * team::SIZE);
    const u32 by_chance = shots::random_number(c) & BY_CHANCE;
    turret::waits.set(the_turret, (u16)(by_chance + (target ? AT_LEAST : AT_LEAST_ALONE)));
    if (target && shots::kind_of_thing(c, target) == KIND_UNIT && unit::vehicle(target)) target = unit::vehicle(target);
    turret::target.set(the_turret, target);
    if (target) call_game(c, ROUTINE_POINTS_AT, the_turret, target);
}

// Four of a mission's do not shoot through what they guard
bool guarded_in_the_way(CPU* c, u32 the_turret, u32 target) {
    const u32 guarded = mem_read32(GUARDED);
    return vehicle::number(the_turret) == GUARD && guarded &&
           call_game(c, ROUTINE_LINE_MEETS_BODY, guarded + thing::BODY, weapon::muzzle.at(vehicle::weapon(the_turret), 0),
                     target + thing::POSITION, 0);
}

u32 goal_of_its_own(CPU* c, u32 the_turret) {
    const u16 waits = (u16)(turret::waits(the_turret) - 1);
    turret::waits.set(the_turret, waits);
    if ((s16)waits <= 0) choose_target(c, the_turret);
    const u32 target = turret::target(the_turret);
    if (!target || guarded_in_the_way(c, the_turret, target)) stop_shooting(c, the_turret);
    else for_no_gunner(c, ROUTINE_BEGIN_TO_SHOOT, the_turret);
    return target;
}

// Where its goal will be when a shot gets there, as if shots were half as fast again. One that is in the air is not taken
// for lower than the ground
void aim_ahead(CPU* c, u32 the_turret, u32 goal, s32 distance, Vector& way) {
    const s32 shot_speed = weapon_type::shot_speed(weapon::type(vehicle::weapon(the_turret)));
    const s32 fast = shot_speed + shot_speed / 2;
    if (!fast) return;                                   // no turret of the disc has such a gun: the console would stop here
    const Vector speed = vector_at(goal + vehicle::VELOCITY);
    const auto goes = [&](s32 in_a_step) { return (in_a_step >> 6) * distance / fast; };
    way.x = (s16)(way.x + goes(speed.x));
    way.z = (s16)(way.z + goes(speed.z));
    if (!(unit::body_flags(goal) & (unit::JUMPED | unit::IN_AIR))) return;
    way.y = (s16)(way.y + goes(speed.y));
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, goal + thing::POSITION) - thing::y(the_turret);
    if (ground < way.y) way.y = (s16)ground;
}

// One step from an angle to the wanted one, the short way round: `most` at a time, but once it is nearer than `near` it is
// there
s32 a_step_nearer(s32 angle, s32 wanted, s32 near, s32 most) {
    const s32 to_go = (wanted - angle) & ANGLE_MASK;
    if (to_go <= near || to_go + near >= ROUND) return wanted;
    return (to_go < HALF_ROUND ? angle + most : angle - most) & ANGLE_MASK;
}

void aim_at(CPU* c, u32 the_turret, u32 goal) {
    const bool unmanned = vehicle::unmanned(the_turret);
    const u32 type_of_gun = weapon::type(vehicle::weapon(the_turret));
    Vector way = {shots::apart(thing::x(goal), thing::x(the_turret)), shots::apart(thing::y(goal), thing::y(the_turret)),
                  shots::apart(thing::z(goal), thing::z(the_turret))};
    const s32 distance = (s32)call_game(c, ROUTINE_ROOT, (u32)(way.x * way.x) + (u32)(way.z * way.z));
    if (unmanned && !shot_type::beam(weapon_type::shot(type_of_gun))) aim_ahead(c, the_turret, goal, distance, way);
    if (!way.x && !way.z) way.x = 1;

    const s32 step = turn_step(the_turret);
    const s32 heading = (s32)call_game(c, ROUTINE_ANGLE_OF, (u32)way.x, (u32)way.z);
    thing::heading.set(the_turret, (u16)a_step_nearer((s16)thing::heading(the_turret), heading, step, step));

    s32 tilt = (s32)call_game(c, ROUTINE_ANGLE_OF, (u32)-way.y, (u32)distance) & ANGLE_MASK;
    if (tilt > STEEPEST && tilt < STEEPEST_UP) tilt = tilt <= HALF_ROUND ? STEEPEST : STEEPEST_UP;
    vehicle::tilt.set(the_turret, (s16)a_step_nearer(vehicle::tilt(the_turret), tilt, step, step >> 2));

    if (unmanned && weapon_type::reach(type_of_gun) < distance) stop_shooting(c, the_turret);
}

}

// GAME 800FF084: makes a turret. Its type takes from its weapon how fast it turns.
// in: the record, its number, a place. out: the record
u32 make_turret(CPU* c) {
    constexpr u16 NO_TEAM = 0xFFFF;
    const u32 the_turret = c->r[4];
    call_game(c, ROUTINE_MAKE, the_turret, c->r[5], c->r[6], c->r[7]);
    const u32 type = vehicle::type(the_turret), its_weapon = vehicle::weapon(the_turret);
    vehicle::routines.set(the_turret, TURRET_ROUTINES);
    turret::target.set(the_turret, 0);
    turret::waits.set(the_turret, 0);
    turret::team.set(the_turret, (s16)NO_TEAM);
    vehicle::unmanned.set(the_turret, vehicle_type::seats(type) == 0);
    vehicle::species.set(the_turret, vehicle_type::species(type));
    if (its_weapon) vehicle_type::base_turn_step.set(type, (s16)weapon_type::aim_step(weapon::type(its_weapon)));
    return the_turret;
}

// GAME 800FF130 (END). in: the turret, shots::FREE_ITS_PLACE or 0
void end_turret(CPU* c) { end_as(c, TURRET_ROUTINES, ROUTINE_END); }

// GAME 800FF45C (FORGET): when its target is no more it looks for another at once. in: the turret, the thing
void turret_forgets(CPU* c) {
    const u32 the_turret = c->r[4], gone = c->r[5];
    if (gone != turret::target(the_turret)) {
        call_game(c, ROUTINE_FORGET, the_turret, gone);
        return;
    }
    turret::target.set(the_turret, 0);
    turret::waits.set(the_turret, 0);
    call_game(c, ROUTINE_THING_FORGETS, the_turret, gone);
}

// GAME 800FED48 (IS_HIT): as any vehicle, but GOAL_OF_MISSION only without its shield. in: the turret, what hits it
void turret_is_hit(CPU* c) {
    const u32 the_turret = c->r[4];
    if (is_goal_of_mission(the_turret) && body::shape(the_turret + vehicle::BODY) == body::PILLAR) return;
    call_game(c, ROUTINE_IS_HIT, the_turret, c->r[5]);
}

// GAME 800FED94: whom one without a seat shoots at: the nearest that is not of its team, a Buddy or a unit of the level's.
// in: the turret, its team, 0 none: then everyone is its enemy. out: the unit, 0 none
u32 nearest_enemy(CPU* c) {
    const u32 the_turret = c->r[4], its_team = c->r[5];
    if (mem_read32(MATCH_IS_OVER)) return 0;
    Nearest nearest(the_turret);
    if (const u32 first = call_game(c, ROUTINE_FIRST_UNIT)) {
        u32 one = first;
        do {
            if (!on_its_side(its_team, one) && !is_hidden(c, one) && !is_spared(one) && !is_gone(one)) nearest.offer(one);
            one = call_game(c, ROUTINE_NEXT_UNIT, one);
        } while (one != first);
    }
    if (const u32 first = call_game(c, ROUTINE_FIRST_PLACED)) {
        u32 one = first;
        do {
            const bool is_enemy = !its_team || call_game(c, ROUTINE_IS_ENEMY, its_team, one);
            if (is_enemy && !is_hidden(c, one) && !is_gone(one)) nearest.offer(one);
            one = call_game(c, ROUTINE_NEXT_PLACED, one);
        } while (one != first);
    }
    return nearest.unit;
}

// GAME 800FF184 (STEP). in: the turret. out: 0 when it has blown up
u32 step_turret(CPU* c) {
    const u32 the_turret = c->r[4];
    if (!call_game(c, ROUTINE_STEP, the_turret)) return 0;
    if (is_goal_of_mission(the_turret)) {
        step_goal_of_mission(c, the_turret);
    } else {
        if (vehicle::flags(the_turret) & vehicle::WRECKED) stop_shooting(c, the_turret);
        else turn_and_place(c, the_turret);
        vehicle::weapon_facing.set(the_turret, (u16)vehicle::tilt(the_turret));   // a turret keeps how far it is tilted there
    }
    call_game(c, ROUTINE_ON_SQUARE, the_turret, 0);
    return 1;
}

// GAME 800FF4A4 (STEERS): turns it as its driver's pad says, or towards whom it is to shoot at.
// in: the turret
void steer_turret(CPU* c) {
    const u32 the_turret = c->r[4];
    const u32 goal = vehicle::unmanned(the_turret) ? goal_of_its_own(c, the_turret) : goal_of_driver(c, the_turret);
    if (goal) aim_at(c, the_turret, goal);
}

}
