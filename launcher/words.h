// words.h - the launcher's words in the player's language (language in teambuddies.ini: the game's own setting). The English ones
// stay in the code, where they are drawn, and are what the Italian and the Spanish are looked up by (words.inc). To show some:
// T(L"Play"); with something to put in, TF(L"Version {0} is out", {tag}); in a table made once, N_(L"Play") and T() where it is
// drawn. tools/check_words.py finds a word without its translations.
#pragma once
#include <initializer_list>
#include <string>
#include <vector>

void words_language(int language); // 0 English, 1 Italian, 2 Spanish, as g_settings.language; anything else is English
const wchar_t* T(const wchar_t* english);
std::wstring TF(const wchar_t* english, std::initializer_list<std::wstring> parts); // {0}, {1}... are the parts
inline constexpr const wchar_t* N_(const wchar_t* english) { return english; }
std::vector<std::wstring> TV(const std::vector<const wchar_t*>& english);
// a whole sentence, or more, that comes from elsewhere in English (the game, a server, the map reader), its numbers and names
// already in it. One nobody translated stays as it is
std::wstring said(const std::wstring& english);
std::wstring said(const std::string& english);
