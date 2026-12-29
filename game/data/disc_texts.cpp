// disc_texts.cpp - see disc_texts.h
#include "disc_texts.h"
#include "archive.h"
#include "disc_files.h"
#include "game/console/psx.h"
#include <algorithm>

// Lines of CR LF; one that begins with '#' is a comment
std::vector<std::string> disc_texts::lines() {
    constexpr size_t LINES = 281;
    std::vector<std::string> lines;
    std::vector<u8> bytes;
    if (!disc_file(archive::TEXT, bytes)) return lines;
    const std::string text(bytes.begin(), bytes.end());
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\0')) line.pop_back();
        if (!line.empty() && line[0] != '#') lines.push_back(line);
    }
    if (lines.size() == LINES) return lines;
    plog("texts: the disc's text has %zu lines, not %zu: left alone\n", lines.size(), LINES);
    return {};
}
