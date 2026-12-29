// vehicles_guns.cpp - the rewrite, family OURS_VEHICLES: the guns on a vehicle, which of its two shoots, how the one that
// turns goes back and shakes, and the sounds of a vehicle.
//
// A gun is a weapon (weapons.h) whose owner is the vehicle: `weapon` is the first, `second_weapon` takes over when its
// gunner has gone on shooting for a while. BOMBER and BOSS have one more, which belongs to the battle.
//
// Each routine here stands for one of the game's (recomp/vehicles_ours.inc) and leaves the same memory.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/weapons/weapons.h"
#include "vehicles.h"

namespace vehicles_ours {
using shots::Vector;
using shots::vector_at;

namespace {


// ---- the game's routines used here, with what they take
const u32 ROUTINE_SHOOT = ra(0x80077E74u);        // (a thing): with the weapon it has manned, if that can
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (a place): the ground's height there

constexpr s32 ROUND = 4096, HALF_ROUND = ROUND / 2;

// Two aeroplanes shoot only from high up
bool needs_height(u32 number) { return number == 9 || number == 10; }
// Nothing shoots from here on these two
bool never_shoots(u32 number) { return number == 26 || number == 83; }

bool is_high_up(CPU* c, u32 the_vehicle) {
    constexpr s32 HIGH = 500;
    return (s32)call_game(c, ROUTINE_GROUND_HEIGHT, the_vehicle + vehicle::POSITION) - thing::y(the_vehicle) >= HIGH;
}

// The bomber does not shoot at sheep: it sucks them in. out: whether that is what it is after
bool goes_for_sheep(CPU* c, u32 the_vehicle) {
    constexpr u32 SHEEP = 32;
    const u32 goal = unit::goal_unit(vehicle::driver(the_vehicle));
    return goal && shots::kind_of_thing(c, goal) == KIND_UNIT && unit_type::number(unit::type(goal)) == SHEEP;
}
void suck_in_sheep(CPU* c, u32 the_vehicle) {
    const u32 its_weapon = mem_read32(BOSS_WEAPON_AT);
    if (weapon::held_unit(its_weapon) || !weapons::may_fire(c, its_weapon)) return;
    weapons::take_hold(c, its_weapon, unit::goal_unit(vehicle::driver(the_vehicle)));
}

// The boss shoots with its third weapon whenever that is ready, and with the others too.
// out: false when it does not shoot at all, with someone caught or after someone who is kept on their spot
bool boss_shoots(CPU* c, u32 the_vehicle) {
    if (boss::caught(the_vehicle)) return false;
    const u32 driver = vehicle::driver(the_vehicle), goal = driver ? unit::goal_unit(driver) : 0;
    if (goal && (unit::body_flags(goal) & unit::PLANTED)) return false;
    const u32 its_weapon = mem_read32(BOSS_WEAPON_AT);
    if (weapons::may_fire(c, its_weapon)) weapon::fires.set(its_weapon, 1);
    if (weapon::pause(vehicle::weapon(the_vehicle))) vehicle::second_waits.set(the_vehicle, 0);
    return true;
}

// Which of its two weapons shoots in this step
u32 weapon_to_shoot(u32 the_vehicle) {
    const u32 first = vehicle::weapon(the_vehicle), second = vehicle::second_weapon(the_vehicle);
    const u16 asked_for = vehicle::which_weapon(the_vehicle);
    vehicle::which_weapon.set(the_vehicle, 0);
    if (asked_for) return asked_for == 1 ? first : second;
    const u16 waits = vehicle::second_waits(the_vehicle);
    if ((s16)waits > 0 || !second) {
        vehicle::second_waits.set(the_vehicle, (u16)(waits - 1));
        return first;
    }
    if (first) weapon::sound_ends.set(first, 1);
    return second;
}

// ---- the parts of step_gun()
// One step of the way back to where the gun points at rest, twice as fast as a computer's gunner aims
s32 on_its_way_back(u32 the_vehicle, s32 angle, s32 rest) {
    const s32 step = weapon_type::aim_step(weapon::type(vehicle::weapon(the_vehicle)));
    const s32 fast = 2 * (s16)step;
    if (abs(angle - rest) < fast) {
        vehicle::gun_returns.set(the_vehicle, 0);
        return rest;
    }
    // the port: with a weapon that does not turn the gun stays, and makes no sound (region_pal.inc, 800F4B8C, 800F4BB4)
    if (!(s16)step) return angle;
    const bool to_the_right = rest == HALF_ROUND ? angle <= HALF_ROUND : angle > HALF_ROUND;
    sound_of_turning(the_vehicle);
    return (s16)(to_the_right ? angle + fast : angle - fast);
}

// For a few steps after a shot the gun is pushed back and comes forward again
void shake(u32 the_vehicle) {
    constexpr s32 FAR = 11;                              // while so many steps are left it still goes back
    const s32 left = (s16)vehicle::recoil_steps(the_vehicle) - 1;
    if (left < 0) {
        vehicle::recoil_size.set(the_vehicle, 0);
        shots::set(vehicle::recoil, the_vehicle, {0, 0, 0});
        return;
    }
    const s32 size = left < FAR ? 8 * left : 27 * (FAR + 2 - left);
    const s32 angle = vehicle::weapon_facing(the_vehicle);
    vehicle::recoil_steps.set(the_vehicle, (u16)left);
    vehicle::recoil_size.set(the_vehicle, (u16)size);
    shots::set(vehicle::recoil, the_vehicle, shots::scaled({-shots::sine(angle), 0, -shots::cosine(angle)}, (s16)size));
}

}

// The gun of a vehicle follows its gunner; without one, or when a player asks for it, it goes back to where it points
// at rest. A vehicle without a gun that turns has none of this.
void step_gun(u32 the_vehicle) {
    const u32 type = vehicle::type(the_vehicle), seat = (u32)(s32)vehicle_type::gunner_seat(type);
    if (vehicle_type::gun_part(type) < 0) return;
    if (!vehicle::gunner(the_vehicle)) vehicle::gun_returns.set(the_vehicle, 1);
    if (vehicle::gun_returns(the_vehicle)) {
        const s32 angle = vehicle::seat_facing(the_vehicle, seat) & (ROUND - 1), rest = vehicle_type::seat_look(type, seat).rest;
        vehicle::seat_facing.set(the_vehicle, seat, (u16)on_its_way_back(the_vehicle, angle, rest));
    }
    vehicle::weapon_facing.set(the_vehicle, vehicle::seat_facing(the_vehicle, seat));
    shots::set(vehicle::mount, the_vehicle, shots::turned(vehicle::turn, the_vehicle, vector_at(type + vehicle_type::GUN_AT),
                                                          vector_at(the_vehicle + vehicle::POSITION)));
    shake(the_vehicle);
}

// ------------------------------------------------------------------ shooting
// The gunner begins to shoot.
void begin_to_shoot(CPU* c, u32 the_vehicle, u32 who) {
    constexpr u16 STEPS_OF_FIRST = 25;                   // so long the first weapon shoots alone
    const u32 first = vehicle::weapon(the_vehicle);
    if (vehicle::gunner(the_vehicle) != who) return;
    vehicle::second_waits.set(the_vehicle, STEPS_OF_FIRST);
    vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) | vehicle::SHOOTS);
    if (first) vehicle::weapon_manned.set(the_vehicle, first);
    type_of_vehicle(the_vehicle).turn_gun(c, the_vehicle);
}

// And stops.
void stop_shooting(u32 the_vehicle, u32 who) {
    const u32 manned = vehicle::weapon_manned(the_vehicle);
    if (vehicle::gunner(the_vehicle) != who) return;
    vehicle::flags.set(the_vehicle, vehicle::flags(the_vehicle) & ~vehicle::SHOOTS);
    if (manned && weapon::long_sound(manned)) weapon::sound_ends.set(manned, 1);
}

// While the gunner holds the button, the one of its weapons whose turn it is shoots. A vehicle that is about to go no
// longer does.
void step_weapons(CPU* c, u32 the_vehicle) {
    const u32 flags = vehicle::flags(the_vehicle), number = vehicle::number(the_vehicle);
    if (flags & vehicle::TIMED) {
        if (const u32 gunner = vehicle::gunner(the_vehicle)) stop_shooting(the_vehicle, gunner);
        return;
    }
    if (!(flags & vehicle::SHOOTS)) return;
    if (needs_height(number) && !is_high_up(c, the_vehicle)) return;
    if (number == BOMBER && goes_for_sheep(c, the_vehicle)) {
        suck_in_sheep(c, the_vehicle);
        return;
    }
    if (number == BOSS && !boss_shoots(c, the_vehicle)) return;
    if (never_shoots(number)) return;

    const u32 its_weapon = weapon_to_shoot(the_vehicle);
    vehicle::weapon_manned.set(the_vehicle, its_weapon);
    if (its_weapon && !weapon::fires(its_weapon)) call_game(c, ROUTINE_SHOOT, the_vehicle);
}

// ------------------------------------------------------------------ its sounds
// The engine's sound follows how fast it goes; that of its gun fades as soon as nothing turns it.
void step_sounds(CPU* c, u32 the_vehicle) {
    constexpr s32 FADES_BY = 300;
    type_of_vehicle(the_vehicle).sound_of_engine(the_vehicle);
    const u32 sound = vehicle::turning_sound(the_vehicle);
    if (!sound) return;
    const s32 loud = (s16)(played_sound::loudness(sound) - FADES_BY);
    if (loud < 0) {
        sounds::stop(sound);
        vehicle::turning_sound.set(the_vehicle, 0);
        return;
    }
    played_sound::loudness.set(sound, (s16)loud);
    sounds::move(sound, the_vehicle + vehicle::POSITION);
}

// Something turns the gun. Its sound begins at half the volume, and has all of it from the next step on.
void sound_of_turning(u32 the_vehicle) {
    constexpr u32 TURNING = 10;
    constexpr s32 HALF = 2048;
    const u32 sound = vehicle::turning_sound(the_vehicle);
    if (sound) played_sound::loudness.set(sound, (s16)mem_read16(EFFECTS_VOLUME));
    else vehicle::turning_sound.set(the_vehicle, sounds::play_of_vehicle(TURNING, the_vehicle + vehicle::POSITION, HALF));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/vehicles_ours.inc)
void step_gun(CPU* c) { step_gun(c->r[4]); }                          // GAME 800F4A90
void begin_to_shoot(CPU* c) { begin_to_shoot(c, c->r[4], c->r[5]); }  // GAME 800F4D78
void stop_shooting(CPU* c) { stop_shooting(c->r[4], c->r[5]); }       // GAME 800F4DDC
void step_weapons(CPU* c) { step_weapons(c, c->r[4]); }               // GAME 800F4E28
void step_sounds(CPU* c) { step_sounds(c, c->r[4]); }                 // GAME 800F5880
void sound_of_turning(CPU* c) { sound_of_turning(c->r[4]); }          // GAME 800F59E4

}
