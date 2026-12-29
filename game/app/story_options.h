// story_options.h - the options a player had chosen in the story's game, for the battles' (story_options.cpp).
#pragma once
#include "shared/settings.h"
#include <string>

// From the story's save in that folder (savedata). False, with nothing changed: there is none, or it is damaged
bool story_options(const std::string& saves, BattleOptions& options);
