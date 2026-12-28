// weapons_life.cpp - the rewrite, family OURS_WEAPONS: how a weapon begins and ends. The list of the weapons of a battle,
// taking a place in it and giving it back.
//
// A place holds one weapon, in a hand, on a vehicle or on the ground. How many there are: gun_places() (rec.h). The game
// does not look whether one is left before it takes it; who asks for a weapon has to.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "weapons.h"

namespace weapons {
namespace {

const u32 LIST = ra(0x801198D8u);
const u32 RECORDS_AT = ra(0x8011A520u);           // -> the record of the first place
const u32 WEAPON_ROUTINES = ra(0x800C7A6Cu);

// ---- the game's routines used here, with what they take
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);   // (a list): the number of the place, which is then in use
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);   // (a list, the number of a place)
const u32 ROUTINE_MAKE_THING = ra(0x800757DCu);   // (a record, whether the battle is to know of it)
const u32 ROUTINE_MAKE_BARE = ra(0x80074AB0u);    // (a record): one the battle does not know of
const u32 ROUTINE_MAKE_SPHERE = ra(0x8007CBACu);  // (the body of a record)
const u32 ROUTINE_END_THING = ra(0x800758DCu);    // (a record, flags)
const u32 ROUTINE_THING_LEAVES = ra(0x80075964u); // (a record): off the ground's square, and no one points at it any more
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);  // (an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);   // (what was drawn for a thing)
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);   // (a sound that goes on)

void clear_weapon(u32 the_weapon) {
    weapon::type.set(the_weapon, 0);
    weapon::countdown.set(the_weapon, 0);
    weapon::half_204.set(the_weapon, 0);
    weapon::owner.set(the_weapon, 0);
    weapon::shots_of_burst.set(the_weapon, 0);
    weapon::held_unit.set(the_weapon, 0);
}

}

void stop_drawing(CPU* c, u32 the_weapon) {
    const u32 model = weapon::model(the_weapon);
    if (!model) return;
    const u32 its_figure = drawn_thing::figure(model);
    drawn_thing::mesh.set(model, 0);
    if (its_figure) {
        call_game(c, ROUTINE_FREE_FIGURE, its_figure);
        drawn_thing::figure.set(model, 0);
    }
    call_game(c, ROUTINE_FREE_DRAWN, model);
    weapon::model.set(the_weapon, 0);
}

// GAME 80103084, and 80105BE0 which only calls it: takes a place for a new weapon.
// out: the record of the place
u32 take_place(CPU* c) {
    const s32 number = (s16)call_game(c, ROUTINE_TAKE_PLACE, LIST);
    const u32 the_weapon = mem_read32(RECORDS_AT) + (u32)number * weapon::SIZE;
    weapon::place.set(the_weapon, (s16)number);
    return the_weapon;
}

// GAME 8010319C, and 80105C00 which only calls it.
// in: the weapon whose place is free from now on
void give_place_back(CPU* c) {
    call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)weapon::place(c->r[4]));
}

// GAME 801046EC: puts in order a place that no weapon has used yet, as the battle is loaded (80102FFC, for each place).
// in: the record. out: the record
u32 make_unused(CPU* c) {
    const u32 the_weapon = c->r[4];
    call_game(c, ROUTINE_MAKE_BARE, the_weapon);
    call_game(c, ROUTINE_MAKE_SPHERE, the_weapon + thing::BODY);
    weapon::routines.set(the_weapon, WEAPON_ROUTINES);
    clear_weapon(the_weapon);
    return the_weapon;
}

// GAME 8010474C: a new weapon, of no type yet, with no owner and not seen.
// in: the record of a place, whether the battle is to know of it. out: the record
u32 make(CPU* c) {
    const u32 the_weapon = c->r[4], battle_knows = c->r[5];
    call_game(c, ROUTINE_MAKE_THING, the_weapon, battle_knows);
    weapon::routines.set(the_weapon, WEAPON_ROUTINES);
    clear_weapon(the_weapon);
    weapon::model.set(the_weapon, 0);
    weapon::pause.set(the_weapon, 0);
    weapon::fires.set(the_weapon, 0);
    weapon::word_240.set(the_weapon, 0);
    weapon::long_sound.set(the_weapon, 0);
    weapon::sound_ends.set(the_weapon, 0);
    weapon::flags.set(the_weapon, weapon::flags(the_weapon) | weapon::SHOWN | weapon::UNKNOWN_08);
    return the_weapon;
}

// GAME 801047BC: the end of a weapon: it is silent, nothing is drawn for it and the battle no longer knows of it.
// in: the weapon, shots::FREE_ITS_PLACE or 0
void end(CPU* c) {
    const u32 the_weapon = c->r[4], flags = c->r[5];
    weapon::routines.set(the_weapon, WEAPON_ROUTINES);
    if (const u32 sound = weapon::long_sound(the_weapon)) call_game(c, ROUTINE_STOP_SOUND, sound);
    stop_drawing(c, the_weapon);
    weapon::owner.set(the_weapon, 0);
    call_game(c, ROUTINE_THING_LEAVES, the_weapon);
    call_game(c, ROUTINE_END_THING, the_weapon, 0);
    if (flags & shots::FREE_ITS_PLACE) call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)weapon::place(the_weapon));
}

// GAME 80105B84: a weapon leaves the battle, but its record stays.
// in: the weapon
void leave_battle(CPU* c) {
    call_game(c, ROUTINE_THING_LEAVES, c->r[4]);
}

// GAME 80105C20: gives a weapon to someone. No one is not taken for an answer: then it stays whose it is.
// in: the weapon, the unit or the vehicle
void set_owner(CPU* c) {
    if (c->r[5]) weapon::owner.set(c->r[4], c->r[5]);
}

// GAME 80105BA4: which weapon of the game's table it is. in: the weapon. out: the number
u32 number(CPU* c) {
    return number_of(c->r[4]);
}

// GAME 80105C48: how fast its shots leave. in: the weapon. out: the speed
u32 shot_speed(CPU* c) {
    return weapon_type::shot_speed(weapon::type(c->r[4]));
}

}
