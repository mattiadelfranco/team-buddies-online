// unit_pick_up.cpp - the rewrite's units family: a unit takes what lies on the ground where it stands, a weapon or a
// power-up. A weapon that is no better than its own only leaves it some ammunition.
#include "game/battle/memory/game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_ITEM_AT = ra(0x8006C708u);         // (-> a place) -> the item (item) that lies there, 0 none
const u32 ROUTINE_TAKE_POWERUP = ra(0x80060760u);    // (a unit, an item) -> 1 if it took it
const u32 ROUTINE_PLACE_AMONG_BUILT = ra(0x800EA4DCu); // (a kind of toy, its number) -> which pile gives it, -1 none does
const u32 ROUTINE_GIVE_WEAPON = ra(0x80077C00u);     // (a unit, the weapon's number, not 0: a used one, 1: the one it has just goes)
const u32 ROUTINE_ADD_AMMUNITION = ra(0x80077BD4u);  // (a unit, how much)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_EXPLAIN_TOY = ra(0x800744E8u);     // (a toy, 0): a mission tells its player what that is, the first time
const u32 WEAPON_TYPES = ra(0x8011A528u);            // -> the type (weapon_type) of each weapon, by its number
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 MAP_WITHOUT_POWERUPS = 30;             // a mission: only the first team can take them there
constexpr u32 BULKY = 5, BULKY_PLACED = 39;          // types of unit that keep the weapon they came with
constexpr u32 TAKEN_SOUND = 9;
constexpr u16 GONE_IN = 12;                          // steps
constexpr s16 HOPS_UP = -8960;
constexpr s32 ABOVE_UNIT = 350;
constexpr u32 ENDS_TAKEN = 3;                        // how an item goes

bool is_players(u32 buddy) { return unit::control(buddy) == unit::BY_PLAYER; }

bool take_powerup(CPU* c, u32 buddy, u32 lying) {
    if (setup::map(SETUP) == MAP_WITHOUT_POWERUPS && team::number(unit::team(buddy)) != 0) return false;
    return call_game(c, ROUTINE_TAKE_POWERUP, buddy, lying) != 0;
}

// How good a weapon is goes by its place among the battle's piles (crate_toy_place), the later the better, but for three
constexpr s32 FROM_NO_PILE = -1, SPECIAL = 4, OTHER_SPECIAL = 5, BEST = 6, ABOVE_ALL = 10;
s32 rank(s32 place) { return place == BEST ? ABOVE_ALL : place; }
bool is_special(s32 rank_of_weapon) { return rank_of_weapon == SPECIAL || rank_of_weapon == OTHER_SPECIAL; }

bool is_better(CPU* c, u32 its_weapon, u32 lying_toy) {
    const s32 offered = rank((s32)call_game(c, ROUTINE_PLACE_AMONG_BUILT, toy::WEAPON, toy::number(lying_toy)));
    const s32 own = rank((s32)weapon::game_number(its_weapon));
    if (is_special(offered)) return true;            // taken whatever it has, and kept whatever else it finds
    return offered != FROM_NO_PILE && offered >= own && !is_special(own);
}

void arm_with(CPU* c, u32 buddy, u32 lying) {
    constexpr u32 OWN_JUST_GOES = 1;
    c->r[6] = item::flags(lying) & item::USED;
    c->r[7] = OWN_JUST_GOES;
    call_game(c, ROUTINE_GIVE_WEAPON, buddy, (u8)toy::number(item::type(lying)));
    c->r[6] = LOUDEST;
    call_game(c, ROUTINE_SOUND, TAKEN_SOUND, unit::x.at(buddy));
}

// The weapon hops up over its head and is gone soon after
void take_ammunition(CPU* c, u32 buddy, u32 lying) {
    if (!(item::flags(lying) & item::USED)) {
        const u32 type = mem_read32(WEAPON_TYPES + 4 * toy::number(item::type(lying)));
        call_game(c, ROUTINE_ADD_AMMUNITION, buddy, weapon_type::ammunition(type));
    }
    item::steps_left.set(lying, GONE_IN);
    item::speed_y.set(lying, HOPS_UP);
    item::push.set(lying, 0);
    item::state.set(lying, item::state(lying) | item::IN_AIR);
    item::flags.set(lying, item::flags(lying) | item::TAKEN | item::USED);
    item::y.set(lying, (s16)(unit::y(buddy) - ABOVE_UNIT));
}

// -> the item is gone
bool take_weapon(CPU* c, u32 buddy, u32 lying) {
    const u32 number = unit_type::number(unit::type(buddy));
    if (number == BULKY || number == BULKY_PLACED) return false;
    const u32 its_weapon = unit::in_hand(buddy);
    const bool takes = !its_weapon || is_better(c, its_weapon, item::type(lying));
    if (takes) arm_with(c, buddy, lying);
    else take_ammunition(c, buddy, lying);
    if (is_players(buddy)) call_game(c, ROUTINE_EXPLAIN_TOY, item::type(lying), 0);
    return takes;
}

bool take(CPU* c, u32 buddy, u32 lying) {
    switch (toy::kind(item::type(lying))) {
    case toy::POWERUP: return take_powerup(c, buddy, lying);
    case toy::WEAPON: return take_weapon(c, buddy, lying);
    }
    return true;
}

}  // namespace

void pick_up_things(CPU* c, u32 buddy) {
    if (unit::takes_nothing(buddy) || unit::vehicle(buddy)) return;
    const u32 lying = call_game(c, ROUTINE_ITEM_AT, unit::x.at(buddy));
    if (!lying || item::state(lying) & item::IN_AIR || item::flags(lying) & item::TAKEN) return;
    if (take(c, buddy, lying)) call_own(c, lying, own_routine::END, ENDS_TAKEN);
}
