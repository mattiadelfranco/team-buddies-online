// game_data.h - the game's data files: what the converter makes of the player's disc, once, and the game reads from then on.
// The one header of the converter that the game and the launcher include.
//
// They are a folder beside the launcher. Its list, one line a file after the first, says what is in it:
//   TBDATA <version>
//   <hash, FNV-1a in 16 hex digits> <bytes> <name, with '/' between folders>
// The files are the same, byte for byte, on every system, so two players have the same data when their lists are the same.
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace game_data {

constexpr char FOLDER[] = "game_data";
constexpr char LIST[] = "files.txt";

// Goes up with every change to what the converter writes: the data made by another version is made again
constexpr int VERSION = 14;

inline std::string first_line_of_list() { return "TBDATA " + std::to_string(VERSION) + "\n"; }

// The levels are files of BUDDIES.DAT, a map each. The converter leaves out how the map is laid out and what its ground shows: that is in
// texts of this repository (levels/), but for the lobby, a map that nothing opens
constexpr uint32_t FIRST_LEVEL = 513, MAPS = 46, LOBBY = 33;
inline bool is_laid_out_by_text(uint32_t map) { return map < MAPS && map != LOBBY; }
inline bool is_level(uint32_t number) { return number >= FIRST_LEVEL && is_laid_out_by_text(number - FIRST_LEVEL); }

// So are the rules of the battles and missions, a file each, of which the converter leaves nothing
constexpr uint32_t FIRST_RULES = 559, RULES = 54;
inline bool is_rules(uint32_t number) { return number >= FIRST_RULES && number - FIRST_RULES < RULES; }

// and when crates and power-ups fall. The settings of all the maps are the first part of two files, the same in both: the converter
// puts zeros there in the rows of the maps with a text
inline bool has_settings_of_maps(uint32_t number) { return number == 955 || number == 956; }

// A file of BUDDIES.DAT, the disc's archive, as the disc has it but for those: the game knows them by their numbers
inline std::string entry_name(uint32_t number) {
    char name[32];
    std::snprintf(name, sizeof name, "entries/%04u.bin", (unsigned)number);
    return name;
}

// A sound of the disc as a WAV file: which file of BUDDIES.DAT has it, and its place there
inline std::string sound_name(uint32_t entry, uint32_t number) {
    char name[40];
    std::snprintf(name, sizeof name, "sounds/%04u/%03u.wav", (unsigned)entry, (unsigned)number);
    return name;
}
// All of them, a line each: that entry, that place, how many bytes of the console's sound memory it took
constexpr char SOUND_LIST[] = "sounds/list.txt";

// A song as a WAV file: the disc's file of songs, without its ending, and its place there
inline std::string song_name(const std::string& file, uint32_t number) {
    char name[16];
    std::snprintf(name, sizeof name, "/%02u.wav", (unsigned)number);
    return "music/" + file + name;
}

// Is it one of those that are only heard, the Buddies' voices and the songs they sing? Battles go the same way without them
inline bool is_only_heard(const std::string& name) {
    constexpr uint32_t FIRST_VOICES = 19, LAST_VOICES = 21;    // what the disc's voices are like
    for (uint32_t number = FIRST_VOICES; number <= LAST_VOICES; number++)
        if (name == entry_name(number)) return true;
    return name.rfind("sounds/", 0) == 0 || name.rfind("music/", 0) == 0;
}

// Numbers that the disc has inside the game's programs, those of a subject: text, a line for each table, its name and its numbers
inline std::string numbers_name(const std::string& subject) { return "numbers/" + subject + ".txt"; }

} // namespace game_data
