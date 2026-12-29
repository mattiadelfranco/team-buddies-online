// outside_routines.h - what a battle asks of the rest of the port, or tells it: online play, the HUD.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API bool netplay_active();
REC_API u32 netplay_frame();

// hd_words.cpp: the game writes over the whole screen of a battle from here on...
REC_API void hd_word_screen_begins();
REC_API void hd_word_screen_end(CPU* c);         // ...until here
REC_API void hd_word_box(int x, int y, int wide, int h);
REC_API void hd_word_box_end(CPU* c);
