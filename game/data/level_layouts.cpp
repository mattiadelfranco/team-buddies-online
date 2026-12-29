// level_layouts.cpp - see level_layouts.h
#include "level_layouts.h"
#include "level_text.h"
#include "converter/game_data.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include "shared/tbmap.h"
#include <fstream>
#include <iterator>
#include <map>
#include <string>

namespace level_layouts {
namespace {

std::map<u32, std::string> s_texts;                    // by the map's number
u64 s_hash;

std::string name_of(u32 map) {
    char name[16];
    snprintf(name, sizeof name, "map_%02u.txt", (unsigned)map);
    return name;
}

// In levels/ beside the program (a build from the sources), or in maker/, where a release has them: the launchers take no package with
// a folder that they do not know
std::string path_of(u32 map) {
    const std::string own = g_base_dir + "levels" + PATH_SEP + name_of(map);
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + name_of(map);
}

} // namespace

void open() {
    s_hash = 14695981039346656037ull;                  // FNV-1a, 64 bits
    for (u32 map = 0; map < game_data::MAPS; map++) {
        if (!game_data::is_laid_out_by_text(map)) continue;
        std::ifstream file(path_of(map), std::ios::binary);
        std::string& text = s_texts[map];
        text.assign(std::istreambuf_iterator<char>(file), {});
        if (text.empty()) fatal("A file of the game is missing:\n%s\nInstall the game again.", path_of(map).c_str());
        for (const char character : text) s_hash = (s_hash ^ (u8)character) * 1099511628211ull;
    }
    plog("level layouts: fnv %016llx\n", (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

std::vector<u8> whole_level(u32 map, const std::vector<u8>& pictures_and_models) {
    std::vector<std::pair<std::string, std::vector<u8>>> files;
    if (!tbmap::read_bind(pictures_and_models, files)) fatal("The pictures and models of map %u are not as they have to be.", map);
    try {
        for (auto& file : level_text::files_of(s_texts.at(map))) files.push_back(std::move(file));
    } catch (const level_text::Error& error) {
        fatal("%s\n%s", path_of(map).c_str(), error.what());
    }
    return tbmap::make_bind(files);
}

} // namespace level_layouts
