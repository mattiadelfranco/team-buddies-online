// hd_buddy.h - trial of the HD look (TB_HD_BUDDIES=0 leaves the game's own): the buddies, drawn by hd_buddy.cpp
#pragma once
#include "buddy_skin.h"
#include "game/hd/models/hd_kept.h"
#include <cmath>
#include <string>
#include <vector>

// one part of a buddy as it is seen in one picture: all that drawing it needs, so that one can be drawn between two
struct HdBuddy {
    enum Part : u8 { NONE, BODY, HAND, HAND_LEFT, BOOT, BOOT_LEFT, BOOT_FAR, BOOT_FAR_LEFT, HIDDEN }; // HIDDEN: the port's shape has it in another part
    Part part = NONE;
    u8 look = 0, mood = 0, team = 0;       // hd_buddy_shapes.inc
    u8 pack = 0;                           // whose animations and looks it has: buddy_pack()'s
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
int hd_buddy_weapon(u32 object);                 // the number of the weapon that unit holds, -1: not a unit, or none
bool hd_buddy_in_battle(u32 object);              // it is one of the battle's units, not a character of a map or a mission
u32 hd_buddy_look(const std::string& name);      // a kind of Buddy by its name in docs/TBBUDDY_FORMAT.md: a bit for each HdBuddy::look it has, 0: none
int hd_buddy_look_of(u32 kind);                   // the HdBuddy::look of a kind of unit by its number, -1: it is no Buddy
int hd_buddy_mood(const std::string& name);       // an expression by its name there: HdBuddy::mood, -1: none
int hd_buddy_group();                            // HdBuddy::group of the unit being drawn, 0: none, or it is in a vehicle, whose sides are among its parts
HdBuddy hd_buddy_part(u32 hash);                 // what a model is in it; NONE: the game draws it
HdBuddy::Part hd_buddy_part_of(u32 hash);        // which part of a Buddy a mesh is (hd_mesh_hash), NONE: of no Buddy
// How a unit looks now, all but where its parts are; HdBuddy::unit is 0 when it is no Buddy. Its face and its lean change little by
// little, so what they were is remembered from one vblank to the next: it may be asked as often as one likes, for a picture only
HdBuddy hd_buddy_of(u32 unit);
// How it is lit. light: the game's colour for the part, red lowest, 0x80 a colour in full; all_white: the whole part shows that alone, as
// one does that is hit
void hd_buddy_lit(HdBuddy& b, u32 light, bool all_white);
// A body kept in the graphics card's memory (hd_card.h), one for each look with each face: a line around it, then what is painted.
// vs_body (gpu.hlsl) turns it as put_body() does on the processor.
// HdBodyPoint::slot: 0 rgb, 1 to 3 HdBodySeen::cloth, 4 the line
struct HdBodyShape { std::vector<HdBodyPoint> points; std::vector<u16> corners; u32 line = 0, first = 0; }; // corners of the line; and of the first area
struct HdBody { HdBodySeen seen; size_t at; float x0, y0, x1, y1; }; // at: before that run of the rest; within it on the screen
int hd_buddy_pic(const HdBuddy& b);              // which of the bodies, -1: it is no body
const HdBodyShape& hd_buddy_shape(int pic);
int hd_buddy_pieces(const BuddyTile& t);         // how many a pack's area is cut into on the body
void hd_buddy_ahead(); // all of them, on a thread of its own while the game starts: some take 4 ms
// in the order it is drawn. body: not among them if the card can draw it (true, and *body says how)
bool hd_buddy_draw(const HdBuddy& b, HdShown& out, HdBody* body = nullptr);
// A body, a hand or a boot as smooth round things, to know what is before it and what behind
struct HdRound {
    bool body;
    int n = 0;                                   // a limb's eggs, their middles and halves along the part's axes
    float mid[2][3], half[2][3], eye[3], back[3][3], m[3][3], at[3];
    // looked at from the camera towards this place in the view: how far before the thing's near side it is (> 0), or behind that (< 0),
    // in the view's measure. false: the thing is not in that direction
    bool before(const float (&at)[3], float& by) const;
    // calls do_(place in the view, how much of the thing it stands for) all over the side of a limb that is seen
    template <class F> void each(F do_) const {
        for (int i = 0; i < n; i++) for (int k = 0; k < 16; k++) { // evenly over a ball
            const float z = 1 - (2 * (float)k + 1) / 16, r = std::sqrt(1 - z * z), a = 2.3999632f * (float)k, u[3] = {r * std::cos(a), r * std::sin(a), z};
            float p[3], to = 0, c[3];
            for (int q = 0; q < 3; q++) { p[q] = mid[i][q] + half[i][q] * u[q]; to += (eye[q] - p[q]) * u[q] / half[i][q]; }
            if (to <= 0) continue;
            for (int q = 0; q < 3; q++) c[q] = m[q][0] * p[0] + m[q][1] * p[1] + m[q][2] * p[2] + at[q];
            if (c[2] >= 16) do_(c, .39f * half[i][1] * half[i][2]);
        }
    }
};
bool hd_buddy_round(const HdBuddy& b, HdRound& o); // its place filled in; false: none of these, or it is not seen
HdBuddy hd_buddy_between(const HdBuddy& a, const HdBuddy& b, float t);
