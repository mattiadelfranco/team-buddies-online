// hud_players.h - the list of who plays a battle, a row a team, read from the battle's records and from the session online.
// hud_modern.cpp puts it in its place.
#pragma once
#include "hud_hd.h"
#include <vector>

// The rows, in the order of the teams: the players' first, then the computer's. Empty when there is none to show
std::vector<HdRow> players_of_battle();
