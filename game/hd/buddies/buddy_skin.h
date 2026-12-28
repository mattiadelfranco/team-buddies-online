// buddy_skin.h - a Buddy pack's looks (docs/TBBUDDY_FORMAT.md): what skins.json says, its pictures and models. The graphics card lays
// a picture on the body as it is (hd_buddy.cpp); where it cannot (Renderer::hd_painted), the body has it as flat areas.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "game/hd/models/hd_kept.h"
#include "game/console/psx.h"

const int BUDDY_LOOKS = 32, BUDDY_MOODS = 18;       // a bit each in hd_buddy_look(); hd_buddy_mood()'s
const int BUDDY_PIC_W = 2048, BUDDY_PIC_H = 1024;   // the body's surface unrolled: its front in the middle, its top up
const u32 BUDDY_CLOTH = 0x1000000, BUDDY_CLOTH_DARK = 0x2000000; // hd_buddy_shapes.inc's names for the team's colours
struct BuddyTile { u16 x0, y0, x1, y1; u32 colour; }; // 0xRRGGBB or one of those two
enum BuddyPartName { BUDDY_BODY, BUDDY_RIGHT_HAND, BUDDY_LEFT_HAND, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT, BUDDY_PARTS };
int buddy_part(const std::string& name); // of that name in a pack's files, -1: none
struct BuddyPicture {
    std::shared_ptr<const HdPicture> image;
    bool in_team = false;          // some of it has the team's colours
    std::vector<BuddyTile> tiles;  // the picture as flat areas, none over another
};
// A model in place of a part's own drawing (hd_textured.h), as its maker laid it: x to the right of who looks at the Buddy's
// face, y up, z towards them, a Buddy being about 420 high. Where 0, 0, 0 is: hd_buddy.cpp, laid()
struct BuddyModel {
    HdSolid solid;                 // never drawn itself: the ones made of it for each team are
    bool in_team = false;          // some of its picture has the team's colours
};
struct BuddySkin {
    static const int OWN = -1, NOTHING = -2;
    bool on = false;
    int picture = -1, moods[BUDDY_MOODS];           // in BuddySkins::pictures, -1: none. moods: what goes over `picture`
    int models[BUDDY_PARTS];                        // in BuddySkins::models, -1: the port's drawing
    int worn = OWN;                                 // or the look whose things it wears
};
struct BuddySkins { BuddySkin looks[BUDDY_LOOKS]; std::vector<BuddyPicture> pictures; std::vector<BuddyModel> models; int count = 0; };
struct BuddyFile { std::string name; std::vector<u8> bytes; };

// The picture for the graphics card. team: the colour of the team's cloth and the darker one, where the picture asks for them
std::shared_ptr<const HdPicture> buddy_skin_painted(const HdPicture& picture, bool in_team, const u8 (&team)[2][3]);
// skins.json and the pack's pictures and models; false with err set when something in them is wrong
bool buddy_skins_read(const std::string& json, const std::vector<BuddyFile>& files, BuddySkins& out, std::string& err);
