// hd_front.h - the game's menus over the game's picture (hd_front.cpp)
#pragma once
#include "game/console/psx.h"
#include <string>
#include <vector>
struct FpsOverlay;
struct CPU;
struct HdMenuText;
struct HdMenuPic;

bool hd_front_packet(u32 addr); // a packet of the list going out (hud_source.cpp); true: a text the port draws, left out
void hd_front_list_end();
void hd_front_frame();          // a frame was shown
void hd_front_reset();
const FpsOverlay* hd_front_overlay(int ww, int wh); // nullptr: the picture shown is not one of the menus'
std::string cd_custom_map_name(); // cdrom.cpp: BATTLE SELECT's map when it is not one of the disc's list, in capitals
// cdrom.cpp: a disc battle map's place among BATTLE SELECT's; -1: another map is picked, own its name - empty when it brings a
// loading picture of its author's - or none is known
int cd_map_cover(u32 map, std::string& own);
int hd_text_language();           // hd_text.cpp: the language shown while the game runs in English, 0 none

// a text of the game's as SYS 80042490 is asked for it: where it starts, the lines between which it is seen, its colour
struct HdTextAsked { u32 font; int x, y; u32 text; int top, bottom; u32 rgb; };
HdTextAsked hd_text_asked(const CPU* c);
// its lines and buttons; what is white there gets that colour
void hd_text_read(const HdTextAsked& asked, std::vector<HdMenuText>& texts, std::vector<HdMenuPic>& pics, u32 white, const float* scroll_x, u32 pad = 0);
void hd_front_button(HdMenuPic& q); // the button as the port shows it now: a key's name, another pad's picture
int hd_language();                  // 0 English, 1 Italian, 2 Spanish, as shown
// hd_words.cpp: a battle's words
// A number over a thing of the world, in the view that begins next: x and y in dots of its part of the screen, the colour red lowest
struct NumberOver { int value; float x, y; u32 colour; };
void hd_words_over_things(std::vector<NumberOver> numbers);
void hd_words_view_begins(int number, u32 a_view, u32 its_picture); // records view and view_picture
void hd_words_view_reaches_screen(int number);
bool hd_words_packet(u32 addr);     // one of theirs, left out
void hd_words_list_end();
void hd_words_frame();
void hd_words_overlays(int px0, int py0, double vw, double vh, const FpsOverlay** out); // HD_WORDS places
const int HD_WORDS = 64;
