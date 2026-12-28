// ours.cpp - the rewrite: which families of the game's routines run as the port's own code (rec.h, "the rewrite").
#include "psx.h"

// The families named in a list like "crates,shots", as bits
u32 ours_families(const char* list) {
    static const struct { const char* name; u32 bit; } names[] = {
        {"rules", OURS_RULES}, {"crates", OURS_CRATES}, {"shots", OURS_SHOTS}, {"weapons", OURS_WEAPONS},
        {"vehicles", OURS_VEHICLES}, {"units", OURS_UNITS}, {"teams", OURS_TEAMS}, {"ai", OURS_AI},
        {"physics", OURS_PHYSICS}, {"battle", OURS_BATTLE}, {"view", OURS_VIEW}, {"tutorial", OURS_TUTORIAL},
        {"lists", OURS_LISTS}, {"effects", OURS_EFFECTS}, {"species", OURS_SPECIES}, {"all", ~0u}};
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

// The families that run as the port's own code for everyone. A family comes here when all its routines are written and
// whole battles, missions and a snapshot carried on leave the same memory with it on as with it off
// (tools/same_run.py, a game built with RECOMP_FLAGS=--clear-frames).
constexpr u32 OURS_FOR_ALL =
    OURS_SHOTS | OURS_UNITS | OURS_WEAPONS | OURS_CRATES | OURS_TEAMS | OURS_LISTS | OURS_BATTLE | OURS_AI |
    OURS_VIEW | OURS_RULES | OURS_EFFECTS | OURS_PHYSICS | OURS_VEHICLES;

// TB_OURS (test harness) adds the families it names to those: "crates,ai", or "all". A list that begins with "none"
// starts from no family instead: "none" is the game's own routines everywhere, "none,crates" the crates alone.
static u32 ours_at_start(const char* list) {
    if (!list || !*list) return OURS_FOR_ALL;
    constexpr size_t NONE = 4;
    const bool from_none = strncmp(list, "none", NONE) == 0 && (list[NONE] == 0 || list[NONE] == ',');
    return (from_none ? 0 : OURS_FOR_ALL) | ours_families(list);
}

u32 g_ours = ours_at_start(getenv("TB_OURS"));

// main.cpp, before the game starts
void ours_log() {
    plog("rewrite: families %03X run as the port's own code (%03X for everyone, the rest by TB_OURS)\n", g_ours, OURS_FOR_ALL);
}
