// battle_things.h - for what the HUD reads of a battle: every unit, vehicle or rule of it, one after the other.
#pragma once
#include "game/battle/memory/game_records.h"
#include "game/battle/memory/unit_places.h"
#include "game/recompiled/region.h"

namespace battle_things {

template <class Use> void for_each(u32 list, u32 records, u32 record_bytes, Use use) {
    for (u32 place = game_list::first(list); place != game_list::END; place = game_list::next(list, place)) use(records + place * record_bytes);
}
template <class Use> void for_each(const UnitPlaces& units, Use use) { for_each(units.list, units.first, units.size, use); }

template <class Use> void for_each_buddy(Use use) { for_each(buddy_places(), use); }
template <class Use> void for_each_placed(Use use) { for_each(placed_unit_places(), use); }
template <class Use> void for_each_animal(Use use) { for_each(animal_unit_places(), use); }

template <class Use> void for_each_vehicle(Use use) {
    const u32 LIST = ra(0x8011736Cu), RECORDS = ra(0x80117EF4u), RECORD_BYTES = ra(0x8011A38Cu);
    for_each(LIST, mem_read32(RECORDS), mem_read32(RECORD_BYTES), use);
}
template <class Use> void for_each_rule(Use use) {
    const u32 LIST = ra(0x801197C0u), RECORDS = ra(0x8011A384u);
    for_each(LIST, mem_read32(RECORDS), rule::SIZE, use);
}

// What four turrets of one mission stand around, 0 none
inline u32 guarded() { return mem_read32(ra(0x800BCAD0u)); }

}  // namespace battle_things
