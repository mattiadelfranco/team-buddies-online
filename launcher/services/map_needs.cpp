// map_needs.cpp - see map_needs.h.
#include "map_needs.h"
#include "launcher/boot/version.h"

namespace map_needs {

// What came to levels after WITHOUT_DISC, for example
//   {"0.21.0", [](const tbmap::Map& map) { return !map.bridges.empty(); }},
static const std::vector<News> k_news = {};

std::string oldest_game(const tbmap::Map& map, const std::vector<News>& news) {
    std::string oldest = WITHOUT_DISC;
    for (const News& one : news)
        if (newer(one.version, oldest) && one.used_by(map)) oldest = one.version;
    return oldest;
}
std::string oldest_game(const tbmap::Map& map) { return oldest_game(map, k_news); }

bool newer(const std::string& version, const std::string& than) {
    Version a, b;
    return version_read(version.c_str(), &a) && version_read(than.c_str(), &b) && version_newer(&a, &b);
}

std::wstring release_in_words(const std::string& version) {
    Version v;
    if (!version_read(version.c_str(), &v)) return L"";
    const std::wstring words = std::to_wstring(v.number[0]) + L"." + std::to_wstring(v.number[1]);
    return v.number[2] ? words + L"." + std::to_wstring(v.number[2]) : words;
}
std::wstring in_words(const std::string& version) {
    Version v;
    if (!version_read(version.c_str(), &v)) return L"";
    return release_in_words(version) + (v.beta == DEFINITIVE ? L"" : L" beta " + std::to_wstring(v.beta));
}

} // namespace map_needs
