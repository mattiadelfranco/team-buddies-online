// game_text.h - the game's texts as the port writes them again (game_text.cpp): their lines, and the buttons among the words
#pragma once
#include "game/console/psx.h"
#include <string>
#include <vector>
struct CPU;
struct VecPic;

int hd_text_language();  // hd_text.cpp: the language shown while the game runs in English, 0 none
int hd_language();       // 0 English, 1 Italian, 2 Spanish, as shown

// What the game's routine is asked for: where the text starts, the lines between which it is seen, its colour
struct HdTextAsked { u32 font; int x, y; u32 text; int top, bottom; u32 rgb; };
HdTextAsked hd_text_asked(const CPU* c);

struct HdTextPart {      // of a line: all of it, or what stands before or after a button
    std::string s;
    float x, y, w, h;    // the letters' box, in the game's pixels
    u32 colour = 0xFFFFFF;
    int align = 0;       // -1 left, 1 right
};
struct HdTextButton {
    IconId icon;
    float x = 0, y = 0, w = 0;     // its top left corner and width in the text, in the game's pixels
    std::string key;               // the key that stands for it now; empty: a pad's button
    const u32* picture = nullptr;  // of a pad of another kind, ICON_CELL each way; nullptr: the port draws the PlayStation's
};
// pad: the record of the player's choice of buttons, 0 none
void hd_text_read(const HdTextAsked& asked, std::vector<HdTextPart>& texts, std::vector<HdTextButton>& buttons, u32 pad = 0);

IconId hd_icon_of(u32 pad_button);        // PAD_*; ICON_NONE: one that no text names
void hd_text_button_now(HdTextButton& b); // key and picture, for what the player holds now
float hd_text_button_width(const HdTextButton& b, float u);                       // u: pixels a unit (hd_sheet.h)
void hd_text_button(VecPic& p, float u, const HdTextButton& b, float x, float y); // round (x, y)
