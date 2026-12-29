// battle_words.h - what a battle says by a number, as words in the player's language, Latin-1 (battle_words.cpp)
#pragma once
#include "game/console/psx.h"
#include <string>

std::string words_of_message(u32 number);    // messages::Number; empty: a level asks for one that there is not
std::string words_of_award(u32 number);      // of the table of the results
