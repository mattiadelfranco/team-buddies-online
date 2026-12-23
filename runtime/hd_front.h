// hd_front.h - the game's menus in the HD look over the game's picture (hd_front.cpp; trial, TB_HD)
#pragma once
#include "psx.h"
#include <string>
struct FpsOverlay;

void hd_front_packet(u32 addr); // a packet of the list going out (hud_source.cpp)
void hd_front_list_end();
void hd_front_frame();          // a frame was shown
const FpsOverlay* hd_front_overlay(int ww, int wh); // nullptr: the picture shown is not one of the menus'
std::string cd_custom_map_name(); // cdrom.cpp: BATTLE SELECT's map when it is not one of the disc's list, in capitals
int hd_text_language();           // hd_text.cpp: the language shown while the game runs in English, 0 none
