// powerup_set.h - power-ups made of effects (powerup_set.cpp), as a weapon set has them ("powerups", docs/POWERUPS.md).
#pragma once
#include <map>
#include <string>
#include <vector>
#include "psx.h"
#include "tbmap.h"

struct PowerupEffect { int kind = 0, amount = 0; u32 ticks = 0; bool team = false; };
using Powerup = std::vector<PowerupEffect>;

// The "powerups" of a weapons.json (null: none), by number. False with err set: not usable.
bool powerups_read(const tbmap::Json* section, std::map<int, Powerup>& out, std::string& err);

// a toy that gives one in this battle, and the game's power-up toy whose picture it has (weapon_set_powerups)
struct PowerupToy { Powerup effects; int look = -1; };
int powerup_look(int toy);   // that toy for one of these; any other is itself
