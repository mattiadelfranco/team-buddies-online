// powerup_set.h - power-ups made of effects (powerup_set.cpp), as a weapon set has them ("powerups", docs/POWERUPS.md).
#pragma once
#include <map>
#include <string>
#include <vector>
#include "game/console/psx.h"
#include "shared/tbmap.h"

struct PowerupEffect {
    int kind = 0;        // which one (powerup_set.cpp: EffectKind)
    int amount = 0;      // its strength, for the kinds that have one
    u32 ticks = 0;       // how long it lasts, in steps of the rules; 0: it does its work at once
    bool team = false;   // every buddy of the team gets it, not only the one that takes the toy
};
using Powerup = std::vector<PowerupEffect>;

// The "powerups" of a weapons.json (null: none), by number. False with err set: not usable.
bool powerups_read(const tbmap::Json* section, std::map<int, Powerup>& out, std::string& err);

// a toy that gives one in this battle (weapon_set_powerups)
struct PowerupToy {
    Powerup effects;
    int look = -1;       // the game's power-up toy whose picture it has
};
// A unit takes the toy with this number. False: it is one of the game's own, and has done nothing yet
bool powerup_take_of_set(CPU* c, u32 unit, u32 toy);
int powerup_look(int toy);   // that toy for one of these; any other is itself

// the toys that show a question mark until they are taken, and the one with that picture
const int FIRST_SURPRISE = 76, LAST_SURPRISE = 81, QUESTION_MARK = 83;

// The sign of a power-up over a unit blinks in its last 30 steps, as the game's own: it is off on the even ones.
inline bool powerup_sign_shows(u32 ticks_left) { return ticks_left > 30 || (ticks_left & 1); }
