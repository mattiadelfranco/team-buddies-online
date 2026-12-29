// disc_texts.h - the words that the disc has, in each of its languages: 0 English, 1 Italian, 2 Spanish
#pragma once
#include <string>
#include <vector>

namespace disc_texts {

constexpr int LANGUAGES = 3;

std::vector<std::string> lines(int language);        // what the game says, in the order of its table; empty: it does not read as that
std::vector<std::string> level_names(int language);  // in capitals, Latin-1, in the order of the missions; empty: as above

}  // namespace disc_texts
