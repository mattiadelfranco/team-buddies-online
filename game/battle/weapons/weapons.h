// weapons.h - what weapons_*.cpp share. A weapon is the thing in
// someone's hands or on a vehicle; its fields and those of its type are in game_records.h (weapon, weapon_type). What
// flies out of it is in shots.h.
//
// The CPU* that some functions still take goes with the console's libraries.
#pragma once
#include "game/battle/sounds/battle_sounds.h"
#include "shots.h"
#include "weapon_routines.h"
#include "game/recompiled/region.h"

namespace weapons {
using shots::kind_of_thing;

// weapons with something of their own in the code
constexpr u32 FIRST_WEAPON = 0;                  // the game's row 0: on the boss it is one of the boss's own
constexpr u32 ARMAGEDDON_BARREL = 11;            // it is not fired: it counts down and goes off
constexpr u32 BOSS_WEAPON = 81, BOSS_SECOND_WEAPON = 82;
constexpr u32 NO_WEAPON = 85;                    // a row that stands for none
constexpr u32 BOSS_VEHICLE = 81;                 // the boss's row among the vehicles

inline u32 number_of(u32 the_weapon) { return weapon::number(weapon::type(the_weapon)); }

// These shoot out of the body of who has them, an animal or a monster: they have no model of their own.
constexpr u32 BODY_WEAPONS[] = {37, 40, 86, 87};
inline bool is_part_of_body(u32 number) {
    for (const u32 one : BODY_WEAPONS)
        if (number == one) return true;
    return false;
}

// Whatever was drawn for it is taken off the screen
void stop_drawing(u32 the_weapon);

const u32 LIST = ra(0x801198D8u);                // the weapons of the battle (game_list)
const u32 RECORDS_AT = ra(0x8011A520u);          // -> the record of the first place
const u32 BATTLE_CLOCK = ra(0x800C048Cu);

// ---- the parts of the model that is drawn for a thing
struct Parts { u32 count, first; };
inline Parts parts_of(u32 drawn) {
    const u32 its_mesh = model::mesh(drawn_thing::mesh(drawn));
    return {(u16)mesh::part_count(its_mesh), mesh::parts(its_mesh)};
}
inline u32 part_at(const Parts& parts, u32 number) { return parts.first + number * mesh_part::SIZE; }

// ---- its sounds. Each weapon has a few of its own; they are heard from where its owner is
inline u32 play_sound(u32 which, u32 the_weapon) {
    return sounds::play_of_weapon(which, weapon::owner(the_weapon) + unit::POSITION, number_of(the_weapon));
}
// The one that goes on is over, and the weapon forgets it: its place in the list is soon another sound's
inline void stop_sound(u32 the_weapon) {
    if (const u32 sound = weapon::long_sound(the_weapon)) sounds::stop(sound);
    weapon::long_sound.set(the_weapon, 0);
}

// ---- what its owner is
inline u32 kind_of_owner(CPU* c, u32 the_weapon) { return kind_of_thing(c, weapon::owner(the_weapon)); }
inline u32 person_of_owner(CPU* c, u32 the_weapon) {
    const u32 owner = weapon::owner(the_weapon);
    return type_of_thing(owner).sort(c, owner);
}
constexpr u32 WALKS = 1;                         // person_of_owner of all that walk

// The last toy it took is this power-up; the port keeps more than one (powerup_set.cpp)
inline bool has_powerup(u32 the_unit, u32 which) { return powerup_slot(the_unit, which) == which; }

// ---- how it begins and ends (weapons_life.cpp)
u32 take_place();                                       // a place in the list for a new one, not made yet; nothing looks whether one is left
void give_back_place(u32 the_weapon);
u32 make(CPU* c, u32 the_weapon, bool battle_knows);    // of no type yet, with no owner and not seen. -> the same
u32 make_unused(CPU* c, u32 the_weapon);                // puts in order a place that no weapon has used yet, as the battle is loaded. -> the same
void end(CPU* c, u32 the_weapon, bool free_its_place);  // it is silent, nothing is drawn for it and the battle no longer knows of it
extern const Thing& WEAPON;                             // the type of all of them (things.h)
void give_to(u32 the_weapon, u32 owner);                // a unit or a vehicle; 0: it stays whose it is

// ---- in the hands of its owner (weapons_hold.cpp)
bool become(CPU* c, u32 the_weapon, u32 type, bool without_ammo);   // one of this type; its owner gets the ammunition it comes with. false: no type
void find_barrels(CPU* c, u32 the_weapon);              // the parts of the model that shots come out of
void find_barrels_of_boss(u32 the_weapon);
void find_palms(u32 the_weapon);                        // the parts where the two hands hold it
u32 safe_distance(u32 the_weapon);                      // nearer than this the computer does not use it
inline bool is_laid(u32 the_weapon) { return shot_type::kind(weapon_type::shot(weapon::type(the_weapon))) == shot_type::MINE; }   // and not fired at anyone
void take_hold(CPU* c, u32 the_weapon, u32 whom);       // of a unit, and it hums for as long as it does. 0, or no unit: it lets go
void forget(CPU* c, u32 the_weapon, u32 ended);         // a thing ends that it may have had hold of
u32 seconds_left(u32 the_weapon);                       // while an Armageddon barrel counts down; NO_COUNTDOWN otherwise
constexpr u32 NO_COUNTDOWN = (u32)-1;

// ---- its step, and its shots (weapons_step.cpp, weapons_fire.cpp, weapons_aim.cpp)
void step_every_weapon(CPU* c);
void step(CPU* c, u32 the_weapon);
bool may_fire(CPU* c, u32 the_weapon);                  // it has not to wait, there is ammunition, and its owner has its hands free
bool fire(CPU* c, u32 the_weapon);                      // if it can. false: it is to be asked again at the next step
void place_muzzle(CPU* c, u32 the_weapon);              // where the next shot comes out
void pull_in(CPU* c, u32 the_weapon);                   // the boss's: the unit it has hold of
void show_sucked_in(CPU* c, u32 the_weapon);            // sparks: that unit is gone
void show_ready(CPU* c, u32 the_weapon);                // now and then sparks: it is about to be ready again

} // namespace weapons
