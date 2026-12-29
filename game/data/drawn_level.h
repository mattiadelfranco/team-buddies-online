// drawn_level.h - a level of the game's for who changes it: the level editor needs the ground's pictures as dots, in one big picture as
// the levels that people make have it, and the game's maps only say which ones they are (ground_pictures.h). So each gets our small
// drawing of it (shared/ground/tile_drawing.h), by which the game knows it again in the level made of it.
#pragma once
#include "game/recompiled/rec.h"
#include <vector>

namespace drawn_level {

// level: a level's file of several parts whose ground has known pictures -> the same with them drawn. Another file: as it is
std::vector<u8> of(const std::vector<u8>& level);

} // namespace drawn_level
