// map_needs.h - the oldest version of the game that a custom level plays on, by what the level uses and not by who made it: the maps
// server tells it to the launchers, and one that is older says to update instead of getting a map that would not play as it was made.
//
// Something new that a level can have (a field of its manifest, a file of its package, a thing on the map) is a line in map_needs.cpp,
// with the version that brings it.
#pragma once
#include "shared/tbmap.h"
#include <string>
#include <vector>

namespace map_needs {

const char* const WITHOUT_DISC = "0.20.0-beta1";     // the first that takes maps without the disc: none needs less

struct News {
    const char* version;                             // as CHANGELOG.md has it: "0.21.0", "0.21.0-beta2"
    bool (*used_by)(const tbmap::Map& map);
};

std::string oldest_game(const tbmap::Map& map);
std::string oldest_game(const tbmap::Map& map, const std::vector<News>& news);

// a version as players read it: "0.20" for 0.20.0, "0.20 beta 2" for 0.20.0-beta2
std::wstring in_words(const std::string& version);
// the same without the beta, for who has it or a later one already: "0.20" for 0.20.0-beta2
std::wstring release_in_words(const std::string& version);
bool newer(const std::string& version, const std::string& than);     // what is no version is newer than none

} // namespace map_needs
