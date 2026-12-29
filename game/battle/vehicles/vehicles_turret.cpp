// vehicles_turret.cpp - turrets. A turret is a vehicle that stands still and has only a
// gun. One with a seat turns as who sits in it wants; one without looks for an enemy by itself, every second or so.
// It never shoots through its own team's base: the game's did, and hurt it.
//
// What one mission has the player destroy (GOAL_OF_MISSION) is of the same species, though it does not shoot: a shield of
// light keeps everything out while the scenery that powers it stands.
//
// Its angles are those of any thing: `heading` where it looks, `tilt` how far down.
//
// Each routine here stands for one of the game's and leaves the same memory.
#include "game/battle/maths/calculations.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/memory/lists.h"
#include "game/battle/memory/pad_table.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/physics/physics.h"
#include "game/data/custom_level_routines.h"
#include "game/battle/effects/effects.h"
#include "game/battle/map/scenery.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/teams/teams.h"
#include "game/battle/map/ground.h"
#include "game/battle/maths/matrices.h"
#include "game/battle/memory/unit_places.h"
#include "game/data/vehicle_numbers.h"
#include "vehicles.h"
#include <algorithm>

namespace vehicles_ours {
using shots::ONE;
using shots::Vector;
using shots::vector_at;

namespace {

const u32 MATCH_IS_OVER = ra(0x80117364u);        // not 0: no turret looks for anyone any more
const u32 GUARDED = ra(0x800BCAD0u);              // -> what the four turrets of number 79 stand around, 0 none

// vehicles by number
constexpr u32 GUARD = 79;                         // four of them stand around something of the enemy's
constexpr u32 GOAL_OF_MISSION = 82;

constexpr s32 ROUND = 4096, HALF_ROUND = ROUND / 2, ANGLE_MASK = ROUND - 1;
constexpr u32 NO_GUNNER = 0;                      // who asks one without a seat to shoot
constexpr s32 STEEPEST = ROUND / 8, STEEPEST_UP = ROUND - STEEPEST;   // no gun is tilted further than this

bool is_goal_of_mission(u32 the_turret) { return vehicle_type::number(vehicle::type(the_turret)) == GOAL_OF_MISSION; }

// ---- its team and that team's base
// 0 none
u32 team_of_turret(u32 the_turret) {
    const s32 number = turret::team(the_turret);
    return number < 0 ? 0 : team_at((u32)number);
}

// Whether its own team's base stands between it and a place. The gun turns round the turret's middle, so the line begins
// there, as high as the muzzle
bool own_base_before(u32 the_turret, const Vector& place) {
    const u32 its_team = team_of_turret(the_turret), its_pad = its_team ? team::pad(its_team) : 0;
    const u32 its_base = its_pad ? pad::base_thing(its_pad) : 0;
    if (!its_base) return false;
    const Vector gun = {thing::x(the_turret), weapon::muzzle(vehicle::weapon(the_turret), 1), thing::z(the_turret)};
    return physics::line_touches(physics::line_between(gun, place), its_base + thing::BODY);
}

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

bool is_hidden(u32 one) {
    const u32 its_vehicle = unit::vehicle(one);
    return its_vehicle ? hidden_from(its_vehicle, 0, false) : type_of_unit(one).hidden_from(one, 0, false);
}
Vector place_of(u32 one) { return vector_at(one + thing::POSITION); }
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
void shape_with_shield(u32 the_turret) {
    constexpr u32 POWERS_SHIELD = 0x8000;                  // the mark of that scenery
    constexpr u32 RADIUS = 750, HEIGHT = 5000, RING = 700;
    const u32 its_body = the_turret + vehicle::BODY;
    if (!scenery_ours::count_with(POWERS_SHIELD)) {
        body::shape.set(its_body, body::BOX);
        const auto& sides = vehicle_numbers().unshielded_sides;
        physics::set_box(its_body, sides[0], sides[1], sides[2]);
        physics::set_offset(its_body, vector_of(vehicle_numbers().unshielded_middle));
        return;
    }
    body::shape.set(its_body, body::PILLAR);
    body::radius.set(its_body, RADIUS);
    body::radius_squared.set(its_body, RADIUS * RADIUS);
    body::pillar_height.set(its_body, HEIGHT);
    physics::set_offset(its_body, Vector{0, 0, 0});

    // a ring of light rises in it, from the ground up again and again
    const s16 on_ground = thing::y(the_turret);
    const s32 risen = 4 * (turret::waits(the_turret) & 0xFF);
    thing::y.set(the_turret, (s16)(on_ground - risen));
    effects::make_glow_at(effects::take_small_effect(), the_turret + vehicle::POSITION, RING, effects::FLAT);
    thing::y.set(the_turret, on_ground);
}

// It shows four colours one after the other while someone is in it. `waits` counts for that and for its slow sway
void step_goal_of_mission(CPU* c, u32 the_turret) {
    constexpr u16 GLOWS_BY = 100;
    shape_with_shield(the_turret);
    u32 glow = 0;
    if (const u32 driver = vehicle::driver(the_turret)) {
        const u16 count = (u16)(turret::waits(the_turret) + GLOWS_BY);
        turret::waits.set(the_turret, count);
        glow = (count >> 8) & 3;
        unit::state_flags.set(driver, (unit::state_flags(driver) & ~unit::ARMS_SHOWN) | unit::LEGS_SHOWN);
    }
    vehicle::colour.set(the_turret, (u16)(vehicle::own_colour(the_turret) + glow));
    physics::body_follows(the_turret);
    thing::heading.set(the_turret, (u16)((shots::sine(turret::waits(the_turret)) + ONE) >> 4));
    step_sounds(c, the_turret);
}

// Its body and its base only turn round; the gun, and who sits at it, are tilted too
void turn_and_place(CPU* c, u32 the_turret) {
    type_of_vehicle(the_turret).steer(c, the_turret);
    for (u32 i = 0; i < 9; i++) vehicle::aim_tilt.set(the_turret, i, i % 4 == 0 ? ONE : 0);
    maths::write_matrix(vehicle::body_turn.at(the_turret, 0), maths::turning_y_last(vector_at(vehicle::tilt.at(the_turret))));
    const Vector turned_round = {0, (s16)thing::heading(the_turret), 0};
    maths::write_matrix(vehicle::turn.at(the_turret, 0), maths::turning_y_last(turned_round));
    physics::body_follows_turned(the_turret, turned_round);
    place_seats(the_turret);
    place_riders(the_turret);
    step_gun(the_turret);
    step_sounds(c, the_turret);
}

// ---- the parts of steer_turret()
s32 turn_step(u32 the_turret) { return vehicle_type::base_turn_step(vehicle::type(the_turret)); }

// -1 or 1 when the pad is pushed all the way to one side
s32 pushed(s32 pad) {
    constexpr s32 ALL_THE_WAY = 127;
    return pad <= -ALL_THE_WAY ? -1 : pad >= ALL_THE_WAY ? 1 : 0;
}

// The pad turns it to the sides and tilts it. It makes a sound as it turns, not once it is tilted as far as it goes
void turn_by_pad(u32 the_turret, u32 driver) {
    const s32 aside = pushed(unit::pad_x(driver)), up_or_down = pushed(unit::pad_z(driver)), step = turn_step(the_turret);
    if (aside) {
        thing::heading.set(the_turret, (u16)((thing::heading(the_turret) + aside * step) & ANGLE_MASK));
        sound_of_turning(the_turret);
    }
    if (!up_or_down) return;
    const s32 tilt = (vehicle::tilt(the_turret) - up_or_down * step) & ANGLE_MASK;
    const bool too_far = tilt > STEEPEST && tilt < STEEPEST_UP;
    vehicle::tilt.set(the_turret, (s16)(!too_far ? tilt : up_or_down < 0 ? STEEPEST : STEEPEST_UP));
    if (!too_far) sound_of_turning(the_turret);
}

// Whom one with a seat aims at by itself: only a computer's driver has someone. 0 no one
u32 goal_of_driver(u32 the_turret) {
    const u32 driver = vehicle::driver(the_turret);
    if (!driver) return 0;
    if (unit::control(driver) == unit::BY_COMPUTER) return unit::goal_unit(driver);
    if (!(unit::state_flags(driver) & unit::LOOKS_ABOUT)) turn_by_pad(the_turret, driver);
    return 0;
}

// It chooses again after 20 to 27 steps, or after 10 to 17 with no one near. A unit in a vehicle is shot at through that
void choose_target(CPU* c, u32 the_turret) {
    constexpr u32 AT_LEAST = 20, AT_LEAST_ALONE = 10, BY_CHANCE = 7;
    if (const u32 before = turret::target(the_turret)) {
        lists::watch_once_less(the_turret, before);
        turret::target.set(the_turret, 0);
    }
    u32 target = nearest_enemy(c, the_turret, team_of_turret(the_turret));
    const u32 by_chance = maths::random_number() & BY_CHANCE;
    turret::waits.set(the_turret, (u16)(by_chance + (target ? AT_LEAST : AT_LEAST_ALONE)));
    if (target && shots::kind_of_thing(c, target) == KIND_UNIT && unit::vehicle(target)) target = unit::vehicle(target);
    turret::target.set(the_turret, target);
    if (target) lists::start_to_watch(the_turret, target);
}

// Four of a mission's do not shoot through what they guard
bool guarded_in_the_way(u32 the_turret, u32 target) {
    const u32 guarded = mem_read32(GUARDED);
    return vehicle::number(the_turret) == GUARD && guarded &&
           physics::line_touches(physics::line_between(shots::get(weapon::muzzle, vehicle::weapon(the_turret)), vector_at(target + thing::POSITION)),
                                 guarded + thing::BODY);
}

// Where its gun points now, as far off as the target but no further than it shoots. The gun follows the target step by step:
// on the way to a new one it can pass over the base
Vector pointed_at(u32 the_turret, u32 target) {
    const s32 x = shots::apart(thing::x(target), thing::x(the_turret)), z = shots::apart(thing::z(target), thing::z(the_turret));
    const s32 reach = weapon_type::reach(weapon::type(vehicle::weapon(the_turret)));
    const s32 away = std::min(maths::square_root((u32)(x * x) + (u32)(z * z)), reach);
    const s32 up = shots::sine(vehicle::tilt(the_turret)) * away >> 12;
    const Vector way = shots::turned_around({0, -up, away}, (s16)thing::heading(the_turret));
    const Vector gun = shots::get(weapon::muzzle, vehicle::weapon(the_turret));
    return {thing::x(the_turret) + way.x, gun.y + way.y, thing::z(the_turret) + way.z};
}

u32 goal_of_its_own(CPU* c, u32 the_turret) {
    const u16 waits = (u16)(turret::waits(the_turret) - 1);
    turret::waits.set(the_turret, waits);
    if ((s16)waits <= 0) choose_target(c, the_turret);
    const u32 target = turret::target(the_turret);
    if (!target || guarded_in_the_way(the_turret, target) || own_base_before(the_turret, pointed_at(the_turret, target)))
        stop_shooting(the_turret, NO_GUNNER);
    else
        begin_to_shoot(c, the_turret, NO_GUNNER);
    return target;
}

// Where its goal will be when a shot gets there, as if shots were half as fast again. One that is in the air is not taken
// for lower than the ground
void aim_ahead(u32 the_turret, u32 goal, s32 distance, Vector& way) {
    const s32 shot_speed = weapon_type::shot_speed(weapon::type(vehicle::weapon(the_turret)));
    const s32 fast = shot_speed + shot_speed / 2;
    if (!fast) return;                                   // no turret of the disc has such a gun: the console would stop here
    const Vector speed = vector_at(goal + vehicle::VELOCITY);
    const auto goes = [&](s32 in_a_step) { return (in_a_step >> 6) * distance / fast; };
    way.x = (s16)(way.x + goes(speed.x));
    way.z = (s16)(way.z + goes(speed.z));
    if (!(unit::body_flags(goal) & (unit::JUMPED | unit::IN_AIR))) return;
    way.y = (s16)(way.y + goes(speed.y));
    const s32 ground = terrain::ground_under(goal) - thing::y(the_turret);
    if (ground < way.y) way.y = (s16)ground;
}

// One step from an angle to the wanted one, the short way round: `most` at a time, but once it is nearer than `near` it is
// there
s32 a_step_nearer(s32 angle, s32 wanted, s32 near, s32 most) {
    const s32 to_go = (wanted - angle) & ANGLE_MASK;
    if (to_go <= near || to_go + near >= ROUND) return wanted;
    return (to_go < HALF_ROUND ? angle + most : angle - most) & ANGLE_MASK;
}

void aim_at(u32 the_turret, u32 goal) {
    const bool unmanned = vehicle::unmanned(the_turret);
    const u32 type_of_gun = weapon::type(vehicle::weapon(the_turret));
    Vector way = {shots::apart(thing::x(goal), thing::x(the_turret)), shots::apart(thing::y(goal), thing::y(the_turret)),
                  shots::apart(thing::z(goal), thing::z(the_turret))};
    const s32 distance = maths::square_root((u32)(way.x * way.x) + (u32)(way.z * way.z));
    if (unmanned && !shot_type::beam(weapon_type::shot(type_of_gun))) aim_ahead(the_turret, goal, distance, way);
    if (!way.x && !way.z) way.x = 1;

    const s32 step = turn_step(the_turret);
    const s32 heading = maths::angle_of(way.x, way.z);
    thing::heading.set(the_turret, (u16)a_step_nearer((s16)thing::heading(the_turret), heading, step, step));

    s32 tilt = maths::angle_of(-way.y, distance) & ANGLE_MASK;
    if (tilt > STEEPEST && tilt < STEEPEST_UP) tilt = tilt <= HALF_ROUND ? STEEPEST : STEEPEST_UP;
    vehicle::tilt.set(the_turret, (s16)a_step_nearer(vehicle::tilt(the_turret), tilt, step, step >> 2));

    if (unmanned && weapon_type::reach(type_of_gun) < distance) stop_shooting(the_turret, NO_GUNNER);
}

}

// Makes a turret. Its type takes from its weapon how fast it turns.
u32 make_turret(CPU* c, u32 the_turret, u32 number, u32 place) {
    constexpr u16 NO_TEAM = 0xFFFF;
    make(c, the_turret, number, place);
    const u32 type = vehicle::type(the_turret), its_weapon = vehicle::weapon(the_turret);
    vehicle::routines.set(the_turret, A_TURRET.mark);
    turret::target.set(the_turret, 0);
    turret::waits.set(the_turret, 0);
    turret::team.set(the_turret, (s16)NO_TEAM);
    vehicle::unmanned.set(the_turret, vehicle_type::seats(type) == 0);
    vehicle::species.set(the_turret, vehicle_type::species(type));
    if (its_weapon) vehicle_type::base_turn_step.set(type, (s16)weapon_type::aim_step(weapon::type(its_weapon)));
    return the_turret;
}

// When its target is no more it looks for another at once.
void turret_forgets(CPU* c, u32 the_turret, u32 gone) {
    if (gone != turret::target(the_turret)) {
        forget(c, the_turret, gone);
        return;
    }
    turret::target.set(the_turret, 0);
    turret::waits.set(the_turret, 0);
    bodies::forget_touched(the_turret, gone);
}

// As any vehicle, but GOAL_OF_MISSION only without its shield.
void turret_is_hit(CPU* c, u32 the_turret, u32 what) {
    if (is_goal_of_mission(the_turret) && body::shape(the_turret + vehicle::BODY) == body::PILLAR) return;
    is_hit(c, the_turret, what);
}

// Whom one without a seat shoots at: the nearest that is not of its team nor behind its base, a Buddy or a unit of the level's.
u32 nearest_enemy(CPU* c, u32 the_turret, u32 its_team) {
    if (mem_read32(MATCH_IS_OVER)) return 0;
    Nearest nearest(the_turret);
    if (const u32 first = first_of(buddy_places())) {
        u32 one = first;
        do {
            if (!on_its_side(its_team, one) && !is_hidden(one) && !is_spared(one) && !is_gone(one) && !own_base_before(the_turret, place_of(one)))
                nearest.offer(one);
            one = next_of(buddy_places(), one);
        } while (one != first);
    }
    if (const u32 first = first_of(placed_unit_places())) {
        u32 one = first;
        do {
            const bool is_enemy = !its_team || teams::unit_is_enemy(its_team, one);
            if (is_enemy && !is_hidden(one) && !is_gone(one) && !own_base_before(the_turret, place_of(one))) nearest.offer(one);
            one = next_of(placed_unit_places(), one);
        } while (one != first);
    }
    return nearest.unit;
}

bool step_turret(CPU* c, u32 the_turret) {
    if (!step(c, the_turret)) return false;
    if (is_goal_of_mission(the_turret)) {
        step_goal_of_mission(c, the_turret);
    } else {
        if (vehicle::flags(the_turret) & vehicle::WRECKED) stop_shooting(the_turret, NO_GUNNER);
        else turn_and_place(c, the_turret);
        vehicle::weapon_facing.set(the_turret, (u16)vehicle::tilt(the_turret));   // a turret keeps how far it is tilted there
    }
    physics::change_sector(c, the_turret);
    return true;
}

// Turns it as its driver's pad says, or towards whom it is to shoot at.
void steer_turret(CPU* c, u32 the_turret) {
    const u32 goal = vehicle::unmanned(the_turret) ? goal_of_its_own(c, the_turret) : goal_of_driver(the_turret);
    if (goal) aim_at(the_turret, goal);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void turret_is_hit(CPU* c) { turret_is_hit(c, c->r[4], c->r[5]); }                // GAME 800FED48
u32 nearest_enemy(CPU* c) { return nearest_enemy(c, c->r[4], c->r[5]); }          // GAME 800FED94
u32 make_turret(CPU* c) { return make_turret(c, c->r[4], c->r[5], c->r[6]); }     // GAME 800FF084
void end_turret(CPU* c) { end(c, c->r[4], shots::frees_place(c->r[5])); }         // GAME 800FF130
u32 step_turret(CPU* c) { return step_turret(c, c->r[4]); }                       // GAME 800FF184
void turret_forgets(CPU* c) { turret_forgets(c, c->r[4], c->r[5]); }              // GAME 800FF45C
void steer_turret(CPU* c) { steer_turret(c, c->r[4]); }                           // GAME 800FF4A4

}
