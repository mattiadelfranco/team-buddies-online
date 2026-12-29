// level_text_check.cpp - game/data/level_text.*: writes the four files of a level's text into a folder, each by its name, and prints
// their names in their order (test_level_text.py).   level_text_check <text> <folder>
#include "../../game/data/level_text.h"
#include <cstdio>
#include <fstream>
#include <iterator>

int main(int count, char** words) {
    if (count != 3) return 2;
    std::ifstream in(words[1], std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    try {
        for (const auto& [name, bytes] : level_text::files_of(text)) {
            std::ofstream(std::string(words[2]) + "/" + name, std::ios::binary).write((const char*)bytes.data(), (std::streamsize)bytes.size());
            printf("%s\n", name.c_str());
        }
    } catch (const level_text::Error& error) {
        printf("%s\n", error.what());
        return 1;
    }
    return 0;
}
