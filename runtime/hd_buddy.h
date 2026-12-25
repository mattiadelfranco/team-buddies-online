// hd_buddy.h - trial of the HD look (TB_HD_BUDDIES=0 leaves the game's own): the buddies, drawn by hd_buddy.cpp
#pragma once
#include "psx.h"
#include <vector>

// one part of a buddy as it is seen in one picture: all that drawing it needs, so that one can be drawn between two
struct HdBuddy {
    enum Part : u8 { NONE, BODY, HAND, HAND_LEFT, BOOT, BOOT_LEFT, BOOT_FAR, BOOT_FAR_LEFT, HIDDEN }; // HIDDEN: the port's shape has it in another part
    Part part = NONE;
    u8 look = 0, mood = 0, team = 0;       // hd_buddy_shapes.inc
    bool white = false, frozen = false, holds = false, asleep = false;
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
HdBuddy hd_buddy_part(u32 hash);                 // what a model is in it; NONE: the game draws it
// A body kept in the graphics card's memory (hd_card.h), one for each look with each face: a line around it, then what is painted.
// vs_body (gpu.hlsl) turns it as put_body() does on the processor.
struct HdBodyPoint { float at[3]; s16 out[4], face[4]; u8 rgb[3], slot; };  // slot: 0 rgb, 1 to 3 HdBodySeen::cloth, 4 the line
struct HdBodyShape { std::vector<HdBodyPoint> points; std::vector<u16> corners; u32 line = 0, first = 0; }; // corners of the line; and of the first area
struct HdBodySeen {                              // gpu.hlsl's Body
    float m[3][4], screen[4], row[4], eye[4], light[4], cloth[3][4]; // row[3]: how thick the line is; eye[3]: how frozen; light[3]: all white
    u32 how[4];                                  // [0]: HwVertex::a1
};
struct HdBody { HdBodySeen seen; size_t at; float x0, y0, x1, y1; }; // at: before that vertex of the rest; within it on the screen
int hd_buddy_pic(const HdBuddy& b);              // which of the bodies, -1: it is no body
HdBodyShape hd_buddy_shape(int pic);
// triangles on the screen, in the order they are drawn. body: not among them if the card can draw it (true, and *body says how)
bool hd_buddy_draw(const HdBuddy& b, std::vector<HdVertex>& out, HdBody* body = nullptr);
HdBuddy hd_buddy_between(const HdBuddy& a, const HdBuddy& b, float t);
