// battle_setup_test.cpp - test harness (TB_SETUP_CHECK=1): the record the menus leave for a battle against the one the port
// writes for the same battle (battle_setup.cpp). The log says where they differ. The memory stays the menus'.
#include "battle_setup.h"
#include "battle_setup_test.h"
#include "game_records.h"
#include "teams.h"
#include <cstdlib>
#include <optional>

namespace {

constexpr u32 WORDS = setup::pads.offset / 4;        // the pads are found by the game, whoever starts the battle
const u32 GHOSTS = ra(0x8004AA6Cu);                  // stands elsewhere, and is written with the record
std::optional<BattleRequest> s_asked;

std::vector<u32> record() {
    std::vector<u32> words;
    for (u32 i = 0; i < WORDS; i++) words.push_back(mem_read32(MATCH_SETUP + 4 * i));
    words.push_back(mem_read32(GHOSTS));
    return words;
}

void put(const std::vector<u32>& words) {
    for (u32 i = 0; i < WORDS; i++) mem_write32(MATCH_SETUP + 4 * i, words[i]);
    mem_write32(GHOSTS, words[WORDS]);
}

}  // namespace

bool battle_setup_is_checked() {
    static const bool checked = getenv("TB_SETUP_CHECK") != nullptr;
    return checked;
}

void battle_setup_asked(const BattleRequest& battle) { s_asked = battle; }

void battle_setup_check() {
    if (!s_asked || !battle_setup_is_checked()) return;
    const std::vector<u32> menus = record();
    put(std::vector<u32>(WORDS + 1, 0));
    battle_setup_write(*s_asked);
    const std::vector<u32> ours = record();
    put(menus);
    u32 different = 0;
    for (u32 i = 0; i <= WORDS; i++) {
        if (menus[i] == ours[i]) continue;
        different++;
        plog("battle setup: +%u is %08X from the menus and %08X from the port\n", 4 * i, menus[i], ours[i]);
    }
    plog("battle setup: %u of %u words differ\n", different, WORDS + 1);
    s_asked.reset();
}
