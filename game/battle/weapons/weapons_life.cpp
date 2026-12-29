// weapons_life.cpp - the rewrite, family OURS_WEAPONS: how a weapon begins and ends. The list of the weapons of a battle,
// taking a place in it and giving it back.
//
// A place holds one weapon, in a hand, on a vehicle or on the ground. How many there are: gun_places() (places_routines.h). The game
// does not look whether one is left before it takes it; who asks for a weapon has to.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "weapons.h"

namespace weapons {
namespace {

// The one type of them (things.h). What sets one weapon apart from another is in its row of the disc's table, weapon::type
struct Weapon final : Thing {
    using Thing::Thing;
    void end(CPU* c, u32 one, bool free_memory) const override { weapons::end(c, one, free_memory); }
    void forget(CPU* c, u32 one, u32 gone) const override { weapons::forget(c, one, gone); }
    ThingKind kind(CPU*, u32) const override { return KIND_WEAPON; }
    u32 sort(CPU*, u32) const override { return thing::ITEM; }
    bool stands_alone(CPU*, u32) const override { return false; }
    u32 warmth_kept(CPU*, u32) const override { return 0; }
};

// ---- the game's routines used here, with what they take
const u32 ROUTINE_MAKE_SPHERE = ra(0x8007CBACu);  // (the body of a record)

void clear_weapon(u32 the_weapon) {
    weapon::type.set(the_weapon, 0);
    weapon::countdown.set(the_weapon, 0);
    weapon::half_204.set(the_weapon, 0);
    weapon::owner.set(the_weapon, 0);
    weapon::shots_of_burst.set(the_weapon, 0);
    weapon::held_unit.set(the_weapon, 0);
}

}

const Thing& WEAPON = Weapon{ra(0x800C7A6Cu)};

void stop_drawing(u32 the_weapon) {
    const u32 model = weapon::model(the_weapon);
    if (!model) return;
    const u32 its_figure = drawn_thing::figure(model);
    drawn_thing::mesh.set(model, 0);
    if (its_figure) {
        figures::give_back_bones(its_figure);
        drawn_thing::figure.set(model, 0);
    }
    figures::give_back_figure(model);
    weapon::model.set(the_weapon, 0);
}

u32 take_place() {
    const s32 number = (s16)lists::take(LIST);
    const u32 the_weapon = mem_read32(RECORDS_AT) + (u32)number * weapon::SIZE;
    weapon::place.set(the_weapon, (s16)number);
    return the_weapon;
}

void give_back_place(u32 the_weapon) { lists::give_back(LIST, (u32)(s32)weapon::place(the_weapon)); }

// Puts in order a place that no weapon has used yet, as the battle is loaded (80102FFC, for each place).
u32 make_unused(CPU* c, u32 the_weapon) {
    lists::make_bare(the_weapon);
    call_game(c, ROUTINE_MAKE_SPHERE, the_weapon + thing::BODY);
    weapon::routines.set(the_weapon, WEAPON.mark);
    clear_weapon(the_weapon);
    return the_weapon;
}

// A new weapon, of no type yet, with no owner and not seen.
u32 make(CPU* c, u32 the_weapon, bool battle_knows) {
    lists::begin_thing(c, the_weapon, battle_knows);
    weapon::routines.set(the_weapon, WEAPON.mark);
    clear_weapon(the_weapon);
    weapon::model.set(the_weapon, 0);
    weapon::pause.set(the_weapon, 0);
    weapon::fires.set(the_weapon, 0);
    weapon::last_shot.set(the_weapon, 0);
    weapon::long_sound.set(the_weapon, 0);
    weapon::sound_ends.set(the_weapon, 0);
    weapon::flags.set(the_weapon, weapon::flags(the_weapon) | weapon::SHOWN | weapon::UNKNOWN_08);
    return the_weapon;
}

// The end of a weapon: it is silent, nothing is drawn for it and the battle no longer knows of it.
void end(CPU* c, u32 the_weapon, bool free_its_place) {
    weapon::routines.set(the_weapon, WEAPON.mark);
    stop_sound(the_weapon);
    stop_drawing(the_weapon);
    weapon::owner.set(the_weapon, 0);
    lists::take_out_of_battle(c, the_weapon);
    lists::end_thing(c, the_weapon, false);
    if (free_its_place) give_back_place(the_weapon);
}

void give_to(u32 the_weapon, u32 owner) {
    if (owner) weapon::owner.set(the_weapon, owner);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/weapons.inc)
u32 take_place(CPU*) { return take_place(); }                                      // GAME 80103084 and 80105BE0
void give_place_back(CPU* c) { give_back_place(c->r[4]); }                         // GAME 8010319C and 80105C00
u32 make_unused(CPU* c) { return make_unused(c, c->r[4]); }                        // GAME 801046EC
u32 make(CPU* c) { return make(c, c->r[4], c->r[5] != 0); }                        // GAME 8010474C
void end(CPU* c) { end(c, c->r[4], shots::frees_place(c->r[5])); }                 // GAME 801047BC
void leave_battle(CPU* c) { lists::take_out_of_battle(c, c->r[4]); }               // GAME 80105B84
u32 number(CPU* c) { return number_of(c->r[4]); }                                  // GAME 80105BA4
void set_owner(CPU* c) { give_to(c->r[4], c->r[5]); }                              // GAME 80105C20
u32 shot_speed(CPU* c) { return weapon_type::shot_speed(weapon::type(c->r[4])); }  // GAME 80105C48
u32 tell_kind(CPU*) { return KIND_WEAPON; }                                        // GAME 80105C78

}
