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
constexpr int VERSION = 9;

inline std::string first_line_of_list() { return "TBDATA " + std::to_string(VERSION) + "\n"; }

// The levels are files of BUDDIES.DAT, a map each. Of these, the maps with battles (the disc's file 4 says which), the converter leaves
// out how the map is laid out: that is in texts of this repository (levels/). The other maps are the story's alone
constexpr uint32_t FIRST_LEVEL = 513;
constexpr uint32_t BATTLE_MAPS[] = {0, 6, 8, 11, 17, 21, 25, 31, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45};
inline bool is_battle_map(uint32_t map) {
    for (const uint32_t one : BATTLE_MAPS) if (one == map) return true;
    return false;
}
inline bool is_battle_level(uint32_t number) { return number >= FIRST_LEVEL && is_battle_map(number - FIRST_LEVEL); }

// A file of BUDDIES.DAT, the disc's archive, as the disc has it but for those levels: the game knows them by their numbers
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

// Numbers that the disc has inside the game's programs, those of a subject: text, a line for each table, its name and its numbers
inline std::string numbers_name(const std::string& subject) { return "numbers/" + subject + ".txt"; }

} // namespace game_data
