// hud_hd.h - the battle HUD's pieces (hud_hd.cpp); hud_modern.cpp places them
#pragma once
#include "vector_art.h"

float hud_hd_unit(double picture_h); // window pixels a unit of the drawings: 1080 units are the picture's height at hud_scale 100

enum HdIcon { HD_NONE = -1, HD_HEART, HD_SHELL, HD_GUN, HD_BAZOOKA, HD_GRENADE, HD_TANK, HD_BUDDY, HD_SUPER_BUDDY, HD_CRATE, HD_GLOBE, HD_NO, HD_CHECK,
              HD_CAR, HD_HAMMER, HD_ORDER, HD_CARRY, HD_CROSS, HD_LOW_AMMO, HD_TURRET, // from HD_CAR on: the pods' badges (HD_CARRY: the red square)
              HD_KEY, HD_ANKH, HD_BIN, HD_LANTERN, // Domination's zones by map, in their team's colour (HD_GREY: nobody's)
              HD_BASE,                              // a team's base, its roof in the team's colour
              HD_RUBBISH, HD_MEDAL, HD_SHIRT, HD_PIG, HD_ALIEN, HD_PENGUIN, HD_ORANGE_FACE, HD_WHITE_FACE, // what missions count
              HD_SKULL,                             // a mission's boss
              HD_ICONS };
void hd_icon(VecPic& p, HdIcon i, float x, float y, float size, int team = 0); // a square of size pixels

// a plate as the ground's painted patches: a deep line, a thread of light at the top left, an even fill
enum HdPlate { PLATE_NIGHT, PLATE_GOLD, PLATE_GRASS, PLATE_RED };
void hd_plate(VecPic& p, float x, float y, float w, float h, float r, float u, HdPlate kind, float alpha = 1);

struct HdCounter { bool on = false; std::string text; HdIcon icon = HD_NONE; const u32* game = nullptr; float pulse = 1; int team = 0; };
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
    bool hot = false;         // under the pointer: a click steers him (buddy_pick.cpp)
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
// A row holds six capsules; a larger team has two rows of smaller ones, the last six on top. All in units of hd_pods_unit
const int HD_PODS_IN_ROW = 6;
const float HD_POD_STEP = 84, HD_POD_ROW = 168;   // from a capsule to the next, from a row to the next
struct HdPodPlace { float x, y; };                // from the picture's top left corner
HdPodPlace hd_pod_place(int pod, int pods);
float hd_pods_unit(float u, int pods);            // u: the HUD's unit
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
void hd_buddy(VecPic& p, float x, float y, float k, int team, bool dim = false); // the whole of one, 140 x 190, its feet at the bottom

// hd_menu.cpp: the game's menus (front end). What the game's own routines were asked to draw in a frame,
// in the game's places (640 x 256), drawn again over the whole window; the words of its pictures are the port's
struct HdMenuPic {
    int n;                    // the game's number of the picture
    float x, y, w, h;         // its top left corner and size
    int toy = -1;             // a toy's picture (57 to 237): its id, with the sprite's name and CRC (hd_item)
    const char* sprite = nullptr;
    u32 crc = 0;
    std::string name;         // a map's name plate with a name of its own (the players' maps)
    std::string key;          // a button's (246 to 253): the key that stands for it; empty: the pad's button,
                              // drawn from px when that is set (another kind of pad)
    const u32* px = nullptr;  // the game's picture, for one the port has no drawing of
    int pw = 0, ph = 0;
};
struct HdMenuText { std::string s; float x, y, w, h; bool selected = false; u32 colour = 0xFFFFFF; int align = 0; bool scroll = false;
                    int typed = 0; }; // the letters' box; align: -1 left, 1 right; scroll: cut at HdMenu::win; typed: the name on TEAM EDIT, see HD_NAME
enum { HD_NAME = 1, HD_NAME_CHOSEN = 2, HD_NAME_MARK = 4 };                                             // it is the row in use; its last letter is marked now
struct HdMenuBar { float x, y, w, h, value; };                                                       // 0 to 1
// screens of the other overlays, numbers of the port's own: a mission's words (GET READY too), the park and the awards (only
// the words, over the game's 3D scene) and a loading picture
enum { HD_BRIEFING = 100, HD_PARK, HD_LOADING };
constexpr float HD_BRIEFING_SIZE = 40, HD_BRIEFING_WIDE = 1110; // its letters and its lines, 1440 to the screen
struct HdMenu {
    int state = -1;           // the game's number of the screen (800D18B4) or one of those; -1: another one, text only
    int title = -1;           // HD_BRIEFING, HD_LOADING: the number of its title's words (hd_menu_words.inc)
    std::string name;         // HD_LOADING: the map, when there is one
    float win[4] = {};        // HD_BRIEFING: the window its words scroll in (x, y, w, h)
    int task = -1;            // HD_LOADING: the mission whose tasks are listed (hd_tasks.inc)
    int lang = 0;             // 0 English, 1 Italian, 2 Spanish
    std::vector<HdMenuPic> pics;
    std::vector<HdMenuText> texts;
    std::vector<HdMenuBar> bars;
    float sel[4] = {};        // the box in the gold frame (x, y, w, h), w = 0: none
    float ask[4] = {};        // a question over the screen, its box (x, y, w, h), w = 0: none; its words and buttons are the
    size_t ask_texts = 0, ask_pics = 0; // last of texts and pics, from these on
};
const char* hd_menu_word(int n, int lang); // of hd_menu_words.inc or the disc's level names; nullptr: none
void hd_menu_levels();                      // reads those names, the first time
std::string hd_two_lines(std::string s);
float hd_button(VecPic& p, float u, const HdMenuPic& q, float x, float y); // one of its buttons round x, y; returns its width in pixels; h 0: only that
void hd_menu(VecPic& p, int w, int h, const HdMenu& m); // the window's size; call it when something changed, not each frame
bool hd_menu_dark(const HdMenu& m); // its ground is black
// hd_medal.cpp: the story's medals, in the game's order: complete, all of it, wrong brothers, sheep sucker, mad mechs, pound, moon, incomplete
bool hd_medal(VecPic& p, int n, float x, float y, float size);
void hd_boss(VecPic& p, float u, const std::string& word, const std::vector<float>& bosses, const std::vector<float>& others); // a mission's boss, or two, how full from 0 to 1, and the smaller ones with it

// hd_say.cpp: the battle's big words (GO!!, YOU LOSE), a letter each: its middle, its height (a capital's) and its turn, in pixels
struct HdLetter { char c; float x, y, h, turn = 0, wide = 1; };
void hd_big(VecPic& p, const std::vector<HdLetter>& word, float alpha = 1);
// a word of them in one row round (x, y), as high as h (a capital) and no wider than room; dots stay small
void hd_word(VecPic& p, const std::string& s, float x, float y, float h, float room, float alpha = 1);
// a line of the battle's plain words: y the middle of its capitals, h their height in pixels, no wider than room; align -1 from x
// on, 0 round x, 1 up to x. Returns its width
float hd_line(VecPic& p, const std::string& s, float x, float y, float h, float room, int align = 0, u32 colour = 0xFFFFFF, float alpha = 1);
// the bubble over a talking buddy: its middle at x, y, `size` wide, its point 0.72 of that below; cell: the icon's place on the
// game's sheet (0 to 15); false: no drawing for that one
bool hd_say(VecPic& p, int cell, float x, float y, float size);
void hd_time_up(VecPic& p, float x, float y, float h); // the crossed clock, a circle h high round (x, y)

// hd_mark.cpp: the marks that float over things in the battle
struct HdButton { // what the player presses, as the port knows it now
    enum Kind { PLAYSTATION, XBOX, KEY, MOUSE } kind = PLAYSTATION;
    int id = 0;       // a pad's: 0 cross, 1 circle, 2 square, 3 triangle (their places on the Xbox one: A, B, X, Y)
    int mouse = 0;    // key_mouse (keys.h): 1 left, 2 middle, 3 right, 4 and 5 the side ones, 6 the wheel, 7 up, 8 down
    std::string cap;  // a key's
};
float hd_button_width(const HdButton& b, float h);
void hd_button(VecPic& p, const HdButton& b, float x, float y, float h);     // round (x, y), h pixels high
void hd_arrow_down(VecPic& p, float x, float y, float h, u32 colour = 0xF6C81C); // round (x, y); "this one"
void hd_prompt(VecPic& p, const HdButton& b, float x, float y, float h);     // the button over the arrow, h high in all
u32 hd_team_colour(int team); // hud_hd.cpp
enum HdOrder { HD_ATTACK, HD_BUILD, HD_DEFEND };
void hd_order(VecPic& p, HdOrder o, float x, float y, float h);              // the order given to a buddy, over its head
void hd_unit_bar(VecPic& p, float x, float y, float h, float full, int team); // the health of the one a medic or a mechanic is at
void hd_corners(VecPic& p, float x, float y, float w, float h, float u, u32 colour = 0x8CD4F6);     // the binoculars' frame, w x h round (x, y)
