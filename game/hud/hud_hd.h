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
std::string latin1(const char* utf8); // hud_modern.cpp: a nickname as the letters of the port's font

struct HdRow { // of the list of who plays (hud_players.cpp)
    std::string name, ping;                    // no ping: there is no session
    u32 name_rgb = 0, ping_rgb = 0;
    int team = 0;
    int health = -1, buddies = -1, points = 0; // health and buddies below 0: not told
    bool mine = false;                         // of a player at this machine: on a lighter band
    bool out = false, beaten = false;          // the player left; the team is out of the battle
};
void hd_players(VecPic& p, float u, const std::vector<HdRow>& rows, bool points); // points: a column of theirs too
float hd_players_high(int rows);               // in units of the drawings

struct HdPod {
    int team = 0;
    float full = 1;           // health, 0 to 1 (0: dead, its eyes crossed)
    bool steered = false;
    bool hot = false;         // under the pointer: a click steers him (buddy_pick.cpp)
    bool hit = false;         // the white flash
    float puff = -1;          // gone up in a puff: 0 just now to 1 over; the capsule is not drawn
    HdIcon badge = HD_NONE;
    int number = 0;           // the number orders with the mouse know him by (order_pointer.cpp), 0 none
    bool chosen = false;      // the order being given goes to him: the number on gold
    HdIcon item = HD_NONE;    // what it carries: one of the port's icons,
    int toy = -1;             // or a toy (hd_item), tried first; -1 none
};
// A row holds six capsules; a larger team has two rows of smaller ones, the last six on top. All in units of hd_pods_unit
const int HD_PODS_IN_ROW = 6;
const float HD_POD_STEP = 84, HD_POD_ROW = 168;   // from a capsule to the next, from a row to the next
struct HdPodPlace { float x, y; };                // from the picture's top left corner
HdPodPlace hd_pod_place(int pod, int pods);
float hd_pods_unit(float u, int pods);            // u: the HUD's unit
float hd_pods_high(float u, int pods);            // in window pixels, u: the HUD's unit
void hd_pods(VecPic& p, float u, const std::vector<HdPod>& pods); // the first at the left; the last capsule's right edge is 9 units from the picture's

struct HdScore { int team, score; bool mine; };
void hd_scores(VecPic& p, float u, const std::vector<HdScore>& rows);
float hd_scores_high(int rows);                   // in units of the drawings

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

// hd_items.cpp: a toy's picture; false: there is no such toy
bool hd_item(VecPic& p, int toy, float x, float y, float size, int team = 0);
int hd_better_toy(int toy);                       // its better version, which has the same picture in a white rim; -1: there is none
bool hd_picture(VecPic& p, const char* name, float x, float y, float size, bool is_upgrade = false); // by the port's own name for it
void hd_buddy(VecPic& p, float x, float y, float k, int team, bool dim = false); // the whole of one, 140 x 190, its feet at the bottom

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
// player_buttons.cpp: the console's button (PAD_CROSS and the like) as that player has it: a key, a button of the mouse or of a
// pad, which is a key with its name when the pad's button has no picture. false: on none
bool hd_button_of(int player, u16 pad_button, HdButton& button);
float hd_button_width(const HdButton& b, float h);
void hd_button(VecPic& p, const HdButton& b, float x, float y, float h);     // round (x, y), h pixels high
void hd_arrow_down(VecPic& p, float x, float y, float h, u32 colour = 0xF6C81C); // round (x, y); "this one"
void hd_prompt(VecPic& p, const HdButton& b, float x, float y, float h);     // the button over the arrow, h high in all
u32 hd_team_colour(int team); // hud_hd.cpp
enum HdOrder { HD_ATTACK, HD_BUILD, HD_DEFEND };
void hd_order(VecPic& p, HdOrder o, float x, float y, float h);              // the order given to a buddy, over its head
void hd_order_sign(VecPic& p, HdOrder o, float x, float y, float h);         // its sign alone, h high round (x, y): a sword, a crate, a shield
void hd_unit_bar(VecPic& p, float x, float y, float h, float full, int team); // the health of the one a medic or a mechanic is at
void hd_number(VecPic& p, int number, float x, float y, float r, float u, bool chosen); // a Buddy's number on a disc round (x, y), pixels
void hd_corners(VecPic& p, float x, float y, float w, float h, float u, u32 colour = 0x8CD4F6);     // the binoculars' frame, w x h round (x, y)
