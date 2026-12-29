// vehicles_step.cpp - the rewrite, family OURS_VEHICLES: what is the same for every vehicle and turret in a step, what a
// hit does to one, and how it blows up.
//
// The step of a species (method STEP) begins with step() below and then moves the vehicle. One that has lost all its life
// gets TIMED: it smokes and shakes for three seconds more, and then blows up. BOSS alone says itself when it goes.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/effects/effects.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/weapons/shot_types.h"
#include "game/battle/weapons/weapons.h"
#include "game/battle/ai/minds.h"
#include "game/battle/map/scenery.h"
#include "game/battle/map/ground.h"
#include "game/battle/physics/physics.h"
#include "game/battle/rules/rules.h"
#include "vehicles.h"

namespace vehicles_ours {
using maths::random_number;
using shots::set_flag;
using shots::StackRoom;

namespace {

const u32 SETUP = ra(0x8004B394u);                // how the match was set up (setup)
const u32 USUAL_TEMPERATURE = ra(0x800B57C8u);    // in degrees
const u32 MILLISECONDS = ra(0x800C0490u);         // how long the battle has lasted: the clock minds go by
const u32 MARKED_BY_WRECKS = ra(0x800BCAD0u);     // -> what stands in the way of a mission until four of vehicle 79 blew up

// ---- the game's routines used here, with what they take
const u32 ROUTINE_GET_OUT = ra(0x80057D94u);      // (a unit)

constexpr u32 COUNTS_WRECKS = 79, SHOT_DOWN_IN_MISSION = 82, TAKES_CREW_ALONG = 74, SHIELDED_IN_MISSION = 8;   // vehicles, by number
constexpr s32 A_DEGREE = 64;                      // of vehicle::warmth

bool hides(u32 the_vehicle) { return vehicle::effect_flags(the_vehicle) & unit::OUT_OF_SIGHT; }
void hide(u32 one) { set_flag(vehicle::effect_flags, one, unit::OUT_OF_SIGHT); }   // a unit keeps this in the same place

// ---- the parts of step()
// On fire, or nearly: it does not cool down any more
void keep_burning(u32 the_vehicle) {
    constexpr s32 AT_LEAST = 75 * A_DEGREE;
    const s32 warmth = vehicle::warmth(the_vehicle);
    if (warmth < vehicle_type::burns_from(vehicle::type(the_vehicle)) * A_DEGREE) return;
    vehicle::warmth.set(the_vehicle, (s16)(warmth > AT_LEAST ? warmth : AT_LEAST));
}

// out: false once its time is up
bool lives_on(u32 the_vehicle) {
    constexpr u16 STEPS_LEFT = 75;                       // three seconds
    const u16 flags = vehicle::flags(the_vehicle);
    if (flags & vehicle::TIMED) {
        const u16 left = (u16)(vehicle::time_left(the_vehicle) - 1);
        vehicle::time_left.set(the_vehicle, left);
        if (left) return true;
        vehicle::flags.set(the_vehicle, flags & ~vehicle::TIMED);
        return false;
    }
    if (vehicle::life(the_vehicle) == thing::hurt(the_vehicle) && vehicle::number(the_vehicle) != BOSS) {
        vehicle::flags.set(the_vehicle, flags | vehicle::TIMED);
        vehicle::time_left.set(the_vehicle, STEPS_LEFT);
    }
    return true;
}

// The zones of the match's rules it is in, the last first
void count_in_zones(u32 the_vehicle) {
    const std::vector<u32> zones = rules::zones_at(the_vehicle + vehicle::POSITION);
    for (size_t left = zones.size(); left; left--) rules::count_vehicle(zones[left - 1], the_vehicle);
}

// A vehicle that can make itself invisible does after a while without a shot, and its driver with it. In any other a
// driver who can do the same is seen
void hide_or_show(CPU* c, u32 the_vehicle, u32 driver) {
    constexpr u16 INVISIBLE_FROM = 120;                  // steps
    if (!vehicle_type::sneaks(vehicle::type(the_vehicle))) {
        if (unit_type::sneaks(unit::type(driver))) bodies::come_in_sight(c, driver);
        return;
    }
    if (vehicle::flags(the_vehicle) & vehicle::SHOOTS) bodies::come_in_sight(c, the_vehicle);
    else bodies::fade_away(the_vehicle);
    if (vehicle::unseen_steps(the_vehicle) >= INVISIBLE_FROM) hide(the_vehicle);
    if (hides(the_vehicle)) hide(driver);
    else bodies::come_in_sight(c, driver);
    unit::unseen_steps.set(driver, vehicle::unseen_steps(the_vehicle));
}

// ---- the parts of blow_up()
void stop(u32 the_vehicle) {
    clear_position(the_vehicle + vehicle::VELOCITY);
    vehicle::facing_waves.set(the_vehicle, 0);
    vehicle::tilt_waves.set(the_vehicle, 0);
}

void throw_riders_out(CPU* c, u32 the_vehicle) {
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        const u32 rider = vehicle::seats(the_vehicle, seat);
        if (!rider) continue;
        call_game(c, ROUTINE_GET_OUT, rider);
        if (vehicle::number(the_vehicle) == TAKES_CREW_ALONG) type_of_thing(rider).end(c, rider, true);
    }
}

void tell_mission(u32 the_vehicle) {
    constexpr u32 MAP = 28, TEXT = 932;
    const u32 number = vehicle::number(the_vehicle);
    if (number == COUNTS_WRECKS) {
        scenery_ours::leave_hole(mem_read32(MARKED_BY_WRECKS), the_vehicle);
    } else if (number == SHOT_DOWN_IN_MISSION && setup::map(SETUP) == MAP) {
        mem_write32(HINT_SINCE, mem_read32(BATTLE_CLOCK));
        mem_write32(HINT, text_of_level(TEXT));
    }
}

void show_and_sound_blast(u32 the_vehicle) {
    constexpr u32 SOUND_OF_BOSS = 39, EXPLOSION = 20;
    constexpr s32 LOUDNESS = 2730, HIGHER = 375;                          // of 256: the explosion's sound is played faster
    const u32 middle = vehicle::stands_at.at(the_vehicle, 0), place = the_vehicle + vehicle::POSITION;
    const u32 radius = vehicle_type::blast_radius(vehicle::type(the_vehicle));
    const u32 light = effects::take_small_effect();
    if (vehicle::number(the_vehicle) == BOSS) {
        effects::make_burst_at(light, effects::LASTING, middle, radius, 0);
        sounds::play(SOUND_OF_BOSS, place);
        return;
    }
    effects::make_mark_at(light, middle, (u16)radius, 0);
    const u32 sound = sounds::play(EXPLOSION, place, LOUDNESS);   // 0 with too many: the game does not ask
    played_sound::pitch.set(sound, (s16)(played_sound::pitch(sound) * HIGHER >> 8));
}

void throw_sparks(u32 the_vehicle) {
    constexpr u32 SPARKS = 6, COLOUR = 0x204020, ANY_GREEN = 0x70;
    for (u32 i = 0; i < SPARKS; i++) {
        const u32 spark = effects::take_small_effect();
        const u32 colour = COLOUR + ((random_number() & ANY_GREEN) << 8);
        effects::make_piece_at(spark, the_vehicle + vehicle::BODY + body::POSITION, colour);
    }
}

// Everything near is hit by it as if it had been run into: ramming says so while it blows up
void hit_all_near(CPU* c, u32 the_vehicle) {
    constexpr u32 KINDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;
    const u32 radius = vehicle_type::blast_radius(vehicle::type(the_vehicle));
    const u32 blast = physics::make_new(physics::take_level_body());
    body::shape.set(blast, body::BALL);
    body::radius.set(blast, (u16)radius);
    body::radius_squared.set(blast, radius * radius);
    physics::put_middle_at(blast, vehicle::stands_at.at(the_vehicle, 0));

    for (const u32 one : physics::things_touching(KINDS, blast)) type_of_thing(one).be_hit(c, one, the_vehicle);
    physics::end_body(blast, true);
}

// ---- the parts of is_hit()
// The boss is hurt only while it has its crew, and not where it is mended
bool can_be_hurt(u32 the_vehicle) {
    return vehicle::number(the_vehicle) != BOSS || (!boss::is_mended(the_vehicle) && boss::has_crew(the_vehicle));
}

void flash(u32 the_vehicle) { bodies::begin_flash(the_vehicle, thing::HURT, 1); }

void rammed(CPU* c, u32 the_vehicle, u32 by) {
    bodies::lose_life(the_vehicle, (s32)harm_of_ramming(by));
    flash(the_vehicle);
}

// Of the crates only the ball of Bomb Ball does anything
void struck_by_ball(CPU* c, u32 the_vehicle, u32 ball) {
    constexpr s32 HARM = 30, DEGREES = 200;
    if (!(crate::flags(ball) & crate::BALL)) return;
    bodies::lose_life(the_vehicle, HARM);
    bodies::go_halfway_to(the_vehicle, DEGREES);
    flash(the_vehicle);
}

// Those who sit in it feel the shot, and know who fired it. Pain that is older than a second is forgotten first
void riders_feel(u32 the_vehicle, u32 harm, u32 who_fired) {
    constexpr s32 PAIN_LASTS = 1000;
    for (u32 seat = 0; seat < vehicle_type::seats(vehicle::type(the_vehicle)); seat++) {
        const u32 rider = vehicle::seats(the_vehicle, seat);
        if (!rider) continue;
        const u32 its_mind = rider + unit::MIND, now = mem_read32(MILLISECONDS);
        ai::feel_pain(its_mind, harm);
        if ((s32)(now - mind::hurt_at(its_mind)) > PAIN_LASTS) {
            mind::hurt_at.set(its_mind, now);
            mind::pain.set(its_mind, 0);
        }
        ai::watch(its_mind, mind::attacker, who_fired);
    }
}

void struck_by_shot(CPU* c, u32 the_vehicle, u32 the_shot) {
    constexpr u32 WITHOUT_FLASH_FROM = 72, WITHOUT_FLASH_TO = 75;   // types of shot
    constexpr u32 THROWS_CREW_OUT = 50;
    const u32 who_fired = shot::owner(the_shot), type = shot::type(the_shot);
    if (who_fired == the_vehicle) return;
    const u32 harm = shots::type_of_shot(the_shot).harm(the_shot);
    if (can_be_hurt(the_vehicle)) bodies::lose_life(the_vehicle, (s32)harm);
    effects::show_hit(c, the_shot);
    const u32 number = shots::known_as(type, ShotAspect::BEHAVIOUR);
    if (number < WITHOUT_FLASH_FROM || number > WITHOUT_FLASH_TO) flash(the_vehicle);
    const s32 degrees = shot_type::temperature(type);
    if (type && degrees != (s32)mem_read32(USUAL_TEMPERATURE) && can_be_hurt(the_vehicle))
        bodies::go_halfway_to(the_vehicle, degrees);
    riders_feel(the_vehicle, harm, who_fired);
    if (vehicle::number(the_vehicle) == BOSS && boss::has_crew(the_vehicle) && harm >= THROWS_CREW_OUT)
        throw_crew_out(c, the_vehicle);
}

}

// What every species does first in its step: its warmth, its guns, its smoke, the zones it is in, and whether it is
// seen.
bool step(CPU* c, u32 the_vehicle) {
    keep_burning(the_vehicle);
    if (vehicle::effect_flags(the_vehicle) & unit::TELEPORTS) {
        drop_crates(the_vehicle);
        bodies::step_unit_or_vehicle(c, the_vehicle);
        return true;
    }
    bodies::enter_tunnel(c, the_vehicle);
    bodies::step_warmth(c, the_vehicle);
    bodies::step_flash(the_vehicle);
    step_weapons(c, the_vehicle);
    clear_position(vehicle::shaken.at(the_vehicle, 0));
    smoke(c, the_vehicle);
    if (!lives_on(the_vehicle)) {
        blow_up(c, the_vehicle);
        return false;
    }
    count_in_zones(the_vehicle);
    if (const u32 driver = vehicle::driver(the_vehicle)) hide_or_show(c, the_vehicle, driver);
    return true;
}

// Its end by force: who is in it gets out, and the blast hits all that is near, unless it is off the map.
void blow_up(CPU* c, u32 the_vehicle) {
    constexpr u32 DARKER_A_LIFE = 64, DARK = 1000;       // of its crater
    const u32 its_body = the_vehicle + vehicle::BODY, type = vehicle::type(the_vehicle);
    stop(the_vehicle);
    vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) | vehicle::WRECKED);
    drop_crates(the_vehicle);
    throw_riders_out(c, the_vehicle);
    tell_mission(the_vehicle);
    show_and_sound_blast(the_vehicle);
    physics::make_single(the_vehicle);
    body::shape.set(its_body, body::NONE);
    body::next.set(its_body, 0);
    vehicle::ramming.set(the_vehicle, vehicle::RAMS);
    if (!vehicle::off_map(the_vehicle)) {
        throw_sparks(the_vehicle);
        terrain::make_crater(shots::get(vehicle::stands_at, the_vehicle), vehicle_type::blast_radius(type),
                             vehicle_type::ram_force(type) * DARKER_A_LIFE + DARK, 0);
        hit_all_near(c, the_vehicle);
    }
    vehicle::ramming.set(the_vehicle, 0);
}

// The less life it has left the more it smokes, somewhere within its box. Without any it also shakes.
void smoke(CPU* c, u32 the_vehicle) {
    constexpr s32 SMOKES_BELOW = 2500, MORE_BELOW = 1000, ALWAYS_BELOW = 500;   // of 4096
    constexpr u32 SMOKE = 20, SHAKES_BY = 15;
    const u32 type = vehicle::type(the_vehicle);
    const s32 left = (s32)bodies::share_of_life(the_vehicle);
    if (left >= SMOKES_BELOW) return;
    if (left <= 0) {
        const auto shaken = [] { return (s16)((random_number() & SHAKES_BY) - SHAKES_BY); };
        vehicle::shaken.set(the_vehicle, 0, shaken());
        vehicle::shaken.set(the_vehicle, 2, shaken());
    }
    const u32 now_and_then = left < ALWAYS_BELOW ? 0 : left < MORE_BELOW ? 2 : 3;
    if ((random_number() & now_and_then) != now_and_then) return;

    const StackRoom room(c, 8);
    const u32 place = room.address();
    copy_place(place, the_vehicle + vehicle::POSITION);
    const s32 width = vehicle_type::box(type, 0), length = vehicle_type::length(type);
    const auto move = [place](u32 axis, s32 by) { mem_write16(place + 2 * axis, (u16)(mem_read16(place + 2 * axis) + by)); };
    if (width) move(0, (s32)random_number() % width - (width >> 1));
    if (length) {
        move(1, -((s32)random_number() % length));      // the game takes its length for its height too
        move(2, (s32)random_number() % length - (length >> 1));
    }
    effects::show_at(c, SMOKE, place, 0);
}

// Something hits it: a shot, another vehicle, the ball of Bomb Ball.
void is_hit(CPU* c, u32 the_vehicle, u32 what) {
    constexpr u32 MISSION_MAP = 4;                       // where vehicle 8 cannot be hurt, nor 74 by the ball
    const u32 number = vehicle::number(the_vehicle), map = setup::map(SETUP);
    if (number == BOMBER) weapons::take_hold(c, mem_read32(BOSS_WEAPON_AT), 0);
    else if (map == MISSION_MAP && number == SHIELDED_IN_MISSION) return;
    if (hides(the_vehicle)) {
        bodies::come_in_sight(c, the_vehicle);
        if (const u32 driver = vehicle::driver(the_vehicle)) bodies::come_in_sight(c, driver);
    }
    switch (shots::kind_of_thing(c, what)) {
    case KIND_VEHICLE: rammed(c, the_vehicle, what); break;
    case KIND_SHOT: struck_by_shot(c, the_vehicle, what); break;
    case KIND_CRATE:
        if (number != TAKES_CREW_ALONG || map != MISSION_MAP) struck_by_ball(c, the_vehicle, what);
        break;
    default: break;
    }
}

u32 harm_of_ramming(u32 the_vehicle) {
    constexpr u32 HARD = 40;
    rely_on(vehicle::ramming(the_vehicle) != 0, "a vehicle hits others only while it says that it rams");
    return vehicle::ramming(the_vehicle) == vehicle::RAMS_HARD ? HARD : vehicle_type::ram_force(vehicle::type(the_vehicle));
}

void play_engine(u32 the_vehicle, s32 effort) {
    const u32 sound = vehicle::engine_sound(the_vehicle), type = vehicle::type(the_vehicle);
    const auto between = [effort](s32 idle, s32 full) { return (s16)(idle + ((full - idle) * effort >> 12)); };
    const s32 loud = between(vehicle_type::engine_loudness(type, 0), vehicle_type::engine_loudness(type, 1));
    const s32 pitch = between(vehicle_type::engine_pitch(type, 0), vehicle_type::engine_pitch(type, 1));
    sounds::move(sound, the_vehicle + vehicle::POSITION);
    played_sound::loudness.set(sound, (s16)(loud * (s16)mem_read16(EFFECTS_VOLUME) << 4 >> 16));
    sounds::tune(sound, (s16)pitch);
}

// The faster it goes, the higher and the louder its engine is.
void sound_of_engine(u32 the_vehicle) {
    if (vehicle::engine_sound(the_vehicle)) play_engine(the_vehicle, vehicle::engine_effort(the_vehicle));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
u32 step(CPU* c) { return step(c, c->r[4]); }                  // GAME 800F31C8
void blow_up(CPU* c) { blow_up(c, c->r[4]); }                  // GAME 800F3440
void smoke(CPU* c) { smoke(c, c->r[4]); }                      // GAME 800F50EC
void is_hit(CPU* c) { is_hit(c, c->r[4], c->r[5]); }           // GAME 800F5288
void sound_of_engine(CPU* c) { sound_of_engine(c->r[4]); }     // GAME 800F5908

}
