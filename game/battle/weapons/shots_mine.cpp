// shots_mine.cpp - a mine, the one shot that waits: ours, the disc has none. It is thrown a short way, stays where it comes
// down, and goes off when an enemy treads on it, on foot or driving. Who laid it and their side walk over it unharmed, but its
// explosion hurts whoever is near, as any does. One that nobody treads on lies there to the end of the battle, unless
// its side lays more than it may have: then its oldest goes in a puff of smoke.
//
// How strong and how wide its explosion is are in values/shots.txt, the rest in
// values/numbers_weapons.txt. In the air it is a shot like the others (shots_step.cpp).
#include "game/battle/effects/effects.h"
#include "game/battle/map/ground.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/physics/physics.h"
#include "game/battle/teams/teams.h"
#include "game/data/weapon_numbers.h"
#include "shots.h"
#include <algorithm>

namespace shots {
namespace {

constexpr u32 WHO_TREADS = 1u << KIND_UNIT | 1u << KIND_VEHICLE;

// Kept as it is thrown: who laid it may be gone long before somebody treads on it
void remember_side(CPU* c, u32 mine) {
    const u32 its_team = team_of(c, shot::owner(mine));
    shot::side.set(mine, its_team ? (s16)team::number(its_team) : shot::NO_SIDE);
}

bool is_on_ground(u32 mine) { return shot::place(mine, 1) >= terrain::ground_under(mine); }   // up is negative

// or on top of a crate or a wall, where its last step left it as it was
bool came_to_rest(u32 mine) {
    for (u32 i = 0; i < 3; i++)
        if (shot::place(mine, i) != shot::last_place(mine, i)) return false;
    return !shot::velocity(mine, 1);               // one that begins to fall is not there yet
}

// Of one that has to go: a mine has no other fuse
constexpr s16 TIME_IS_UP = 0;
bool time_is_up(u32 mine) { return shot::fuse_left(mine) == TIME_IS_UP; }

// A side's oldest goes, in its next step, if there are more than a team may have
void keep_to_limit(s16 side) {
    if (side == shot::NO_SIDE) return;
    std::vector<u32> lying = all_of_kind(shot_type::MINE);
    lying.erase(std::remove_if(lying.begin(), lying.end(), [&](u32 one) { return shot::side(one) != side || !shot::steps_lain(one) || time_is_up(one); }), lying.end());
    if (lying.size() <= weapon_numbers().mines_of_team) return;
    const u32 oldest = *std::max_element(lying.begin(), lying.end(), [](u32 a, u32 b) { return shot::steps_lain(a) < shot::steps_lain(b); });
    shot::fuse_left.set(oldest, TIME_IS_UP);
}

void lie_down(u32 mine) {
    shot::steps_lain.set(mine, 1);
    shot::spares.set(mine, 0);                     // what its owner rode as it was thrown is not spared for ever
    keep_to_limit(shot::side(mine));
}

bool is_enemy(CPU* c, u32 mine, u32 one) {
    if (shot::side(mine) == shot::NO_SIDE) return true;
    const u32 its_team = team_at((u32)shot::side(mine));
    return kind_of_thing(c, one) == KIND_VEHICLE ? teams::vehicle_is_enemy(its_team, one) : teams::unit_is_enemy(its_team, one);
}

bool is_trodden_on(CPU* c, u32 mine) {
    const std::vector<u32> there = physics::things_touching(WHO_TREADS, mine + thing::BODY);
    return std::any_of(there.begin(), there.end(), [&](u32 one) { return is_enemy(c, mine, one); });
}

// out: whether it lies there still
bool lie(CPU* c, u32 mine) {
    constexpr u16 MOST_STEPS = 0xFFFF;             // after 43 minutes it counts no further
    if (shot::steps_lain(mine) < MOST_STEPS) shot::steps_lain.set(mine, (u16)(shot::steps_lain(mine) + 1));
    set_reach(mine, weapon_numbers().mine_tread);
    if (!is_armed(mine) || !is_trodden_on(c, mine)) return true;
    explode(c, mine);
    return false;
}

void settle_on_ground(u32 mine) {
    shot::place.set(mine, 1, (s16)terrain::ground_under(mine));
    place_body(mine);
}

}

bool is_armed(u32 mine) { return shot::steps_lain(mine) > weapon_numbers().mine_arming; }

// A step of a mine. What it lies on may still go, the crate under it or the ground, in a crater: then it falls again.
bool step_mine(CPU* c, u32 mine) {
    if (!shot::age(mine)) remember_side(c, mine);
    if (time_is_up(mine)) {
        effects::show_at(c, effects::SMOKE_SEEN, shot::place.at(mine, 0), 0);
        return false;
    }
    if (is_on_ground(mine)) {
        settle_on_ground(mine);
    } else {
        set_reach(mine, weapon_numbers().mine_size);
        if (!step(c, mine)) return false;
        if (!came_to_rest(mine)) return true;
    }
    if (!shot::steps_lain(mine)) lie_down(mine);
    return lie(c, mine);
}

}
