// rules_text_check.cpp - game/data/rules_text.*: writes the mission script of a text into a file (test_rules_text.py).
//   rules_text_check <text> <script>
#include "../../game/data/rules_text.h"
#include <cstdio>
#include <fstream>
#include <iterator>

int main(int count, char** words) {
    if (count != 3) return 2;
    std::ifstream in(words[1], std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(in), {}};
    try {
        const std::vector<uint8_t> script = rules_text::script_of(text);
        std::ofstream(words[2], std::ios::binary).write((const char*)script.data(), (std::streamsize)script.size());
    } catch (const rules_text::Error& error) {
        printf("%s\n", error.what());
        return 1;
    }
    return 0;
}
