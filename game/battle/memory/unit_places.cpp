// unit_places.cpp - the rewrite's units family: the places the units of a battle are kept in (unit_places.h). A new unit
// takes one, its end gives it back, and one looks through those in use.
#include "unit_places.h"
#include "lists.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/buddies/units.h"
#include "game/battle/map/map_size_routines.h"

namespace {

const u32 ROUTINE_MAKE_ANIMAL = ra(0x800673E8u), ROUTINE_MAKE_PLACED_UNIT = ra(0x8006A6FCu), ROUTINE_MAKE_BUDDY = ra(0x8005EF4Cu);   // (its place)
const u32 BATTLE_CLOCK = ra(0x800BDF98u);

u32 take_place(const UnitPlaces& units) {
    const u32 place = lists::take(units.list);
    const u32 one = units.at(place);
    unit::list_place.set(one, (u16)place);
    return one;
}

void give_back_place(const UnitPlaces& units, u32 one) { lists::give_back(units.list, (u32)(s16)unit::list_place(one)); }

u32 take_return_place() {
    const UnitPlaces returns = return_places();
    const u32 place = lists::take(returns.list), waiting = returns.at(place);
    unit_return::place.set(waiting, (s16)place);
    return waiting;
}

// One of some types comes back a while after its death, where the level had placed it
void note_return(u32 one) {
    const u32 type = unit::type(one);
    if (unit_type::comes_back_after(type) == unit_type::NEVER_BACK) return;
    const u32 waiting = take_return_place();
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
namespace unit_places {

void make_units(CPU* c) {
    const UnitPlaces buddies = buddy_places(), placed = placed_unit_places(), animals = animals_of_game();
    for (const UnitPlaces& places : {buddies, placed, animals, return_places()}) lists::forget_rows_of(places.list);
    for (u32 i = 0; i < animals.count; i++) call_game(c, ROUTINE_MAKE_ANIMAL, animals.at(i));
    for (u32 i = 0; i < placed.count; i++) call_game(c, ROUTINE_MAKE_PLACED_UNIT, placed.at(i));
    for (u32 i = 0; i < buddies.count; i++) call_game(c, ROUTINE_MAKE_BUDDY, buddies.at(i));
}

void begin_lists() {
    lists::lay_out_list(buddy_places().list, buddy_places().count);
    lists::lay_out_list(placed_unit_places().list, placed_unit_places().count);
    lists::lay_out_list(animal_unit_places().list, animal_places());        // how many depends on the battle
    lists::lay_out_list(return_places().list, unit_return_places());
}

void set_edges(s16 least_x, s16 least_z, s16 most_x, s16 most_z) {
    position::x.set(MAP_LEAST, least_x);
    position::z.set(MAP_LEAST, least_z);
    position::x.set(MAP_MOST, most_x);
    position::z.set(MAP_MOST, most_z);
}

// ---------------------------------------------------------------- a place taken and given back
u32 take_for_buddy() { return take_place(buddy_places()); }
u32 take_for_animal() { return take_place(animal_unit_places()); }
u32 take_for_placed() { return take_place(placed_unit_places()); }

void buddy_is_gone(u32 one) { give_back_place(buddy_places(), one); }
void animal_is_gone(u32 one) {
    note_return(one);
    give_back_place(animal_unit_places(), one);
}
void placed_is_gone(u32 one) {
    note_return(one);
    give_back_place(placed_unit_places(), one);
}
void return_is_over(u32 waiting) { lists::give_back(return_places().list, (u32)unit_return::place(waiting)); }

// ---------------------------------------------------------------- the nearest
Nearest nearest_buddy(u32 place, u32 wanted_flags, u32 left_out) {
    const UnitPlaces buddies = buddy_places();
    Nearest nearest = {0, ~0u};
    for (u32 i = game_list::first(buddies.list); i != game_list::END; i = buddies.next(i)) {
        const u32 one = buddies.at(i);
        if (wanted_flags && !(unit::state_flags(one) & wanted_flags)) continue;
        if (one == left_out || unit_type::number(unit::type(one)) == unit_type::BUDDY_GHOST) continue;
        const u32 way = way_squared(place, one + thing::POSITION);
        if (way < nearest.way_squared) nearest = {one, way};
    }
    return nearest;
}

} // namespace unit_places

// ---------------------------------------------------------------- still called by their addresses (recomp/units.inc)
void units_make_all(CPU* c) {                                                                   // GAME 800E4230
    constexpr u32 MADE = 1, OF_THE_BATTLE = 0xFFFF;      // or ended, which leaves nothing to do; and whose units
    if (c->r[4] == MADE && c->r[5] == OF_THE_BATTLE) unit_places::make_units(c);
}
u32 units_begin_lists(CPU*) { unit_places::begin_lists(); return 1; }                           // GAME 800E3400
void units_set_edges(CPU* c) { unit_places::set_edges((s16)c->r[4], (s16)c->r[5], (s16)c->r[6], (s16)c->r[7]); }   // GAME 800E3EC0
u32 units_place_for_buddy(CPU*) { return unit_places::take_for_buddy(); }                       // GAME 800E3650
u32 units_place_for_animal(CPU*) { return unit_places::take_for_animal(); }                     // GAME 800E36A4
u32 units_place_for_placed(CPU*) { return unit_places::take_for_placed(); }                     // GAME 800E36E8
u32 units_place_for_return(CPU*) { return take_return_place(); }                                // GAME 800E3734
void units_buddy_is_gone(CPU* c) { unit_places::buddy_is_gone(c->r[4]); }                       // GAME 800E3770
void units_animal_is_gone(CPU* c) { unit_places::animal_is_gone(c->r[4]); }                     // GAME 800E3798
void units_placed_is_gone(CPU* c) { unit_places::placed_is_gone(c->r[4]); }                     // GAME 800E382C
void units_return_is_over(CPU* c) { unit_places::return_is_over(c->r[4]); }                     // GAME 800E38C0
u32 units_first(CPU*) { return first_of(buddy_places()); }                                      // GAME 800E38E8
u32 units_first_animal(CPU*) { return first_of(animal_unit_places()); }                         // GAME 800E392C
u32 units_first_placed(CPU*) { return first_of(placed_unit_places()); }                         // GAME 800E3960
u32 units_next(CPU* c) { return next_of(buddy_places(), c->r[4]); }                             // GAME 800E3D7C
u32 units_next_animal(CPU* c) { return next_of(animal_unit_places(), c->r[4]); }                // GAME 800E3DF0
u32 units_next_placed(CPU* c) { return next_of(placed_unit_places(), c->r[4]); }                // GAME 800E3E54
// GAME 800E4060 (.., .., .., -> where the square of the way is written, 0 nowhere)
u32 units_nearest_buddy(CPU* c) {
    const u32 write_way_at = c->r[7];
    const unit_places::Nearest nearest = unit_places::nearest_buddy(c->r[4], c->r[5], c->r[6]);
    if (write_way_at) mem_write32(write_way_at, nearest.way_squared);
    return nearest.one;
}
