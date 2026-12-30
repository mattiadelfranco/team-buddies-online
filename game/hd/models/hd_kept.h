// hd_kept.h - things of flat faces that keep their shape: weapons, turrets, bases, power-ups, a buddy's hands, feet and hat, the
// rows of bushes around the map. Their corners lie in the graphics card's memory from when they are first seen (hd_card.h) and
// vs_solid (gpu.hlsl) turns, lights and grows them; for a picture only how they are seen follows, and which faces in which order.
// Without the card hd_kept.cpp does the same on the processor.
#pragma once
#include "game/console/psx.h"
#include <memory>
#include <vector>

struct HdPicture; // hd_textured.h

struct HdBodyPoint { float at[3]; s16 out[4], face[4]; u8 rgb[3], slot; }; // of a buddy's body (hd_buddy.h), and of a solid as solid_point() makes it
struct HdBodySeen {                              // gpu.hlsl's Body
    float m[3][4], screen[4], row[4], eye[4], light[4], cloth[3][4]; // row[3]: how thick the line is; eye[3]: how frozen; light[3]: all white
    // for a solid: eye[0]: how thick the pale line around the dark one is; light[3]: all white; a colour of `cloth` is multiplied by the point's own
};

enum HdSolidKind { SOLID_OWN = 0, SOLID_CLOTH = 1, SOLID_INK = 4, SOLID_HALO = 5, SOLID_TEXTURED = 6, SOLID_PICTURE = 7, SOLID_DARK = 8 }; // CLOTH + 0..2; TEXTURED: of the solid's own picture; PICTURE: of the backdrop; + DARK: in no light, `low` all over
// n: which way it faces; low: how light it is where it is turned away; out: its way for a line around the thing, at most 2 long
HdBodyPoint solid_point(const float (&at)[3], const float (&n)[3], const float (&out)[3], const u8 (&rgb)[3], float low, int kind);
// a point of a solid with a picture of its own; texture: where in it, 32767 for `repeats` times its size; dimmest: `low`, of 255
HdBodyPoint solid_textured_point(const float (&at)[3], const float (&n)[3], const s16 (&texture)[2], u8 dimmest, u8 repeats);

struct HdSolid {
    std::vector<HdBodyPoint> points;
    std::vector<u32> order;                      // corners that are always drawn in the same order: for HdShown::Run::fixed
    std::shared_ptr<const HdPicture> picture;    // the one its SOLID_TEXTURED points show. Its faces come in no order: only the card draws it, by their distance
    bool painted = false;                        // with a picture: it is paint on what is drawn just before it, so its far side is not seen, and how far it is is known already
    bool one_sided = false;                      // with a picture: a face a, b, c is seen only from the side that (b - a) x (c - a) points to
    u32 outline = 0;                             // with a picture: so many corners of `order` are its outline, the others its faces
    struct Version { u32 outline, outline_n, faces, faces_n; float off; }; // its corners in `order`, and how far it is off the model
    std::vector<Version> versions;               // with a picture: the model as it is, then simpler ones (hd_simpler.h), if it has them
    struct Part { u32 from, n; };
    mutable std::vector<Part> changed;           // points changed since the card had them; for the one who has them there to empty
    u32 id = 0, made = 0;                        // its number, and how often it was made anew
    float mid[3] = {}, half[3] = {}, out = 0;    // the box it lies in, its longest `out`
    void done();                                 // its points are all there (again)
};

// One thing as it is seen in one picture, drawn run by run
struct HdShown {
    struct Run {
        const HdSolid* solid;                    // null: triangles worked out here, v[first .. first + n)
        u32 seen, first, n;                      // corners of the solid: order[first .. first + n), or the solid's own `order`
        bool fixed;
    };
    std::vector<Run> runs;
    std::vector<HdBodySeen> seen;
    std::vector<u16> order;
    std::vector<HdVertex> v;
    int rides = -1;                              // the one of `seen` v goes along with, -1: none
    u32 who = 0;                                 // whose it is, so that pieces of it find it again in the picture before; 0: nobody's
    bool empty() const { return runs.empty(); }
    void clear() { runs.clear(); seen.clear(); order.clear(); v.clear(); rides = -1; who = 0; }
    void begin(const HdSolid* s, u32 how) { end(); runs.push_back({s, how, (u32)(s ? order.size() : v.size()), 0, false}); } // what is put in order, or in v, from here on
    void end() {
        if (runs.empty()) return;
        Run& r = runs.back();
        if (!r.fixed) r.n = (u32)(r.solid ? order.size() : v.size()) - r.first;
        if (!r.n) runs.pop_back();
    }
};

bool hd_solid_ahead(const HdSolid& s, const HdBodySeen& how); // all of it is before the camera
bool hd_solid_box(const HdSolid& s, const HdBodySeen& how, float (&box)[4]); // it lies within: x0 y0 x1 y1 on the screen; false: not known, some of it is too near
void hd_solid_run(const HdShown& s, const HdShown::Run& r, std::vector<HdVertex>& out); // its triangles, worked out on the processor
void hd_solid_all(const HdShown& s, std::vector<HdVertex>& out);      // ... of all runs

// A thing flashes in a colour: white when it is hit, red, green or yellow when an order is about it
struct HdFlash { u8 r = 255, g = 255, b = 255; bool is_white() const { return r == 255 && g == 255 && b == 255; } };
HdFlash hd_flash_of(u32 light);                 // the light the game puts on it then (800BCB74: white hit, red to attack, green to defend, yellow to build), 0x80 being all
void hd_flash_in(HdShown& s, HdFlash colour);   // what was drawn all white, in that colour: on the processor, the card has only white
void hd_line_in(HdShown& s, HdFlash colour);    // the line around its solids (SOLID_INK), in that colour: on the processor, the card has only the dark one
HdBodySeen hd_seen_between(const HdBodySeen& a, const HdBodySeen& b, float t);
void hd_seen_ride(const HdBodySeen& from, const HdBodySeen& to, HdVertex* v, size_t n); // triangles seen as in `from`, as they are in `to`
