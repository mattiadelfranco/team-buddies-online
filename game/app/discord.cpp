// discord.cpp - what the player's Discord status says while the game's window is up (discord_ipc.h): the menus, story
// mode, a battle and of which kind. A game that waits unseen for the launcher shows nothing: the launcher does. Off
// with discord_presence = false; runs with TB_INI or TB_HIDDEN leave the real Discord alone.
#include "game/console/psx.h"
#include "shared/discord_ipc.h"
#include "game/platform/platform_common.h"
#include "shared/tbmap.h"
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace {
bool s_on;
bool s_story; // the menus were left for story mode's map

struct Place { std::string details, state; };

const char* battle_type(int t) {
    return t >= 0 && t < tbmap::BATTLE_TYPE_COUNT ? tbmap::BATTLE_TYPES[t].title : "";
}

// where the player is, from the overlay loaded at the shared address: MNU the menus (team and battle setup
// included), ROT story mode's map and briefings, GAME every battle, MPLR the movie player. false while one
// loads (the last place stays)
bool where(const std::string& ov, Place& p) {
    if (ov == "ROT") s_story = true;
    if (ov == "MNU") s_story = false;
    if (netplay_active()) {
        const BattleSetup b = netplay_battle();
        if (session_between_battles()) p = {"Online", "Choosing a battle"};
        else if (ov == "GAME") p = {"Online battle", b.on ? battle_type(b.type) : ""};
        else return false;
        const int n = netplay_players().count;
        if (n > 1) p.state += (p.state.empty() ? "" : ", ") + std::to_string(n) + " players";
        return true;
    }
    if (ov == "GAME") p = s_story ? Place{"Story Mode", "On a mission"} : g_quick.on ? Place{"Offline Battle", battle_type(g_quick.type)} : Place{"In battle", ""};
    else if (ov == "ROT") p = {"Story Mode", "Choosing a mission"};
    else if (ov == "MNU") p = {"In the menus", ""};
    else if (ov == "MPLR") p = {"Watching a movie", ""};
    else return false;
    return true;
}
} // namespace

// --since N: the launcher's status began then, and the game's goes on from it
void discord_start(int argc, char** argv) {
    if (!g_settings.discord || (!getenv("TB_DISCORD_PIPE") && (getenv("TB_INI") || hidden_run()))) return;
    long long since = 0;
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--since")) since = atoll(argv[i + 1]);
    discord_ipc_start(since > 0 ? since : (long long)time(nullptr));
    s_on = true;
    if (!launcher_background()) discord_ipc_show("Starting the game", "");
}

// game thread, every vblank: twice a second, a place that held for a second goes to Discord
void discord_tick() {
    static unsigned n;
    if (n++ % 30) return;
    const std::string ov = rec_loaded_overlays();
    static std::string last_ov = "-";
    if (ov != last_ov && g_settings.log_level >= 2) plog("overlay: %s (vblank %u)\n", ov.empty() ? "none" : ov.c_str(), n);
    last_ov = ov;
    if (!s_on) return;
    const std::string log = discord_ipc_log();
    if (!log.empty()) plog("%s", log.c_str());
    static Place candidate;
    static int held;
    static bool unseen; // the window was not up: what it comes with shows at once
    Place p;
    const bool known = where(ov, p);
    if (launcher_background()) { // the launcher's window is up, and so is its status
        discord_ipc_hide();
        unseen = true;
        return;
    }
    if (!known) return;
    if (p.details != candidate.details || p.state != candidate.state) {
        candidate = p;
        held = 0;
        if (!unseen) return;
    }
    if (++held >= 2 || unseen) discord_ipc_show(p.details, p.state);
    unseen = false;
}
