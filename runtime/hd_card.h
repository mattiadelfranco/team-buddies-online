// hd_card.h - the HD ground kept in the graphics card's memory. Each painted piece of a square goes there once, when it is
// first seen; per picture and triangle only the three corners the game has worked out follow, and vs_ground (gpu.hlsl) does
// there what HwRenderer::hd_job() does on the processor. This is what is kept where; gpu_hw.h fills it, the renderers draw it.
// TB_HD_CARD=0 (test aid): worked out on the processor, as where the card has no room for it.
#pragma once
#include "hd_world.h"
#include <algorithm>
#include <cstdlib>
#include <vector>

const int HD_NETS = (HD_NET + 1) * (HD_NET + 1);

struct HdCard {
    // one triangle of the ground in one picture: vs_ground's GroundIn, beside its points
    struct Corner { float x, y, w; };
    struct Tri { Corner at[3]; float burnt[3][3]; u32 corners, attr; };
    static_assert(sizeof(Tri) == 80 && sizeof(HdPoint) == 12, "the vertex layouts of the renderers");
    // what the triangles of one picture of the liquids share: gpu.hlsl's Ground
    struct Shared { float net[(HD_NETS + 3) / 4 * 4], at[4], tone[4]; };
    static_assert(sizeof(Shared) == 75 * 16, "gpu.hlsl's Ground");
    struct Draw { size_t before; HdPlace what; float net; int x0, y0, x1, y1; }; // drawn before that vertex of the batch; the scissor

    static const u32 POINTS_FIRST = 1u << 20, POINTS_MOST = 1u << 24; // room for points (12 bytes each) and thrice as many corners of triangles (2 bytes)
    static const size_t TRIS = 16384;                                 // in one batch

    std::vector<Draw> draws;
    std::vector<Tri> tris;             // one for each draw
    std::vector<HdPoint> new_points;   // painted since the last batch, and their corners: what goes where there
    std::vector<u16> new_corners;
    struct Part { u32 to, n; };        // so many of them, one after the other, go there
    std::vector<Part> to_points, to_corners;
    u32 room = 0;                      // points the buffers hold; 0: none, the processor does it
    u32 points = 0, corners = 0;       // used
    u32 age = 1;                       // the buffers' contents: a piece put there at another age is not there any more
    bool tried = false;                // to make the first ones

    static bool on() { static const bool v = [] { const char* e = getenv("TB_HD_CARD"); return !e || *e != '0'; }(); return v; }

    bool holds(const HdPiece& p) const { return p.card.made == age; }
    // A piece painted anew takes its old place again if that is large enough, else one behind all the others. Its old place
    // may be read by what this batch draws: that is to be drawn first.
    bool in_batch(const HdPiece& p, size_t which) const { return refits(p, which) && places[which].batch == batch; }
    bool fits(const HdPiece& p, size_t which) const { return refits(p, which) || (points + spare(p.pts.size()) <= room && corners + spare(p.fan) <= room * 3); }
    // Full: larger, with what is there, as long as pieces still in use fill half of it; else begun again
    bool grows() const { return in_use > room / 2 && room < POINTS_MOST; }

    void put(const HdPiece& p, size_t which) { // which: of all the pieces of the map
        if (which >= places.size()) places.resize(which + 1);
        Place& l = places[which];
        size_t np = p.pts.size(), nc = even(p.fan); // how many are sent: the room left behind a new one too, so that they follow one another
        if (!refits(p, which)) {
            in_use += spare(np) - l.points_room;
            l = {points, spare(np), corners, spare(nc), 0};
            points += l.points_room;
            corners += l.corners_room;
            np = l.points_room;
            nc = l.corners_room;
        }
        p.card = {age, l.points, l.corners, p.fan};
        part(to_points, l.points, (u32)np);
        part(to_corners, l.corners, (u32)nc);
        const size_t from = new_points.size(), from_c = new_corners.size();
        new_points.insert(new_points.end(), p.pts.begin(), p.pts.end());
        new_points.resize(from + np);
        for (const HdShape& s : p.shapes)
            for (int k = 2; k < std::min<int>(s.n, HD_SHAPE_MOST); k++) for (int c : {0, k - 1, k}) new_corners.push_back((u16)(s.first + c)); // a fan
        new_corners.resize(from_c + nc);
    }
    void drawn(size_t which) { places[which].batch = batch; }
    void empty() { age++; points = corners = in_use = 0; places.clear(); uploaded(); }
    void uploaded() { new_points.clear(); new_corners.clear(); to_points.clear(); to_corners.clear(); }
    void sent() { draws.clear(); tris.clear(); batch++; }

    static Shared shared(float at) {
        Shared s = {};
        const float* t = hd_net_table(at);
        std::copy(t, t + HD_NETS, s.net);
        s.at[0] = at;
        hd_env_tone_by(1, s.tone[0], s.tone[1]);
        hd_env_tone_by(0.5f, s.tone[2], s.tone[3]);
        return s;
    }

private:
    struct Place { u32 points = 0, points_room = 0, corners = 0, corners_room = 0, batch = 0; }; // batch: the last one that drew it
    std::vector<Place> places; // each piece's, as last put
    u32 in_use = 0;            // their points
    u32 batch = 1;
    static u32 spare(size_t n) { return even(n + n / 8); }
    static u32 even(size_t n) { return (u32)(n + 1) & ~1u; } // corners: whole pairs, 4 bytes, are copied fastest
    bool refits(const HdPiece& p, size_t which) const { return which < places.size() && p.pts.size() <= places[which].points_room && p.fan <= places[which].corners_room; }
    static void part(std::vector<Part>& to, u32 at, u32 n) {
        if (!to.empty() && to.back().to + to.back().n == at) to.back().n += n;
        else to.push_back({at, n});
    }
};
