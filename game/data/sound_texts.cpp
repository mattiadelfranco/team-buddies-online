// sound_texts.cpp - see sound_texts.h.
#include "sound_texts.h"
#include "values_folder.h"
#include <algorithm>
#include <iterator>
#include <string>

namespace sound_texts {
namespace {

Voice s_voices[VOICES];
u8 s_groups[WEAPON_GROUPS];

// read_line(a line of it), for each that says something
template <class ReadLine> void read(const std::string& name, const char* mark, ReadLine read_line) {
    values_folder::made_of(name, [&](const std::string& text) {
        const text_file::Lines lines = text_file::read(text, mark, {}).heading;
        for (size_t at = 1; at < lines.size(); at++) read_line(lines[at]);
        return true;
    });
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
    read_voices();
    read_groups();
}

const Voice& voice(u32 which) { return s_voices[which]; }
u32 sounds_of_group(u32 group) { return s_groups[group]; }

} // namespace sound_texts
