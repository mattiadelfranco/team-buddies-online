// weapon_set.h - a weapon set (.tbweapons): the player's own numbers for the game's weapons and their shots.
// Format: docs/TBWEAPONS_FORMAT.md.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "psx.h"

// A set is played with the HD graphics alone (settings_hd): without them none is read, and the game's weapons stay.
// The set of g_settings.weapon_set (TB_WEAPONS: another file) is read and checked; none, or one that is refused (a
// line in the log says why), leaves the game's own weapons.
void weapon_set_init();
// The custom level that is picked has this weapons.json (empty: none), or none is picked any more (cdrom.cpp)
void weapon_set_level(const std::vector<u8>& numbers, const std::string& level);
// A set from its bytes, for a check without the game: false with err set when it is not a usable set.
bool weapon_set_check(const std::vector<u8>& bytes, std::string& err);
// Online, the host's set is the session's on every machine (netplay.cpp): the weapons.json of the set of the settings
// (empty: none, or more than a session carries), a check of one that came from the host, and the session's (empty: none).
const u32 WEAPON_SET_MAX_NUMBERS = 256 * 1024;
const std::vector<u8>& weapon_set_numbers();
bool weapon_set_numbers_ok(const std::vector<u8>& numbers, std::string& err);
void weapon_set_session(const std::vector<u8>& numbers);
// The HD look (hd_arms.cpp): the colours the battle's set gives the weapon this mesh of the game's is of, each one
// of the port's drawing (0xRRGGBB) and what it becomes; null: none, the drawing as it is.
const std::vector<std::pair<u32, u32>>* weapon_set_colors(u32 mesh);
