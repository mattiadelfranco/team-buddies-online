// hd_words.h - a battle's words over the picture (hd_words.cpp)
#pragma once
#include "game/console/psx.h"
#include <vector>
struct FpsOverlay;

// A number over a thing of the world, in the view that begins next: x and y in dots of its part of the screen, the colour red lowest
struct NumberOver { int value; float x, y; u32 colour; };
void hd_words_over_things(std::vector<NumberOver> numbers);
void hd_words_view_begins(int number, u32 a_view, u32 its_picture); // records view and view_picture
void hd_words_view_reaches_screen(int number);
void hd_words_way_on();             // after the results: the button that goes on
void hd_words_way_on_reaches_screen();
void hd_words_frame();              // a frame was shown
const int HD_WORDS = 64;
void hd_words_overlays(int px0, int py0, double vw, double vh, const FpsOverlay** out); // HD_WORDS places
