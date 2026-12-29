// battle_start.cpp - a battle begins without the game's menus: what the launcher, the command line or the host of a session
// asked for is written where the menus leave it (battle_setup.cpp), and the game goes on as if they had been left.
#include "game/battle/memory/battle_storage.h"
#include "battle_routines.h"
#include "battle_start.h"
#include "battle_list.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/console/custom_level_routines.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/buddies/units.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

QuickBattle g_quick;
static_assert(TEAMS_WITH_STARS == TEAMS_IN_RECORD && TEAMS_WITH_STARS + TEAMS_BESIDE_THOSE == TEAMS_AT_MOST);
u8 g_more_stars[TEAMS_BESIDE_THOSE];
int g_pad_first = 0;

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 TABLE_OF_MAPS = ra(0x800CDBB4u);           // -> the maps to choose from: +4 per map a u16 count and a u16 first
                                                     // record; a record is most players, battle type, u16 mission script
const u32 NEXT_VBLANK = ra(0x800205ACu);             // (0): waits for it
const u32 READ_MAPS = ra(0x800CE5B4u);               // (): the table of the maps to choose from, off the disc
const u32 READ_TEXTS = ra(0x80043860u);              // (): the game's words

const u32 HOME_FN = ra(0x800C38B4u), HOME_SIG0 = 0x27BDFFB0, HOME_SIG1 = 0xAFBF004C;   // the menus are loaded
const u32 MENUS_RUN = ra(0x800CF3BCu);               // 1: they do (0 before, 2 as they are left)
const u32 MENU_SCREEN = ra(0x800CF3C0u);
const u32 MENU_MAP = ra(0x800CF392u);                // BATTLE SELECT's row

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
    bool done = false, resolved = false;
    BattleSetup battle;
    int teams_beyond = 0;     // the teams of a battle with more than the record has (six_offline), else 0
    bool left = false;        // the menus were left for it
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

// the type asked for if the map holds the players' teams in it, else the first that does
int quick_type(int map, int players) {
    if (g_quick.type >= 0 && g_quick.type < tbmap::BATTLE_TYPE_COUNT && most_teams_of(map, g_quick.type) >= players) return g_quick.type;
    for (int type = 0; type < tbmap::BATTLE_TYPE_COUNT; type++)
        if (most_teams_of(map, type) >= players) return type;
    plog("quick battle: map %d has no battle for %d players: Death Match\n", map, players);
    return 0;
}

// the map, battle type and computer teams asked for, as the map has them
void quick_resolve() {
    q.resolved = true;
    quick_seats();
    const int players = g_quick.players, map = quick_map(), type = quick_type(map, players);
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
    q.battle.stars = g_quick.stars;
    q.battle.more = g_quick.more != 0;
    // more teams than the record has (six.cpp, g_six): set at a machine reset, unseen as no picture was drawn yet
    q.teams_beyond = players + computers > TEAMS_IN_RECORD ? players + computers : 0;
    if (six_mixed_teams() != q.teams_beyond) {
        six_offline(q.teams_beyond);
        machine_request_reset();
    }
    plog("quick battle: map %d, battle type %d, %d players, %d computer teams (the map holds %d)\n", map, type, players, computers, most);
}

bool quick_waits() { return !q.done && !netplay_active() && netplay_lobby().stage == LOBBY_OFF; }

// While the launcher's players still make the battle up, and until the reset that five or six teams need, pictures go by
void quick_start(CPU* c) {
    for (;;) {
        if (g_quick.on && !q.resolved) quick_resolve();
        if (q.resolved && six_mixed_teams() == q.teams_beyond) break;
        call_game(c, NEXT_VBLANK);
    }
    write_next_battle(q.battle, g_quick.players, teams_of(g_quick.players, q.battle.cpus, q.battle.stars));
    q.done = true;
    plog("quick battle: started by the port\n");
}

bool menus_run() {
    return mem_read32(HOME_FN) == HOME_SIG0 && mem_read32(HOME_FN + 4) == HOME_SIG1 && mem_read32(MENUS_RUN) == 1;
}

// Back in the menus after a battle of five or six teams: the game's own four again
void quick_is_over() {
    if (!q.done || !six_mixed_teams()) return;
    if (!menus_run()) { q.left = true; return; }
    if (!q.left) return;
    q.left = false;
    six_offline(0);
    platform_restart_hide();
    machine_request_reset();
}

}  // namespace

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
    battle_pick(battle.map, players + battle.cpus, battle.buddies, battle.more != 0);
}

// SYS 8003A7E4 () -> what comes after the menus: a battle that was asked for begins without them
bool battle_start(CPU* c) {
    constexpr u32 A_BATTLE_FOLLOWS = 1;
    const bool in_session = netplay_active(), on_this_pc = (g_quick.on || launcher_solo()) && quick_waits();
    if (!in_session && !on_this_pc) return false;
    battle_storage::mark(battle_storage::BELOW);
    battle_storage::mark(battle_storage::ABOVE);
    for (u32 read : {READ_TEXTS, READ_MAPS}) call_game(c, read);   // the launcher shows some of both while it waits
    platform_restart_shown();                        // nothing to hide: no menu is drawn
    platform_loading_reset();                        // the wait goes at normal pace: no picture tells that the reading is over
    if (in_session) session_battle_start(c);
    else quick_start(c);
    maths::random_number();                          // the menus take one: the battle's begin after it
    battle_storage::back_to_mark(battle_storage::ABOVE);
    battle_storage::back_to_mark(battle_storage::BELOW);
    c->r[2] = A_BATTLE_FOLLOWS;
    return true;
}

void menus_frame() {
    constexpr u32 HOME = 0, BATTLE_SELECT = 2;
    if (!netplay_active()) quick_is_over();
    if (!menus_run()) return;
    const u32 screen = mem_read32(MENU_SCREEN);
    if (screen == HOME) battle_menu(-1);             // is it still the battle the launcher's buddies are for?
    if (screen == BATTLE_SELECT) battle_menu((s16)mem_read16(MENU_MAP));
}

// --battle-now [players=1-4] [map=N|id] [type=0-3] [cpus=0-11] [limit=0-4] [toys=0-24|map] [buddies=4-12|map] [stars=a digit a team] [more=0-1] [give=weapon] [ride=vehicle]:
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
            else if (key == "stars") tbmap::stars_from_text(v, g_quick.stars);
            else if (key == "more") g_quick.more = v == "1";
            else if (key == "buddies") g_quick.buddies = num ? std::clamp(atoi(v.c_str()), tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS) : 0;
        }
        plog("quick battle: asked for (%d players, map %s, type %d, computer teams %d)\n", g_quick.players,
             g_quick.map_id.empty() ? std::to_string(g_quick.map).c_str() : g_quick.map_id.c_str(), g_quick.type, g_quick.cpus);
        return true;
    }
    return false;
}
