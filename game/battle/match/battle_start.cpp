// battle_start.cpp - a battle begins without the game's menus: what the launcher, the command line or the host of a session
// asked for is written where the menus leave it (battle_setup.cpp), and the game goes on as if they had been left.
#include "battle_start.h"
#include "battle_list.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/buddies/units.h"
#include <algorithm>

static_assert(TEAMS_WITH_STARS == TEAMS_IN_RECORD && TEAMS_WITH_STARS + TEAMS_BESIDE_THOSE == TEAMS_AT_MOST);
u8 g_more_stars[TEAMS_BESIDE_THOSE];
extern u64 g_dbg_frames;

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 TABLE_OF_MAPS = ra(0x800CDBB4u);           // -> the maps to choose from: +4 per map a u16 count and a u16 first
                                                     // record; a record is most players, battle type, u16 mission script
const u32 READ_MAPS = ra(0x800CE5B4u);               // (): the table of the maps to choose from, off the disc
const u32 READ_TEXTS = ra(0x80043860u);              // (): the game's words
const u32 HEAP_MARK = ra(0x8003D754u);               // (0 from below, 1 from above): what is taken from here on...
const u32 HEAP_BACK = ra(0x8003D7B4u);               // ... is given back all together

constexpr int MAPS_TO_CHOOSE = 64;                   // the custom levels' too

// The number of the mission script with the rules of a map's battle of a type, 0 when it has none
u32 mission_of(int map, int type) {
    const u32 maps = mem_read32(TABLE_OF_MAPS), entry = maps + 4 + 4 * extra_rec((u32)map);
    for (u32 i = 0; i < mem_read16(entry); i++) {
        const u32 record = maps + 4 * (mem_read16(entry + 2) + i);
        if (mem_read8(record + 1) == tbmap::BATTLE_TYPES[type].record) return mem_read16(record + 2);
    }
    return 0;
}

}  // namespace

// The console's own wait gives up after less than a frame when nothing else runs, and says so each time
void next_frame(CPU* c) {
    for (const u64 frame = g_dbg_frames; g_dbg_frames == frame; rt_events(c)) g_cycles = std::max(g_cycles, g_next_event);
}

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
        const int colour = six_colour(taken, player ? options::team_colours(OPTIONS, i) : i, 1);
        taken |= 1u << colour;
        teams.push_back({player ? BattleTeam::PLAYER : BattleTeam::COMPUTER, (u16)colour, stars[(size_t)i]});
    }
    return teams;
}

void write_next_battle(const BattleSetup& battle, int players, const std::vector<BattleTeam>& record) {
    BattleRequest request;
    request.map = map_pick(battle.map);
    request.row = battle.map;
    request.type = battle.type;
    request.mission = mission_of(battle.map, battle.type);
    request.length = battle.limit;
    request.toys = map_toys(battle.map, battle.toys);
    request.teams = record;
    battle_setup_write(request);
    for (u32 i = 0; i < TEAMS_BESIDE_THOSE; i++) g_more_stars[i] = battle.stars[TEAMS_WITH_STARS + i];
    battle_pick(players + battle.cpus, battle.buddies, battle.more != 0);
}

// SYS 8003A7E4 () -> what comes after the menus: here the next battle is waited for in their place
void battle_start(CPU* c) {
    constexpr u32 A_BATTLE_FOLLOWS = 1;
    for (u32 end : {0u, 1u}) call_game(c, HEAP_MARK, end);
    for (u32 read : {READ_TEXTS, READ_MAPS}) call_game(c, read);   // the launcher shows some of both while it waits
    platform_restart_shown();
    platform_loading_reset();                        // the wait goes at normal pace: no picture tells that the reading is over
    if (netplay_active()) session_battle_start(c);
    else offline_battle_start(c);
    maths::random_number();                          // the menus take one: the battle's begin after it
    for (u32 end : {1u, 0u}) call_game(c, HEAP_BACK, end);
    c->r[2] = A_BATTLE_FOLLOWS;
}
