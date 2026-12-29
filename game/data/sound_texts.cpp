// sound_texts.cpp - see sound_texts.h.
#include "sound_texts.h"
#include "text_file.h"
#include "game/console/psx.h"
#include "shared/files.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

namespace sound_texts {
namespace {

Voice s_voices[VOICES];
u8 s_groups[WEAPON_GROUPS];
u64 s_hash;

// In values/ beside the program (a build from the sources), or in maker/, where a release has them (battle_values.cpp)
std::string path_of(const std::string& name) {
    const std::string own = g_base_dir + "values" + PATH_SEP + name;
    return file_exists(own) ? own : g_base_dir + "maker" + PATH_SEP + "values_" + name;
}

// read_line(a line of it), for each that says something
template <class ReadLine> void read(const std::string& name, const char* mark, ReadLine read_line) {
    std::ifstream file(path_of(name), std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), {}};
    if (text.empty()) fatal("A file of the game is missing or damaged:\n%s\nInstall the game again.", path_of(name).c_str());
    for (const char letter : text) s_hash = (s_hash ^ (u8)letter) * 1099511628211ull;   // as FNV-1a
    try {
        const text_file::Lines lines = text_file::read(text, mark, {}).heading;
        for (size_t at = 1; at < lines.size(); at++) read_line(lines[at]);
    } catch (const text_file::Error& error) {
        fatal("values/%s, %s.", name.c_str(), error.what());
    }
}

// Every voice in its place: its number, its pause, its sign, its steps
void read_voices() {
    u32 next = 0;
    read("voices.txt", "TBVOICES", [&](const text_file::Line& line) {
        line.expect(4);
        if (line.u8(0) != (int)next || next == VOICES) line.wrong("the voices have to come in order, from 0 to " + std::to_string(VOICES - 1));
        s_voices[next++] = {(u8)line.u8(1), (s8)line.whole(2, INT8_MIN, INT8_MAX), (u16)line.whole(3, 0, INT16_MAX)};
    });
    if (next != VOICES) fatal("values/voices.txt has %u voices, not %u.", next, VOICES);
}

// Of the groups that have any: its number, then the names of its sounds
void read_groups() {
    constexpr const char* NAMES[] = {"shot", "loading", "hit", "falls", "burst"};   // as sounds::WeaponSound
    std::fill(std::begin(s_groups), std::end(s_groups), (u8)0);
    read("weapon_sounds.txt", "TBWEAPONSOUNDS", [&](const text_file::Line& line) {
        u8& group = s_groups[line.whole((size_t)0, 0, WEAPON_GROUPS - 1)];
        if (group) line.wrong("this group is there twice");
        for (size_t word = 1; word < line.words.size(); word++) {
            const auto name = std::find(std::begin(NAMES), std::end(NAMES), line.words[word]);
            if (name == std::end(NAMES)) line.wrong("there is no sound called " + std::string(line.words[word]));
            group |= (u8)(1 << (name - std::begin(NAMES)));
        }
    });
}

} // namespace

void open() {
    s_hash = 14695981039346656037ull;                 // FNV-1a, 64 bits
    read_voices();
    read_groups();
}

u64 hash() { return s_hash; }
const Voice& voice(u32 which) { return s_voices[which]; }
u32 sounds_of_group(u32 group) { return s_groups[group]; }

} // namespace sound_texts
