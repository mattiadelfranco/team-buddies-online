// storage_routines.h - the memory for what is loaded with a battle.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

// The memory for what is loaded (battle_storage.cpp, recomp/battle_storage.inc): what is known of its blocks and marks; and the
// port's answers to the game's own routines that take some
const u32 STORAGE_LISTS = PORT_RAM + 0x75400, STORAGE_LISTS_BYTES = 0x1600;
REC_API void storage_begin(CPU* c);
REC_API void storage_take(CPU* c);
REC_API void storage_give_back(CPU* c);
REC_API void storage_keep_of_last(CPU* c);
REC_API void storage_begin_last_at(CPU* c);
REC_API void storage_mark(CPU* c);
REC_API void storage_back_to_mark(CPU* c);
