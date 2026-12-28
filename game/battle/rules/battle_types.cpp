// battle_types.cpp - the types of battle: for each a card that says what sets it apart. The game asks its cards
// (recomp/battle_types.inc) where it used to compare the type's number, so one more type is one more card.
#include "game/battle/memory/game_records.h"
#include "shared/tbmap.h"

namespace {

struct Card {
    const char* name;
    u32 traits;                                      // battle_trait, a bit each
};

template <class... Traits> constexpr u32 with(Traits... traits) { return ((1u << traits) | ...); }

using namespace battle_trait;

// In the order of setup::BattleType: a type's number is the place of its card
constexpr Card CARDS[] = {
    {"story", with(IS_MISSION, SENDS_UNITS)},
    {"death match", with(GHOSTS, ENDS_WITHOUT_PLAYERS, SHOWS_COUNTERS, SHUFFLED_TEAMS, BARE_GROUND, HIDDEN_POWERUPS)},
    {"capture", with(CAPTIVES, SENDS_UNITS, NEVER_BEATEN, BARE_GROUND, HIDDEN_POWERUPS)},
    {"domination", with(HELD_ZONES, NEVER_BEATEN, SHUFFLED_TEAMS, BARE_GROUND, HIDDEN_POWERUPS)},
    {"bomb ball", with(BALL, NO_STUNS, NEVER_BEATEN)},
};
static_assert(sizeof CARDS / sizeof *CARDS == setup::BOMB_BALL + 1);
static_assert(sizeof CARDS / sizeof *CARDS == tbmap::BATTLE_TYPE_COUNT + 1, "the story, and each type that levels and rooms have");

}  // namespace

bool battle_type_has(u32 type, u32 trait) {
    return type < sizeof CARDS / sizeof *CARDS && (CARDS[type].traits >> trait & 1);
}
