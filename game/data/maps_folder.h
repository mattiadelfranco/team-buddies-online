// maps_folder.h - the custom levels' packages (.tbmap, docs/TBMAP_FORMAT.md) on this PC: maps/ next to the game. The player's
// own, and the copies of those that hosts sent, each called <id>-<16 digits>.tbmap, the digits the hash of its bytes.
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <vector>

namespace maps_folder {

// All of them. The player's own first, in the order of their names; then the copies, the newest first. Of two with one id the
// first is the one to use; the launcher's Maps page has them in the same order.
std::vector<std::string> packages();
std::vector<u8> read(const std::string& path);       // empty: it can't be read, or it is bigger than a package may be

// A file whose name only looks like a copy's is the player's own, and is never removed
bool is_copy(const std::string& path, const std::vector<u8>& bytes);

std::string path_of_copy(const std::string& id, u64 hash);
bool keep_copy(const std::string& path, const std::vector<u8>& bytes);   // it is there whole, or not at all
void remove_other_copies(const std::string& id, const std::string& but, const std::vector<std::string>& in_use);

}  // namespace maps_folder
