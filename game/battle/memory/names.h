// names.h - names in the game's memory, as the levels' and the models' files have them: letters, then a zero. What the game
// looks for among them is written where it is looked for.
#pragma once
#include "game/recompiled/rec.h"
#include <string_view>

inline bool name_begins(u32 at, std::string_view letters) {
    for (u32 i = 0; i < letters.size(); i++)
        if (mem_read8(at + i) != (u8)letters[i]) return false;
    return true;
}

inline bool name_is(u32 at, std::string_view whole) { return name_begins(at, whole) && !mem_read8(at + (u32)whole.size()); }
