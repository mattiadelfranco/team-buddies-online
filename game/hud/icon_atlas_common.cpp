// icon_atlas_common.cpp - the button glyph atlas (icon_atlas.h) once painted: where its cells are.
#include "icon_atlas.h"
#include <cstring>

static std::vector<u32> s_atlas; // premultiplied BGRA, (ICON_COUNT * ICON_CELL) x (ICON_ROWS * ICON_CELL)
static bool s_has[ICON_ROWS][ICON_COUNT];

void write_png(const std::string& path, const u8* rgba, int w, int h, int pitch); // platform_common.cpp

void icon_atlas_set(std::vector<u32>&& pixels, const bool (&has)[ICON_ROWS][ICON_COUNT]) {
    s_atlas = std::move(pixels);
    memcpy(s_has, has, sizeof s_has);
    // debugging aid: TB_ICON_DUMP=<file.png> saves the atlas (on black)
    if (const char* f = getenv("TB_ICON_DUMP")) {
        std::vector<u32> rgba(s_atlas.size());
        for (size_t i = 0; i < s_atlas.size(); i++) {
            const u32 p = s_atlas[i];
            rgba[i] = ((p >> 16) & 0xFF) | (p & 0xFF00) | ((p & 0xFF) << 16) | 0xFF000000u;
        }
        write_png(f, (const u8*)rgba.data(), ICON_COUNT * ICON_CELL, ICON_ROWS * ICON_CELL, ICON_COUNT * ICON_CELL * 4);
    }
}

const u32* icon_atlas_pixels(int& w, int& h) {
    w = ICON_COUNT * ICON_CELL;
    h = ICON_ROWS * ICON_CELL;
    return s_atlas.empty() ? nullptr : s_atlas.data();
}

int icon_slot(InputDevice dev, IconId id) {
    if (id == ICON_NONE || s_atlas.empty()) return -1;
    int row = dev == DEV_XBOX ? 0 : dev == DEV_KEYBOARD ? 1 : -1;
    if (row < 0 || !s_has[row][id]) return -1;
    return row * ICON_COUNT + id;
}
