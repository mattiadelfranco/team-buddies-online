// chat_text.h - what a line of the online chat may hold, for the launcher's room and the battle alike: up to LETTERS of the
// letters that the game's own font draws (Latin-1: English, Italian, Spanish, French, German...), kept and sent as UTF-8.
#pragma once
#include <cstddef>
#include <string>

namespace chat_text {

inline constexpr size_t LETTERS = 80, BYTES = 2 * LETTERS; // a letter of these takes two bytes at most

inline bool is_allowed(char32_t letter) { return (letter >= ' ' && letter <= '~') || (letter > 0xA0 && letter <= 0xFF && letter != 0xAD); }
inline bool continues(char byte) { return ((unsigned char)byte & 0xC0) == 0x80; } // a letter's second byte

inline size_t letters(const std::string& line) {
    size_t n = 0;
    for (const char byte : line) n += !continues(byte);
    return n;
}

// The letter goes at the end of the line being written; false: not one of ours, no room, or a space before anything else
inline bool add(std::string& line, char32_t letter) {
    if (letter == 0x2019) letter = '\''; // the apostrophe that phones and Macs write
    if (!is_allowed(letter) || letters(line) >= LETTERS || (letter == ' ' && line.empty())) return false;
    if (letter < 0x80) line += (char)letter;
    else {
        line += (char)(0xC0 | letter >> 6);
        line += (char)(0x80 | (letter & 0x3F));
    }
    return true;
}

inline void drop_last(std::string& line) {
    while (!line.empty() && continues(line.back())) line.pop_back();
    if (!line.empty()) line.pop_back();
}

// The line as it may be shown, whatever came from outside: other letters are left out, and the spaces at its ends
inline std::string clean(const char* text, size_t most) {
    std::string line;
    for (size_t i = 0; i < most && text[i]; i++) {
        const unsigned char byte = (unsigned char)text[i];
        if (byte < 0x80) add(line, byte);
        else if ((byte == 0xC2 || byte == 0xC3) && i + 1 < most && continues(text[i + 1])) add(line, (char32_t)((byte & 3) << 6 | (text[++i] & 0x3F)));
    }
    while (!line.empty() && line.back() == ' ') line.pop_back();
    return line;
}

} // namespace chat_text
