// session_battle.cpp - the battles of an online session, where the game had its menus. The first is the one everyone was told
// as the session began; each one after it is the choice of the host's launcher, which comes with the host's input
// (launcher_link_input), so every machine takes it at the same frame and writes the same battle.
// Player n + 1 has team n and pad n. The first four teams are in the battle's record, the others six.cpp's.
#include "game/battle/match/battle_start.h"
#include "game/battle/match/pictures.h"
#include "game/recompiled/region.h"
#include "snapshot.h"
#include "shared/tbmap.h"
#include "game/battle/buddies/units.h"
#include "game/menus/waiting_screen.h"
#include <algorithm>

namespace {

enum Stage : u32 { ARRIVING, WAITING, PLAYING };

struct SessionBattle {
    Stage stage = ARRIVING;
    BattleSetup battle;      // the one that runs, or ran last
    int players = 0;         // of the session, those who left too
    int teams = 0;           // of the battle, players and computers
    u32 computers = 0;       // bits: those of the players' teams that the computer has, as they left before the battle began
} s_now;

int players_of_session() {
    int n = 0;
    while (n < FLOW_PLAYERS && g_pads[n].connected) n++;
    return n;
}

BattleSetup battle_in(const PadState& pad, const tbmap::TeamStars& stars) {
    BattleSetup battle;
    battle.on = 1;
    battle.type = (u8)(pad.lx >> 6);
    battle.map = (u8)(pad.lx & 63);
    battle.limit = (u8)(pad.ly >> 5);
    battle.toys = (u8)(pad.ly & 31);
    battle.cpus = (u8)(pad.buttons & next_battle::CPUS);
    battle.more = (u8)((pad.buttons & next_battle::EXTENDED) != 0);
    battle.buddies = next_battle::buddies_of(pad.ry);
    battle.stars = stars;
    return battle;
}

bool can_be_played(const BattleSetup& battle, int players) {
    return battle.on && battle.type < tbmap::BATTLE_TYPE_COUNT && battle.limit < BATTLE_LENGTHS && battle.toys <= TOYS_SET &&
           most_teams_of(battle.map, battle.type) >= players;
}

// The host's next battle, a frame of its pad; the two frames before said the stars, if a team has any
BattleSetup wait_for_host(CPU* c, int players) {
    tbmap::TeamStars stars = {};
    for (;; pictures::wait_for_vblank(c)) {
        waiting_screen_frame(THE_HOSTS_NEXT_BATTLE);
        const PadState& pad = g_pads[0];
        if (!next_battle_pad(pad)) continue;
        if (pad.ry == next_battle::STARS) { next_battle::read_stars(pad, stars, 0); continue; }
        if (pad.ry == next_battle::MORE_STARS) { next_battle::read_stars(pad, stars, next_battle::STARS_IN_PAD); continue; }
        const BattleSetup battle = battle_in(pad, stars);
        if (can_be_played(battle, players)) return battle;
        plog("session: map %d has no battle of type %d for %d players: another one is waited for\n", battle.map, battle.type, players);
        stars = {};
    }
}

// More than four teams need the CPU time that five or six players get (SIX_CPI). A session's setting may not give it, and
// stays the same from its start
int computers_beside(int players, const BattleSetup& battle) {
    const int places = players > TEAMS_IN_RECORD || g_settings.cpu_cpi <= 1.0 ? TEAMS_AT_MOST : TEAMS_IN_RECORD;
    return std::clamp(std::min(most_teams_of(battle.map, battle.type), places) - players, 0, (int)battle.cpus);
}

// Of two to four players, one who left has a team of the computer's in the next battle. Of five or six, a team that stands still
u32 teams_left_to_computer(int players) {
    u32 teams = 0;
    for (int i = 1; i < players && players <= TEAMS_IN_RECORD; i++)
        if (netplay_player_gone(i)) teams |= 1u << i;
    return teams;
}

// Players 5 and 6 are not in the record: six.cpp takes their colours from here
void colour_players_beyond(const std::vector<BattleTeam>& teams, int players) {
    u32 taken = 0;
    for (const BattleTeam& team : teams) taken |= 1u << team.colour;
    for (int i = TEAMS_IN_RECORD; i < players; i++) {
        int& colour = g_six_pick[i - TEAMS_IN_RECORD];
        colour = free_team_colour(taken, colour);
        taken |= 1u << colour;
    }
}

bool is_computer(int team) { return s_now.computers >> team & 1; }

}  // namespace

void session_battle_start(CPU* c) {
    const bool first = s_now.stage == ARRIVING;
    s_now.stage = WAITING;
    six_online_teams(0);
    online_series_menus();
    pictures::wait_for_vblank(c);                    // from here on the frames are the session's own, with everyone's pads
    const int players = players_of_session();
    const BattleSetup battle = first ? netplay_battle() : wait_for_host(c, players);
    waiting_screen_gone();

    s_now.players = players;
    s_now.battle = battle;
    s_now.battle.cpus = (u8)computers_beside(players, battle);
    s_now.teams = players + s_now.battle.cpus;
    s_now.computers = teams_left_to_computer(players);
    std::vector<BattleTeam> teams = teams_of(players, s_now.battle.cpus, battle.stars);
    for (int i = 0; i < (int)teams.size(); i++)
        if (is_computer(i)) teams[i].by = BattleTeam::COMPUTER;
    colour_players_beyond(teams, players);
    write_next_battle(s_now.battle, players, teams);
    six_online_teams(s_now.teams);
    s_now.stage = PLAYING;
    plog("session: battle: type %d, map %d, limit %d, toys %d, %d players, %d computer teams, buddies %d, stars %s, limits %d\n",
         battle.type, battle.map, battle.limit, battle.toys, players, s_now.battle.cpus, battle.buddies, tbmap::stars_as_text(battle.stars).c_str(), battle.more);
}

void session_battle_reset() { s_now = SessionBattle(); }

void session_battle_snap(Snap& s) {
    s.section("SBAT");
    s.value(s_now);
}

BattleSetup session_battle() { return s_now.battle; }
bool session_arrives() { return s_now.stage == ARRIVING; }
bool session_between_battles() { return s_now.stage == WAITING; }

bool online_team_cpu(int team) {
    return team >= TEAMS_IN_RECORD ? team >= s_now.players && team < s_now.teams : team >= 0 && is_computer(team);
}

int online_team_player(int team, int players) { return team >= 0 && team < players && !online_team_cpu(team) ? team : -1; }

// The teams that players have get their views in order. One who left keeps the number of the seat: there is no view for it
int online_player_view(int player) {
    if (is_computer(player)) return player;
    int view = 0;
    for (int i = 0; i < player; i++) view += !is_computer(i);
    return view;
}
