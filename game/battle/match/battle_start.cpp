// battle_start.cpp - a battle begins without the game's menus: what the launcher, the command line or the host of a session
// asked for is written where the menus leave it (battle_setup.cpp), and the game goes on as if they had been left.
#include "battle_start.h"
#include "battle_list.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/buddies/units.h"
#include "game/menus/waiting_screen.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

QuickBattle g_quick;
u8 g_more_stars[2];
int g_pad_first = 0;
extern u64 g_dbg_frames;

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 TABLE_OF_MAPS = ra(0x800CDBB4u);           // -> the maps to choose from: +4 per map a u16 count and a u16 first
                                                     // record; a record is most players, battle type, u16 mission script
const u32 RANDOM_NUMBER = ra(0x800209DCu);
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

// ---------------------------------------------------------------- a battle on this PC (g_quick)
struct Quick {
    bool resolved = false;    // the battle is made up...
    bool begun = false;       // ... and was left to the game
    BattleSetup battle;
    int teams_beyond = 0;     // the teams of a battle with more than the record has (six_offline), else 0
} q;

// the battle's players, as many as the keyboard and the controllers can seat
void quick_seats() {
    gamepad_close_ranks();
    static const bool scripted = getenv("TB_INPUT2") != nullptr; // test harness: pads 2-4 come from the scripts
    const int pads = gamepad_count();
    if (!scripted) g_quick.players = std::clamp(g_quick.players, 1, std::min(pads + 1, TEAMS_IN_RECORD));
    g_pad_first = g_quick.players > 1 && pads < g_quick.players ? 1 : 0;
}

int quick_map() {
    if (g_quick.map_id.empty()) return g_quick.map;
    const int level = cd_pack_file_by_id(g_quick.map_id);
    if (level < 0) plog("quick battle: no custom level %s: the first map instead\n", g_quick.map_id.c_str());
    return std::max(level, 0);
}

// the type asked for if the map holds the players' teams in it, else the first that does; -1: none, as on the lessons' map
int quick_type(int map, int players) {
    if (g_quick.type >= 0 && g_quick.type < tbmap::BATTLE_TYPE_COUNT && most_teams_of(map, g_quick.type) >= players) return g_quick.type;
    for (int type = 0; type < tbmap::BATTLE_TYPE_COUNT; type++)
        if (most_teams_of(map, type) >= players) return type;
    return -1;
}

// the map, battle type and computer teams asked for, as the map has them
void quick_resolve() {
    q.resolved = true;
    quick_seats();
    const int players = g_quick.players;
    int map = quick_map(), type = quick_type(map, players);
    if (type < 0) {
        const BattleSetup fits = battle_that_fits(players);
        plog("quick battle: map %d has no battle for %d players: map %d instead\n", map, players, fits.map);
        map = fits.map;
        type = fits.type;
    }
    const int most = std::max({most_teams_of(map, type), 2, players}), room = most - players;
    const int asked = g_quick.cpus >= 0 ? std::min(g_quick.cpus, room) : room;
    const int computers = std::clamp(asked, players > 1 ? 0 : 1, TEAMS_AT_MOST - players);
    q.battle.on = 1;
    q.battle.type = (u8)type;
    q.battle.map = (u8)map;
    q.battle.limit = (u8)std::clamp(g_quick.limit, 0, (int)BATTLE_LENGTHS - 1);
    q.battle.toys = (u8)std::clamp(g_quick.toys, 0, TOYS_SET);
    q.battle.cpus = (u8)computers;
    q.battle.buddies = (u8)g_quick.buddies;
    q.battle.stars = (u16)g_quick.stars;
    q.battle.more = g_quick.more != 0;
    // more teams than the record has (six.cpp, g_six): set at a machine reset, unseen as no picture was drawn yet
    q.teams_beyond = players + computers > TEAMS_IN_RECORD ? players + computers : 0;
    if (six_mixed_teams() != q.teams_beyond) {
        six_offline(q.teams_beyond);
        machine_request_reset();
    }
    plog("quick battle: map %d, battle type %d, %d players, %d computer teams (the map holds %d)\n", map, type, players, computers, most);
}

// What was played last is over: a battle on this PC, or the rest of one whose session ended. The game goes back to its own
// four teams at the next machine reset, which every session begins with
void end_last_battle() {
    if (q.begun) {
        launcher_solo_over();
        g_quick.on = false;
        q = Quick();
        six_offline(0);
    }
    if (netplay_ghosts()) netplay_leave();
}

// Until a battle on this PC is asked for, and has come through the reset that five or six teams need. A session that
// begins meanwhile starts the console again
void wait_for_quick_battle(CPU* c) {
    for (;; next_frame(c)) {
        if (g_quick.on && !q.resolved && netplay_lobby().stage == LOBBY_OFF) quick_resolve();
        if (q.resolved && six_mixed_teams() == q.teams_beyond) return;
        if (!q.resolved) waiting_screen_frame(A_BATTLE);
    }
}

void quick_start(CPU* c) {
    end_last_battle();
    wait_for_quick_battle(c);
    write_next_battle(q.battle, teams_of(g_quick.players, q.battle.cpus, q.battle.stars));
    q.begun = true;
    plog("quick battle: started by the port\n");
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

std::vector<BattleTeam> teams_of(int players, int computers, u32 stars) {
    std::vector<BattleTeam> teams;
    u32 taken = 0;
    for (int i = 0; i < std::min(players + computers, TEAMS_IN_RECORD); i++) {
        const bool player = i < players;
        const int colour = six_colour(taken, player ? options::team_colours(OPTIONS, i) : i, 1);
        taken |= 1u << colour;
        teams.push_back({player ? BattleTeam::PLAYER : BattleTeam::COMPUTER, (u16)colour, (u16)team_star(stars, i)});
    }
    return teams;
}

void write_next_battle(const BattleSetup& battle, const std::vector<BattleTeam>& teams) {
    BattleRequest request;
    request.map = map_pick(battle.map);
    request.row = battle.map;
    request.type = battle.type;
    request.mission = mission_of(battle.map, battle.type);
    request.length = battle.limit;
    request.toys = map_toys(battle.map, battle.toys);
    request.teams = teams;
    battle_setup_write(request);
    for (int i = 0; i < TEAMS_AT_MOST - TEAMS_IN_RECORD; i++) g_more_stars[i] = (u8)team_star(battle.stars, TEAMS_IN_RECORD + i);
    battle_pick(battle.buddies, battle.more != 0);
}

// SYS 8003A7E4 () -> what comes after the menus: here the next battle is waited for in their place
void battle_start(CPU* c) {
    constexpr u32 A_BATTLE_FOLLOWS = 1;
    for (u32 end : {0u, 1u}) call_game(c, HEAP_MARK, end);
    for (u32 read : {READ_TEXTS, READ_MAPS}) call_game(c, read);   // the launcher shows some of both while it waits
    platform_restart_shown();
    platform_loading_reset();                        // the wait goes at normal pace: no picture tells that the reading is over
    if (netplay_active()) session_battle_start(c);
    else quick_start(c);
    waiting_screen_gone();
    call_game(c, RANDOM_NUMBER);                     // the menus take one: the battle's begin after it
    for (u32 end : {1u, 0u}) call_game(c, HEAP_BACK, end);
    c->r[2] = A_BATTLE_FOLLOWS;
}

// --battle-now [players=1-4] [map=N|id] [type=0-3] [cpus=0-3] [limit=0-4] [toys=0-24|map] [buddies=4-12|map] [stars=N, psx.h team_star] [more=0-1] [give=weapon] [ride=vehicle]:
// map N is BATTLE SELECT's (0-47), anything else a custom level's id
bool quick_battle_args(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--battle-now") != 0) continue;
        g_quick.on = true;
        for (int k = i + 1; k < argc && strchr(argv[k], '=') && argv[k][0] != '-'; k++) {
            const std::string a = argv[k], key = a.substr(0, a.find('=')), v = a.substr(a.find('=') + 1);
            const bool num = !v.empty() && v.find_first_not_of("0123456789") == std::string::npos;
            if (key == "map" && num) g_quick.map = std::clamp(atoi(v.c_str()), 0, 63);
            else if (key == "map") g_quick.map_id = v;
            else if (key == "players") g_quick.players = std::clamp(atoi(v.c_str()), 1, 4);
            else if (key == "type") g_quick.type = v == "auto" ? -1 : atoi(v.c_str());
            else if (key == "cpus") g_quick.cpus = v == "auto" ? -1 : atoi(v.c_str());
            else if (key == "limit") g_quick.limit = atoi(v.c_str());
            else if (key == "toys") g_quick.toys = num ? atoi(v.c_str()) : TOYS_MAP;
            else if (key == "give") g_quick.give = num ? std::clamp(atoi(v.c_str()), 0, 92) : -1;   // 89 to 92: a weapon set's new ones
            else if (key == "ride") g_quick.ride = num ? atoi(v.c_str()) : -1;
            else if (key == "stars") g_quick.stars = num ? std::clamp(atoi(v.c_str()), 0, STARS_END - 1) : 0;
            else if (key == "more") g_quick.more = v == "1";
            else if (key == "buddies") g_quick.buddies = num ? std::clamp(atoi(v.c_str()), tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS) : 0;
        }
        plog("quick battle: asked for (%d players, map %s, type %d, computer teams %d)\n", g_quick.players,
             g_quick.map_id.empty() ? std::to_string(g_quick.map).c_str() : g_quick.map_id.c_str(), g_quick.type, g_quick.cpus);
        return true;
    }
    return false;
}
