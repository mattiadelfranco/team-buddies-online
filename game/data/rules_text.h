// rules_text.h - the rules of a battle or a mission, from their text (levels/rules_NN.txt, which levels/README.md describes) to the
// mission script that a battle reads (game/battle/rules/mode_load.cpp), as the disc had it.
#pragma once
#include "text_file.h"
#include <string>
#include <vector>

namespace rules_text {

using text_file::Error;
std::vector<uint8_t> script_of(const std::string& text);

} // namespace rules_text
