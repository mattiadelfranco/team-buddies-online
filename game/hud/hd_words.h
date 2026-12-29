// hd_words.h - a battle's words over the picture (hd_words.cpp)
#pragma once
#include "game/console/psx.h"
struct FpsOverlay;

void hd_words_view_begins(int number, u32 a_view, u32 its_picture); // records view and view_picture
void hd_words_view_reaches_screen(int number);
bool hd_words_packet(u32 addr);     // one of theirs, left out
void hd_words_list_end();
void hd_words_frame();              // a frame was shown
const int HD_WORDS = 64;
void hd_words_overlays(int px0, int py0, double vw, double vh, const FpsOverlay** out); // HD_WORDS places
