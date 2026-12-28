// unit_places.cpp - the rewrite's units family: the places the units of a battle are kept in (unit_places.h). A new unit
// takes one, its end gives it back, and one looks through those in use.
#include "unit_places.h"
#include "level_parts.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);    // (a list, how many places): empty, its rows out of the battle's store
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);     // (a list): it has no rows yet
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);      // (a list) -> the place taken, put first; the list must have a free one
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);      // (a list, the place)
const u32 ROUTINE_MAKE_ANIMAL = ra(0x800673E8u), ROUTINE_MAKE_PLACED_UNIT = ra(0x8006A6FCu), ROUTINE_MAKE_BUDDY = ra(0x8005EF4Cu);   // (its place)
const u32 BATTLE_CLOCK = ra(0x800BDF98u);

u32 take_place(CPU* c, const UnitPlaces& units) {
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, units.list);
    const u32 one = units.at(place);
    unit::list_place.set(one, (u16)place);
    return one;
}

void free_place(CPU* c, const UnitPlaces& places, s32 place) { call_game(c, ROUTINE_FREE_PLACE, places.list, (u32)place); }
void give_back_place(CPU* c, const UnitPlaces& units, u32 one) { free_place(c, units, (s16)unit::list_place(one)); }

u32 take_return_place(CPU* c) {
    const UnitPlaces returns = return_places();
    const u32 place = call_game(c, ROUTINE_TAKE_PLACE, returns.list), waiting = returns.at(place);
    unit_return::place.set(waiting, (s16)place);
    return waiting;
}

// One of some types comes back a while after its death, where the level had placed it
void note_return(CPU* c, u32 one) {
    const u32 type = unit::type(one);
    if (unit_type::comes_back_after(type) == unit_type::NEVER_BACK) return;
    const u32 waiting = take_return_place(c);
    unit_return::type.set(waiting, (u16)unit_type::number(type));
    unit_return::when.set(waiting, (s16)(mem_read32(BATTLE_CLOCK) + unit_type::comes_back_after(type)));
    unit_return::team.set(waiting, team::number(unit::team(one)));
    const u32 from = one + unit::PLACED_AT, to = waiting + unit_return::POSITION;
    position::first_half.set(to, position::first_half(from));
    position::second_half.set(to, position::second_half(from));
}

u32 way_squared(u32 from, u32 to) {
    const auto along = [](s16 a, s16 b) { return (s16)map_sub16((u16)a, (u16)b); };
    return length_squared({along(position::x(from), position::x(to)), (s16)(position::y(from) - position::y(to)),
                           along(position::z(from), position::z(to))});
}

}  // namespace

// ---------------------------------------------------------------- the lists
// GAME 800E4230 (1: make them, 0: end them, whose units): the program makes the units it keeps for good as the battle's
// code is loaded. Their end leaves nothing to do
bool units_make_all(CPU* c) {
    constexpr u32 MADE = 1, OF_THE_BATTLE = 0xFFFF;
    if (c->r[4] != MADE || c->r[5] != OF_THE_BATTLE) return true;
    const UnitPlaces buddies = buddy_places(), placed = placed_unit_places(), animals = animals_of_game();
    for (const UnitPlaces& places : {buddies, placed, animals, return_places()}) call_game(c, ROUTINE_FORGET_ROWS, places.list);
    for (u32 i = 0; i < animals.count; i++) call_game(c, ROUTINE_MAKE_ANIMAL, animals.at(i));
    for (u32 i = 0; i < placed.count; i++) call_game(c, ROUTINE_MAKE_PLACED_UNIT, placed.at(i));
    for (u32 i = 0; i < buddies.count; i++) call_game(c, ROUTINE_MAKE_BUDDY, buddies.at(i));
    return true;
}

// GAME 800E3400 () -> 1: a battle starts, no place is taken
bool units_begin_lists(CPU* c) {
    call_game(c, ROUTINE_LAY_OUT_LIST, buddy_places().list, buddy_places().count);
    call_game(c, ROUTINE_LAY_OUT_LIST, placed_unit_places().list, placed_unit_places().count);
    call_game(c, ROUTINE_LAY_OUT_LIST, animal_unit_places().list, animal_places());        // how many depends on the battle
    call_game(c, ROUTINE_LAY_OUT_LIST, return_places().list, unit_return_places());
    c->r[2] = 1;
    return true;
}

// GAME 800E3EC0 (the least x and z a unit can be at, the most x and z)
bool units_set_edges(CPU* c) {
    position::x.set(MAP_LEAST, (s16)c->r[4]);
    position::z.set(MAP_LEAST, (s16)c->r[5]);
    position::x.set(MAP_MOST, (s16)c->r[6]);
    position::z.set(MAP_MOST, (s16)c->r[7]);
    return true;
}

// ---------------------------------------------------------------- a place taken and given back
// GAME 800E3650, 800E36A4, 800E36E8 () -> a place for a new Buddy, a new animal, a new unit the level places
bool units_place_for_buddy(CPU* c) {
    c->r[2] = take_place(c, buddy_places());
    return true;
}
bool units_place_for_animal(CPU* c) {
    c->r[2] = take_place(c, animal_unit_places());
    return true;
}
bool units_place_for_placed(CPU* c) {
    c->r[2] = take_place(c, placed_unit_places());
    return true;
}

// GAME 800E3734 () -> a place for a unit that is to come back (unit_return)
bool units_place_for_return(CPU* c) {
    c->r[2] = take_return_place(c);
    return true;
}

// GAME 800E3770, 800E3798, 800E382C (a Buddy, an animal, a unit the level placed): it is gone, its place is free
bool units_buddy_is_gone(CPU* c) {
    give_back_place(c, buddy_places(), c->r[4]);
    return true;
}
bool units_animal_is_gone(CPU* c) {
    const u32 one = c->r[4];
    note_return(c, one);
    give_back_place(c, animal_unit_places(), one);
    return true;
}
bool units_placed_is_gone(CPU* c) {
    const u32 one = c->r[4];
    note_return(c, one);
    give_back_place(c, placed_unit_places(), one);
    return true;
}

// GAME 800E38C0 (a unit_return): the unit is back, no one waits there any more
bool units_return_is_over(CPU* c) {
    free_place(c, return_places(), unit_return::place(c->r[4]));
    return true;
}

// ---------------------------------------------------------------- the units one after the other
// GAME 800E38E8, 800E392C, 800E3960 () -> the first Buddy, the first animal, the first unit the level placed, 0 none
bool units_first(CPU* c) {
    c->r[2] = first_of(buddy_places());
    return true;
}
bool units_first_animal(CPU* c) {
    c->r[2] = first_of(animal_unit_places());
    return true;
}
bool units_first_placed(CPU* c) {
    c->r[2] = first_of(placed_unit_places());
    return true;
}

// GAME 800E3D7C, 800E3DF0, 800E3E54 (one, or 0) -> the next of its kind (next_of)
bool units_next(CPU* c) {
    c->r[2] = next_of(buddy_places(), c->r[4]);
    return true;
}
bool units_next_animal(CPU* c) {
    c->r[2] = next_of(animal_unit_places(), c->r[4]);
    return true;
}
bool units_next_placed(CPU* c) {
    c->r[2] = next_of(placed_unit_places(), c->r[4]);
    return true;
}

// GAME 800E4060 (-> a place, unit::state_flags of which it must have one, 0 any, a unit that is left out, -> where the
// square of the way is written, 0 nowhere) -> the Buddy nearest to that place, ghosts left out, 0 none
bool units_nearest_buddy(CPU* c) {
    const u32 place = c->r[4], wanted = c->r[5], left_out = c->r[6], write_way_at = c->r[7];
    const UnitPlaces buddies = buddy_places();
    u32 nearest = 0, shortest = ~0u;
    for (u32 i = game_list::first(buddies.list); i != game_list::END; i = buddies.next(i)) {
        const u32 one = buddies.at(i);
        if (wanted && !(unit::state_flags(one) & wanted)) continue;
        if (one == left_out || unit_type::number(unit::type(one)) == unit_type::BUDDY_GHOST) continue;
        const u32 way = way_squared(place, one + thing::POSITION);
        if (way >= shortest) continue;
        shortest = way;
        nearest = one;
    }
    if (write_way_at) mem_write32(write_way_at, shortest);
    c->r[2] = nearest;
    return true;
}
