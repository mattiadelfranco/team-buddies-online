// hud_hd.h - the battle HUD's pieces in the HD look (hud_hd.cpp); hud_modern.cpp places them
#pragma once
#include "vector_art.h"

bool hud_hd_on(); // TB_HD (trial of the HD look) names a folder, hud_style = modern, and not TB_HD_HUD=0
float hud_hd_unit(double picture_h); // window pixels a unit of the drawings: 1080 units are the picture's height at hud_scale 100

enum HdIcon { HD_NONE = -1, HD_HEART, HD_SHELL, HD_GUN, HD_BAZOOKA, HD_GRENADE, HD_TANK, HD_BUDDY, HD_SUPER_BUDDY, HD_CRATE, HD_GLOBE, HD_NO, HD_CHECK,
              HD_CAR, HD_HAMMER, HD_ORDER, HD_CARRY, HD_CROSS, HD_LOW_AMMO, HD_TURRET, // from HD_CAR on: the pods' badges (HD_CARRY: the red square)
              HD_KEY, HD_ICONS }; // HD_KEY: Domination's zone, in its team's colour (HD_GREY: nobody's)
void hd_icon(VecPic& p, HdIcon i, float x, float y, float size, int team = 0); // a square of size pixels

// a plate as the ground's painted patches: a deep line, a thread of light at the top left, an even fill
enum HdPlate { PLATE_NIGHT, PLATE_GOLD, PLATE_GRASS, PLATE_RED };
void hd_plate(VecPic& p, float x, float y, float w, float h, float r, float u, HdPlate kind, float alpha = 1);

struct HdCounter { bool on = false; std::string text; HdIcon icon = HD_NONE; const u32* game = nullptr; float pulse = 1; };
// game: 32 x 32 texels; pulse: the icon's size while it warns, up to 1 (still)
void hd_counters(VecPic& p, float u, const HdCounter* c, int n);
void hd_timer(VecPic& p, float u, const std::string& text);
void hd_menu_button(VecPic& p, float u, bool hot);
void hd_name(VecPic& p, float u, const std::string& name, u32 colour);

struct HdRow { std::string name, ping; u32 name_rgb, ping_rgb; int team, health, buddies; bool out; }; // health < 0: not shown
void hd_players(VecPic& p, float u, const std::vector<HdRow>& rows);

struct HdPod {
    int team = 0;
    float full = 1;           // health, 0 to 1 (0: dead, its eyes crossed)
    bool steered = false;
    bool hit = false;         // the white flash
    float puff = -1;          // gone up in a puff: 0 just now to 1 over; the capsule is not drawn
    HdIcon badge = HD_NONE;
    HdIcon item = HD_NONE;    // what it carries: one of the port's icons, or the game's picture
    const u32* item_px = nullptr;
    int item_w = 0, item_h = 0;
    int toy = -1;             // or its toy id, tried first, with the sprite's name and CRC (hd_item)
    const char* sprite = nullptr;
    u32 crc = 0;
};
void hd_pods(VecPic& p, float u, const std::vector<HdPod>& pods); // the first at the left; the last capsule's right edge is 9 units from the picture's

struct HdScore { int team, score; bool mine; };
void hd_scores(VecPic& p, float u, const std::vector<HdScore>& rows);

// the radar: the disc, what is on it (x, y from the middle, 1 = the rim) and the arrows on the rim. A team of
// HD_GREY is nobody's, HD_WHITE and HD_RED are the missions' targets
const int HD_GREY = -1, HD_WHITE = -2, HD_RED = -3;
struct HdBlip {
    enum Kind { BUDDY, NEUTRAL, BASE, BASE_LOST, SQUARE, BALL, TARGET, ARROW } kind; // SQUARE: a zone, or an animal of a group
    float x, y;
    int team = HD_GREY;
};
// radius: half its width; square: the whole map for 3 or 4 players on one screen; alarm: this player's base is hit
void hd_radar(VecPic& p, float u, float radius, const std::vector<HdBlip>& blips, bool alarm = false, bool square = false);

// hd_items.cpp: a toy's picture by its id; false: not known. For the ids with more than one: the name of its sprite and
// the CRC-32 (zlib) of the sprite's words in VRAM, row by row, low byte first (0: not known)
bool hd_item(VecPic& p, int toy, const char* sprite, u32 crc, float x, float y, float size, int team = 0);
bool hd_picture(VecPic& p, const char* name, float x, float y, float size, bool mega = false); // by the port's own name for it
