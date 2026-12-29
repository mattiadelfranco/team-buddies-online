// outside_routines.h - what a battle asks of the rest of the port, or tells it: online play, the HUD.
// What the recompiled code calls of it (game/recompiled/routines.h)
#pragma once
#include "game/recompiled/rec.h"

REC_API bool netplay_active();
REC_API u32 netplay_frame();

// hd_words.cpp: a routine that writes in a battle begins (HD_AT_*), HD_AT_VIEW with the view; its texts and numbers
enum { HD_AT_NONE, HD_AT_VIEW, HD_AT_SCREEN };
REC_API void hd_word_place(int at, u32 view);
REC_API void hd_word_screen_end(CPU* c);
REC_API void hd_word_box(int x, int y, int wide, int h);
REC_API void hd_word_box_end(CPU* c);
