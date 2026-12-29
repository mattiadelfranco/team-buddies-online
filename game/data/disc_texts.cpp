// disc_texts.cpp - see disc_texts.h
#include "disc_texts.h"
#include "archive.h"
#include "bundles.h"
#include "disc_files.h"
#include "game/console/psx.h"
#include "shared/tbmap.h"
#include <algorithm>

namespace {

constexpr size_t LINES = 281, FEWEST_LEVELS = 32;

// Latin-1: its small letters are 32 after the capitals, but for the sign of division and the y with two dots
u8 capital(u8 letter) {
    const bool small_letter = (letter >= 'a' && letter <= 'z') || (letter >= 0xE0 && letter < 0xFF && letter != 0xF7);
    return small_letter ? (u8)(letter - 0x20) : letter;
}

// "_C" in a name begins a line, any other blank is a space
std::string level_name(const std::string& text) {
    std::string name;
    for (size_t i = 0; i < text.size(); i++) {
        u8 letter = (u8)text[i];
        if (letter == '_') { i++; letter = ' '; }
        if (letter > ' ') name += (char)capital(letter);
        else if (!name.empty() && name.back() != ' ') name += ' ';
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

}  // namespace

// Lines of CR LF; one that begins with '#' is a comment
std::vector<std::string> disc_texts::lines(int language) {
    std::vector<std::string> lines;
    std::vector<u8> bytes;
    if (language < 0 || language >= LANGUAGES || !disc_file(archive::TEXT + (u32)language, bytes)) return lines;
    const std::string text(bytes.begin(), bytes.end());
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\0')) line.pop_back();
        if (!line.empty() && line[0] != '#') lines.push_back(line);
    }
    if (lines.size() == LINES) return lines;
    plog("texts: the text of language %d has %zu lines, not %zu: left alone\n", language, lines.size(), LINES);
    return {};
}

// A name is "=_C<name>#"
std::vector<std::string> disc_texts::level_names(int language) {
    std::vector<std::string> names;
    std::vector<u8> bytes;
    Bundle files;
    if (language < 0 || !disc_file(archive::LEVEL_NAMES, bytes) || !tbmap::read_bind(bytes, files) || (size_t)language >= files.size()) return names;
    const std::string text(files[(size_t)language].second.begin(), files[(size_t)language].second.end());
    for (size_t at = 0, end; (at = text.find('=', at)) != std::string::npos && (end = text.find('#', at)) != std::string::npos; at = end)
        names.push_back(level_name(text.substr(at + 1, end - at - 1)));
    if (names.size() >= FEWEST_LEVELS) return names;
    plog("texts: %zu level names in language %d, not as expected: left alone\n", names.size(), language);
    return {};
}
