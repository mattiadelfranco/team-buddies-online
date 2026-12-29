// lists.h - the lists of a battle's things, who watches whom, and what all things have (lists_*.cpp in this folder). The fields of
// the records are in game_records.h: game_list, list_ends, watch_link, watcher, thing. The figures they are drawn as:
// game/battle/models/figures.h.
//
// A function with a CPU* still calls a routine of the game by its address. It loses it with the last of those.
#pragma once
#include "game_records.h"
#include "game/battle/weapons/shots.h"   // calling a routine of the game

namespace lists {

using shots::call_game;

// ---- a list of numbered places, some of them in use (game_list; lists_places.cpp)
void lay_out_list(u32 list, u32 places);   // all free, its rows cut from the battle's store
u32 take(u32 list);                        // -> the place, first of those in use now; nothing looks whether there is a free one
void give_back(u32 list, u32 place);
void forget_rows_of(u32 list);              // it has no rows yet
void begin_store(u32 places);              // the memory the rows of all lists are cut from, with room for so many places
void trim_store();                         // all lists are laid out: what none of them has asked for goes back

// ---- a chain of links (list_ends; lists_watch.cpp)
void put_first(u32 ends, u32 link);
void take_out(u32 ends, u32 link);

// ---- who watches whom (watcher; lists_watch.cpp)
u32 make_bare(u32 one);                    // it has no number and is of no type yet; 0 does no harm. -> the same
void join_anew(u32 one);                   // gives it a number, whatever it had there
void end_bare(CPU* c, u32 one, bool free_memory);   // it is bare again
void leave(CPU* c, u32 one);               // it is no more: those that watch it are told, and it has no links left
void start_to_watch(u32 who, u32 what);     // or once more: it is told when `what` is no more
void watch_once_less(u32 who, u32 what);    // what: 0 nothing
void begin_program_of_watchers();          // as the game's program starts
void begin_battle_of_watchers();           // no one watches anyone

// ---- what all things have (thing; lists_things.cpp)
u32 begin_thing(CPU* c, u32 one, bool in_battle);     // at the middle of the map, unhurt and at rest. in_battle: others may watch it. -> the same
void end_thing(CPU* c, u32 one, bool free_memory);
void take_out_of_battle(CPU* c, u32 one);  // all that watch it forget it, and it is in no sector of the map
void touch(u32 one, u32 other);            // what it bumps into, and so watches, instead of what it did before; 0 nothing

// The flags the old form of an end is given
inline bool frees_memory(u32 flags) { return (flags & 1) != 0; }

inline void clear_words(u32 from, u32 bytes) {
    for (u32 address = from; address < from + bytes; address += 4) mem_write32(address, 0);
}

} // namespace lists
