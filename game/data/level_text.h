// level_text.h - how a map of the battles is laid out, from its text (levels/map_NN.txt, which levels/README.md describes) to the four
// files that a battle reads of it, as the disc had them. A level's other three, its pictures and models, are not ours.
#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace level_text {

// The text is not as it has to be: what() says on which line, and what is wrong
struct Error : std::runtime_error {
    Error(int line, const std::string& what) : std::runtime_error("line " + std::to_string(line) + ": " + what) {}
};

// The level's last four files, by name and in their order: what the battle finds there, the ground, the edges of high land,
// the kinds of ground
std::vector<std::pair<std::string, std::vector<uint8_t>>> files_of(const std::string& text);

} // namespace level_text
