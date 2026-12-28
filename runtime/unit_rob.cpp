// unit_rob.cpp - the rewrite's units family: thieves. Some units take the weapon of whom they strike, a few steps after the
// blow and only from in front of them; from who has a worse one than theirs they take ammunition instead.
#include "game_records.h"
#include "units.h"
#include <algorithm>
#include <cstdlib>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TIE = ra(0x80074B30u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (x, z) -> the angle of that direction
const u32 ROUTINE_WEAPON_NUMBER = ra(0x80105BA4u);   // (a weapon) -> which weapon of the game it is
const u32 ROUTINE_GIVE_WEAPON = ra(0x80077C00u);     // (a unit, the weapon's number, not 0: a used one, 1: the one it has just goes)
const u32 ROUTINE_LET_WEAPON_GO = ra(0x80077EC8u);   // (a unit, 1: it dies) -> the item that lies there now, 0 none
const u32 ROUTINE_ADD_AMMUNITION = ra(0x80077BD4u);  // (a unit, how much)
const u32 ROUTINE_IS_IN_VIEW = ra(0x8008E7E8u);      // (-> a place) -> whether a player sees it
const u32 ROUTINE_TOY = ra(0x8007409Cu);             // (toy::row) -> the toy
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
    constexpr u32 OWN_JUST_GOES = 1;
    const u32 number = (u8)call_game(c, ROUTINE_WEAPON_NUMBER, unit::in_hand(robbed));
    c->r[6] = 0;
    c->r[7] = OWN_JUST_GOES;
    call_game(c, ROUTINE_GIVE_WEAPON, thief, number);
    if (const u32 lying = call_game(c, ROUTINE_LET_WEAPON_GO, robbed, 0)) item::flags.set(lying, item::flags(lying) | item::TAKEN);
    say(c, thief, WEAPON_VOICE);
}

void show_ammunition_sign(CPU* c, u32 place) {
    constexpr u32 AMMUNITION = 63, MOVEMENT = 2, GREY = 0x0F0F0F;
    if (call_game(c, ROUTINE_IS_IN_VIEW, place)) show_sign(c, place, toy::icon(call_game(c, ROUTINE_TOY, AMMUNITION)), MOVEMENT, GREY);
}

void take_ammunition(CPU* c, u32 robbed, u32 thief) {
    const u32 taken = std::min<u32>(unit::ammo(robbed), MOST_AMMUNITION);
    call_game(c, ROUTINE_ADD_AMMUNITION, thief, taken);
    call_own(c, robbed, own_routine::SPEND_AMMUNITION, taken);
    show_ammunition_sign(c, unit::x.at(robbed));
    say(c, thief, AMMUNITION_VOICE);
}

void rob(CPU* c, u32 robbed, u32 thief) {
    if (takes_weapon(robbed, thief)) take_weapon(c, robbed, thief);
    else take_ammunition(c, robbed, thief);
}

// The thief looks at it from near
bool can_reach(CPU* c, u32 thief, u32 robbed) {
    const auto from_thief = [&](const Field<s16>& along) { return (s32)(s16)map_sub16((u16)along(robbed), (u16)along(thief)); };
    const Space way = {from_thief(unit::x), from_thief(unit::y), from_thief(unit::z)};
    if (length_squared(way) > NEAR_SQUARED) return false;
    const s32 angle = (s32)call_game(c, ROUTINE_ANGLE_OF, (u32)way.x, (u32)way.z) & ANGLE_MASK;
    return std::abs(angle - unit::facing(thief)) < IN_FRONT;   // the game does not see that a whole turn is none
}

}  // namespace

// ENG 80064DE8 (unit, who struck it): a thief will have its weapon
bool unit_begin_robbery(CPU* c) {
    const u32 robbed = c->r[4], thief = c->r[5], before = unit::robbed_by(robbed);
    if (is_of_type(robbed, BULKY, BULKY_PLACED) || !is_of_type(thief, THIEF, THIEF_PLACED) || thief == before) return true;
    if (before) call_game(c, ROUTINE_UNTIE, robbed, before);
    call_game(c, ROUTINE_TIE, robbed, thief);
    unit::robbed_by.set(robbed, thief);
    unit::robbed_since.set(robbed, mem_read32(STEPS_NOW));
    return true;
}

// ENG 80064E94 (unit that a thief has struck): the thief takes its weapon, or ammunition
bool unit_rob(CPU* c) {
    const u32 robbed = c->r[4];
    rob(c, robbed, unit::robbed_by(robbed));
    return true;
}

// ENG 80065088 (unit that a thief has struck): one step of that, until the thief has it or is too far away
bool unit_robbery_step(CPU* c) {
    const u32 robbed = c->r[4], thief = unit::robbed_by(robbed);
    if (mem_read32(STEPS_NOW) - unit::robbed_since(robbed) < STEPS_TO_ROB) return true;
    if (can_reach(c, thief, robbed)) rob(c, robbed, thief);
    call_game(c, ROUTINE_UNTIE, robbed, thief);
    unit::robbed_by.set(robbed, 0);
    return true;
}
