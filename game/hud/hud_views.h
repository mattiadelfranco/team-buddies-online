// hud_views.h - the battle HUD (its pieces: hud_hd.h), a view at a time: hud_views.cpp reads what there is to
// show of each view, battle_views.cpp says which of them are drawn in a picture, and it is drawn over that picture
#pragma once
#include "game/console/psx.h"
struct FpsOverlay;

void hud_read_view(u32 its_picture, u32 its_camera, u32 view); // a view begins: what the HUD shows of it (view 0: no player's)
int hud_view_now();                                  // its number
void hud_view_reaches_screen(int view);              // it is in the picture that is drawn now
// What the view being drawn shows besides (view_drawing.cpp)
void hud_radar(u32 a_view, s32 heading);             // the angle its camera looks at
void hud_scores(u32 own_team);
void hud_zones();                                    // the signs of Domination's zones: with one view
void hud_zones_of_view(u32 a_view);                  // and with more
// What the views share (over_views.cpp)
void hud_map();                                      // three or four views have one map, in place of their radars
void hud_clock(int seconds_left);                    // how long the battle still goes on
void hud_view_frame();                               // a frame was shown
float hud_view_boxes_unit(double vh);                 // the build boxes' unit: smaller in split screen, like their view
int hud_view_rows();                                  // how many counters the first view has: 2 (health, ammo), 3 with the team's base
int hud_views_count();                               // how many views that frame has, 0 outside a battle
bool hud_views_shown();                              // the frame shown has a battle HUD drawn here
// into slots out[0] to out[HUD_VIEW_OVERLAYS - 1] (nullptr: nothing), over a picture of vw x vh at px0, py0
const int HUD_VIEW_OVERLAYS = 26;
// Where the list of who plays goes, in the same picture: at the right edge below what the last view has there; in the free quarter of
// three views; of four, whose corners are all taken, in the middle below the map
struct ListPlace {
    float unit = 1;                                   // the list's, smaller where there is no room for the whole HUD's
    float x = 0, bottom = 0;
    bool centred = false;                             // x is its middle, else its right edge
    bool with_points = false;                         // no room for the scores beside it: they are a column of the list
};
// Where the online chat goes, with its one view: between the radar and the MENU button, beside the signs of Domination's zones. In
// units of the drawings, from the picture's left edge and from its top and bottom
struct ChatPlace { float left, top, bottom; };
ChatPlace hud_view_chat_place();
ListPlace hud_view_list_place(int px0, int py0, double vw, double vh, int rows);
void hud_view_overlays(int px0, int py0, double vw, double vh, const char* timer, bool scores_in_list, const FpsOverlay** out);
