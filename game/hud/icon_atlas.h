// icon_atlas.h - the atlas of keyboard and Xbox button glyphs that the words show in place of the game's
// PlayStation prompts (game_text.cpp): its layout, painted once at startup by icon_atlas_build (icon_atlas.cpp: GDI+ on Windows;
// icon_atlas_draw.cpp: drawn by hand in the SDL build) and kept by icon_atlas_common.cpp.
#pragma once
#include "game/console/psx.h"
#include <algorithm>
#include <cstring>
#include <vector>

const int ICON_CELL = 256, ICON_ROWS = 2; // row 0 = Xbox, row 1 = keyboard, one cell per IconId

// on-screen width/height of the game's sprite for each icon (32x16 texels in 640-wide modes = square)
inline float icon_aspect(int id) { return id == ICON_START || id == ICON_SELECT ? 1.5f : 1.0f; }

// the cap of the first key the ini puts on an icon's button; nullptr: no key
inline const char* icon_key(int id) {
    static const int act[ICON_COUNT] = {BA_CROSS, BA_CIRCLE, BA_SQUARE, BA_TRIANGLE, BA_START, BA_SELECT, BA_L1, BA_R1, BA_L2, BA_R2};
    if (id < 0 || id >= ICON_COUNT) return nullptr;
    const int* k = g_settings.bind.key[act[id]];
    const int key = k[0] >= 0 ? k[0] : k[1];
    return key < 0 || key >= KEY_COUNT ? nullptr : key_info(key).cap;
}

// the keyboard row's key cap for an icon (nullptr: the PlayStation prompt stays, always so past Start) and the em size it is
// drawn at in a w-wide cell (five letters as "ENTER" on Start)
inline const char* icon_key_cap(int id, float w, float& size) {
    const char* t = id <= ICON_START ? icon_key(id) : nullptr;
    if (!t) return nullptr;
    const size_t n = strlen(t);
    size = n <= 1 ? 150.0f : std::min(150.0f, 84.0f * 5 / n * w / 384);
    return t;
}

// the painted atlas: premultiplied BGRA, (ICON_COUNT * ICON_CELL) x (ICON_ROWS * ICON_CELL); has = which cells
// hold a glyph
void icon_atlas_set(std::vector<u32>&& pixels, const bool (&has)[ICON_ROWS][ICON_COUNT]);
