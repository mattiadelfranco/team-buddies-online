// hud_radar.h - what the battle's HUD shows of where things are, read from the records of the battle: the marks on the radar
// of a view and on the map that three or four views share, and whose each of Domination's zones is. hud_views.cpp draws it.
#pragma once
#include "hud_hd.h"
#include "game/console/psx.h"
#include <vector>

struct RadarMark {
    HdBlip::Kind kind;
    int team;            // its colour: a team's, HD_GREY nobody's, or HD_WHITE and HD_RED for a mission's targets
    s16 x, z;            // where it is on the ground
    bool shown_outside;  // beyond the rim an arrow stands for it
};

// `viewer`: the unit the view follows
std::vector<RadarMark> marks_of_radar(u32 viewer);
std::vector<RadarMark> marks_of_map();
std::vector<int> colours_of_zones();   // from the top of the screen, HD_GREY nobody's
