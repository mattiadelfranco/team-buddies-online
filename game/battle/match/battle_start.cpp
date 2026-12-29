// battle_start.cpp - a battle begins without the game's menus: what the launcher, the command line or the host of a session
// asked for is written where the menus leave it (battle_setup.cpp), and the game goes on as if they had been left.
#include "battle.h"
#include "battle_routines.h"
#include "battle_start.h"
#include "battle_list.h"
#include "game/battle/memory/game_records.h"
#include "game/console/custom_level_routines.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

static_assert(TEAMS_WITH_STARS == TEAMS_IN_RECORD && TEAMS_WITH_STARS + TEAMS_BESIDE_THOSE == TEAMS_AT_MOST);
u8 g_more_stars[TEAMS_BESIDE_THOSE];

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options

constexpr int MAPS_TO_CHOOSE = 64;                   // the custom levels' too

// The battle of a type that a map has, nullptr: none
const BattleOffered* battle_on(const std::vector<BattleOffered>& battles, int type) {
    for (const BattleOffered& battle : battles) if (battle.record == tbmap::BATTLE_TYPES[type].record) return &battle;
    return nullptr;
}

}  // namespace

// The console's own wait gives up after less than a frame when nothing else runs, and says so each time
int most_teams_of(int map, int type) {
    int most = 0;
    for (const BattleOffered& battle : battles_offered((u32)map))
        if (battle.record == tbmap::BATTLE_TYPES[type].record) most = std::max(most, (int)battle.most_teams);
    return most;
}

BattleSetup battle_that_fits(int players) {
    BattleSetup battle;                              // of what is not said here, the usual choice
    battle.on = 1;
    for (int map = 0; map < MAPS_TO_CHOOSE; map++) {
        if (most_teams_of(map, battle.type) < players) continue;
        battle.map = (u8)map;
        break;
    }
    return battle;
}

std::vector<BattleTeam> teams_of(int players, int computers, const tbmap::TeamStars& stars) {
    std::vector<BattleTeam> teams;
    u32 taken = 0;
    for (int i = 0; i < std::min(players + computers, TEAMS_IN_RECORD); i++) {
        const bool player = i < players;
        const int colour = free_team_colour(taken, player ? options::team_colours(OPTIONS, i) : i);
        taken |= 1u << colour;
        teams.push_back({player ? BattleTeam::PLAYER : BattleTeam::COMPUTER, (u16)colour, stars[(size_t)i]});
    }
    return teams;
}

void write_next_battle(const BattleSetup& battle, int players, const std::vector<BattleTeam>& record) {
    BattleRequest request;
    const std::vector<BattleOffered> battles = battles_offered(battle.map);
    const BattleOffered* offered = battle_on(battles, battle.type);
    request.mission = offered ? offered->mission : 0;
    request.map = map_pick(battle.map, tbmap::BATTLE_TYPES[battle.type].mode, request.mission);
    request.row = battle.map;
    request.type = battle.type;
    request.length = battle.limit;
    request.toys = map_toys(battle.map, battle.toys);
    request.teams = record;
    battle_setup_write(request);
    for (u32 i = 0; i < TEAMS_BESIDE_THOSE; i++) g_more_stars[i] = battle.stars[TEAMS_WITH_STARS + i];
    battle_pick(players + battle.cpus, battle.buddies, battle.more != 0);
}

void battle::wait_for_next(CPU* c) {
    platform_restart_shown();
    platform_loading_reset();                        // the wait goes at normal pace: no picture tells that the reading is over
    if (netplay_active()) session_battle_start(c);
    else offline_battle_start(c);
}

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_start.inc)
u32 battle_start(CPU* c) { battle::wait_for_next(c); return game_program::PLAYS_BATTLE; }     // SYS 8003A7E4
