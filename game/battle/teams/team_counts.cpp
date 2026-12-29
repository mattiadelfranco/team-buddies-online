// team_counts.cpp - what the battle counts for each team, and the awards the results give out of those numbers.
// ENG 8007A8C4-8007B2A0, hooked in recomp/teams.inc. The records are team_count in game_records.h.
#include "teams.h"
#include <algorithm>

using namespace team_count;

namespace {

// The awards of the results, in the order of the game's pictures for them
enum Award : u32 {
    HARMS_ITS_OWN, LIVES_LONG, KILLS_AND_LIVES, COLLECTS, DOES_IT_ALL, HUNTS_GHOSTS,
    DEFENDS, ATTACKS, WRECKS_SCENERY, DRIVES, FLIES, AWARDS
};
constexpr s32 LEAST_SCORE = 5000;                    // an award goes only to a score above it

struct Scores {
    u32 of[AWARDS][TEAMS];                           // u32: the sums go round as the game's do, and are compared as s32
};

void score_team(Scores& scores, u32 team, u32 teams) {
    const u32 counts = counts_of(team);
    const auto how_many = [counts](Counted what) { return (u32)counted(counts, what); };
    u32 all_kills = 0;
    for (u32 victim = 0; victim < teams; victim++) all_kills += kills(counts, victim);
    const u32 kills_of_own = kills(counts, team), kills_of_others = all_kills - kills_of_own;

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

namespace teams {

void count_death(CPU* c, u32 dead, u32 killer) {
    if (!dead) return;
    const u32 victim = team::number(unit::team(dead));
    if (victim < TEAMS) {
        const u32 counts = counts_of(victim);
        counted.set(counts, LOST, (u16)(counted(counts, LOST) + 1));
    }
    if (!killer) return;
    if (call_own(c, dead, own_routine::SORT) == SORT_BUDDY) {
        const u32 by = team::number(killer);
        if (by < TEAMS && victim < TEAMS) kills.set(counts_of(by), victim, (u16)(kills(counts_of(by), victim) + 1));
    } else {
        const bool ghost = call_own(c, dead, own_routine::SORT) == thing::GHOST;
        count_up(killer, ghost ? GHOSTS_KILLED : OTHERS_KILLED, 1);
    }
}

void count_wreck(u32 a_team, u32 wrecked) {
    count_up(a_team, scenery::flags(wrecked) & scenery::BASE ? BASES_WRECKED : SCENERY_WRECKED, 1);
}

void count_up(u32 a_team, u32 what, u32 how_many) {
    if (!a_team || team::number(a_team) >= TEAMS) return;
    const u32 counts = counts_of(team::number(a_team)), before = counted(counts, what);
    const u32 longest = (s32)how_many < (s32)before ? before : how_many;
    counted.set(counts, what, (u16)(what == LONGEST_LIFE ? longest : before + how_many));
}

void count_order(u32 a_team, u32 its_sound) {
    switch (its_sound) {
    case 261: case 263: break;                       // neither
    case 267: case 269: case 271: case 573: count_up(a_team, ORDERS_TO_DEFEND, 1); break;
    default: count_up(a_team, OTHER_ORDERS, 1);
    }
}

// Three are given, each to the highest score that is left
void give_awards(u32 how_many_teams) {
    const u32 teams = std::min(how_many_teams, TEAMS);
    if (teams < 2 || setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return;
    Scores scores = {};
    for (u32 team = 0; team < teams; team++) {
        for (u32 place = 0; place < AWARD_PLACES; place++)
            awards.set(counts_of(team), place, NO_AWARD);
        score_team(scores, team, teams);
    }
    for (u32 given = 0; given < AWARD_PLACES; given++) give_best_award(scores, teams);
}

void begin_counts() {
    for (u32 team = 0; team < TEAMS; team++) {
        const u32 counts = counts_of(team);
        for (u32 what = 0; what < COUNTED_THINGS; what++) counted.set(counts, what, 0);
        for (u32 victim = 0; victim < TEAMS; victim++) kills.set(counts, victim, 0);
        for (u32 place = 0; place < AWARD_PLACES; place++) awards.set(counts, place, NO_AWARD);
    }
}

}  // namespace teams

// ---------------------------------------------------------------- still called by their addresses (recomp/teams.inc)
void team_count_death(CPU* c) { teams::count_death(c, c->r[4], c->r[5]); }        // ENG 8007A8C4
void team_count_wreck(CPU* c) { teams::count_wreck(c->r[4], c->r[5]); }           // ENG 8007AA14
void team_count_up(CPU* c) { teams::count_up(c->r[4], c->r[5], c->r[6]); }        // ENG 8007AA5C
void team_count_order(CPU* c) { teams::count_order(c->r[4], c->r[5]); }           // ENG 8007AB04
void team_give_awards(CPU* c) { teams::give_awards(c->r[4]); }                    // ENG 8007AB94
void team_counts_begin(CPU*) { teams::begin_counts(); }                           // ENG 8007B2A0
