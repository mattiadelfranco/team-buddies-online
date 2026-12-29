// pad_names.cpp - see pad_names.h
#include "pad_names.h"
#include "shared/team_colours.h"
#include <array>
#include <map>

namespace {

using Names = std::array<uint64_t, team_colours::COLOURS>;   // by the team's colour
const std::map<uint64_t, Names> NAMES = {
#include "pad_names.inc"
};

} // namespace

uint64_t name_of_pad(uint64_t dots, int colour) {
    const auto pad = NAMES.find(dots);
    return pad == NAMES.end() ? 0 : pad->second.at((size_t)colour);
}
