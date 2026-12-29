// game_text.h - the texts of a battle as the port writes them (game_text.cpp): their lines, and the buttons among the words
#pragma once
#include "game/console/psx.h"
#include <string>
#include <vector>
struct CPU;
struct VecPic;

int hd_language();       // 0 English, 1 Italian, 2 Spanish, as shown

// A text in the player's language, Latin-1: '\n' begins a line, "_x" is a button (game_text.cpp). Where it starts, or in the middle of
// the screen's width; the lines between which it is seen; its colour, red lowest
struct HdTextAsked { std::string text; int x, y; bool centred; int top, bottom; u32 rgb; };

struct HdTextPart {      // of a line: all of it, or what stands before or after a button
    std::string s;
    float x, y, w, h;    // in the game's pixels: its left side, the middle of its line, its width, how high a capital is
    u32 colour = 0xFFFFFF;
    int align = 0;       // -1 left, 1 right
};
struct HdTextButton {
    IconId icon;
    float x = 0, y = 0, w = 0;     // in the game's pixels: its left side, the middle of its line, its width
    std::string key;               // the key that stands for it now; empty: a pad's button
    const u32* picture = nullptr;  // of a pad of another kind, ICON_CELL each way; nullptr: the port draws the PlayStation's
};
void hd_text_read(const HdTextAsked& asked, std::vector<HdTextPart>& texts, std::vector<HdTextButton>& buttons);

IconId hd_icon_of(u32 pad_button);        // PAD_*; ICON_NONE: one that no text names
void hd_text_button_now(HdTextButton& b); // key and picture, for what the player holds now
float hd_text_button_width(const HdTextButton& b, float u);                       // u: pixels a unit (hd_sheet.h)
void hd_text_button(VecPic& p, float u, const HdTextButton& b, float x, float y); // round (x, y)
