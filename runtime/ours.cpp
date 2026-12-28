// ours.cpp - the rewrite: which families of the game's routines run as the port's own code (rec.h, "the rewrite").
#include "psx.h"

static u32 from_env() {
    static const struct { const char* name; u32 bit; } names[] = {
        {"rules", OURS_RULES}, {"crates", OURS_CRATES}, {"shots", OURS_SHOTS}, {"weapons", OURS_WEAPONS},
        {"vehicles", OURS_VEHICLES}, {"units", OURS_UNITS}, {"teams", OURS_TEAMS}, {"ai", OURS_AI},
        {"physics", OURS_PHYSICS}, {"all", ~0u}};
    u32 on = 0;
    for (const char* p = getenv("TB_OURS"); p && *p;) {
        const char* end = strchr(p, ',');
        const size_t n = end ? (size_t)(end - p) : strlen(p);
        for (const auto& x : names)
            if (strlen(x.name) == n && memcmp(x.name, p, n) == 0) on |= x.bit;
        p = end ? end + 1 : p + n;
    }
    return on;
}

u32 g_ours = from_env();

// main.cpp, before the game starts
void ours_log() {
    if (g_ours) plog("rewrite: families %03X run as the port's own code (TB_OURS)\n", g_ours);
}
