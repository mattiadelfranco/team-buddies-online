// lists.h - what the rewrite's lists_*.cpp share (family OURS_LISTS, recomp/lists.inc). The fields of the records are in
// game_records.h: game_list, list_ends, watch_link, watcher, thing, toy.
#pragma once
#include "game_records.h"
#include "lists_routines.h"
#include "game/battle/weapons/shots.h"   // calling a routine of the game

namespace lists {

using shots::call_game;

// ---- a list of numbered places, some of them in use (game_list; lists_places.cpp)
void lay_out_list(u32 list, u32 places);   // all free, its rows cut from the battle's store
u32 take(u32 list);                        // -> the place, first of those in use now; nothing looks whether there is a free one
void give_back(u32 list, u32 place);
void forget_rows_of(u32 list);              // it has no rows yet

// ---- the models (lists_models.cpp)
u32 model_of(u32 kind, u32 which);          // the model a thing is drawn as, 0 none: its kind, and which of them it is

// ---- a chain of links (list_ends; lists_watch.cpp)
void put_first(u32 ends, u32 link);
void take_out(u32 ends, u32 link);

// ---- who watches whom (watcher; lists_watch.cpp)
void make_bare(u32 one);                   // it has no number and is of no type yet
void join_anew(u32 one);                   // gives it a number, whatever it had there
void end_bare(CPU* c, u32 one, u32 flags); // it is bare again, and with bit 0 of the flags its memory is free
void leave(CPU* c, u32 one);               // it is no more: those that watch it are told, and it has no links left
void start_to_watch(u32 who, u32 what);
void watch_once_less(u32 who, u32 what);

inline void clear_words(u32 from, u32 bytes) {
    for (u32 address = from; address < from + bytes; address += 4) mem_write32(address, 0);
}

} // namespace lists
