// disc_voices.h - what the player's own disc is still asked for in battles, and only heard: the Buddies' voices and the songs they sing.
// converter/ made files of ours of them, game_data/. They may not be there, all of them or some: then those are not heard, and the
// battle goes as it does for who has them.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace disc_voices {

void open();                                          // finds which there are

std::vector<u8> file(const std::string& name);        // by its name there (converter/game_data.h); empty: it is not there, or not whole
std::string path_of(const std::string& name);         // where it is, for what reads it piece by piece; empty: it is not there

} // namespace disc_voices
