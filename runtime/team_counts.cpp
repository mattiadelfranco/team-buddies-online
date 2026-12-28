// team_counts.cpp - what the battle counts for each team, and the awards the results give out of those numbers.
// ENG 8007A8C4-8007B2A0, hooked in recomp/teams.inc. The records are team_count in game_records.h.
#include "tbmap.h"
#include "teams.h"

using namespace team_count;

// Where it is counted how many Buddies of `victim` a team has killed. The record holds four teams, the fifth to the
// eighth are elsewhere. In a battle of four a Buddy of one of the level's groups would be counted over what follows: the game
// does not look, and has no such Buddies
u32 kills_at(u32 team, u32 victim) {
    if (!g_six || victim < TEAMS_BY_GAME) return kills.at(counts_of(team), victim);
    constexpr u32 LATE_KILLS = 0x8000B300u, SIZE_OF_LATE = 8;    // six.cpp, KILLS
    return LATE_KILLS + team * SIZE_OF_LATE + (victim - TEAMS_BY_GAME) * 2;
}

namespace {

const u32 ROUTINE_ADD = ra(0x8007AA5Cu);             // team_count_up, below

inline u32 most_teams() { return g_six ? six_rows() : TEAMS_BY_GAME; }

void count_up(CPU* c, u32 team, u32 what) {
    c->r[6] = 1;
    call_game(c, ROUTINE_ADD, team, what);
}

// The awards of the results, in the order of the game's pictures for them
enum Award : u32 {
    HARMS_ITS_OWN, LIVES_LONG, KILLS_AND_LIVES, COLLECTS, DOES_IT_ALL, HUNTS_GHOSTS,
    DEFENDS, ATTACKS, WRECKS_SCENERY, DRIVES, FLIES, AWARDS
};
constexpr s32 LEAST_SCORE = 5000;                    // an award goes only to a score above it

struct Scores {
    u32 of[AWARDS][tbmap::MOST_TEAMS];                      // u32: the sums go round as the game's do, and are compared as s32
};

void score_team(Scores& scores, u32 team, u32 teams) {
    const u32 counts = counts_of(team);
    const auto how_many = [counts](Counted what) { return (u32)counted(counts, what); };
    u32 all_kills = 0;
    for (u32 victim = 0; victim < teams; victim++) all_kills += mem_read16(kills_at(team, victim));
    const u32 kills_of_own = mem_read16(kills_at(team, team)), kills_of_others = all_kills - kills_of_own;

    const u32 harms_its_own = 400 * how_many(HARM_TO_OWN_SIDE) + 2000 * kills_of_own;
    scores.of[HARMS_ITS_OWN][team] = harms_its_own;
    scores.of[LIVES_LONG][team] = 30 * how_many(LONGEST_LIFE) + 8 * how_many(LOOSE_CRATES_OPENED) - (u32)((s32)harms_its_own / 2);
    scores.of[KILLS_AND_LIVES][team] = 1800 * kills_of_others - 6000 * how_many(LOST);
    scores.of[COLLECTS][team] = 200 * how_many(CRATES_PUT_ON_PAD) + 90 * how_many(LOOSE_CRATES_OPENED);
    scores.of[DOES_IT_ALL][team] = how_many(HARM_DONE) + 1000 * all_kills + 600 * how_many(LOST) +
                                   800 * how_many(GHOSTS_KILLED) + 800 * how_many(OTHERS_KILLED);
    scores.of[HUNTS_GHOSTS][team] = 3000 * how_many(GHOSTS_KILLED);
    scores.of[DEFENDS][team] = 5000 + 1000 * how_many(ORDERS_TO_DEFEND) - 1000 * how_many(OTHER_ORDERS) - 2000 * kills_of_others;
    scores.of[ATTACKS][team] = 500 * how_many(OTHER_ORDERS) - 500 * how_many(ORDERS_TO_DEFEND) + 1000 * kills_of_others;
    scores.of[WRECKS_SCENERY][team] = 700 * how_many(SCENERY_WRECKED) + 2500 * how_many(BASES_WRECKED);
    scores.of[DRIVES][team] = 40 * how_many(TIMES_IN_VEHICLE);
    scores.of[FLIES][team] = 40 * how_many(TIMES_IN_THE_AIR);
}

// The highest score of all gives its award to its team, and that award is gone for the others
void give_best_award(Scores& scores, u32 teams) {
    s32 best = LEAST_SCORE;
    u32 best_award = AWARDS, best_team = 0;
    for (u32 award = 0; award < AWARDS; award++)
        for (u32 team = 0; team < teams; team++)
            if ((s32)scores.of[award][team] > best) {
                best = (s32)scores.of[award][team];
                best_award = award;
                best_team = team;
            }
    if (best_award == AWARDS) return;
    for (u32& score : scores.of[best_award]) score = 0;
    const u32 counts = counts_of(best_team);
    for (u32 place = 0; place < AWARD_PLACES; place++)
        if (awards(counts, place) == NO_AWARD) {
            awards.set(counts, place, (u16)best_award);
            return;
        }
}

}

// ENG 8007A8C4 (a dead unit, the team that hit it last or 0): the death is counted for its own team, and for the other what
// it has killed
bool team_count_death(CPU* c) {
    const u32 dead = c->r[4], killer = c->r[5];
    if (!dead) return true;
    const u32 victim = team::number(unit::team(dead));
    if (victim < most_teams()) {
        const u32 counts = counts_of(victim);
        counted.set(counts, LOST, (u16)(counted(counts, LOST) + 1));
    }
    if (!killer) return true;
    if (call_own(c, dead, own_routine::SORT) == SORT_BUDDY) {
        const u32 by = team::number(killer);
        if (by < most_teams()) mem_write16(kills_at(by, victim), (u16)(mem_read16(kills_at(by, victim)) + 1));
    } else {
        const bool ghost = call_own(c, dead, own_routine::SORT) == thing::GHOST;
        count_up(c, killer, ghost ? GHOSTS_KILLED : OTHERS_KILLED);
    }
    return true;
}

// ENG 8007AA14 (the team that wrecked it, a piece of scenery)
bool team_count_wreck(CPU* c) {
    count_up(c, c->r[4], scenery::flags(c->r[5]) & scenery::BASE ? BASES_WRECKED : SCENERY_WRECKED);
    return true;
}

// ENG 8007AA5C (a team or 0, what, how many): added to what the team has of it; how long a member has lived is not added,
// the longest counts
bool team_count_up(CPU* c) {
    const u32 a_team = c->r[4], what = c->r[5], how_many = c->r[6];
    if (!a_team || team::number(a_team) >= most_teams()) return true;
    const u32 counts = counts_of(team::number(a_team)), before = counted(counts, what);
    const u32 longest = (s32)how_many < (s32)before ? before : how_many;
    counted.set(counts, what, (u16)(what == LONGEST_LIFE ? longest : before + how_many));
    return true;
}

// ENG 8007AB04 (a team, the sound of an order its player gave)
bool team_count_order(CPU* c) {
    switch (c->r[5]) {
    case 261: case 263: break;                       // neither
    case 267: case 269: case 271: case 573: count_up(c, c->r[4], ORDERS_TO_DEFEND); break;
    default: count_up(c, c->r[4], OTHER_ORDERS);
    }
    return true;
}

// ENG 8007AB94 (how many teams), as the battle is over: each team's awards for the results. Three are given, each to the
// highest score that is left; a mission has none
bool team_give_awards(CPU* c) {
    const u32 teams = c->r[4] < most_teams() ? c->r[4] : most_teams();
    if (teams < 2 || setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return true;
    Scores scores = {};
    for (u32 team = 0; team < teams; team++) {
        for (u32 place = 0; place < AWARD_PLACES; place++)
            awards.set(counts_of(team), place, NO_AWARD);
        score_team(scores, team, teams);
    }
    for (u32 given = 0; given < AWARD_PLACES; given++) give_best_award(scores, teams);
    return true;
}

// ENG 8007B2A0: nothing counted and no awards, as a battle starts
bool team_counts_begin(CPU*) {
    if (g_six) six_kill_reset();
    for (u32 team = 0; team < most_teams(); team++) {
        const u32 counts = counts_of(team);
        for (u32 what = 0; what < COUNTED_THINGS; what++) counted.set(counts, what, 0);
        for (u32 victim = 0; victim < TEAMS_BY_GAME; victim++) kills.set(counts, victim, 0);
        for (u32 place = 0; place < AWARD_PLACES; place++) awards.set(counts, place, NO_AWARD);
    }
    return true;
}
