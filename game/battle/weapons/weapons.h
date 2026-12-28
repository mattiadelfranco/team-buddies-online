// weapons.h - what the rewrite's weapons_*.cpp share (family OURS_WEAPONS, recomp/weapons.inc). A weapon is the thing in
// someone's hands or on a vehicle; its fields and those of its type are in game_records.h (weapon, weapon_type). What
// flies out of it is another family, OURS_SHOTS: the ways to call the game's routines are the same, from shots.h.
#pragma once
#include "shots.h"
#include "game/recompiled/region.h"

namespace weapons {
using shots::call_game;
using shots::call_method;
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
void stop_drawing(CPU* c, u32 the_weapon);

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
constexpr u32 SOUND_OF_SHOT = 0, SOUND_OF_LOADING = 1;
inline u32 play_sound(CPU* c, u32 which, u32 the_weapon) {
    constexpr u32 LOUDEST = 4095;
    return call_game(c, ra(0x8004033Cu), which, weapon::owner(the_weapon) + unit::POSITION, LOUDEST, number_of(the_weapon));
}
// The one that goes on is over. The weapon still names it: whoever asks for this says what comes in its place
inline void stop_sound(CPU* c, u32 the_weapon) {
    if (const u32 sound = weapon::long_sound(the_weapon)) call_game(c, ra(0x8003E4B4u), sound);
}

// ---- what its owner is
inline u32 kind_of_owner(CPU* c, u32 the_weapon) { return kind_of_thing(c, weapon::owner(the_weapon)); }
inline u32 person_of_owner(CPU* c, u32 the_weapon) {
    const u32 owner = weapon::owner(the_weapon);
    return call_method(c, thing::routines(owner), shots::PERSON, owner);
}
constexpr u32 WALKS = 1;                         // person_of_owner of all that walk

// The last toy it took is this power-up; the port keeps more than one (powerup_set.cpp)
inline bool has_powerup(u32 the_unit, u32 which) { return powerup_slot(the_unit, which) == which; }
}
