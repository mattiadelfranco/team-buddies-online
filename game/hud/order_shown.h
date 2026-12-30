// order_shown.h - what orders with the mouse show: order_pointer.cpp makes it of the battle and of what the player does, and
// order_drawing.cpp paints it for the presenter. The places of what can be clicked are worked out once here, for both.
#pragma once
#include "game/platform/platform_common.h"
#include <string>
#include <vector>

namespace order_hud {

// An order's word: what the button would give about a thing, and what a Buddy is at
enum Word { W_NONE, W_ATTACK, W_ATTACK_BASE, W_DEFEND_BASE, W_DESTROY, W_FETCH, W_GET_IN, W_FOLLOW, W_GO, W_STAY, WORDS };
extern const char* const WORD[WORDS];      // in English (notice_words.inc has the others)
bool never_ends(int word);                 // he keeps at it until he is told something else

// The picture's place in the window, and the unit of what is drawn
struct Window { int w = 0, h = 0, left = 0, top = 0, wide = 0, high = 0; float u = 0; };
Window window_of(int ww, int wh);

struct Box {
    int x = 0, y = 0, w = 0, h = 0;
    bool has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// The menu of a thing: the order's word and what it asks over rows of numbers, six in a row, and ALL after the last number
struct MenuLayout { int w = 0, h = 0; std::vector<Box> chips; };   // from its top left corner; the last chip is ALL
MenuLayout menu_layout(float u, int members, bool by_pad);       // by_pad: with a line under them that says the pad's buttons

// The menu of a teammate: his number and what he is at, then a row for each thing he can be told, which a click gives at once
enum MateRow { ROW_FOLLOW, ROW_DEFEND, ROW_STAY, ROW_SWITCH, MATE_ROWS };
struct MateLayout { int w = 0, h = 0; Box rows[MATE_ROWS]; };
MateLayout mate_layout(float u, bool by_pad);

// The panel under the pods: the tick that has new orders wait for their turn, then a row for each order that someone of the team
// is at, with their numbers. A Buddy that has more to do after it has a row of his own, with the signs of that under the word;
// so has one who fetches crates with a vehicle, with a square after the word for each crate it holds, gold for those it has
struct PanelRow {
    int word = W_NONE;
    std::vector<int> places;               // who, by their places in the team's list
    bool everyone = false;                 // all who can be sent: the row says ALL in the place of their numbers
    bool paused = false;                   // the player steers him: what he has to do waits, and there is no word
    std::vector<int> then;                 // the words of what he does after it, in its order
    int crates = 0, holds = 0;             // he fetches crates with a vehicle: those it has, and how many it holds. holds 0: no
};
const int MOST_CHIPS = 5;                  // numbers in a row; of more than that the last says how many others
struct PanelRowLayout { Box row, back; std::vector<Box> chips, then; };   // back: the cross that calls them back
struct PanelLayout { int w = 0, h = 0; Box head, queue; std::vector<PanelRowLayout> rows; Box all; };   // all: the button that calls everyone
PanelLayout panel_layout(float u, const std::vector<PanelRow>& rows, bool open, bool by_pad);   // by_pad: the pad is on it, with that line

// What the pointer is on, of the panel
struct PanelHot {
    enum Part { NOTHING, HEAD, QUEUE, ROW, BACK, CHIP, THEN, ALL } part = NOTHING;
    int row = -1, chip = -1;               // chip: which of the row's numbers, or of what comes after
    bool operator==(const PanelHot& o) const { return part == o.part && row == o.row && chip == o.chip; }
};

struct Tag { int x, y, number; bool gold; };
const int FILLED = 8;                      // steps of the bar that fills while the button is held
struct Shown {
    bool giving = false;                   // the button is down: the word at the pointer
    int word = W_NONE, number = 0;         // number: of who would go, 0 no one
    bool all = false;
    bool unarmed = false;                  // there is someone to send, but this order takes a weapon and no one has one
    bool full = false;                     // or they all have as many jobs as a Buddy keeps
    bool queued = false;                   // the panel's tick is on: a new order waits for its turn
    bool by_pad = false;                   // it is given with the binoculars up: the menus are the pad's, and say its buttons
    bool by_press = false;                 // a menu of the pad's that it opened from the panel: a button answers it, not letting one go
    bool to_mate = false;                  // it is about a teammate: a click opens his menu
    int filled = 0;                        // of FILLED: how much of the half second has gone by
    int x = 0, y = 0;                      // the pointer
    bool mark = false, mark_on_ground = false;   // the corners round what it is about, or an arrow over the place
    int mark_x = 0, mark_y = 0, mark_w = 0, mark_h = 0;
    std::vector<Tag> tags;                 // the numbers over the Buddies
    bool menu = false;
    int menu_x = 0, menu_y = 0, menu_word = W_NONE, hot = -1, nearest = -1;   // chips: the one under the pointer, the nearest's
    std::vector<int> numbers;              // of the menu's chips; ALL comes after them
    bool mate = false;                     // a teammate's menu
    int mate_x = 0, mate_y = 0, mate_number = 0, mate_job = W_NONE, mate_hot = -1;
    bool mate_has_base = false;            // or else the row of the base is dim
    bool panel = false;
    int panel_right = 0, panel_top = 0;    // its top right corner
    bool panel_open = true;
    std::vector<PanelRow> panel_rows;
    PanelHot panel_hot;
    bool panel_by_pad = false;             // the pad is on the panel: panel_hot is where, and a line under it says the pad's buttons
    OrderPods pods;
};
Shown shown_now();                         // order_pointer.cpp: as it last was

}  // namespace order_hud
