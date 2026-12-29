// bundles.h - the files of the game's archive that hold others (BIND): each has a name, and they have an order
#pragma once
#include "game/recompiled/rec.h"
#include <string>
#include <utility>
#include <vector>

using Bundle = std::vector<std::pair<std::string, std::vector<u8>>>;   // tbmap::read_bind reads one, tbmap::make_bind makes the file again

// The disc's bundle with this number in the archive, whose first file is `first`. False, with a line in the log: it is not
// as expected
bool disc_bundle(u32 number, const char* first, Bundle& files);

std::vector<u8> disc_table(const std::string& name);                   // one of the game's tables (WEAPONS.BIN...); empty: there is none
