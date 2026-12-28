// weapons_fire.cpp - the rewrite, family OURS_WEAPONS: a weapon shoots. The shots it makes, each on its way (a shot's own
// life is another family, shots_*.cpp), the ammunition they take, the push backwards and the sound.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "weapons.h"
#include <algorithm>

namespace weapons {
using namespace shots;

namespace {

const u32 MATCH_IS_OVER = ra(0x80117364u);        // not 0: nothing is shot any more
const u32 SPARED_BY_VEHICLE_79 = ra(0x800BCAD0u); // -> what the shots of vehicle 79 pass through
constexpr u32 VEHICLE_79 = 79;
constexpr u32 SPECIES_NOT_PUSHED = 11;            // the only vehicles that a shot of theirs does not push back

// ---- the game's routines used here, with what they take
const u32 ROUTINE_SECTOR_OF = ra(0x8006C3B8u);    // (-> a place, 0): -> its sector, 0 off the map
const u32 ROUTINE_MAY_FIRE = ra(0x80105A04u);     // (a weapon): `may_fire` below
const u32 ROUTINE_CARRIES = ra(0x800546F8u);      // (a unit): 1 if it carries something
const u32 ROUTINE_NEW_SHOT = ra(0x80106EA0u);     // (a type of shot, who fires it): the shot, 0 when there are too many
const u32 ROUTINE_LAUNCH = ra(0x8010B81Cu);       // (a shot, the angle it leaves aside from where its weapon looks)
const u32 ROUTINE_SHOW_FLASH = ra(0x800859A4u);   // (a shot): what is seen at the muzzle, as its type has it
const u32 ROUTINE_POINTS_AT = ra(0x80074B30u);    // (a record, a thing): the record is to hear when the thing ends
const u32 ROUTINE_COUNT_FOR_TEAM = ra(0x8007AA5Cu); // (a team, what, how many): for the numbers at the battle's end
constexpr u32 AMMUNITION_USED = 0;                // what
const u32 ROUTINE_END_POWERUP = ra(0x80061020u);  // (a unit)
const u32 ROUTINE_SET_ENDING = ra(0x80078A50u);   // (a thing, how it would go if it died now)
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);     // (x, z): the angle of that direction
const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);  // (a number)

// ---- places in the table of routines of a unit or a vehicle, beside those of shots.h
constexpr Method LOSES_LIFE = (Method)9;          // (how much)
constexpr Method USES_AMMO = (Method)11;          // (how much)
constexpr Method IS_PUSHED_BACK = (Method)16;     // of a vehicle: (the sine and the cosine of the angle it shot at)

bool has_type_flag(u32 the_weapon, u32 flag) { return weapon_type::flags(weapon::type(the_weapon)) & flag; }

// as the console divides: nothing stops at a division by 0
s32 divided(CPU* c, s32 number, s32 by) {
    op_div(c, (u32)number, (u32)by);
    return (s32)c->lo;
}

s32 square_root(CPU* c, s32 number) { return (s32)call_game(c, ROUTINE_SQUARE_ROOT, (u32)number); }

// The angle aside at which a shot of one that spreads leaves: more often a small one than a large one
s32 angle_aside(CPU* c, u32 the_weapon) {
    constexpr u32 ANY_SHARE = 4095;
    constexpr s32 QUARTER = 1024;
    const s32 spread = weapon_type::spread(weapon::type(the_weapon));
    const s32 anywhere = (s16)(((s32)(random_number(c) & ANY_SHARE) * spread >> 12) - (spread >> 1));
    return (s16)divided(c, anywhere * QUARTER, (s32)(random_number(c) & ANY_SHARE) + QUARTER);
}

// It leaves through this one, and does not hit it
void spare(CPU* c, u32 the_shot, u32 one) {
    shot::spares.set(the_shot, one);
    call_game(c, ROUTINE_POINTS_AT, the_shot, one);
}

// What the shot is told of who fires it and with what
void prepare_shot(CPU* c, u32 the_weapon, u32 the_shot) {
    const u32 owner = weapon::owner(the_weapon);
    shot::weapon.set(the_shot, number_of(the_weapon));
    const u32 kind = kind_of_owner(c, the_weapon);
    if (kind == KIND_VEHICLE && vehicle::number(owner) == VEHICLE_79) spare(c, the_shot, mem_read32(SPARED_BY_VEHICLE_79));
    else if (kind == KIND_UNIT && unit::vehicle(owner)) spare(c, the_shot, unit::vehicle(owner));
    if (has_type_flag(the_weapon, weapon_type::BETTER)) set_flag(shot::state, the_shot, shot::BETTER_WEAPON);
}

// With the power-up Gun Frenzy a shot costs nothing, and does more
void pay_for_shot(CPU* c, u32 the_weapon, u32 the_shot) {
    const u32 owner = weapon::owner(the_weapon), cost = weapon_type::ammo_a_shot(weapon::type(the_weapon));
    if (person_of_owner(c, the_weapon) == WALKS) {
        call_game(c, ROUTINE_COUNT_FOR_TEAM, unit::team(owner), AMMUNITION_USED, cost);
        if (has_powerup(owner, toy::GUN_FRENZY)) {
            set_flag(shot::state, the_shot, shot::UPGRADED);
            return;
        }
    }
    call_method(c, thing::routines(owner), USES_AMMO, owner, cost);
}

// The Armageddon barrel goes off where its owner is, and no one lives through that
void die_of_armageddon(CPU* c, u32 owner, u32 the_shot) {
    constexpr u32 ENDING = 0x30000, ALL_LIFE = 999;
    copy_place(shot::place.at(the_shot, 0), owner + unit::POSITION);
    powerup_drop(owner);                             // the port's own power-ups
    call_game(c, ROUTINE_END_POWERUP, owner);
    call_game(c, ROUTINE_SET_ENDING, owner, ENDING);
    call_method(c, thing::routines(owner), LOSES_LIFE, owner, ALL_LIFE);
}

// The speed at which a shot thrown at this tilt comes down at the target: what the way there and its height ask for, and
// no more than the weapon can. It is the weapon's when the target lies above the line the shot leaves along.
s32 speed_to_reach(CPU* c, u32 owner, u32 target, s32 tilt, s32 fastest) {
    constexpr s32 PULL_OF_GROUND = 26;
    const Vector from = vector_at(owner + unit::POSITION), to = vector_at(target + unit::POSITION);
    const s32 x = apart(to.x, from.x), z = apart(to.z, from.z);
    const s32 distance_squared = (s32)((u32)(x * x) + (u32)(z * z));
    const s32 up_or_down = square_root(c, distance_squared) * sine(tilt) + (to.y - from.y) * cosine(tilt);
    const s32 under_the_line = divided(c, up_or_down, cosine(tilt));
    if (under_the_line <= 0) return fastest;
    const s32 needed = square_root(c, divided(c, (s32)((u32)distance_squared * PULL_OF_GROUND), under_the_line));
    return std::min(fastest, needed);
}

s32 angle_of_shot(CPU* c, u32 the_shot) {
    const Vector heading = get(shot::heading, the_shot);
    return (s32)call_game(c, ROUTINE_ANGLE_OF, (u32)heading.x, (u32)heading.z);
}

void throw_at_target(CPU* c, u32 the_weapon, u32 the_shot) {
    const u32 owner = weapon::owner(the_weapon), target = unit::target(owner);
    const s32 tilt = (s32)weapon_type::tilt(weapon::type(the_weapon));
    const s32 around = angle_of_shot(c, the_shot);
    s32 speed = weapon_type::shot_speed(weapon::type(the_weapon));
    if (target) speed = speed_to_reach(c, owner, target, tilt, speed);
    set(shot::velocity, the_shot, {(sine(around) * speed >> 12) * cosine(tilt) >> 12, -speed * sine(tilt) >> 12,
                                   (cosine(around) * speed >> 12) * cosine(tilt) >> 12});
}

// those that are thrown and come down on their target
bool is_thrown(u32 number) {
    constexpr u32 THROWN[] = {2, 5, 51, 54, 58, 59, 62, 63, 67, 68, 71, 72, 75, 76};
    return std::find(std::begin(THROWN), std::end(THROWN), number) != std::end(THROWN);
}

void push_back(CPU* c, u32 the_weapon, u32 last_made) {
    const u32 owner = weapon::owner(the_weapon), kind = kind_of_owner(c, the_weapon);
    if (kind == KIND_UNIT) {
        const s32 recoil = weapon_type::recoil(weapon::type(the_weapon));
        unit::thrown_x.set(owner, (u16)(unit::thrown_x(owner) - (unit::facing_sine(owner) * recoil >> 12)));
        unit::thrown_z.set(owner, (u16)(unit::thrown_z(owner) - (unit::facing_cosine(owner) * recoil >> 12)));
    } else if (kind == KIND_VEHICLE && vehicle::species(owner) != SPECIES_NOT_PUSHED) {
        const s32 around = angle_of_shot(c, last_made);
        call_method(c, thing::routines(owner), IS_PUSHED_BACK, owner, (u32)sine(around), (u32)cosine(around));
    }
}

// One that sounds for as long as it fires goes on with the sound it makes, unless that was fading already
void sound_shot(CPU* c, u32 the_weapon) {
    if (has_type_flag(the_weapon, weapon_type::LONG_SOUND)) {
        if (weapon::long_sound(the_weapon) && !weapon::sound_ends(the_weapon)) return;
        stop_sound(c, the_weapon);
        weapon::long_sound.set(the_weapon, play_sound(c, SOUND_OF_SHOT, the_weapon));
        weapon::sound_ends.set(the_weapon, 0);
        return;
    }
    if (number_of(the_weapon) == ARMAGEDDON_BARREL) stop_sound(c, the_weapon);   // its hum; the explosion has a sound itself
    else play_sound(c, SOUND_OF_SHOT, the_weapon);
    weapon::long_sound.set(the_weapon, 0);
}

// For the computer, which gives up on someone it does not hit: a shot is counted for who fired it, in a vehicle its gunner
void count_shot(CPU* c, u32 the_weapon) {
    const u32 person = person_of_owner(c, the_weapon);
    u32 who = weapon::owner(the_weapon);
    if (person == KIND_VEHICLE) who = vehicle::gunner(who);
    else if (person != WALKS && person != KIND_SEVEN && person != KIND_EIGHT) return;
    if (who) unit::not_hit_steps.set(who, (u16)(unit::not_hit_steps(who) + 1));
}

}

// GAME 80105A04: whether it can shoot now: it has not to wait, there is ammunition or its burst is not over, and its owner
// has its hands free.
// in: the weapon. out: 1 or 0
u32 may_fire(CPU* c) {
    const u32 the_weapon = c->r[4], owner = weapon::owner(the_weapon), type = weapon::type(the_weapon);
    if (number_of(the_weapon) == ARMAGEDDON_BARREL && owner) {
        if (weapon::countdown(the_weapon) || weapon::pause(the_weapon)) return 0;
        return !call_game(c, ROUTINE_CARRIES, owner);
    }
    bool ready = weapon::shots_of_burst(the_weapon) <= weapon_type::burst(type);
    if (ready && unit::ammo(owner) < (s32)(weapon_type::ammo_a_shot(type) * weapon_type::shots_at_once(type)))
        ready = person_of_owner(c, the_weapon) == WALKS && has_powerup(owner, toy::GUN_FRENZY);
    if (!ready || weapon::waits(the_weapon)) return 0;
    const u32 kind = kind_of_owner(c, the_weapon);
    if (kind == KIND_UNIT || kind == KIND_SEVEN || kind == KIND_EIGHT) return !call_game(c, ROUTINE_CARRIES, owner);
    return 1;
}

// GAME 80104C8C: it shoots, if it can.
// in: the weapon. out: 1 when it is done with being asked to, 0 to be asked again at the next step
u32 fire(CPU* c) {
    const u32 the_weapon = c->r[4], owner = weapon::owner(the_weapon), type = weapon::type(the_weapon);
    const bool is_armageddon = number_of(the_weapon) == ARMAGEDDON_BARREL;
    if (!is_armageddon && !call_game(c, ROUTINE_SECTOR_OF, weapon::muzzle.at(the_weapon, 0), 0)) return 1;   // off the map
    if (!call_game(c, ROUTINE_MAY_FIRE, the_weapon) && !is_armageddon) return 0;

    weapon::shots_of_burst.set(the_weapon, (u16)(weapon::shots_of_burst(the_weapon) + 1));
    weapon::countdown.set(the_weapon, powerup_reload(owner, weapon_type::between_shots(type)));   // the port's own power-ups
    if (!weapon::countdown(the_weapon)) play_sound(c, SOUND_OF_LOADING, the_weapon);
    weapon::last_shot.set(the_weapon, mem_read32(BATTLE_CLOCK));
    if (mem_read32(MATCH_IS_OVER)) return 1;

    u32 the_shot = 0;
    for (u32 i = 0; i < weapon_type::shots_at_once(type); i++) {
        const s32 aside = has_type_flag(the_weapon, weapon_type::SPREADS) ? angle_aside(c, the_weapon) : 0;
        the_shot = call_game(c, ROUTINE_NEW_SHOT, weapon_type::shot(type), owner);
        if (!the_shot) return 0;
        prepare_shot(c, the_weapon, the_shot);
        pay_for_shot(c, the_weapon, the_shot);
        call_game(c, ROUTINE_LAUNCH, the_shot, (u32)aside);
        if (i == 0) call_game(c, ROUTINE_SHOW_FLASH, the_shot);
        if (is_armageddon) die_of_armageddon(c, owner, the_shot);
        const u16 next = (u16)(weapon::barrel(the_weapon) + 1);
        weapon::barrel.set(the_weapon, next < weapon::barrel_count(the_weapon) ? next : 0);
    }
    push_back(c, the_weapon, the_shot);
    if (kind_of_owner(c, the_weapon) == KIND_UNIT && is_thrown(number_of(the_weapon))) throw_at_target(c, the_weapon, the_shot);
    sound_shot(c, the_weapon);
    count_shot(c, the_weapon);
    return 1;
}

}
