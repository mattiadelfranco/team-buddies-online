// unit_turn.cpp - the rewrite's units family: a unit's turn, all that comes to it in one step of the rules. Around what it
// does itself (unit_round.cpp) stand what it bumps into (unit_bump.cpp), what it picks up (unit_pick_up.cpp), its
// power-up, and its ways into the battle and out of it.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_COUNT_FOR_TEAM = ra(0x8007AA5Cu);  // (a team, what, how many): for the numbers at the battle's end
const u32 ROUTINE_RANDOM = ra(0x80020984u);          // ()
const u32 ROUTINE_MOVE_SOUND = ra(0x8003E494u);      // (a sound, a place): it is heard from there now
const u32 ROUTINE_LET_WEAPON_GO = ra(0x80077EC8u);   // (a unit, 1: it does so itself)
const u32 ROUTINE_ROB = ra(0x80065088u);             // (a unit): the weapon of unit::robs is struck away, if it is near and in front
const u32 ROUTINE_NEAREST_VEHICLE = ra(0x800F27D0u); // (-> a place, 0) -> the nearest vehicle
const u32 ROUTINE_LOAD_OF_VEHICLE = ra(0x80102EC8u); // (a vehicle) -> what it carries of its own, 0 nothing
const u32 ROUTINE_HOLD_CAUGHT = ra(0x8006319Cu);     // (a unit): the one it holds up goes along with its hands
const u32 ROUTINE_ROUND = ra(0x80055600u);           // (a unit): unit_round
const u32 ROUTINE_SHOW_OUTCOME = ra(0x80063E3Cu);    // (a unit): the battle is over, it is glad or sad about it
const u32 ROUTINE_END_POWERUP = ra(0x80061020u);     // (a unit)
const u32 ROUTINE_SET_TOUCHED = ra(0x80075788u);     // (a unit, a thing or 0): unit::touched, with its ties
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_HEIGHT_UNDER = ra(0x800AB6B0u);    // (-> a place) -> the ground's height there

const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 BATTLE_WAITS = ra(0x800C0460u);            // 1: while its only player looks about
const u32 END_FLAGS = ra(0x800BDF7Cu);               // how the battle is ending, a bit each:
constexpr u32 SHOWS_OUTCOME = 0x3000;                // either of these: its units show what they think of it
const u32 LOUDNESS_OF_EFFECTS = ra(0x8004CF56u);     // s16, as the player set it

// ---------------------------------------------------------------- the game's numbers
constexpr u32 STEPS_A_COUNT = 32;                    // the numbers for the battle's end grow by one in so many
constexpr u32 COUNT_IN_VEHICLE = 5, COUNT_IN_THE_AIR = 6, COUNT_ALIVE = 10;   // some of the counts of a team
constexpr u32 FLYING_SPECIES = 1u << 6 | 1u << 7 | 1u << 9 | 1u << 10;   // vehicle::species
constexpr u32 CHATTERER = 52;                        // a type of unit
constexpr u32 FIRST_CHATTER = 21, CHATTERS = 3;      // what it says, by chance 3 in 4096 at each step
constexpr u32 SCARED_GAIT = 5;
constexpr u32 ARMAGEDDON_BARREL = 11;                // a weapon no one can throw away
constexpr u32 MAP_WITH_CARRIER = 30, CARRIER = 81;  // a mission, and the vehicle there that takes units along
constexpr u32 INVISIBLE_FROM = 120;                  // of unit::unseen_steps

bool on_foot(u32 buddy) { return !unit::vehicle(buddy); }
void drop_flag(u32 buddy, u32 flags) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flags); }
u32 random(CPU* c) { return call_game(c, ROUTINE_RANDOM); }
u32 type_number(u32 buddy) { return unit_type::number(unit::type(buddy)); }

void count_for_team(CPU* c, u32 buddy, u32 what, u32 how_many) {
    c->r[6] = how_many;
    call_game(c, ROUTINE_COUNT_FOR_TEAM, unit::team(buddy), what);
}

// ---------------------------------------------------------------- what goes by itself
void count_time(CPU* c, u32 buddy) {
    if (mem_read32(STEPS_NOW) % STEPS_A_COUNT) return;
    unit::alive_steps.set(buddy, unit::alive_steps(buddy) + 1);
    count_for_team(c, buddy, COUNT_ALIVE, unit::alive_steps(buddy));
    if (on_foot(buddy)) return;
    const bool flies = FLYING_SPECIES >> (vehicle::species(unit::vehicle(buddy)) & 31) & 1;
    count_for_team(c, buddy, flies ? COUNT_IN_THE_AIR : COUNT_IN_VEHICLE, 1);
}

void chatter(CPU* c, u32 buddy) {
    if (type_number(buddy) != CHATTERER || !on_foot(buddy) || (random(c) & 0xFFF) >= 3) return;
    say(c, buddy, FIRST_CHATTER + ((random(c) & 0xFF) * CHATTERS >> 8));
}

// The sound of its shield goes where it goes
void carry_shield_sound(CPU* c, u32 buddy) {
    if (!unit::shield_sound(buddy)) return;
    call_game(c, ROUTINE_MOVE_SOUND, unit::shield_sound(buddy), unit::x.at(buddy));
    played_sound::loudness.set(unit::shield_sound(buddy), (s16)((s16)mem_read16(LOUDNESS_OF_EFFECTS) / 2));
}

void grow_older(u32 buddy) {
    constexpr u8 LONG_AGO = 255;
    if (unit::attack_age(buddy) < LONG_AGO) unit::attack_age.set(buddy, unit::attack_age(buddy) + 1);
    if (const u16 scared = unit::scared_steps(buddy)) {
        unit::scared_steps.set(buddy, scared - 1);
        unit::gait_number.set(buddy, scared > 1 ? SCARED_GAIT : 0);
    }
}

void throw_weapon_away(CPU* c, u32 buddy) {
    constexpr u16 BOTH = unit::FIRE_BUTTON | unit::GET_IN_BUTTON;
    if ((unit::buttons_held(buddy) & BOTH) != BOTH || !unit::in_hand(buddy)) return;
    if (weapon::number(weapon::type(unit::in_hand(buddy))) != ARMAGEDDON_BARREL) call_game(c, ROUTINE_LET_WEAPON_GO, buddy, 1);
}

// In one mission a vehicle takes units along: such a one does nothing at all
bool is_taken_along(CPU* c, u32 buddy) {
    if (setup::map(SETUP) != MAP_WITH_CARRIER || type_number(buddy) == CHATTERER) return false;
    const u32 nearest = call_game(c, ROUTINE_NEAREST_VEHICLE, unit::x.at(buddy), 0);
    return vehicle::number(nearest) == CARRIER && call_game(c, ROUTINE_LOAD_OF_VEHICLE, nearest) == buddy;
}

// ---------------------------------------------------------------- its ways into the battle and out of it
void stop_looking_about(u32 buddy) {
    const u32 its_view = unit::view(buddy);
    if (unit::control(buddy) != unit::BY_PLAYER || !its_view || !view::camera(its_view)) return;
    drop_flag(buddy, unit::LOOKS_ABOUT);
    const u32 its_camera = view::camera(its_view);
    camera::flags.set(its_camera, camera::flags(its_camera) & ~camera::LOOKS_ABOUT);
    mem_write32(BATTLE_WAITS, 0);
}

void arrive(CPU* c, u32 buddy) {
    if (!(unit::state_flags(buddy) & unit::JUST_BORN)) return;
    if (setup::tutorial(SETUP)) return drop_flag(buddy, unit::JUST_BORN);
    const bool has_arrived = call_own(c, buddy, own_routine::ARRIVE) != 0;
    if (!has_arrived || team::number(unit::team(buddy)) >= setup::players(SETUP)) return;
    const u32 type = unit::type(buddy);
    unit_type::flags_68.set(type, unit_type::flags_68(type) & ~unit_type::GREETS);
}

void show_outcome(CPU* c, u32 buddy) {
    if (mem_read32(END_FLAGS) & SHOWS_OUTCOME && !setup::tutorial(SETUP)) call_game(c, ROUTINE_SHOW_OUTCOME, buddy);
}

// ---------------------------------------------------------------- its power-up
void wear_powerup_off(CPU* c, u32 buddy) {
    powerup_tick(buddy);                             // the port's own power-ups first
    const s16 left = (s16)unit::powerup_ticks(buddy);
    if (unit::powerup(buddy) < 0 || left < 0) return;
    unit::powerup_ticks.set(buddy, (u16)(left - 1));
    if (left == 1) call_game(c, ROUTINE_END_POWERUP, buddy);
}

// A small fire that turns into smoke
void show_exhaust(CPU* c, u32 place, u32 speed, u32 least_size, u32 more_size) {
    constexpr u32 PUFF_OF_FIRE = 7, ORANGE = 0x004080, DARK_ORANGE = 0x000F1F;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    const u32 size = least_size + (random(c) & (more_size - 1));
    show_cloud(c, effect, place, speed, {PUFF_OF_FIRE, size, ORANGE, DARK_ORANGE});
}

// All of it, with the two bytes that follow
void copy_place(u32 buddy, u32 to) {
    position::first_half.set(to, position::first_half(buddy + unit::POSITION));
    position::second_half.set(to, position::second_half(buddy + unit::POSITION));
}

// Each of its boots leaves fire behind
void fire_from_boots(CPU* c, u32 buddy) {
    constexpr s32 ABOVE_GROUND = 50;
    const Flat ahead = direction_at((u16)unit::facing(buddy));
    c->r[29] -= 2 * position::SIZE;
    const u32 place = c->r[29], speed = place + position::SIZE;
    clear_vector(speed);
    position::x.set(speed, (s16)(-ahead.x >> 8));
    position::y.set(speed, -8);
    position::z.set(speed, (s16)(-ahead.z >> 8));

    copy_place(buddy, place);
    position::x.set(place, (s16)(unit::x(buddy) + (-ahead.x >> 5) + (ahead.z >> 6)));
    position::y.set(place, (s16)(unit::y(buddy) - ABOVE_GROUND));
    position::z.set(place, (s16)(unit::z(buddy) + (-ahead.z >> 5) - (ahead.x >> 6)));
    show_exhaust(c, place, speed, 100, 64);
    position::x.set(place, (s16)(unit::x(buddy) - (ahead.x >> 5) - (ahead.z >> 6)));
    position::z.set(place, (s16)(unit::z(buddy) - (ahead.z >> 5) + (ahead.x >> 6)));
    show_exhaust(c, place, speed, 100, 64);
    c->r[29] += 2 * position::SIZE;
}

void fire_from_back(CPU* c, u32 buddy) {
    constexpr s32 HEIGHT_OF_BACK = 70;
    const Flat ahead = direction_at((u16)unit::facing(buddy));
    c->r[29] -= position::SIZE;
    const u32 place = c->r[29];
    copy_place(buddy, place);
    position::x.set(place, (s16)(unit::x(buddy) - (ahead.x >> 5) - (ahead.x >> 6)));
    position::y.set(place, (s16)(unit::y(buddy) - HEIGHT_OF_BACK));
    position::z.set(place, (s16)(unit::z(buddy) - (ahead.z >> 5) - (ahead.z >> 6)));
    show_exhaust(c, place, 0, 120, 128);
    c->r[29] += position::SIZE;
}

// The nearer the ground, the harder it is pushed up
void hover(CPU* c, u32 buddy) {
    constexpr s32 LOW = 600, HIGH = 850, HARD_PUSH = 1280, SOFT_PUSH = 960, RISES_ENOUGH = -3199;
    if (!(unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED))) {
        clear_vector(unit::speed_x.at(buddy));
        unit::speed_y.set(buddy, -HARD_PUSH);
        unit::body_flags.set(buddy, (unit::body_flags(buddy) | unit::IN_AIR | unit::JUMPED) & ~unit::ON_THING);
    }
    // under the ground, it is as if it were very high
    const u32 height = call_game(c, ROUTINE_HEIGHT_UNDER, unit::x.at(buddy)) - (u32)(s32)unit::y(buddy);
    if (height < (u32)LOW) unit::speed_y.set(buddy, (s16)(unit::speed_y(buddy) - HARD_PUSH));
    else if (height < (u32)HIGH && unit::speed_y(buddy) >= RISES_ENOUGH) unit::speed_y.set(buddy, (s16)(unit::speed_y(buddy) - SOFT_PUSH));
}

void fly_with_powerup(CPU* c, u32 buddy) {
    const s16 wears = (s16)powerup_slot(buddy, toy::ROCKET_BOOTS, toy::JET_PACK);
    if (wears == (s16)toy::ROCKET_BOOTS && on_foot(buddy)) fire_from_boots(c, buddy);
    if (wears != (s16)toy::JET_PACK) return;
    if (on_foot(buddy)) fire_from_back(c, buddy);
    hover(c, buddy);
}

void go_out_of_sight(u32 buddy) {
    if (!unit_type::sneaks(unit::type(buddy)) || unit::unseen_steps(buddy) < INVISIBLE_FROM) return;
    if (!(unit::effect_flags(buddy) & unit::OUT_OF_SIGHT))
        unit::effect_flags.set(buddy, unit::effect_flags(buddy) | unit::OUT_OF_SIGHT);
}

void take_turn(CPU* c, u32 buddy) {
    count_time(c, buddy);
    chatter(c, buddy);
    carry_shield_sound(c, buddy);
    grow_older(buddy);
    throw_weapon_away(c, buddy);
    if (unit::robs(buddy)) call_game(c, ROUTINE_ROB, buddy);
    if (is_taken_along(c, buddy)) return;
    call_game(c, ROUTINE_HOLD_CAUGHT, buddy);
    if (unit::effect_flags(buddy) & unit::TELEPORTS) {
        call_game(c, ROUTINE_ROUND, buddy);
        return;
    }
    if (unit::state_flags(buddy) & unit::DYING) {
        stop_looking_about(buddy);
        call_own(c, buddy, own_routine::DYING_STEP);
        return;
    }
    arrive(c, buddy);
    show_outcome(c, buddy);
    wear_powerup_off(c, buddy);
    call_game(c, ROUTINE_ROUND, buddy);
    call_game(c, ROUTINE_SET_TOUCHED, buddy, 0);
    if (unit::body_flags(buddy) & unit::MOVED) {
        if (bump_into_things(c, buddy)) return;
        hold_load_over_pad(c, buddy);
    }
    pick_up_things(c, buddy);
    fly_with_powerup(c, buddy);
    go_out_of_sight(buddy);
}

}  // namespace

// ENG 8005F4E8 (unit): its turn in a step of the rules
bool unit_turn(CPU* c) {
    take_turn(c, c->r[4]);
    return true;
}
