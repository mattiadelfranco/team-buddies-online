// disc_image.h - the player's disc, a CUE file and the BINs it names. What the battles use of the disc is in game_data/, made
// from it once (disc_files.h); from the disc itself come only the game's programs, and what the level editor takes.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace disc_image {

bool open(const std::string& cue_path);
std::vector<u8> read_file(const std::string& name);                    // one of the first folder; empty: it is not there
bool copy_file(const std::string& name, const std::string& path);      // as it is, piece by piece: the archive is 190 MB

constexpr size_t SECTOR_BYTES = 2352;
bool read_sector(u32 number, u8 (&sector)[SECTOR_BYTES]);              // whole, with its head; zeros and false: there is none

struct Track { bool audio; u32 start, length; };                      // in sectors
const std::vector<Track>& tracks();
u32 sectors();

}  // namespace disc_image
