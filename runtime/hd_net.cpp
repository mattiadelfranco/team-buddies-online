// hd_net.cpp - trial of the HD look (TB_HD): what moves on liquids. On lava and mud a net of light, as in the game's own
// pictures of them: one table for the whole map, since the net repeats from square to square like those. On water the white
// strokes of the PC version's pictures, each lit and put out along its length. Both go on when the game changes the picture
// of a liquid, so they stop when the game does. Drawing only.
#include "hd_world.h"
#include <algorithm>
#include <cmath>

namespace {

struct Net { float at = -1, v[HD_NET + 1][HD_NET + 1] = {}; }; // v: -1 the dark of a cell .. 1 the light between them
Net s_nets[4];                       // the last ones used: a view's, an in-between frame's
int s_net;                           // the one last used
float s_at;                          // pictures of the game's since the start
int s_whole, s_since, s_every = 4;   // how many so far; ground lists since the last one, and between the two before

void lay_net(Net& net, float at) {
    net.at = at;
    struct Cell { float x, z, r, turn; };
    static const Cell CELLS[] = {{0.14f, 0.16f, 0.02f, 0.f}, {0.50f, 0.08f, -0.03f, 2.1f}, {0.83f, 0.27f, 0.03f, 4.0f}, {0.37f, 0.42f, 0.04f, 1.2f},
                                 {0.04f, 0.60f, -0.01f, 3.1f}, {0.66f, 0.63f, 0.03f, 5.3f}, {0.31f, 0.80f, 0.f, 0.7f}, {0.90f, 0.86f, -0.03f, 2.7f}};
    const float t = at * 6.2831853f / 16;
    for (int j = 0; j < HD_NET; j++) for (int i = 0; i < HD_NET; i++) {
        float a = 9, b = 9; // the two nearest cells
        for (const Cell& c : CELLS) {
            float x = i / (float)HD_NET - c.x - 0.055f * std::cos(t + c.turn), z = j / (float)HD_NET - c.z - 0.055f * std::sin(t + 2 * c.turn);
            x -= std::round(x); z -= std::round(z);
            const float d = std::hypot(x, z) - c.r - 0.03f * std::sin(t + 3 * c.turn);
            if (d < a) { b = a; a = d; } else b = std::min(b, d);
        }
        auto smooth = [](float v) { v = std::clamp(v, 0.f, 1.f); return v * v * (3 - 2 * v); };
        net.v[j][i] = smooth(1 - (b - a) / 0.11f) - smooth((b - a - 0.06f) / 0.14f);
    }
    for (int k = 0; k <= HD_NET; k++) { net.v[k][HD_NET] = net.v[k][0]; net.v[HD_NET][k] = net.v[0][k]; }
}

const Net& net_of(float at) {
    if (s_nets[s_net].at != at) {
        int k = 0;
        while (k < 4 && s_nets[k].at != at) k++;
        if (k == 4) lay_net(s_nets[k = (s_net + 1) % 4], at);
        s_net = k;
    }
    return s_nets[s_net];
}

} // namespace

const float* hd_net_table(float at) { return net_of(at).v[0]; }

void hd_net_step(bool changed) {
    s_since++;
    if (changed) { s_every = std::clamp(s_since, 1, 12); s_since = 0; s_whole++; }
    s_at = (float)s_whole + std::min(1.f, (float)(s_since + 1) / (float)s_every);
}

float hd_net_at() { return s_at; }

HdPoint hd_net_on(HdPoint q, float at) {
    if (q.net >= HD_GLINT) {
        float u = (float)(q.net - HD_GLINT) / 127 - at / 44;
        u -= std::floor(u);
        const float k = std::clamp(std::min(u, 0.42f - u) / 0.1f, 0.f, 1.f);
        auto by = [&](u8 c, float e) { return (u8)((float)c + (e - (float)c) * k + 0.5f); };
        q.r = by(q.r, 238); q.g = by(q.g, 248); q.b = by(q.b, 246);
        hd_env_tone(q.r, q.g, q.b);
        return q;
    }
    const float (&v)[HD_NET + 1][HD_NET + 1] = net_of(at).v;
    const int i = std::clamp((int)std::lround(q.x * HD_NET), 0, HD_NET), j = std::clamp((int)std::lround(q.z * HD_NET), 0, HD_NET);
    const float n = v[j][i] * (float)q.net / 127;
    const bool lava = q.r > 170 && q.b < 90;
    const float to[3] = {n > 0 ? 255.f : lava ? 206.f : q.r * 0.70f, n > 0 ? lava ? 226.f : 252.f : lava ? 58.f : q.g * 0.78f, n > 0 ? lava ? 90.f : 246.f : lava ? 12.f : q.b * 0.86f};
    const float k = n > 0 ? n * (lava ? 0.85f : 0.62f) : -n * 0.8f;
    auto by = [&](u8 c, float e) { return (u8)std::clamp((float)c + (e - (float)c) * k + 0.5f, 0.f, 255.f); };
    q.r = by(q.r, to[0]); q.g = by(q.g, to[1]); q.b = by(q.b, to[2]);
    hd_env_tone(q.r, q.g, q.b, lava ? 0.5f : 1); // lava still glows
    return q;
}

const HdPoint* hd_net_lit(const HdPiece& piece, float at) {
    if (piece.lit_at != at) {
        piece.lit.clear();
        if (std::any_of(piece.pts.begin(), piece.pts.end(), [](const HdPoint& q) { return q.net != 0; })) {
            piece.lit = piece.pts;
            for (HdPoint& q : piece.lit) if (q.net) q = hd_net_on(q, at);
        }
        piece.lit_at = at;
    }
    return piece.lit.empty() ? piece.pts.data() : piece.lit.data();
}
