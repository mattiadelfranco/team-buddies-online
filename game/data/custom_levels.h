// custom_levels.h - the custom levels (.tbmap) that this game has: those of maps/, read at the start, and the one that the host
// of a session sends. While one is picked the game gets its files in the place of the disc's (disc_files.h).
#pragma once
#include "level_files.h"

namespace custom_levels {

void load();
u32 count();
const tbmap::Map& level(u32 which);                  // which: from 0
int with_id(const std::string& id);                  // -> which, NONE: there is none
int with_hash(u64 hash);
constexpr int NONE = -1;

std::vector<u8> package(u32 which);                  // its file, to send it; empty: it is gone, or changed since it was read
bool add_from_host(u64 hash, const std::vector<u8>& package);   // and it is kept in maps/. False: this game can't use it

// The next battle is on this one (NONE: on another map), of the type with this mode, by this mission's rules
void pick(int which, u32 mode = 0, u32 mission = 0);
void use_own_toys(bool own);                         // false: the host chose what the crates build
const tbmap::Map* picked();                          // nullptr: none

}  // namespace custom_levels
