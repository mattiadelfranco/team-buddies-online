// ours.cpp - the rewrite: which families of the game's routines run as the port's own code (rec.h, "the rewrite").
#include "game/console/psx.h"

namespace {
// "all": those that leave the memory as the game's own routines do. OURS_DRAWN does not, it leaves the game's drawing out: only by its name
const u32 EVERY_FAMILY = ~(u32)OURS_DRAWN;
const struct { const char* name; u32 bit; } FAMILY_NAMES[] = {
    {"rules", OURS_RULES}, {"crates", OURS_CRATES}, {"shots", OURS_SHOTS}, {"weapons", OURS_WEAPONS},
    {"vehicles", OURS_VEHICLES}, {"units", OURS_UNITS}, {"teams", OURS_TEAMS}, {"ai", OURS_AI},
    {"physics", OURS_PHYSICS}, {"battle", OURS_BATTLE}, {"view", OURS_VIEW},
    {"lists", OURS_LISTS}, {"effects", OURS_EFFECTS}, {"start", OURS_START}, {"types", OURS_TYPES},
    {"turn", OURS_TURN}, {"ground", OURS_GROUND}, {"scenery", OURS_SCENERY}, {"bodies", OURS_BODIES},
    {"models", OURS_MODELS}, {"species", OURS_SPECIES}, {"sounds", OURS_SOUNDS}, {"drawn", OURS_DRAWN}, {"all", EVERY_FAMILY}};

// The families a word names, as bits; 0 when it names none
u32 families_named(const char* word, size_t length) {
    for (const auto& family : FAMILY_NAMES)
        if (strlen(family.name) == length && memcmp(family.name, word, length) == 0) return family.bit;
    return 0;
}

// Gives each word of a list like "crates,shots" to `take`, with its length
template <typename Take> void each_word(const char* list, Take take) {
    for (const char* word = list; word && *word;) {
        const char* comma = strchr(word, ',');
        const size_t length = comma ? (size_t)(comma - word) : strlen(word);
        take(word, length);
        word = comma ? comma + 1 : word + length;
    }
}

// Whether a word of TB_OURS changes nothing, and the line of the log that says why. A game started with such a word
// runs as one started without it: a comparison of the two (tools/same_run.py) would say SAME and have compared nothing.
bool changes_nothing(const char* word, size_t length) {
    const u32 families = families_named(word, length);
    if (!families) {
        plog("rewrite: TB_OURS names \"%.*s\", which is no family\n", (int)length, word);
        return true;
    }
    if (families != EVERY_FAMILY && (families & OURS_FOR_ALL)) {
        plog("rewrite: TB_OURS names \"%.*s\", a family that is on for everyone already: to prove a change to it, "
             "compare a game built before the change with one built after (tools/same_run.py BEFORE AFTER DISC)\n",
             (int)length, word);
        return true;
    }
    return false;
}
}

// The families named in a list like "crates,shots", as bits
u32 ours_families(const char* list) {
    u32 on = 0;
    each_word(list, [&](const char* word, size_t length) { on |= families_named(word, length); });
    return on;
}

// TB_OURS (test harness) adds the families it names to those that are on for everyone (rec.h, OURS_FOR_ALL),
// or "all". Those of everyone are never off: they keep the records of the teams (team_table.h) in a place and a shape
// the game's own routines do not know.
u32 g_ours = OURS_FOR_ALL | ours_families(getenv("TB_OURS"));

// main.cpp, before the game starts. False: this game cannot do what the test harness asks of it, or a word of TB_OURS
// asks for nothing (changes_nothing). The players' game holds none of the game's own routines that a family on for
// everyone replaces (rec.h, OURS_WITHOUT_THE_GAMES_OWN), and TB_OURS_CHECK and TB_ROUTINE_TEST run those: a comparison
// there would be ours against ours.
bool ours_start() {
    const bool asks_the_games_own = getenv("TB_OURS_CHECK") || getenv("TB_ROUTINE_TEST");
    if (OURS_WITHOUT_THE_GAMES_OWN && asks_the_games_own) {
        plog("rewrite: TB_OURS_CHECK and TB_ROUTINE_TEST need a game built whole from the disc (build.sh all): "
             "this one has left out the game's own routines of the families %03X\n", OURS_WITHOUT_THE_GAMES_OWN);
        return false;
    }
    bool a_word_changes_nothing = false;
    each_word(getenv("TB_OURS"), [&](const char* word, size_t length) {
        if (changes_nothing(word, length)) a_word_changes_nothing = true;
    });
    if (a_word_changes_nothing) return false;
    plog("rewrite: families %03X run as the port's own code (%03X for everyone, the rest by TB_OURS)\n", g_ours, OURS_FOR_ALL);
    return true;
}
