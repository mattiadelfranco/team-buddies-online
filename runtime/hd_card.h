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
    std::vector<HdPoint> new_points;   // painted since the last batch: they go behind what is there
    std::vector<u16> new_corners;
    u32 room = 0;                      // points the buffers hold; 0: none, the processor does it
    u32 points = 0, corners = 0;       // used
    u32 age = 1;                       // the buffers' contents: a piece put there at another age is not there any more
    bool tried = false;                // to make the first ones

    static bool on() { static const bool v = [] { const char* e = getenv("TB_HD_CARD"); return !e || *e != '0'; }(); return v; }

    bool holds(const HdPiece& p) const { return p.card.made == age; }
    bool fits(const HdPiece& p) const { return points + p.pts.size() <= room && corners + p.fan <= room * 3; }
    // A piece painted anew goes behind the others and its old place is lost until the buffers are begun again, so they are
    // made larger only when what is still in use fills half of them.
    u32 room_next() const { return in_use > room / 2 ? std::min(room * 2, POINTS_MOST) : room; }

    void put(const HdPiece& p, size_t which) { // which: of all the pieces of the map
        p.card = {age, points, corners, p.fan};
        new_points.insert(new_points.end(), p.pts.begin(), p.pts.end());
        for (const HdShape& s : p.shapes)
            for (int k = 2; k < std::min<int>(s.n, HD_SHAPE_MOST); k++) for (int c : {0, k - 1, k}) new_corners.push_back((u16)(s.first + c)); // a fan
        points += (u32)p.pts.size();
        corners += p.fan;
        if (which >= sizes.size()) sizes.resize(which + 1);
        in_use += (u32)p.pts.size() - sizes[which];
        sizes[which] = (u32)p.pts.size();
    }
    void empty() { age++; points = corners = in_use = 0; new_points.clear(); new_corners.clear(); sizes.clear(); }
    void sent() { draws.clear(); tris.clear(); }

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
    std::vector<u32> sizes; // points of each piece, as last put
    u32 in_use = 0;         // their sum
};
