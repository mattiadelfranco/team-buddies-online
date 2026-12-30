// drawn_distance.cpp - from how far the player wants to see the battle, and the way there from how it is seen now.
#include "drawn_distance.h"
#include "game/battle/camera/view_distance.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "shared/settings.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace drawn_distance {
namespace {

constexpr u32 MOST_VIEWS = 8;
std::array<double, MOST_VIEWS> s_more = {};        // of each view: how much farther than its camera, as a part of the camera's distance

int& choice() { return MAP_BIG ? g_settings.view_distance_large : g_settings.view_distance; }

double* more_of(u32 its_camera) {
    for (u32 number = 0; number < std::min<u32>(MOST_VIEWS, setup::views(MATCH_SETUP)); number++)
        if (view_link::camera(view_link_at(number)) == its_camera) return &s_more[number];
    return nullptr;
}

} // namespace

int chosen() { return choice(); }

void go_farther(int steps) { choice() = view_distance_kept(choice() + steps * VIEW_STEP); }

void next() { choice() = choice() < VIEW_FARTHEST ? choice() + VIEW_STEP : VIEW_NEAREST; }

void go_on(u32 its_camera) {
    constexpr double PART_OF_WAY = .25;            // as the camera goes after its unit
    double* const more = more_of(its_camera);
    if (!more) return;
    if (view_ours::can_be_farther(its_camera)) *more += ((double)(choice() - VIEW_NEAREST) / VIEW_NEAREST - *more) * PART_OF_WAY;
    else *more = 0;                                // the camera goes there at once too
}

double behind(u32 its_camera) {
    const double* const more = more_of(its_camera);
    return more ? *more * std::hypot(camera::up(its_camera), camera::back(its_camera)) : 0;
}

} // namespace drawn_distance
