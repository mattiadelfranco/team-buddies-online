// story_options.cpp - the battles took their options from the story's save, a memory card's file that only the story's game
// writes (branch stable-0.19). They are settings of the port now (BattleOptions); this takes over, once, what a player had
// chosen there.
//
// The save is a file with the console's own name for it. After its title and icon it has the game's data three times over:
// options first, the story's progress behind them. The third counts when the first two are not the same, as for the game.
#include "story_options.h"
#include "game/data/the_disc.h"
#include "game/recompiled/rec.h"
#include "shared/files.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <vector>

namespace {

const char* const SAVE = "BESCES-02986Buddies.bin";
constexpr size_t TITLE_BYTES = 256, DATA_BYTES = 2560, COPIES = 3;

// Where each option is in the data, whose numbers have their low byte first. Four players have theirs
namespace saved {
constexpr size_t CONTROLS = 12, VIBRATION = 28, MUSIC = 92, EFFECTS = 94, SPEECH = 96;   // the first two: 4 bytes a player; the others 2
constexpr size_t AUTOSWITCH = 80;                    // a byte a player
constexpr int PLAYERS = 4;
}

std::vector<u8> read_whole(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const u8* sound_copy(const std::vector<u8>& save) {
    if (save.size() < TITLE_BYTES + COPIES * DATA_BYTES || save[0] != 'S' || save[1] != 'C') return nullptr;
    const u8* const first = &save[TITLE_BYTES];
    return std::equal(first, first + DATA_BYTES, first + DATA_BYTES) ? first : first + 2 * DATA_BYTES;
}

u8 percent(const u8* number) {
    constexpr int LOUDEST = 2048;
    return (u8)std::lround(std::min(number[0] | number[1] << 8, LOUDEST) * 100.0 / LOUDEST);
}

}  // namespace

bool story_options(const std::string& saves, BattleOptions& options) {
    const std::vector<u8> save = read_whole(saves + PATH_SEP + the_disc::CODE + PATH_SEP + SAVE);
    const u8* const data = sound_copy(save);
    if (!data) return false;
    for (int i = 0; i < saved::PLAYERS; i++) {
        BattleOptions::Player& player = options.player[i];
        player.controls = data[saved::CONTROLS + 4 * i];   // one with buttons of his own gets type A: the launcher's page has those
        player.vibration = data[saved::VIBRATION + 4 * i];
        player.autoswitch = data[saved::AUTOSWITCH + i];
    }
    options.music = percent(data + saved::MUSIC);
    options.effects = percent(data + saved::EFFECTS);
    options.speech = percent(data + saved::SPEECH);
    options = battle_options_kept(options);
    return true;
}
