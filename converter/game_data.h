// game_data.h - what is only heard of the player's disc, the Buddies' voices and the songs they sing: the converter makes files of ours of
// it, once, and the game reads them from then on. Battles need nothing else of the disc, and go the same way without these.
// The one header of the converter that the game and the launcher include.
//
// They are a folder beside the launcher. Its list, one line a file after the first, says what is in it:
//   TBDATA <version>
//   <hash, FNV-1a in 16 hex digits> <bytes> <name, with '/' between folders>
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>

namespace game_data {

constexpr char FOLDER[] = "game_data";
constexpr char LIST[] = "files.txt";

// Goes up with every change to what the converter writes: the data made by another version is made again
constexpr int VERSION = 18;

inline std::string first_line_of_list() { return "TBDATA " + std::to_string(VERSION) + "\n"; }

// BUDDIES.DAT, the disc's archive, has its files by numbers, and the game still asks for them by the same. The levels are a file each, in
// place of which there are texts of this repository: how the map is laid out (levels/) and what its things measure (models/). Nothing opens
// the lobby
constexpr uint32_t FIRST_LEVEL = 513, MAPS = 46, LOBBY = 33;
inline bool is_laid_out_by_text(uint32_t map) { return map < MAPS && map != LOBBY; }
inline bool is_level(uint32_t number) { return number >= FIRST_LEVEL && is_laid_out_by_text(number - FIRST_LEVEL); }

// So are the rules of the battles and missions
constexpr uint32_t FIRST_RULES = 559, RULES = 54;
inline bool is_rules(uint32_t number) { return number >= FIRST_RULES && number - FIRST_RULES < RULES; }

// Who says what in which of the sounds is in a file for each language, which is kept as the disc has it
constexpr uint32_t VOICES_OF_LANGUAGES[] = {19, 20, 21};
constexpr uint32_t FIRST_VOICES = 23, LAST_VOICES = 423;     // the files of sounds with those voices
inline std::string entry_name(uint32_t number) {
    char name[32];
    std::snprintf(name, sizeof name, "entries/%04u.bin", (unsigned)number);
    return name;
}

// A voice as a WAV file: which file of BUDDIES.DAT has it, and its place there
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

} // namespace game_data
