// disc_texts.h - what the disc has written in English. The words of the battles are the port's own (game/hud/battle_words.cpp),
// but for one long message that is read here
#pragma once
#include <string>
#include <vector>

namespace disc_texts {

std::vector<std::string> lines();    // what the game says, in the order of its table; empty: it does not read as that

}  // namespace disc_texts
