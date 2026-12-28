// buddy_skin.h - a Buddy pack's looks (docs/TBBUDDY_FORMAT.md): what skins.json says, and its pictures as flat areas, since
// the HD look paints a Buddy's body with those (hd_buddy.cpp).
#pragma once
#include <string>
#include <vector>
#include "psx.h"

namespace tbmap { struct Image; }

const int BUDDY_LOOKS = 32, BUDDY_MOODS = 18;       // a bit each in hd_buddy_look(); hd_buddy_mood()'s
const int BUDDY_PIC_W = 2048, BUDDY_PIC_H = 1024;   // the body's surface unrolled: its front in the middle, its top up
const u32 BUDDY_CLOTH = 0x1000000, BUDDY_CLOTH_DARK = 0x2000000; // hd_buddy_shapes.inc's names for the team's colours
struct BuddyTile { u16 x0, y0, x1, y1; u32 colour; }; // 0xRRGGBB or one of those two
struct BuddyPicture { std::vector<BuddyTile> tiles; }; // none over another
struct BuddySkin {
    static const int OWN = -1, NOTHING = -2;
    bool on = false;
    int picture = -1, moods[BUDDY_MOODS];           // in BuddySkins::pictures, -1: none. moods: what goes over `picture`
    int worn = OWN;                                 // or the look whose things it wears
};
struct BuddySkins { BuddySkin looks[BUDDY_LOOKS]; std::vector<BuddyPicture> pictures; int count = 0; };
struct BuddyFile { std::string name; std::vector<u8> bytes; };

// skins.json and the pack's pictures; false with err set when something in them is wrong
bool buddy_skins_read(const std::string& json, const std::vector<BuddyFile>& files, BuddySkins& out, std::string& err);
