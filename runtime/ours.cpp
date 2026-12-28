// ours.cpp - the rewrite: which families of the game's routines run as the port's own code (rec.h, "the rewrite").
#include "psx.h"

// The families named in a list like "crates,shots", as bits
u32 ours_families(const char* list) {
    static const struct { const char* name; u32 bit; } names[] = {
        {"rules", OURS_RULES}, {"crates", OURS_CRATES}, {"shots", OURS_SHOTS}, {"weapons", OURS_WEAPONS},
        {"vehicles", OURS_VEHICLES}, {"units", OURS_UNITS}, {"teams", OURS_TEAMS}, {"ai", OURS_AI},
        {"physics", OURS_PHYSICS}, {"battle", OURS_BATTLE}, {"view", OURS_VIEW}, {"tutorial", OURS_TUTORIAL},
        {"lists", OURS_LISTS}, {"effects", OURS_EFFECTS}, {"start", OURS_START}, {"types", OURS_TYPES},
        {"turn", OURS_TURN}, {"ground", OURS_GROUND}, {"scenery", OURS_SCENERY}, {"bodies", OURS_BODIES}, {"models", OURS_MODELS},
        {"all", ~0u}};
    u32 on = 0;
    for (const char* p = list; p && *p;) {
        const char* end = strchr(p, ',');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        for (const auto& x : names)
            if (strlen(x.name) == n && memcmp(x.name, p, n) == 0) on |= x.bit;
        p = end ? end + 1 : p + n;
    }
    return on;
}

// TB_OURS (test harness) adds the families it names to those that are on for everyone (rec.h, OURS_FOR_ALL): "tutorial",
// or "all". Those of everyone are never off: they keep the records of the teams (team_table.h) in a place and a shape
// the game's own routines do not know.
u32 g_ours = OURS_FOR_ALL | ours_families(getenv("TB_OURS"));

// main.cpp, before the game starts. False: this game cannot do what the test harness asks of it. The players' game holds
// none of the game's own routines that a family on for everyone replaces (rec.h, OURS_WITHOUT_THE_GAMES_OWN), and
// TB_OURS_CHECK and TB_ROUTINE_TEST run those: a comparison there would be ours against ours.
bool ours_start() {
    const bool asks_the_games_own = getenv("TB_OURS_CHECK") || getenv("TB_ROUTINE_TEST");
    if (OURS_WITHOUT_THE_GAMES_OWN && asks_the_games_own) {
        plog("rewrite: TB_OURS_CHECK and TB_ROUTINE_TEST need a game built whole from the disc (build.sh all): "
             "this one has left out the game's own routines of the families %03X\n", OURS_WITHOUT_THE_GAMES_OWN);
        return false;
    }
    plog("rewrite: families %03X run as the port's own code (%03X for everyone, the rest by TB_OURS)\n", g_ours, OURS_FOR_ALL);
    return true;
}
