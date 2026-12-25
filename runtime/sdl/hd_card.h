// hd_card.h - prototype (TB_HD_CARD=1): the HD ground kept in the graphics card's memory. Each painted piece of a square
// goes there once, when it is first seen; per picture and triangle only the three corners the game has worked out follow,
// and ground.hlsl does the rest of HwRenderer::hd_square(). This is what is kept where; gpu_sdlgpu.cpp does the drawing.
#pragma once
#include "../hd_world.h"
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <vector>

struct HdCard {
    // one triangle of the ground in one picture: ground.hlsl's GroundIn, beside its points
    struct Corner { float x, y, w; };
    struct Tri { Corner at[3]; float burnt[3][3]; u32 corners, attr; };
    static_assert(sizeof(Tri) == 80 && sizeof(HdPoint) == 12, "the vertex layouts of gpu_sdlgpu.cpp");
    // what the triangles of one picture of the liquids share: ground.hlsl's Ground
    struct Shared { float net[73 * 4], at[4], tone[4]; };
    struct Draw { size_t before; HdPiece::Card what; float net; int x0, y0, x1, y1; }; // drawn before that vertex of the batch; the scissor

    static const u32 POINTS_FIRST = 1u << 20, POINTS_MOST = 1u << 24; // room for points (12 bytes each) and thrice as many corners of triangles (2 bytes)
    static const size_t TRIS = 16384;                                 // in one batch

    std::vector<Draw> draws;
    std::vector<Tri> tris;             // one for each draw
    std::vector<HdPoint> new_points;   // painted since the last batch: they go behind what is there
    std::vector<u16> new_corners;
    u32 room = 0;                      // points the buffers hold
    u32 points = 0, corners = 0;       // used
    u32 age = 1;                       // the buffers' contents: a piece put there at another age is not there any more

    static bool on() { static const bool v = [] { const char* e = getenv("TB_HD_CARD"); return e && *e == '1'; }(); return v; }

    static u32 corners_of(const HdPiece& p) {
        u32 n = 0;
        for (const HdShape& s : p.shapes) n += 3u * (u32)std::max(0, std::min<int>(s.n, 32) - 2);
        return n;
    }
    bool holds(const HdPiece& p) const { return p.card.made == age; }
    bool fits(const HdPiece& p) const { return points + p.pts.size() <= room && corners + corners_of(p) <= room * 3; }
    void put(const HdPiece& p) {
        p.card = {age, points, corners, 0};
        new_points.insert(new_points.end(), p.pts.begin(), p.pts.end());
        for (const HdShape& s : p.shapes)
            for (int k = 2; k < std::min<int>(s.n, 32); k++) for (int c : {0, k - 1, k}) new_corners.push_back((u16)(s.first + c)); // as hd_fan()
        p.card.n = corners_of(p);
        points += (u32)p.pts.size();
        corners += p.card.n;
    }
    void empty() { age++; points = corners = 0; new_points.clear(); new_corners.clear(); }

    static Shared shared(float at) {
        Shared s = {};
        const float* t = hd_net_table(at);
        std::copy(t, t + (HD_NET + 1) * (HD_NET + 1), s.net);
        s.at[0] = at;
        hd_env_tone_by(1, s.tone[0], s.tone[1]);
        hd_env_tone_by(0.5f, s.tone[2], s.tone[3]);
        return s;
    }
};
