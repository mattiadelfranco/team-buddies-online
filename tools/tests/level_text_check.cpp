// level_text_check.cpp - game/data/level_text.* and level_times.*: writes the five files of a level's text into a folder, each by its name, and
// the settings of one map alone with its times, and prints their names in their order (test_level_text.py).   level_text_check <text> <folder>
#include "../../game/data/level_times.h"
#include <cstdio>
#include <fstream>
#include <iterator>

int main(int count, char** words) {
    if (count != 3) return 2;
    std::ifstream in(words[1], std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    std::vector<uint8_t> one_map(4 + 128 + 3 * 4);     // its record, and three tables without a row
    one_map[0] = 1;
    try {
        const level_text::Files made = level_text::files_of(text);
        std::vector<level_text::NamedFile> files = {made.first};
        files.insert(files.end(), made.last.begin(), made.last.end());
        files.emplace_back("LEVELS.BIN", level_times::with_times(one_map, {{0, level_text::times_of(text)}}));
        for (const auto& [name, bytes] : files) {
            std::ofstream(std::string(words[2]) + "/" + name, std::ios::binary).write((const char*)bytes.data(), (std::streamsize)bytes.size());
            printf("%s\n", name.c_str());
        }
    } catch (const level_text::Error& error) {
        printf("%s\n", error.what());
        return 1;
    }
    return 0;
}
