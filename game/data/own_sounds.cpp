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

std::vector<std::shared_ptr<const DiscSound>> s_effects;
std::map<std::pair<u32, u32>, s32> s_numbers;        // of the effects, by the disc's file and the place in it
std::map<std::string, std::string> s_songs;          // the name of ours, by the disc's file and the number in it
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

std::vector<u8> bytes_of(const std::string& name) {
    std::ifstream file(path_of(name), std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

std::vector<u8> read(const std::string& name) {
    std::vector<u8> bytes = bytes_of(name);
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

// A line of a list: a name, what of the disc's it stands for, one or more, and where it is heard
struct Line { std::string name; std::vector<std::string> places; };

std::vector<Line> read_list(const std::string& name) {
    const std::vector<u8> bytes = read(name);
    std::istringstream list(std::string(bytes.begin(), bytes.end()));
    std::vector<Line> lines;
    for (std::string text; std::getline(list, text);) {
        if (text.empty() || text[0] == '#') continue;
        std::istringstream parts(text);
        std::string first, places;
        std::getline(parts, first, '|');
        std::getline(parts, places, '|');
        Line line;
        std::istringstream(first.substr(first.rfind('/') + 1)) >> line.name;   // the kind before it is for who makes the sounds
        std::istringstream each(places);
        for (std::string place; each >> place;) line.places.push_back(place);
        lines.push_back(line);
    }
    return lines;
}

void open_effects() {
    s_effects.clear();
    s_numbers.clear();
    for (const Line& line : read_list("effects.txt")) {
        s_effects.push_back(sound_in(line.name + ".wav"));
        for (const std::string& its : line.places) {
            unsigned file, place;
            if (sscanf(its.c_str(), "%u/%u", &file, &place) != 2) damaged("effects.txt");
            s_numbers[{file, place}] = (s32)s_effects.size() - 1;
        }
    }
}

void open_songs() {
    s_songs.clear();
    for (const Line& line : read_list("songs.txt")) {
        const std::string name = line.name + ".mp3";
        if (!file_exists(path_of(name))) damaged(name);
        for (const std::string& its : line.places) s_songs[its] = name;
    }
}

}  // namespace

void open() {
    s_hash = 14695981039346656037ull;                 // FNV-1a, 64 bits
    open_effects();
    open_songs();
    plog("own sounds: in place of %zu sounds and %zu songs of the disc, fnv %016llx\n", s_numbers.size(), s_songs.size(), (unsigned long long)s_hash);
}

u64 hash() { return s_hash; }

s32 effect_in_place_of(u32 file, u32 place) {
    const auto found = s_numbers.find({file, place});
    return found == s_numbers.end() ? NONE : found->second;
}

const std::shared_ptr<const DiscSound>& effect(u32 number) { return s_effects.at(number); }

std::vector<uint8_t> song_in_place_of(const std::string& file, u32 number) {
    const auto found = s_songs.find(file + "/" + std::to_string(number));
    return found == s_songs.end() ? std::vector<uint8_t>() : bytes_of(found->second);
}

bool has_song_of_map(u32 map) { return s_songs.count(SONG_OF_MAP + ("/" + std::to_string(map))) != 0; }

}  // namespace own_sounds
