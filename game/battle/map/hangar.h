// hangar.h - what a hangar brings to a battle that no crate and no place of the level names (scenery_hangar.cpp). The game
// had it on the one map of the disc that has a hangar; a level made in the editor can have one anywhere.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

// Both empty when the battle has no hangar. Known once the ground is read
std::vector<u32> unit_types_of_hangar();             // the units it sends out, and its owner, who comes when it is broken
std::vector<u32> vehicles_of_hangar();               // the turrets that guard it
