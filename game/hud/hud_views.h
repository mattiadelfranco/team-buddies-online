// hud_views.h - the battle HUD (its pieces: hud_hd.h), a view at a time: hud_views.cpp reads what there is to
// show as the game builds each view, hud_source.cpp says which views the list going out holds, and it is drawn over the picture
#pragma once
#include "game/console/psx.h"
struct FpsOverlay;

int hud_view_now();                                  // the number of the view being built (hud_source.cpp keeps it with its primitives)
void hud_view_reaches_screen(int view);              // the list going out has a packet of that view
void hud_view_list_end();
void hud_view_frame();                               // a frame was shown
float hud_view_boxes_unit(double vh);                 // the build boxes' unit: smaller in split screen, like their view
int hud_view_rows();                                  // how many counters the first view has: 2 (health, ammo), 3 with the team's base
int hud_views_count();                               // how many views that frame has, 0 outside a battle
bool hud_views_shown();                              // the frame shown has a battle HUD drawn here
// into slots out[0] to out[HUD_VIEW_OVERLAYS - 1] (nullptr: nothing), over a picture of vw x vh at px0, py0
const int HUD_VIEW_OVERLAYS = 26;
void hud_view_overlays(int px0, int py0, double vw, double vh, const char* timer, const FpsOverlay** out);
