// hud_counters.h - what the battle's HUD counts for a player: what a level asks for, the life and the ammunition of the unit
// it steers, the life of its base; and the life of the big enemies that four missions have. Read from the records of the
// battle, drawn by hud_views.cpp.
#pragma once
#include "hud_hd.h"
#include "game/console/psx.h"
#include <vector>

struct ViewCounters {
    enum { GOAL, LIFE, AMMO, BASE, COUNT };          // from the top
    HdCounter counters[COUNT];
    bool any() const;
    int rows() const;                                // how much room they take: life and ammunition always have theirs
};
// Those of a view (namespace view) with its camera (namespace camera), to be asked once for each picture of it: a number that
// changes is not there at once but counts up or down to what it is to be
ViewCounters counters_of(u32 a_view, u32 its_camera);

int life_shown(u32 a_view);                          // the life of who its player steers, 0 no one's
bool is_base_alarmed(u32 one);                       // something has just happened to the base of this unit's team

struct BigEnemies {
    std::vector<float> bosses, others;               // how much of its life each has left, 1: all of it
    bool empty() const { return bosses.empty() && others.empty(); }
};
bool is_mission_of_big_enemies();                    // they stand where other battles have the capsules of the team
BigEnemies big_enemies_of(u32 a_view, u32 its_camera);
