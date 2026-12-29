// level_texts.cpp - see level_texts.h
#include "level_texts.h"
#include "bundles.h"
#include "level_text.h"
#include "level_times.h"
#include "rules_text.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include "shared/tbmap.h"
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace level_texts {
namespace {

std::map<u32, std::string> s_maps;                     // by the map's number, as its times
std::map<u32, level_text::Times> s_times;
std::map<u32, std::vector<u8>> s_rules;                // what is made of them, by their own numbers
u64 s_hash;

std::string name_of(const char* what, u32 number) {
    char name[24];
    snprintf(name, sizeof name, "%s_%02u.txt", what, (unsigned)number);
    return name;
}
std::string map_name(u32 map) { return name_of("map", map); }
std::string rules_name(u32 rules) { return name_of("rules", rules); }

// In levels/ beside the program (a build from the sources), or in maker/, where a release has them: the launchers take no package with
// a folder that they do not know
std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "levels" + PATH_SEP + name;
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + name;
}

std::string read(const std::string& name) {
    std::ifstream file(path_of(name), std::ios::binary);
    std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) fatal("A file of the game is missing:\n%s\nInstall the game again.", path_of(name).c_str());
    for (const char character : text) s_hash = (s_hash ^ (u8)character) * 1099511628211ull;
    return text;
}

// What `make` makes of a text; one that is wrong ends the program, saying where
template <class Make> auto made_of(const std::string& name, const std::string& text, Make make) {
    try {
        return make(text);
    } catch (const text_file::Error& error) {
        fatal("%s\n%s", path_of(name).c_str(), error.what());
    }
}

Bundle parts_of(u32 number, const std::vector<u8>& converted) {
    Bundle parts;
    if (!tbmap::read_bind(converted, parts) || parts.empty()) fatal("The game's file %u is not as it has to be.", number);
    return parts;
}

std::vector<u8> whole_level(u32 number, const std::vector<u8>& things) {
    const u32 map = number - game_data::FIRST_LEVEL;
    level_text::Files ours = made_of(map_name(map), s_maps.at(map), level_text::files_of);
    Bundle parts = parts_of(number, things);
    parts.insert(parts.begin(), std::move(ours.first));
    for (level_text::NamedFile& part : ours.last) parts.push_back(std::move(part));
    return tbmap::make_bind(parts);
}

std::vector<u8> whole_settings(u32 number, const std::vector<u8>& without_times) {
    Bundle parts = parts_of(number, without_times);
    std::vector<u8>& settings = parts.front().second;
    settings = level_times::with_times(settings, s_times);
    if (settings.empty()) fatal("The settings of the maps, in the game's file %u, are not as they have to be.", number);
    return tbmap::make_bind(parts);
}

} // namespace

void open() {
    s_hash = 14695981039346656037ull;                  // FNV-1a, 64 bits
    for (u32 map = 0; map < game_data::MAPS; map++) {
        if (!game_data::is_laid_out_by_text(map)) continue;
        s_maps[map] = read(map_name(map));
        s_times[map] = made_of(map_name(map), s_maps[map], level_text::times_of);
    }
    for (u32 rules = 0; rules < game_data::RULES; rules++) s_rules[rules] = made_of(rules_name(rules), read(rules_name(rules)), rules_text::script_of);
    plog("level texts: fnv %016llx\n", (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

bool are_in(u32 number) {
    return game_data::is_level(number) || game_data::is_rules(number) || game_data::has_settings_of_maps(number);
}

std::vector<u8> whole_file(u32 number, const std::vector<u8>& converted) {
    if (game_data::is_level(number)) return whole_level(number, converted);
    if (game_data::has_settings_of_maps(number)) return whole_settings(number, converted);
    return s_rules.at(number - game_data::FIRST_RULES);
}

} // namespace level_texts
