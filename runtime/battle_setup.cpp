// battle_setup.cpp - what the game's menus would leave for a battle that is about to be loaded, written by the port: the
// record the whole battle reads who plays, where and for how long from (SCES-02986 MNU 800CB964 to 800CBB90, START on
// BATTLE SELECT), and what TEAM SELECT keeps of the teams. Offline Battle starts with it while family OURS_START is on.
#include "battle_setup.h"
#include "game_records.h"
#include "psx.h"
#include "tbmap.h"
#include "teams.h"
#include <algorithm>
#include <cassert>
#include <string>

namespace {

const u32 GHOSTS = ra(0x8004AA6Cu);                  // not 0: who has died comes back as a ghost
const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 TEXTS = ra(0x80046B14u);                   // -> the game's texts, each by where its address stands
constexpr u32 TEAM_AND_LINE_END = 504;               // of them: a team's name without its number
constexpr u32 TEAMS_IN_RECORD = 4;                   // of the others each has its own record alone (six.cpp)
constexpr s16 NONE = -1;                             // of a limit: there is none

constexpr s16 minutes(s16 count) {
    constexpr s16 STEPS_A_MINUTE = 25 * 60;
    return (s16)(count * STEPS_A_MINUTE);
}

// How long a battle goes on, in the order of the choices: for a time, or until a team has the points its type asks for
struct Length { s16 time; bool for_points; };
constexpr Length LENGTHS[] = {{NONE, false}, {minutes(5), false}, {minutes(10), false}, {minutes(15), false}, {NONE, true}};
constexpr u32 FIVE_MINUTES = 1, FOR_POINTS = 4;

// In the order of tbmap::BATTLE_TYPES. A Death Match is not played for points
constexpr s16 POINTS_THAT_WIN[] = {NONE, 10, 50, 50};
static_assert(sizeof POINTS_THAT_WIN / sizeof *POINTS_THAT_WIN == tbmap::BATTLE_TYPE_COUNT);

u32 length_of(const BattleRequest& battle) {
    const bool no_points = battle.length == FOR_POINTS && POINTS_THAT_WIN[battle.type] == NONE;
    return no_points ? FIVE_MINUTES : battle.length;
}

u16 how_many(const BattleRequest& battle, BattleTeam::By by) {
    return (u16)std::count_if(battle.teams.begin(), battle.teams.end(), [&](const BattleTeam& team) { return team.by == by; });
}

// A pad has a place in the multitap of port 1, or is alone in a port of its own. One that is connected and that no player
// of the battle has is written down as well
u8 pad_of(u32 number, BattleTeam::By by) {
    constexpr u32 PLACES_A_PORT = 4, PORTS = 2;
    const bool there = pads_multitap() || number < PORTS;
    if (by != BattleTeam::PLAYER && !(there && g_pads[number].connected)) return setup::NO_PAD;
    return (u8)(pads_multitap() ? number : number * PLACES_A_PORT);
}

void write_name(u32 team) {
    constexpr u32 LONGEST = options::NAME_BYTES - 1;
    std::string name;
    for (u32 text = mem_read32(mem_read32(TEXTS) + TEAM_AND_LINE_END); mem_read8(text); text++) name += (char)mem_read8(text);
    name += ' ';
    name += (char)('1' + team);
    name.resize(LONGEST);
    for (u32 i = 0; i <= LONGEST; i++) mem_write8(options::team_names.at(OPTIONS, team) + i, i < LONGEST ? (u8)name[i] : 0);
}

void write_teams(const BattleRequest& battle) {
    constexpr u16 COLOUR_OF_NO_TEAM = 3;
    const u16 players = how_many(battle, BattleTeam::PLAYER), computers = how_many(battle, BattleTeam::COMPUTER);
    setup::views.set(MATCH_SETUP, players);
    setup::players.set(MATCH_SETUP, players);
    setup::teams.set(MATCH_SETUP, (u16)(players + computers));
    setup::screens.set(MATCH_SETUP, players - 1u);
    for (u32 i = 0; i < TEAMS_IN_RECORD; i++) {
        const BattleTeam team = i < battle.teams.size() ? battle.teams[i] : BattleTeam{BattleTeam::NOBODY, COLOUR_OF_NO_TEAM, 0};
        setup::colours.set(MATCH_SETUP, i, team.colour);
        setup::stars.set(MATCH_SETUP, i, team.stars);
        setup::played_by.set(MATCH_SETUP, i, team.by);
        const u8 pad = pad_of(i, team.by);
        setup::pads.set(MATCH_SETUP, i, pad);
        view::pad.set(view_at(i), pad);
        options::team_colours.set(OPTIONS, i, team.colour);
        options::team_stars.set(OPTIONS, i, (u8)team.stars);
        write_name(i);
    }
}

void write_length(const BattleRequest& battle) {
    const Length& length = LENGTHS[length_of(battle)];
    setup::steps_left.set(MATCH_SETUP, NONE);        // the clock starts when the battle has been loaded
    setup::time_limit.set(MATCH_SETUP, length.time);
    setup::points_limit.set(MATCH_SETUP, length.for_points ? POINTS_THAT_WIN[battle.type] : NONE);
}

void write_no_results() {
    constexpr u16 NOTHING = 0xFFFF;
    for (const Field<u16> field : {setup::map_of_result, setup::end_text, setup::prize_text, setup::bonus_prize_text})
        field.set(MATCH_SETUP, NOTHING);
}

// What the players chose, as the rows of the lists: the results and the next battle look at it
void write_choices(const BattleRequest& battle) {
    setup::chosen_type.set(MATCH_SETUP, (u16)battle.type);
    setup::chosen_map.set(MATCH_SETUP, (u16)battle.row);
    setup::chosen_toys.set(MATCH_SETUP, (u16)battle.toys);
    setup::chosen_length.set(MATCH_SETUP, (u16)length_of(battle));
    setup::versus.set(MATCH_SETUP, 1);
}

}  // namespace

void battle_setup_write(const BattleRequest& battle) {
    assert(battle.type < (u32)tbmap::BATTLE_TYPE_COUNT && battle.length <= FOR_POINTS);
    write_teams(battle);
    write_length(battle);
    write_choices(battle);
    write_no_results();
    setup::map.set(MATCH_SETUP, (u16)battle.map);
    setup::mission.set(MATCH_SETUP, (u16)battle.mission);
    setup::battle_type.set(MATCH_SETUP, (s16)tbmap::BATTLE_TYPES[battle.type].record);
    setup::word_12.set(MATCH_SETUP, setup::FIRST_TOYS + battle.toys);
    setup::tutorial.set(MATCH_SETUP, 0);
    setup::story.set(MATCH_SETUP, 0);
    mem_write32(GHOSTS, 0);
}
