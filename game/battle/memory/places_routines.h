// places_routines.h - where the things of a battle are kept, and how many it can have.
#pragma once
#include "game/battle/models/model_routines.h"
#include "game/recompiled/rec.h"

// The units of the teams, Buddies and ghosts, a place of 932 bytes each (unit_places.h): twelve teams of twelve, and one more
// for each team, whose ghost comes while the member it comes for still has its place
const u32 TEAM_UNITS = PORT_RAM + 0x100000, TEAM_UNIT_PLACES = 12 * (12 + 1);
// The units placed by a level (PLD block 6: farmers, legionnaires, yetis, mechs ...) live in a pool of 9 places
// (GAME 800E0F5C); custom levels may place more: 24 places of 904 bytes at PORT_RAM.
const u32 NPC_UNITS = PORT_RAM, NPC_PLACES = 24;

void units_make_all(CPU* c);
u32 units_begin_lists(CPU* c);
void units_set_edges(CPU* c);
u32 units_place_for_buddy(CPU* c);
u32 units_place_for_animal(CPU* c);
u32 units_place_for_placed(CPU* c);
void units_buddy_is_gone(CPU* c);
void units_animal_is_gone(CPU* c);
void units_placed_is_gone(CPU* c);
void units_return_is_over(CPU* c);
u32 units_place_for_return(CPU* c);
u32 units_first(CPU* c);
u32 units_first_animal(CPU* c);
u32 units_first_placed(CPU* c);
u32 units_next(CPU* c);
u32 units_next_animal(CPU* c);
u32 units_next_placed(CPU* c);
u32 units_nearest_buddy(CPU* c);

// How many of each thing a battle has room for, on any map. The game had far fewer (45 crates, 18 vehicles, 8 animals ...) and
// filled some of its lists without looking whether they were full, over whatever came after them. The records of these are in
// the port's own memory, at the address beside the number; those of the last group in what the battle takes as it is loaded.
// A figure (the bones of a unit's pose) for every unit there can be
const u32 ANIMAL_UNITS = PORT_RAM + 0x9A000, ANIMAL_PLACES = 32;
const u32 FIGURE_PLACES = PORT_RAM + 0x14C000, FIGURE_COUNT = TEAM_UNIT_PLACES + NPC_PLACES + ANIMAL_PLACES;
const u32 UNIT_RETURNS = PORT_RAM + 0xAB000, UNIT_RETURN_COUNT = NPC_PLACES + ANIMAL_PLACES;   // placed units to come back
const u32 LINK_HEADS = PORT_RAM + 0xAE000, LINK_HEAD_COUNT = 2 * WATCHED_COUNT;   // who watches what (lists_watch.cpp): two
const u32 LINK_PLACES = PORT_RAM + 0xC0000, LINK_COUNT = 4096;                    // heads for each that is watched, and the links
const u32 CRATE_UNITS = PORT_RAM + 0x80000, CRATE_COUNT = 200;
const u32 ITEM_UNITS = PORT_RAM + 0xA2000, ITEM_COUNT = 192;             // weapons, hearts and the like that lie on the ground
const u32 SMALL_EFFECTS = PORT_RAM + 0xAC000, SMALL_EFFECT_COUNT = 200;

const u32 VEHICLE_COUNT = 64, GUN_COUNT = 2 * VEHICLE_COUNT;   // guns: the weapons of units and vehicles
const u32 MINE_COUNT = 12 * 50;                                // land mines: twelve teams with what each may have (numbers_weapons.txt)
const u32 SHOT_COUNT = 256 + MINE_COUNT;                       // whatever flies, and the mines, which leave the others their places
const u32 EFFECT_COUNT = 512;                                  // smoke, sparks, flashes
const u32 MIND_COUNT = 3840;                                   // what the units' minds have in hand: goals

// With so many crates on the map none drops from the sky, and none comes out of a bigger one that breaks. The places left are
// for what a team makes on its pad: with none it could make nothing
const u32 CRATES_DROPPED_MOST = CRATE_COUNT - 5;

u32 vehicle_size();          // bytes of the record of each
bool room_for_vehicle(u32 guns);   // for one more, with so many guns on it
// ENG 8006CA58, 8006CD34, 8006D21C and 8006DAAC list what a body touches in a room of 32 pointers on their caller's stack. They
// wrote on past it when more crates than that lay on top of each other, and the caller went on with what was there.
const u32 TOUCHES_MOST = 32;
bool group_full(u32 group);     // ENG 80078D34, a unit joins a group
u32 group_count(u32 group);     // ENG 80078D8C, one has left it: how many are in its list
bool animals_full(u32 type);   // is a placed unit of this type an animal, and no place left for one?
bool can_be_placed(u32 type);  // does the game know how to make one of this type that comes from no crate? Not for a few
