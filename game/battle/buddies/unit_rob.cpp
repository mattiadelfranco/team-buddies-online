// unit_rob.cpp - the rewrite's units family: thieves. Some units take the weapon of whom they strike, a few steps after the
// blow and only from in front of them; from who has a worse one than theirs they take ammunition instead.
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/lists.h"
#include "game/battle/weapons/weapons.h"
#include "game/battle/items/toys.h"
#include "game/battle/physics/bodies.h"
#include "units.h"
#include <algorithm>
#include <cstdlib>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_IS_IN_VIEW = ra(0x8008E7E8u);      // (-> a place) -> whether a player sees it
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began

// ---------------------------------------------------------------- the game's numbers
constexpr u32 THIEF = 4, THIEF_PLACED = 40;          // types of unit
constexpr u32 BULKY = 5, BULKY_PLACED = 39;          // that keep the weapon they came with
constexpr u32 STEPS_TO_ROB = 4;
constexpr u32 NEAR_SQUARED = 0x5FFFF;
constexpr s32 IN_FRONT = 550;                        // an angle to either side
constexpr u32 MOST_AMMUNITION = 20;
constexpr u32 WEAPON_VOICE = 53, AMMUNITION_VOICE = 54;   // what the thief says

bool is_of_type(u32 buddy, u32 type, u32 placed) {
    const u32 number = unit_type::number(unit::type(buddy));
    return number == type || number == placed;
}

// Which of two weapons is the better one goes by their numbers, but the sixth is better than all
s32 rank_of_weapon(u32 buddy) {
    constexpr s32 UNARMED = -1, BEST = 6, ABOVE_ALL = 10;
    const u32 in_hand = unit::in_hand(buddy);
    const s32 number = in_hand ? (s32)weapon::game_number(in_hand) : UNARMED;
    return number == BEST ? ABOVE_ALL : number;
}

// From one without a weapon there is only ammunition to take. The game says so with a rank one below the thief's, which
// goes wrong when the thief has the first weapon of all: then it is given what the bare hands have for a weapon
bool takes_weapon(u32 robbed, u32 thief) {
    constexpr s32 UNARMED = -1;
    const s32 has = rank_of_weapon(robbed), of_thief = rank_of_weapon(thief);
    if (has == UNARMED) return of_thief - 1 == UNARMED;
    return has >= of_thief;
}

void take_weapon(CPU* c, u32 robbed, u32 thief) {
    constexpr bool DROPS_OWN = true;
    const u32 number = (u8)weapons::number_of(unit::in_hand(robbed));
    bodies::take_weapon(c, thief, (u8)number, false, DROPS_OWN);
    if (const u32 lying = bodies::drop_weapon(c, robbed, false)) item::flags.set(lying, item::flags(lying) | item::TAKEN);
    say(c, thief, WEAPON_VOICE);
}

void show_ammunition_sign(CPU* c, u32 place) {
    constexpr u32 AMMUNITION = 63, MOVEMENT = 2, GREY = 0x0F0F0F;
    if (call_game(c, ROUTINE_IS_IN_VIEW, place)) show_sign(c, place, toy::icon(toys::numbered(AMMUNITION)), MOVEMENT, GREY);
}

void take_ammunition(CPU* c, u32 robbed, u32 thief) {
    const u32 taken = std::min<u32>(unit::ammo(robbed), MOST_AMMUNITION);
    bodies::add_ammunition(thief, taken);
    call_own(c, robbed, own_routine::SPEND_AMMUNITION, taken);
    show_ammunition_sign(c, unit::x.at(robbed));
    say(c, thief, AMMUNITION_VOICE);
}

void rob(CPU* c, u32 robbed, u32 thief) {
    if (takes_weapon(robbed, thief)) take_weapon(c, robbed, thief);
    else take_ammunition(c, robbed, thief);
}

// The thief looks at it from near
bool can_reach(u32 thief, u32 robbed) {
    const auto from_thief = [&](const Field<s16>& along) { return (s32)(s16)map_sub16((u16)along(robbed), (u16)along(thief)); };
    const Space way = {from_thief(unit::x), from_thief(unit::y), from_thief(unit::z)};
    if (length_squared(way) > NEAR_SQUARED) return false;
    const s32 angle = maths::angle_of(way.x, way.z) & ANGLE_MASK;
    return std::abs(angle - unit::facing(thief)) < IN_FRONT;   // the game does not see that a whole turn is none
}

}  // namespace

// It was struck by this one: if that is a thief, it will have the weapon
void unit_begin_robbery(u32 robbed, u32 thief) {
    const u32 before = unit::robbed_by(robbed);
    if (is_of_type(robbed, BULKY, BULKY_PLACED) || !is_of_type(thief, THIEF, THIEF_PLACED) || thief == before) return;
    if (before) lists::watch_once_less(robbed, before);
    lists::start_to_watch(robbed, thief);
    unit::robbed_by.set(robbed, thief);
    unit::robbed_since.set(robbed, mem_read32(STEPS_NOW));
}

// One step of a unit that a thief has struck, until the thief has it or is too far away
void unit_robbery_step(CPU* c, u32 robbed) {
    const u32 thief = unit::robbed_by(robbed);
    if (mem_read32(STEPS_NOW) - unit::robbed_since(robbed) < STEPS_TO_ROB) return;
    if (can_reach(thief, robbed)) rob(c, robbed, thief);
    lists::watch_once_less(robbed, thief);
    unit::robbed_by.set(robbed, 0);
}

// ---------------------------------------------------------------- still called by their addresses
void unit_begin_robbery(CPU* c) { unit_begin_robbery(c->r[4], c->r[5]); }   // ENG 80064DE8
void unit_robbery_step(CPU* c) { unit_robbery_step(c, c->r[4]); }   // ENG 80065088
void unit_rob(CPU* c) { rob(c, c->r[4], unit::robbed_by(c->r[4])); }   // ENG 80064E94
