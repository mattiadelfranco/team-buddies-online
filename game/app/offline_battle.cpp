// offline_battle.cpp - the battles on this PC, where the game had its menus: the launcher's Offline Battle and --battle-now.
// g_quick is the one asked for. It is made up as its map has it, waited for on the waiting screen until then, and written by
// battle_start.cpp. The battles of an online session are session_battle.cpp's.
#include "game/battle/match/battle_start.h"
#include "game/battle/match/next_frame.h"
#include "game/data/battle_maps.h"
#include "game/menus/waiting_screen.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>

QuickBattle g_quick;
int g_pad_first = 0;

namespace {

struct Quick {
    bool resolved = false;    // the battle is made up...
    bool begun = false;       // ... and was left to the game
    BattleSetup battle;
    int teams_beyond = 0;     // the teams of a battle with more than the record has (six_offline), else 0
} q;

bool s_again = false;         // when a battle is over the same one begins again: where no launcher asks for the next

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
    const int level = battle_maps::row_of_level(g_quick.map_id);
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
    q.battle.on = 1;
    q.battle.type = (u8)type;
    q.battle.map = (u8)map;
    const int alone = players > 1 ? 0 : 1;           // a player alone has a team against them at least
    q.battle.cpus = (u8)(g_quick.cpus < 0 ? TEAMS_AT_MOST : std::max(g_quick.cpus, alone));
    const int computers = std::max(alone, computers_beside(players, q.battle));
    q.battle.limit = (u8)std::clamp(g_quick.limit, 0, (int)BATTLE_LENGTHS - 1);
    q.battle.toys = (u8)std::clamp(g_quick.toys, 0, TOYS_SET);
    q.battle.cpus = (u8)computers;
    q.battle.buddies = (u8)g_quick.buddies;
    q.battle.stars = g_quick.stars;
    // more teams than the record has (six.cpp, g_six): set at a machine reset, unseen as no picture was drawn yet
    q.teams_beyond = players + computers > TEAMS_IN_RECORD ? players + computers : 0;
    if (six_mixed_teams() != q.teams_beyond) {
        six_offline(q.teams_beyond);
        machine_request_reset();
    }
    plog("quick battle: map %d, battle type %d, %d players, %d computer teams (the map holds %d)\n", map, type, players, computers, most_teams_of(map, type));
}

// What was played last is over: a battle on this PC, or the rest of one whose session ended. The game goes back to its own
// four teams at the next machine reset, which every session begins with
void end_last_battle() {
    if (q.begun) {
        launcher_solo_over();
        g_quick.on = s_again;
        q = Quick();
        six_offline(0);
    }
    if (netplay_ghosts()) netplay_leave();
}

// Until a battle on this PC is asked for, and has come through the reset that more than four teams need. A session that
// begins meanwhile starts the console again
void wait_for_battle() {
    for (;; next_frame()) {
        if (g_quick.on && !q.resolved && netplay_lobby().stage == LOBBY_OFF) quick_resolve();
        if (q.resolved && six_mixed_teams() == q.teams_beyond) return;
        if (!q.resolved) waiting_screen_frame(A_BATTLE);
    }
}

}  // namespace

void offline_battle_start() {
    end_last_battle();
    wait_for_battle();
    waiting_screen_gone();
    write_next_battle(q.battle, g_quick.players, teams_of(g_quick.players, q.battle.cpus, q.battle.stars));
    q.begun = true;
    plog("quick battle: started by the port\n");
}

// --battle-now [players=1-4] [map=N|id] [type=0-3] [cpus=0-11] [limit=0-4] [toys=0-24|map] [buddies=4-12|map] [stars=a digit a team] [give=weapon] [ride=vehicle] [again=1]:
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
            else if (key == "give") g_quick.give = num ? std::clamp(atoi(v.c_str()), 0, 93) : -1;   // 89 to 92: a weapon set's new ones; 93: the land mines
            else if (key == "ride") g_quick.ride = num ? atoi(v.c_str()) : -1;
            else if (key == "again") s_again = v == "1";
            else if (key == "stars") tbmap::stars_from_text(v, g_quick.stars);
            else if (key == "buddies") g_quick.buddies = num ? std::clamp(atoi(v.c_str()), tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS) : 0;
        }
        plog("quick battle: asked for (%d players, map %s, type %d, computer teams %d)\n", g_quick.players,
             g_quick.map_id.empty() ? std::to_string(g_quick.map).c_str() : g_quick.map_id.c_str(), g_quick.type, g_quick.cpus);
        return true;
    }
    return false;
}
