// own_sounds.cpp - see own_sounds.h
#include "own_sounds.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>

namespace own_sounds {
namespace {

std::map<std::pair<u32, u32>, std::shared_ptr<const DiscSound>> s_sounds;   // by the disc's file and the place in it
u64 s_hash;

// In sounds/ beside the program (a build from the sources), or in maker/, where a release has them: the launchers take no package with
// a folder that they do not know
std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "sounds" + PATH_SEP + name;
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + name;
}

[[noreturn]] void damaged(const std::string& name) {
    fatal("A file of the game is missing or damaged:\n%s\nInstall the game again.", path_of(name).c_str());
}

std::vector<u8> read(const std::string& name) {
    std::ifstream file(path_of(name), std::ios::binary);
    std::vector<u8> bytes{std::istreambuf_iterator<char>(file), {}};
    if (bytes.empty()) damaged(name);
    for (const u8 byte : bytes) s_hash = (s_hash ^ byte) * 1099511628211ull;
    return bytes;
}

// The rules and the vehicles give the pitch of a sound as if it had the disc's usual rate; ours have more values for the same time
std::shared_ptr<const DiscSound> sound_in(const std::string& name) {
    constexpr u32 OUR_RATE = 44100, USUAL_RATE_OF_DISC = 11025;
    DiscSound sound = read_sound(read(name));
    if (sound.rate != OUR_RATE || sound.values.empty()) damaged(name);
    sound.values_for_one = OUR_RATE / USUAL_RATE_OF_DISC;
    return std::make_shared<const DiscSound>(std::move(sound));
}

// A line of the list: its name, the disc's sounds it stands for (file/place, one or more), where it is heard
void read_line(const std::string& line) {
    std::istringstream parts(line);
    std::string name, places;
    std::getline(parts, name, '|');
    std::getline(parts, places, '|');
    name = name.substr(name.rfind('/') + 1);          // the kind before it is for who makes the sounds
    name = name.substr(0, name.find_last_not_of(' ') + 1);
    const std::shared_ptr<const DiscSound> sound = sound_in(name + ".wav");
    std::istringstream each(places);
    u32 file, place;
    for (char slash; each >> file >> slash >> place;) s_sounds[{file, place}] = sound;
}

}  // namespace

void open() {
    s_hash = 14695981039346656037ull;                 // FNV-1a, 64 bits
    s_sounds.clear();
    const std::vector<u8> bytes = read("effects.txt");
    std::istringstream list(std::string(bytes.begin(), bytes.end()));
    for (std::string line; std::getline(list, line);)
        if (!line.empty() && line[0] != '#') read_line(line);
    plog("own sounds: in place of %zu of the disc, fnv %016llx\n", s_sounds.size(), (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

std::shared_ptr<const DiscSound> in_place_of(u32 file, u32 place) {
    const auto found = s_sounds.find({file, place});
    return found == s_sounds.end() ? nullptr : found->second;
}

}  // namespace own_sounds
