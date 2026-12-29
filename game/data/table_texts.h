// table_texts.h - the tables of the battles that are more than a record for each thing (battle_values.h has those), from texts of ours in
// values/. What is made of them has the shape the battle reads it in (game_records.h): a custom level brings some of them in it.
// Each function takes the whole text; one that is not as it has to be throws text_file::Error. The texts say at their top what they hold.
#pragma once
#include "bundles.h"
#include "text_file.h"
#include <map>
#include <string>

namespace table_texts {

using text_file::Bytes;

// How the computer's Buddies decide (game/battle/ai/ai_tables.cpp)
Bytes senses(const std::string& text);                 // percept_file
Bytes orders(const std::string& text);                 // action_file
struct Minds {
    Bundle ball;                                       // of who plays Bomb Ball
    std::map<uint32_t, Bundle> of_maps;                // of each map's units, an attitude_file for each type of unit
};
Minds minds(const std::string& text);

Bytes scenery(const std::string& text);                // scenery_file: the types of scenery
Bytes first_units(const std::string& text);            // first_units: who each team begins with

struct Battle {
    uint32_t most_teams;                               // the bases its map has
    uint32_t record;                                   // its type, by the number the game has for it (tbmap::BattleType)
    uint32_t mission;                                  // the script with its rules, by its number
};
using Battles = std::map<uint32_t, std::vector<Battle>>;
Battles battles(const std::string& text);              // which battles each map has

} // namespace table_texts
