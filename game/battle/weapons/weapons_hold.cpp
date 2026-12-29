// weapons_hold.cpp - the rewrite, family OURS_WEAPONS: what a weapon is in the hands of its owner. It becomes a weapon of
// some type: its model is drawn and the game looks in the model for the parts it needs by the names that who drew it gave
// them: the barrels, where shots come out, and the two places where hands hold it.
//
// A weapon on foot has a model of its own. One on a vehicle is a part of the vehicle's model, and so are the boss's; a
// few animals and monsters shoot out of their own bodies. Then the parts are looked for in the model of the owner.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/battle/models/figures.h"
#include "weapons.h"
#include <algorithm>

namespace weapons {
namespace {

// ---- the names of parts, in the game's memory
const u32 BOSS_BARREL = ra(0x800C7A08u), BOSS_SECOND_BARREL = ra(0x800C7A10u), BOSS_PICTURE = ra(0x800C7A18u);
const u32 VEHICLE_BARREL = ra(0x800C7A20u), VEHICLE_SECOND_BARREL = ra(0x800C7A28u);
const u32 BARREL = ra(0x800C7A30u), EYES = ra(0x800C7A38u);
const u32 RIGHT_PALM = ra(0x800C7A40u), LEFT_PALM = ra(0x800C7A4Cu);

const u32 BOSS_PICTURES = ra(0x8011A390u);         // where on the boss its pictures go, a position each

// ---- the game's routines used here, with what they take
const u32 ROUTINE_GIVE_AMMO = ra(0x80077BD4u);     // (a unit or a vehicle, how much)
const u32 ROUTINE_TOY_PLACE = ra(0x800EA4DCu);     // (a kind of toy, which of it): where it is among those of this battle
const u32 ROUTINE_CRATES_LEAVE = ra(0x800E490Cu);  // (whether at the next step, whether with explosions): every crate

constexpr u32 TOY_OF_WEAPON = 2;                   // the kind of toy that a weapon comes out of
constexpr u32 STEPS_A_SECOND = 25;

// Whether a part's name begins with the letters of another; without `letters` the whole name must be the same
bool is_named(u32 part, u32 name, u32 letters = ~0u) {
    for (u32 i = 0; i < letters; i++) {
        const u8 letter = mem_read8(part + mesh_part::NAME + i);
        if (letter != mem_read8(name + i)) return false;
        if (!letter) return true;
    }
    return true;
}

// Those that `is_barrel` says yes to are the weapon's barrels, in the order of the model
template <class IsBarrel> void keep_barrels(u32 the_weapon, const Parts& parts, IsBarrel is_barrel) {
    u32 count = 0;
    for (u32 i = 0; i < parts.count; i++)
        if (is_barrel(part_at(parts, i))) weapon::barrels.set(the_weapon, count++, (u16)i);
    weapon::barrel_count.set(the_weapon, (u16)count);
    weapon::barrel.set(the_weapon, 0);
}

// ---- what is drawn for it
u32 new_drawn(u32 kind, u32 number) {
    const u32 drawn = figures::take_figure();
    drawn_thing::mesh.set(drawn, 0);
    drawn_thing::figure.set(drawn, 0);
    figures::draw_as(drawn, kind, number & 0xFFFF);
    return drawn;
}

// One that is a part of its owner is not shown by itself, but has a picture all the same: the owner's.
void draw_as_owner(u32 the_weapon, u32 kind, u32 number) {
    const u32 drawn = new_drawn(kind, number);
    weapon::model.set(the_weapon, drawn);
    weapon::flags.set(the_weapon, weapon::flags(the_weapon) & ~weapon::SHOWN);
    drawn_thing::mesh.set(drawn, drawn_thing::mesh(weapon::model(weapon::owner(the_weapon))));
}

void draw(CPU* c, u32 the_weapon, u32 number) {
    if (is_part_of_body(number))
        draw_as_owner(the_weapon, KIND_UNIT, unit_type::number(unit::type(weapon::owner(the_weapon))));
    else if (number == BOSS_SECOND_WEAPON)
        draw_as_owner(the_weapon, KIND_VEHICLE, BOSS_VEHICLE);
    else
        weapon::model.set(the_weapon, new_drawn(kind_of_thing(c, the_weapon), number));
}

bool is_of_boss(CPU* c, u32 the_weapon) {
    const u32 number = number_of(the_weapon), owner = weapon::owner(the_weapon);
    if (number == BOSS_WEAPON) return true;
    return number == FIRST_WEAPON && kind_of_thing(c, owner) == KIND_VEHICLE && vehicle::number(owner) == BOSS_VEHICLE;
}

}

// A weapon becomes one of some type, for the owner it has. The ammunition it comes with goes to the owner.
bool become(CPU* c, u32 the_weapon, u32 type, bool without_ammo) {
    stop_drawing(the_weapon);
    const u32 number = weapon::number(type);         // the game reads it before it asks whether there is a type
    if (number == NO_WEAPON || !type) return false;
    weapon::type.set(the_weapon, type);
    draw(c, the_weapon, number);
    weapon::game_number.set(the_weapon, call_game(c, ROUTINE_TOY_PLACE, TOY_OF_WEAPON, number));
    find_barrels(c, the_weapon);

    const u32 owner = weapon::owner(the_weapon);
    if (kind_of_thing(c, owner) != KIND_VEHICLE) find_palms(the_weapon);
    weapon::rounds.set(the_weapon, weapon_type::ammunition(type));
    if (!owner) return true;
    if (!without_ammo) call_game(c, ROUTINE_GIVE_AMMO, owner, weapon_type::ammunition(type));
    weapon::rounds.set(the_weapon, 0);
    return true;
}

// Finds the parts that shots come out of.
void find_barrels(CPU* c, u32 the_weapon) {
    constexpr u32 VEHICLE_LETTERS = 6, LETTERS = 4;
    if (is_of_boss(c, the_weapon)) {
        find_barrels_of_boss(the_weapon);
        return;
    }
    const u32 owner = weapon::owner(the_weapon), number = number_of(the_weapon);
    if (kind_of_thing(c, owner) == KIND_VEHICLE) {
        const bool first = vehicle_type::weapon(vehicle::type(owner)) == (s32)number;
        const u32 name = first ? VEHICLE_BARREL : VEHICLE_SECOND_BARREL;
        keep_barrels(the_weapon, parts_of(weapon::model(owner)), [&](u32 part) { return is_named(part, name, VEHICLE_LETTERS); });
        return;
    }
    const u32 drawn = weapon::model(the_weapon);
    if (!drawn) return;
    keep_barrels(the_weapon, parts_of(drawn), [&](u32 part) {
        return is_named(part, BARREL, LETTERS) || (is_part_of_body(number) && is_named(part, EYES, LETTERS));
    });
}

// The same for a weapon of the boss, which has two sorts of barrels. It also notes where on the boss the
// pictures go that are drawn flat.
void find_barrels_of_boss(u32 the_weapon) {
    constexpr u32 LETTERS = 6;
    u32 picture_at = BOSS_PICTURES;
    keep_barrels(the_weapon, parts_of(weapon::model(weapon::owner(the_weapon))), [&](u32 part) {
        if (is_named(part, BOSS_BARREL, LETTERS) || is_named(part, BOSS_SECOND_BARREL, LETTERS)) return true;
        if (is_named(part, BOSS_PICTURE, LETTERS)) {
            shots::copy_place(picture_at, mesh_part::middle.at(part, 0));
            picture_at += position::SIZE;
        }
        return false;
    });
}

// Finds the parts of its model where the two hands hold it.
void find_palms(u32 the_weapon) {
    if (!weapon::model(the_weapon)) return;
    const Parts parts = parts_of(weapon::model(the_weapon));
    for (u32 i = 0; i < parts.count; i++) {
        if (is_named(part_at(parts, i), RIGHT_PALM)) weapon::right_palm.set(the_weapon, (u16)i);
        else if (is_named(part_at(parts, i), LEFT_PALM)) weapon::left_palm.set(the_weapon, (u16)i);
    }
}

// Nearer than this the computer does not use it: the explosion would reach whoever fires.
u32 safe_distance(u32 the_weapon) {
    const u32 type = weapon::type(the_weapon);
    return std::max<u32>(weapon_type::lock_least(type), shot_type::reach(weapon_type::shot(type)));
}

// The weapon takes hold of a unit, and hums for as long as it does (80106758). What is not a unit it lets go.
void take_hold(CPU* c, u32 the_weapon, u32 whom) {
    const u32 before = weapon::held_unit(the_weapon);
    if (before && whom != before) lists::watch_once_less(the_weapon, before);
    if (whom && kind_of_thing(c, whom) != KIND_UNIT) whom = 0;
    if (whom && whom != weapon::held_unit(the_weapon)) {
        lists::start_to_watch(the_weapon, whom);
        weapon::held_since.set(the_weapon, mem_read32(BATTLE_CLOCK));
        weapon::long_sound.set(the_weapon, play_sound(sounds::SHOT, the_weapon));
    }
    weapon::held_unit.set(the_weapon, whom);
}

// A thing ends that this weapon may have had hold of. Then all the crates of the battle blow up.
void forget(CPU* c, u32 the_weapon, u32 ended) {
    if (ended != weapon::held_unit(the_weapon)) return;
    weapon::held_unit.set(the_weapon, 0);
    call_game(c, ROUTINE_CRATES_LEAVE, 1, 1);
    stop_sound(the_weapon);
}

// For the number on the screen while an Armageddon barrel counts down.
u32 seconds_left(u32 the_weapon) {
    if (number_of(the_weapon) != ARMAGEDDON_BARREL || !weapon::countdown(the_weapon)) return NO_COUNTDOWN;
    return weapon::countdown(the_weapon) / STEPS_A_SECOND;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/weapons.inc)
u32 become(CPU* c) { return become(c, c->r[4], c->r[5], c->r[6] != 0); }  // GAME 80104A7C
void find_barrels(CPU* c) { find_barrels(c, c->r[4]); }                   // GAME 80105DE4
void find_barrels_of_boss(CPU* c) { find_barrels_of_boss(c->r[4]); }      // GAME 80105C88
void find_palms(CPU* c) { find_palms(c->r[4]); }                          // GAME 8010611C
u32 safe_distance(CPU* c) { return safe_distance(c->r[4]); }              // GAME 8010660C
void take_hold(CPU* c) { take_hold(c, c->r[4], c->r[5]); }                // GAME 80106690
void forget(CPU* c) { forget(c, c->r[4], c->r[5]); }                      // GAME 8010663C
u32 seconds_left(CPU* c) { return seconds_left(c->r[4]); }                // GAME 80106928

}
