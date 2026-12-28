// hud_team.h - what the battle's HUD shows of a player's team, read from the records of its units: a capsule for each member
// and what the team builds. hud_views.cpp draws it.
#pragma once
#include "hud_hd.h"
#include "game/console/psx.h"
#include <vector>

struct TeamPod {
    HdPod picture;
    int toy = -1;             // the power-up it has, as the toy whose picture shows it, -1 none
    int place = -1;           // which of its team's places it has (team::units), -1 it has just died
};
struct TeamBox {
    std::vector<TeamPod> pods;   // from the left
    int building = 0;            // the item the team builds, 0 none
    bool free_build = false;
    bool empty() const { return pods.empty() && !building && !free_build; }
};

// The box of a view (namespace view) with its camera (namespace camera), as it is now; empty when the game shows none there
TeamBox team_box_of(u32 a_view, u32 its_camera);
