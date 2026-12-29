// hd_sheet.h - drawing over the whole window in units: 1080 are its height, and what is drawn is 1440 of them wide, in the
// middle. The waiting screen (waiting_screen.cpp) and the loading screen (loading_screen.cpp) are drawn so.
#pragma once
#include "game/hud/hud_hd.h"
#include <string>
#include <vector>

const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF, GOLD = 0xF2B90F, YELLOW = 0xFFD84A;

struct Sheet { // the 1440 units' left edge at 0
    VecPic& p;
    float u, ox; // pixels a unit; the pixel of that edge
    float X(float x) const { return ox + x * u; }
    // a line of text round (x, y), as large as `size` and no wider than `room`
    void text(const std::string& s, float x, float y, float size, float room, u32 colour = WHITE, float rim = 0.19f);
    void words(const std::string& s, float x, float y, float size, float room, u32 colour = WHITE); // in more lines, at each '\n'
    void plate(float x, float y, float w, float h, float r, HdPlate k, float alpha = 1);
    void path(const char* d, float x, float y, float k, u32 fill, u32 line = INK, float width = 5);
};

std::vector<std::string> lines_of(const std::string& s);
void tree(Sheet& s, float x, float y, float k); // 100 x 170
// a stack of crates, seen from a corner: how many each way and up; z: the side of one
void stack(Sheet& s, float cx, float cy, float z, int nx, int ny, int nz);
