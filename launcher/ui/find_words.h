// find_words.h - what is typed in a search, looked for in a name: each of its words anywhere there, in any order, whether
// letters are capitals or have accents or not
#pragma once
#include <sstream>
#include <string>

namespace find_words {

// The letter as it is compared: small, and without its accent if it is one of Latin-1's
inline wchar_t plain(wchar_t letter) {
    constexpr wchar_t FIRST = 0xC0, LAST = 0xFF;   // from here on, the capitals and then the small ones, 32 each
    constexpr char LETTERS[] = "aaaaaaaceeeeiiiidnooooo ouuuuyps";
    if (letter >= L'A' && letter <= L'Z') return (wchar_t)(letter - L'A' + L'a');
    return letter >= FIRST && letter <= LAST ? (wchar_t)LETTERS[(letter - FIRST) % 32] : letter;
}

inline std::wstring plain(std::wstring words) {
    for (wchar_t& letter : words) letter = plain(letter);
    return words;
}

inline bool all_in(const std::wstring& typed, const std::wstring& name) {
    std::wistringstream words(plain(typed));
    const std::wstring there = plain(name);
    for (std::wstring word; words >> word;)
        if (there.find(word) == std::wstring::npos) return false;
    return true;
}

}  // namespace find_words
