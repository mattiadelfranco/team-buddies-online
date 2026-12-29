// copied_entries.cpp - the files of BUDDIES.DAT that the battles still read in the disc's own shape, each as it is. What our texts
// have is left out: how a level's map is laid out and what its ground shows, and the rules (levels/), the tables (values/), the measures
// of the models and the pictures (models/). So is what only the story and the disc's menus show.
#include "game_data.h"
#include "kept_parts.h"
#include "parts.h"
#include <algorithm>
#include <iterator>

namespace converter {
namespace {

struct Files { uint32_t first, last; };
template <size_t COUNT> bool is_one_of(const Files (&files)[COUNT], uint32_t number) {
    return std::any_of(std::begin(files), std::end(files), [number](const Files& some) { return some.first <= number && number <= some.last; });
}

// The story's screens and those of the loading, in three languages, and what the menus have: pictures, words, sounds. A battle opens
// none of them. The launcher shows the English loading pictures as the maps' covers, so those stay
constexpr uint32_t LOBBY = game_data::FIRST_LEVEL + game_data::LOBBY;   // a map that nothing opens
constexpr Files OF_MENUS[] = {{LOBBY, LOBBY}, {10, 10}, {12, 12}, {613, 663}, {684, 953}, {1254, 1268}};
// The ball of Bomb Ball; the units, the weapons, the vehicles, and the units in other clothes
constexpr Files OF_THINGS[] = {{3, 3}, {1005, 1253}};
// What things there are, how the computer decides, who begins where
constexpr Files OF_TABLES[] = {{4, 4}, {954, 1004}};
constexpr Files OF_SCREEN[] = {{0, 2}};                // what every battle has on its screen, a file for each language

// The letters, and the colours that a crate pad's squares take from their team. The port draws the pads without them, but a level's own
// picture for one has its name from the colours it takes the place of (game/renderer/texpack.h)
bool is_kept_of_screen(const std::string& name) {
    const auto ends_with = [&](const std::string& ending) { return name.size() >= ending.size() && name.compare(name.size() - ending.size(), ending.size(), ending) == 0; };
    return ends_with(".FNT") || ends_with("PADCLUTS.TIM");
}

// What the battles have of one
std::vector<uint8_t> kept_of(uint32_t number, std::vector<uint8_t> entry) {
    const bool is_ours = game_data::is_level(number) || game_data::is_rules(number) || is_one_of(OF_THINGS, number) ||
                         is_one_of(OF_TABLES, number);
    if (is_ours || is_one_of(OF_MENUS, number)) return {};
    if (is_one_of(OF_SCREEN, number)) return with_parts(entry, is_kept_of_screen);
    return entry;
}

} // namespace

void copy_entries(BuddiesDat& archive, GameFiles& files) {
    for (uint32_t number = 0; number < archive.count(); number++)
        files.add(game_data::entry_name(number), kept_of(number, archive.entry(number)));
}

} // namespace converter
