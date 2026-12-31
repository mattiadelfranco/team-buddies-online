// battle_maps.h - the maps that a battle can be on, each by its row in the list to choose from: the disc's, the port's own
// (made_maps.h) and the custom levels (custom_levels.h). The launcher, the rooms and the command line name a map by its row.
#pragma once
#include "game/recompiled/rec.h"
#include "shared/tbmap.h"
#include <string>
#include <vector>

namespace battle_maps {

void open();                                         // once the disc's files are there
constexpr int NONE = -1;

const tbmap::Map* custom_level(u32 row);             // nullptr: that row has another kind of map, or none
int made_from(u32 row);                              // the disc's map that one of the port's own is made from, NONE: it is none of them
int row_of_level(const std::string& id);             // the custom level with this id, NONE: there is none
int row_of_level_file(u64 hash);                     // the one whose file has this hash (tbmap::Map)
int most_teams();                                    // the most that any map here has bases for: 4 to 12

// The next battle is on the map of this row, of the type with this mode, by this mission's rules -> its number on the disc, or
// that of the disc's map it stands in for
u32 pick(u32 row, u32 mode, u32 mission);
void pick_none();
bool added_map_picked(std::string& name);            // one that the disc has not -> true, and its name

u32 world_toys(u32 row);                             // the choice of toys that is of the map's own world
u32 toys_of(u32 row, u32 toys);                      // the disc's choice that stands for this one (TOYS_MAP, TOYS_SET) on this map

// Online every player has the same list: with a custom level it alone comes after the maps that all have, else there is none.
// `package`: its file, when it came from the host
void offer_for_session(u64 hash, const std::vector<u8>& package);
void offer_all();
u32 first_custom_row();

}  // namespace battle_maps
