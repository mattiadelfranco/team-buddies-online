// pad_names.cpp - see pad_names.h
#include "pad_names.h"
#include "known_tiles.h"
#include "tile_drawing.h"
#include "shared/team_colours.h"
#include <array>
#include <map>

namespace ground {
namespace {

using Names = std::array<uint64_t, team_colours::COLOURS>;   // by the team's colour
const std::map<uint64_t, Names> NAMES = {
#include "pad_names.inc"
};

} // namespace

uint64_t name_of_pad(const TileDots& dots, int colour) {
    const KnownTile* const drawn = drawn_tile({dots, {}});
    const auto pad = NAMES.find(drawn ? drawn->picture : hash_of(dots));
    return pad == NAMES.end() ? 0 : pad->second.at((size_t)colour);
}

} // namespace ground
