// places_routines.h - where the things of a battle are kept, and how many it can have.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/battle/models/model_routines.h"
#include "game/recompiled/rec.h"

// The units of the teams, Buddies and ghosts, a place of 932 bytes each (unit_places.h): twelve teams of twelve, and one more
// for each team, whose ghost comes while the member it comes for still has its place
const u32 TEAM_UNITS = PORT_RAM + 0x100000, TEAM_UNIT_PLACES = 12 * (12 + 1);
// The units placed by a level (PLD block 6: farmers, legionnaires, yetis, mechs ...) live in a pool of 9 places
// (GAME 800E0F5C); custom levels may place more: 24 places of 904 bytes at PORT_RAM (recomp.cpp patches, all builds).
const u32 NPC_UNITS = PORT_RAM, NPC_PLACES = 24;

REC_API void units_make_all(CPU* c);
REC_API u32 units_begin_lists(CPU* c);
REC_API void units_set_edges(CPU* c);
REC_API u32 units_place_for_buddy(CPU* c);
REC_API u32 units_place_for_animal(CPU* c);
REC_API u32 units_place_for_placed(CPU* c);
REC_API void units_buddy_is_gone(CPU* c);
REC_API void units_animal_is_gone(CPU* c);
REC_API void units_placed_is_gone(CPU* c);
REC_API void units_return_is_over(CPU* c);
REC_API u32 units_place_for_return(CPU* c);
REC_API u32 units_first(CPU* c);
REC_API u32 units_first_animal(CPU* c);
REC_API u32 units_first_placed(CPU* c);
REC_API u32 units_next(CPU* c);
REC_API u32 units_next_animal(CPU* c);
REC_API u32 units_next_placed(CPU* c);
REC_API u32 units_nearest_buddy(CPU* c);

// the lists that then, or on a custom level, have more places (battle_lists.cpp). A figure for every unit there can be (156, 24 and 32)
const u32 ANIMAL_UNITS = PORT_RAM + 0x9A000, ANIMAL_PLACES = 32;
const u32 FIGURE_PLACES = PORT_RAM + 0x14C000, FIGURE_COUNT = TEAM_UNIT_PLACES + NPC_PLACES + ANIMAL_PLACES;
const u32 UNIT_RETURNS = PORT_RAM + 0xAB000, UNIT_RETURN_COUNT = NPC_PLACES + ANIMAL_PLACES;
const u32 LINK_HEADS = PORT_RAM + 0xAE000, LINK_HEAD_COUNT = 2 * WATCHED_COUNT;
const u32 LINK_PLACES = PORT_RAM + 0xC0000, LINK_COUNT = 4096;
REC_API u32 figure_places();   // ENG 800ADF6C, a battle is being laid out: how many
REC_API u32 figures_at();
REC_API u32 animal_places();   // GAME 800E3400, the same
REC_API u32 animals_at();
REC_API u32 animals_now();     // how many places this battle has
const u32 CRATE_UNITS = PORT_RAM + 0x80000, CRATE_COUNT = 200;
REC_API u32 crate_places();    // GAME 800E449C: how many crates this battle can have on the map, 45 or CRATE_COUNT
REC_API u32 crates_at();       // where they are, 240 bytes each
REC_API u32 crates_most();     // how many places there are
REC_API u32 crates_dropped_most();   // with so many on the map none drops from the sky, 40 in the game
// The other things of a battle, for the extended limits alone. X_places: how many a battle that starts gets; X_most: how many
// this one has. The game takes the memory of the vehicles, their guns, the shots and the effects by those numbers; the
// things on the ground and the small effects have a fixed address, and more of them are in PORT_RAM.
const u32 ITEM_UNITS = PORT_RAM + 0xA2000, ITEM_COUNT = 192;
const u32 SMALL_EFFECTS = PORT_RAM + 0xAC000, SMALL_EFFECT_COUNT = 200;
REC_API u32 vehicle_places();        // 18 or 64
REC_API u32 vehicles_most();
REC_API u32 vehicle_size();          // bytes of the record of each: 1540, and 1832 in the mission whose boss is one
REC_API bool vehicles_full();        // GAME 800F23F4, a vehicle is about to be made: there is no room for it and its guns
REC_API u32 gun_places();            // the guns mounted on them, two on each at most: 28 or 128
REC_API u32 guns_most();
REC_API u32 shot_places();           // whatever flies or lies to explode: 70 or 256
REC_API u32 shots_most();
REC_API u32 item_places();           // weapons, hearts and the like that lie on the ground: 48 or ITEM_COUNT
REC_API u32 items_most();
REC_API u32 items_at();
REC_API u32 effect_places();         // smoke, sparks, flashes: 120 or 512
REC_API u32 effects_most();
REC_API u32 small_effect_places();   // 50 or SMALL_EFFECT_COUNT
REC_API u32 small_effects_most();
REC_API u32 small_effects_at();
// ENG 8006CA58, 8006CD34, 8006D21C and 8006DAAC list what a body touches in a room of 32 pointers on their caller's stack. They
// wrote on past it when more crates than that lay on top of each other, and the caller went on with what was there.
const u32 TOUCHES_MOST = 32;
REC_API u32 picture_bytes(u32 game_bytes); // the memory for one picture's drawing commands
REC_API u32 unit_return_places();
REC_API u32 unit_returns_at();
REC_API u32 unit_returns_most();
REC_API void link_places();    // ENG 80074BC4: the game has just laid out its own
REC_API u32 link_heads_at();
REC_API u32 links_at();
REC_API u32 mind_places();
REC_API u32 mind_bytes(u32 size);
REC_API bool group_full(u32 group);     // ENG 80078D34, a unit joins a group
REC_API u32 group_count(u32 group);     // ENG 80078D8C, one has left it: how many are in its list
bool animals_full(u32 type);   // is a placed unit of this type an animal, and no place left for one?
bool can_be_placed(u32 type);  // does the game know how to make one of this type that comes from no crate? Not for a few
