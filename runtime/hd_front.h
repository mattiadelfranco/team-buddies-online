// hd_front.h - the game's menus in the HD look over the game's picture (hd_front.cpp; trial, TB_HD)
#pragma once
#include "psx.h"
#include <string>
struct FpsOverlay;

bool hd_front_packet(u32 addr); // a packet of the list going out (hud_source.cpp); true: a text the port draws, left out
void hd_front_list_end();
void hd_front_frame();          // a frame was shown
const FpsOverlay* hd_front_overlay(int ww, int wh); // nullptr: the picture shown is not one of the menus'
std::string cd_custom_map_name(); // cdrom.cpp: BATTLE SELECT's map when it is not one of the disc's list, in capitals
// cdrom.cpp: a disc battle map's place among BATTLE SELECT's; -1: another map is picked, own its name - empty when it brings a
// loading picture of its author's - or none is known
int cd_map_cover(u32 map, std::string& own);
int hd_text_language();           // hd_text.cpp: the language shown while the game runs in English, 0 none
