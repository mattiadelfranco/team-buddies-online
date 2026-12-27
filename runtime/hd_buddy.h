// hd_buddy.h - trial of the HD look (TB_HD_BUDDIES=0 leaves the game's own): the buddies, drawn by hd_buddy.cpp
#pragma once
#include "hd_kept.h"
#include <vector>

// one part of a buddy as it is seen in one picture: all that drawing it needs, so that one can be drawn between two
struct HdBuddy {
    enum Part : u8 { NONE, BODY, HAND, HAND_LEFT, BOOT, BOOT_LEFT, BOOT_FAR, BOOT_FAR_LEFT, HIDDEN }; // HIDDEN: the port's shape has it in another part
    Part part = NONE;
    u8 look = 0, mood = 0, team = 0;       // hd_buddy_shapes.inc
    bool white = false, frozen = false, holds = false, asleep = false;
    u8 flash[3] = {255, 255, 255};         // white: the light on it, which is a colour when it gives an order
    float rim = 0;                         // in a vehicle: how high on the body its opening is, what is below is not drawn; 0: all of it is
    u32 unit = 0;
    int group = 0;                         // of the parts drawn together
    float lean[3] = {0, 0, 1};             // forwards, to its right, stretch: radians, radians, times
    float heal = 0, clock = 0;             // how far the crosses are, 0: none; seconds
    u32 colour = 0;                        // the game's, for hands and feet
    double m[3][3] = {}, at[3] = {};       // from the part to the view, as the GTE has it
    double bm[3][3] = {}, bat[3] = {};     // the body's
    float ox = 0, oy = 0, h = 0, wide = 1, line = 0;
    float light[3] = {0, -1, 0};           // towards it, in the view
};

bool hd_buddies();                               // they are asked for
void hd_buddy_unit(u32 object);                  // the parts that follow are of this unit; 0 or no unit: none
const u8 (&hd_buddy_team(int colour))[2][3];     // a team's cloth and the darker one: 0 blue, brown, green, grey, orange, pink, purple, red, 8 yellow
u32 hd_buddy_ridden();                           // the vehicle being drawn when somebody is in it, or that of the unit being drawn; 0: none
HdBuddy hd_buddy_part(u32 hash);                 // what a model is in it; NONE: the game draws it
// A body kept in the graphics card's memory (hd_card.h), one for each look with each face: a line around it, then what is painted.
// vs_body (gpu.hlsl) turns it as put_body() does on the processor.
// HdBodyPoint::slot: 0 rgb, 1 to 3 HdBodySeen::cloth, 4 the line
struct HdBodyShape { std::vector<HdBodyPoint> points; std::vector<u16> corners; u32 line = 0, first = 0; }; // corners of the line; and of the first area
struct HdBody { HdBodySeen seen; size_t at; float x0, y0, x1, y1; }; // at: before that run of the rest; within it on the screen
int hd_buddy_pic(const HdBuddy& b);              // which of the bodies, -1: it is no body
const HdBodyShape& hd_buddy_shape(int pic);
void hd_buddy_ahead(); // all of them, on a thread of its own while the game starts: some take 4 ms
// in the order it is drawn. body: not among them if the card can draw it (true, and *body says how)
bool hd_buddy_draw(const HdBuddy& b, HdShown& out, HdBody* body = nullptr);
HdBuddy hd_buddy_between(const HdBuddy& a, const HdBuddy& b, float t);
