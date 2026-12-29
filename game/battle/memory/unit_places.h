// unit_places.h - where the units of a battle are kept. There are three kinds of them: the Buddies of the teams, the units
// a level places (farmers, soldiers ...) and the animals. Each kind has a row of places, all of one size, and a list
// (namespace game_list) of those in use, chained by their numbers, so that one can be freed in the middle of a round.
// A fourth list holds the units that died and are to come back (unit_return).
#pragma once
#include "game_records.h"
#include "places_routines.h"
#include "game/recompiled/region.h"

struct UnitPlaces {
    u32 list;                                        // of the places in use
    u32 first, size, count;                          // where the first place is, the bytes of one, how many there are

    u32 at(u32 place) const { return first + place * size; }
    u32 next(u32 place) const { return game_list::next(list, place); }
    u32 place_of(u32 one) const { return (one - first) / size; }
    bool holds(u32 address) const { return address >= first && place_of(address) < count; }   // of one of them, or in the middle of it
    bool begins_at(u32 address) const { return holds(address) && (address - first) % size == 0; }
};

inline constexpr u32 PLACED_UNIT_BYTES = 904, ANIMAL_BYTES = 960;

inline UnitPlaces buddy_places() { return {ra(0x8010C230u), TEAM_UNITS, unit::SIZE, TEAM_UNIT_PLACES}; }
inline UnitPlaces placed_unit_places() { return {ra(0x8010E6DCu), NPC_UNITS, PLACED_UNIT_BYTES, NPC_PLACES}; }
inline UnitPlaces animal_unit_places() { return {ra(0x8010E6F4u), animals_at(), ANIMAL_BYTES, animals_now()}; }
// The animals that are made with the battle's code; a battle with more of them has copies of the first (battle_lists.cpp)
inline UnitPlaces animals_of_game() { return {ra(0x8010E6F4u), ra(0x8010E724u), ANIMAL_BYTES, 8}; }
inline UnitPlaces return_places() { return {ra(0x8010E70Cu), unit_returns_at(), unit_return::SIZE, unit_returns_most()}; }

// The first unit in use, 0 none
inline u32 first_of(const UnitPlaces& places) {
    const u32 place = game_list::first(places.list);
    return place == game_list::END ? 0 : places.at(place);
}

// The one after it; after the last, or when asked with 0, the first again
inline u32 next_of(const UnitPlaces& places, u32 one) {
    const u32 place = one ? places.next(unit::list_place(one)) : game_list::END;
    return place == game_list::END ? first_of(places) : places.at(place);
}

// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
namespace unit_places {

// ---- as the battle's code comes into memory, and as a battle starts
void make_units(CPU* c);                             // the units the program keeps for good, one in each place
void begin_lists();                                  // no place is taken
void set_edges(s16 least_x, s16 least_z, s16 most_x, s16 most_z);   // the part of the map a unit can be on

// ---- a place for a new unit, and one that is gone and leaves its place free
u32 take_for_buddy();
u32 take_for_animal();
u32 take_for_placed();                               // a unit the level places
void buddy_is_gone(u32 one);
void animal_is_gone(u32 one);                        // it and the next come back a while later, if their type does
void placed_is_gone(u32 one);
void return_is_over(u32 waiting);                    // a unit_return: the unit is back

// ---- the Buddy nearest to a place, ghosts left out
struct Nearest { u32 one, way_squared; };            // one: 0 none, and the way is as long as can be
Nearest nearest_buddy(u32 place, u32 wanted_flags, u32 left_out);   // wanted_flags: of unit::state_flags it has one of these; 0 any

} // namespace unit_places
