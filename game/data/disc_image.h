// disc_image.h - the player's disc, a CUE file and the BINs it names. Battles never open it: what they use of the disc is in
// game_data/, made from it once (disc_files.h). Only what the level editor takes comes from the disc itself.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace disc_image {

bool open(const std::string& cue_path);
std::vector<u8> read_file(const std::string& name);                    // one of the first folder; empty: it is not there
bool copy_file(const std::string& name, const std::string& path);      // as it is, piece by piece: the archive is 190 MB

}  // namespace disc_image
