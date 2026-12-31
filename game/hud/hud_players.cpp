// hud_players.cpp - who plays this battle: for each team its colour, whose it is, and how many of its buddies are left.
//
// The same list for a battle on this PC and one online. On this PC the first player has the nickname the launcher keeps, the
// others of a split screen their number, and everyone's buddies are told: nobody hides behind a screen of his own. Online
// there are the nicknames of the session, the health of the buddy each player steers and the pings, and what the host's rules
// (netplay_rules().stats) keep to each player is told of nobody but this machine's own.
// Every machine runs the whole battle, so all of it is in its own memory. Everything here only reads.
//
// TB_HUD_PLAYERS (tests, on this PC): "Mattia*:34,Luca:118,Ada!" stands in for a session's players, in the order of their
// teams: a name, * this machine's, ! gone, and the ping when it is known.
#include "hud_players.h"
#include "hud_counters.h"
#include "game/battle/match/battle_program.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/console/psx.h"
#include "game/platform/platform_common.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

namespace {

constexpr u32 PLAIN = 0xFFFFFF, OURS = 0xFFD84A, GREY = 0x9A9AA6;

// ---------------------------------------------------------------- the session
NetPlayers players_from_text(const char* text) {
    NetPlayers session;
    std::istringstream items(text);
    for (std::string item; std::getline(items, item, ',') && session.count < FLOW_PLAYERS;) {
        NetPlayer& player = session.p[session.count++];
        std::string name = item.substr(0, item.find(':'));
        if (item.size() > name.size()) player.ms = atoi(item.c_str() + name.size() + 1);
        for (; !name.empty() && (name.back() == '*' || name.back() == '!'); name.pop_back()) (name.back() == '*' ? player.me : player.out) = true;
        player.named = player.reg = true;
        snprintf(player.name, sizeof player.name, "%s", name.c_str());
    }
    return session;
}

NetPlayers session_players() {
    static const char* const test = getenv("TB_HUD_PLAYERS");
    return test ? players_from_text(test) : netplay_players();
}

// green, yellow, red as it grows; orange while this machine waits for that player's input
void tell_ping(const NetPlayer& player, HdRow& row) {
    constexpr int GOOD = 80, FAIR = 150, MOST_SHOWN = 999;
    if (player.out) row.ping = "OUT", row.ping_rgb = GREY;
    else if (player.ms < 0) row.ping = "--", row.ping_rgb = 0xB8B8C4;
    else {
        row.ping = std::to_string(std::min(player.ms, MOST_SHOWN)) + "MS";
        row.ping_rgb = player.stall ? 0xFF9628 : player.ms < GOOD ? 0x7CF06A : player.ms < FAIR ? OURS : 0xFF5A4A;
    }
}

// ---------------------------------------------------------------- a row
std::string numbered_player(int player) { return in_players_language("Player") + " " + std::to_string(player + 1); }

// What a battle's memory says of a team, whoever has it
HdRow row_of_team(u32 a_team) {
    HdRow row;
    row.team = (int)team::colour(a_team);
    row.points = (int)team::points(a_team);
    // a ghost still counts as a member of the team that has lost
    row.buddies = team::lost(a_team) ? 0 : (int)team::alive(a_team);
    row.beaten = !row.buddies && !plays_on_without_members();
    row.name = "CPU";
    row.name_rgb = PLAIN;
    return row;
}

void tell_player_here(int player, HdRow& row) {
    const bool named = player == 0 && !g_settings.nickname.empty();
    row.name = named ? latin1(g_settings.nickname.c_str()) : numbered_player(player);
    row.mine = true;
}

void tell_player_online(const NetPlayer& player, int number, HdRow& row) {
    row.name = player.named ? latin1(name_shown(player.name, player.reg).c_str()) : numbered_player(number);
    row.mine = player.me;
    row.out = player.out;
    tell_ping(player, row);
    if (const u32 its_view = view_link::view(view_link_at((u32)online_player_view(number)))) row.health = life_shown(its_view);
}

}  // namespace

std::vector<HdRow> players_of_battle() {
    std::vector<HdRow> rows;
    if (!battle_is_loaded()) return rows;
    const NetPlayers session = session_players();
    const bool online = session.count > 0;
    // a battle that goes on after its session is over: who the others were is not known any more
    if (!online && g_view_filter) return rows;
    const int here = setup::players(MATCH_SETUP);
    for (int i = 0; i < (int)mem_read32(PLAYING_TEAMS); i++) {
        HdRow row = row_of_team(team_at((u32)i));
        const int player = online ? online_team_player(i, session.count) : i < here ? i : -1;
        if (player >= 0 && online) tell_player_online(session.p[player], player, row);
        else if (player >= 0) tell_player_here(player, row);
        if (row.mine) row.name_rgb = OURS;
        else if (online && !netplay_rules().stats) row.health = row.buddies = -1;
        if (row.out || row.beaten) row.name_rgb = GREY;
        rows.push_back(row);
    }
    return rows;
}

u32 colour_of_player(int player) {
    if (!battle_is_loaded() || player < 0 || player >= (int)mem_read32(PLAYING_TEAMS)) return PLAIN;
    return team_colours::of((int)team::colour(team_at((u32)player))).light;
}
