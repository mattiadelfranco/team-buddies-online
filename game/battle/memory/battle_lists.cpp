// battle_lists.cpp - is there room for one more? For a vehicle with its guns, for an animal, and in a level's group of units, which
// holds fewer than a level can put in one. How many places each list has: places_routines.h.
#include "unit_places.h"
#include "game/battle/buddies/species.h"

namespace {
const u32 LIVE_VEHICLES = ra(0x8011736Cu), GUNS = ra(0x801198D8u);   // namespace game_list

// A level's group of placed units is a team to the game: the same record, with six places for its units.
bool in_group(u32 group, u32 unit) {
    const u32 members = team::members.at(group);
    for (u32 place = game_list::first(members); place != game_list::END; place = game_list::next(members, place))
        if (team::units(group, place) == unit) return true;
    return false;
}

// the first unit of a list that belongs to the group and is not among its members; 0: none
u32 left_over(u32 group, const UnitPlaces& units) {
    for (u32 place = game_list::first(units.list); place != game_list::END; place = units.next(place)) {
        const u32 candidate = units.at(place);
        if (unit::team(candidate) == group && unit::routines(candidate) != species::ANY_UNIT.mark && !in_group(group, candidate)) return candidate;
    }
    return 0;
}

// puts a unit in the group's list, at its head, as the game does; the list has a free place
void add_to_group(u32 group, u32 unit) {
    const u32 members = team::members.at(group);
    const u32 used = game_list::used(members);
    const u32 old_first = game_list::first(members);
    const u32 place = mem_read16(game_list::free_row(members) + 2 * used);
    mem_write16(game_list::next_row(members) + 2 * place, (u16)old_first);
    mem_write16(game_list::previous_row(members) + 2 * place, (u16)game_list::END);
    if (old_first != game_list::END) mem_write16(game_list::previous_row(members) + 2 * old_first, (u16)place);
    game_list::first.set(members, place);
    game_list::used.set(members, used + 1);
    team::units.set(group, place, unit);
}
} // namespace

u32 vehicle_size() { return mem_read32(ra(0x8011A38Cu)); }          // GAME 800F2324 works it out for each battle

bool room_for_vehicle(u32 guns) { return !game_list::full(LIVE_VEHICLES) && game_list::used(GUNS) + guns <= GUN_COUNT; }

bool animals_full(u32 type) { return species::is_placed_as_animal(type) && game_list::full(animal_unit_places().list); }

// The list of a group has six places, and a level can put more units in one. The seventh and those after it took places
// that are not there: the list lost its units, and from the tenth on it could go round for ever. They stay out of it...
bool group_full(u32 group) { return game_list::full(team::members.at(group)); }

// ... until one that is in it goes: then the next comes in, so a group is empty only when all its units are gone
u32 group_count(u32 group) {
    if (!group_full(group)) {
        u32 waiting = left_over(group, animal_unit_places());
        if (!waiting) waiting = left_over(group, placed_unit_places());
        if (waiting) add_to_group(group, waiting);
    }
    return game_list::used(team::members.at(group));
}
