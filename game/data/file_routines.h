// file_routines.h - the files the game asks for.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API void game_file_load(CPU* c);                 // SYS 8003D234, 8003D0CC (disc_files.cpp)
REC_API void game_file_size(CPU* c);                 // SYS 8003CFC0
