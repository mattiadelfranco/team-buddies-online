// look.h - the launcher's look, the web site's: each section is a piece of ground (grass, water, dirt...) with cream boards
// on it, drawn with a dark outline and a thick lower side. Colours come from ui.h's col::, which follow what is being
// drawn on: use_ground() and use_board() switch them.
#pragma once
#include "ui.h"

namespace look {
enum Ground { G_HEDGE, G_GRASS, G_PLAN, G_SEA, G_DIRT, G_STONE, G_COUNT };

void set_ground(Ground g);   // the page's, for the frame
void use_ground();           // col:: for what is written on the page's ground
void use_night();            // for the menu and the disc's bar, dark blue
void use_board();            // for a board

// the menu and the ground beside it, joined at the menu's chosen item (tab); full: no menu (the first start)
void land(Rc tab, float menu_w, float bar_h);
void land_full(float low);   // the ground in the lower part, from y = low down

void board(Rc r, float radius = 14);            // a cream board; its colours are in use from here on
void plate(Rc r, u32 face, u32 side, float radius, float down = 0, float depth = 4); // a raised plate (buttons); down: pressed, 0-1
void field(Rc r, bool focus, float radius = 10); // where text is typed, or a choice shown
void bar(Rc r, float from, float to);             // how far something is, 0 to 1, in the middle of r
void scrim(float a = 1);                          // over the window, behind a dialog
void seat(Rc r, int team, bool on);              // a player's place in a room
void art(const char* name, Rc r, float alpha = 1, u32 tint = 0); // a picture of launcher/art, whole inside r, on its lower edge; tint: all in one colour
void buddy(int seat, Rc r, u32 empty = 0);       // the buddy of a seat; -1: nobody's, a shadow (in the text's colour, or in empty)
inline constexpr int TEAMS = 8;                          // the teams' colours; in a battle of more they come again
extern const u32 kTeam[TEAMS], kTeamInk[TEAMS];          // their colours, and the same to write with on a board
} // namespace look
