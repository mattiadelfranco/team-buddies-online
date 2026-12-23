// hd_ground.cpp - trial of the HD look (TB_HD=<folder>): the ground as shapes painted by the port, for the one map
// whose plan is in <folder>/ground.txt.
//
// The look follows the 1999 screenshots of the unreleased PC version: two greens in big patches whose borders are
// only straight lines and quarter circles of half a square, with a dark line; raised land in plain colours, its
// faces shading into each other. No colour is flat: wide soft light and shade lies over everything, land darkens at
// the foot of a hill and in its shadow, and slopes lighten towards their top. A patch is given by the corners of the squares that are
// dark (65 x 65); which of the 16 pieces a square shows follows from its four.
// Every triangle the game draws becomes a list of convex polygons cut to it, worked out once per map.
#include "hd_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

namespace {

const int N = 64, C = N + 1;
struct V2 { float x, z; };
struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
using Poly = std::vector<V2>;

struct Plan {
    bool ok = false;
    int height[C][C];     // eighths of a square
    char top[N][N], side[N][N];
    bool dark[C][C];
    std::vector<V2> crosses;
    std::vector<int> pads;
};
Plan s_plan;
u64 s_seen;               // the map's tables the pieces were made for
bool s_fits;
bool s_other_cut[N][N];   // a square's diagonal runs from x + 1, z to x, z + 1
bool s_flip;              // the plan's rows run the other way than the game's
std::vector<std::array<HdPiece, 4>> s_pieces; // per square, by the corner a triangle leaves out
struct Tile;
std::vector<std::shared_ptr<Tile>> s_tiles;  // squares worked out so far
std::vector<V2> s_cross[N][N];
float s_high[C][C];       // the corners' heights in the game, in squares
float s_burn[C][C];       // 1, less where an explosion has darkened the ground
u8 s_stuff[N][N][2];      // what each square's two triangles are made of
const Rgb INK = {13, 13, 14}, DARK = {40, 148, 84}, CROSS = {58, 160, 100};
// the colours are those of the unreleased version's screenshots: pale and blue green, orange earth, dark brown, soft blue

float hgt(int x, int z) { // the rounded tops made flat
    const float h = s_plan.height[z][x] / 8.f;
    return h >= 2.4f ? 3.f : h;
}
bool flat_around(V2 c) { // the squares a cross covers are level in the game too
    const int x0 = std::max(0, (int)(c.x - 0.43f)), x1 = std::min(N, (int)(c.x + 0.43f) + 1);
    const int z0 = std::max(0, (int)(c.z - 0.43f)), z1 = std::min(N, (int)(c.z + 0.43f) + 1);
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) if (s_plan.height[z][x] != s_plan.height[z0][x0]) return false;
    return true;
}
V3 at(int x, int z) { return {(float)x, hgt(x, z), (float)z}; }

const Rgb RAISED = {92, 188, 126};
Rgb top_of(char c) { return c == 'b' ? Rgb{0, 137, 205} : c == 'o' ? Rgb{232, 158, 30} : c == 'p' ? DARK : RAISED; }
Rgb side_of(char c) { return c == 's' ? Rgb{198, 105, 37} : c == 'c' ? Rgb{126, 74, 41} : RAISED; }

// the light green: one colour. Light and dark only tell a change of level
const Rgb LIGHT = {136, 199, 100};

struct Tri { int x, z, out; int cx[3], cz[3]; bool level, grass; Rgb col; V3 n; };

// the triangle of a square that leaves corner `out` out (bit 0: x + 1, bit 1: z + 1)
Tri tri_of(int x, int z, int out) {
    Tri t{};
    t.x = x; t.z = z; t.out = out;
    int k = 0;
    for (int c = 0; c < 4; c++) if (c != out) { t.cx[k] = x + (c & 1); t.cz[k] = z + (c >> 1); k++; }
    const V3 a = at(t.cx[0], t.cz[0]), b = at(t.cx[1], t.cz[1]), c = at(t.cx[2], t.cz[2]);
    const V3 u = {b.x - a.x, b.y - a.y, b.z - a.z}, v = {c.x - a.x, c.y - a.y, c.z - a.z};
    V3 n = {u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    const float l = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z) * (n.y < 0 ? -1.f : 1.f);
    t.n = {n.x / l, n.y / l, n.z / l};
    t.level = t.n.y > 0.999f;
    const char top = s_plan.top[z][x];
    // beside a slope the colour is the raised land's: the part of the square on the ground is grass
    t.grass = t.level && a.y == 0 && (top == '.' || top == 'g' || s_plan.side[z][x] != '.');
    t.col = t.level ? top_of(top) : side_of(s_plan.side[z][x]);
    return t;
}

void cut_half(Poly& p, V2 a, V2 b) { // keeps what is left of a -> b
    Poly o;
    auto side = [&](V2 q) { return (b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x); };
    for (size_t i = 0; i < p.size(); i++) {
        const V2 s = p[i], e = p[(i + 1) % p.size()];
        const float ds = side(s), de = side(e);
        if (ds >= 0) o.push_back(s);
        if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float t = ds / (ds - de); o.push_back({s.x + (e.x - s.x) * t, s.z + (e.z - s.z) * t}); }
    }
    p.swap(o);
}

float bilinear(float x, float z, float (*f)(int, int)) {
    x = std::clamp(x, 0.f, (float)N - 0.001f);
    z = std::clamp(z, 0.f, (float)N - 0.001f);
    const int i = (int)x, j = (int)z;
    const float a = x - i, b = z - j;
    return (f(i, j) * (1 - a) + f(i + 1, j) * a) * (1 - b) + (f(i, j + 1) * (1 - a) + f(i + 1, j + 1) * a) * b;
}

// light on a colour: the sun warms it, the shade cools it
Rgb lit(Rgb c, float l) {
    if (c.g > c.r && c.g > c.b && l < 1) return {c.r * std::pow(l, 1.9f), c.g * std::pow(l, 0.95f), c.b * std::pow(l, 0.85f)}; // grass turns blue green
    return {c.r * std::pow(l, 1.25f), c.g * l, c.b * std::pow(l, 0.75f)};
}

// A square's surface, rounded: the game's heights smoothed over most of a square around, and what lies on it smoothed
// the same way, so that a hill's outline, its edges and the lines on it bend together. Eight steps per square.
const int S = 8, K = 11, W = S + 3; // nodes -1 .. S + 1
const int KINDS = 7;               // grass, stone, clay, raised green, water, lava, pad
struct Tile {
    bool plain;                    // level all around and of one kind: nothing to round
    int kind;
    float up[W][W];                // above the game's own surface
    float high[W][W];              // the rounded surface
    float light[W][W], grass[W][W]; // of slopes and raised land; of the grass
    bool has[KINDS];
    float part[KINDS][W][W];       // how much of the surroundings is of each kind
};

int kind_of(char c) { return c == 's' ? 1 : c == 'c' ? 2 : c == 'b' ? 4 : c == 'o' ? 5 : c == 'p' ? 6 : 3; }
Rgb colour_of(int k) { const char* c = " scgbop"; return k == 1 || k == 2 ? side_of(c[k]) : top_of(c[k]); }

int half_at(int i, int j, float a, float b) { return s_other_cut[j][i] ? a + b > 1 : a <= b; } // the square's triangle

float calm(float h) { return h >= 2.4f ? 3.f : h; } // for the light a hill's bumpy top is level

template <class F> float high_at(float x, float z, F of) { // the game's surface
    x = std::clamp(x, 0.f, (float)N); z = std::clamp(z, 0.f, (float)N);
    const int i = std::min((int)x, N - 1), j = std::min((int)z, N - 1);
    const float a = x - i, b = z - j, h0 = of(s_high[j][i]), h1 = of(s_high[j][i + 1]), h2 = of(s_high[j + 1][i]), h3 = of(s_high[j + 1][i + 1]);
    if (s_other_cut[j][i]) return a + b <= 1 ? h0 + (h1 - h0) * a + (h2 - h0) * b : h3 + (h2 - h3) * (1 - a) + (h1 - h3) * (1 - b);
    return a > b ? h0 + (h1 - h0) * a + (h3 - h1) * b : h0 + (h2 - h0) * b + (h3 - h2) * a;
}

// the rounding given to a sharp edge: a little less than the smoothing, so that feet stay on the ground
float round_by(float d) { const float e = d > 0 ? 0.06f : 0.04f, r = std::sqrt(d * d + e * e) - e; return d > 0 ? r : -r; }

float bump(float d, float wide) { return std::exp(-d * d / (2 * wide * wide)); } // d in squares
const float WIDTHS[4] = {0.36f, 0.48f, 0.54f, 0.80f}; // small things, the surface, outlines on the ground, hollows
enum { FINE, SURFACE, OUTLINE, HOLLOW };

// The land the light falls on: the corners' heights spread over their neighbours, with a cubic spline through them. It
// has no edge anywhere, so that one side of a hill passes into the next without a ray.
#ifndef SPREAD
#define SPREAD 2
#endif
const float LINE = 0.032f; // half the width of every line on the ground, in squares: as in the screenshots

float wave(float x, float z) { // -1 .. 1: lobes about a square and a half long, here more, there less
    const float a = std::sin(4.2f * x + 1.2f * std::sin(1.7f * z + 0.4f)), b = std::sin(3.9f * z + 1.2f * std::sin(1.9f * x + 2.f));
    return 0.5f * (a + b) * (0.7f + 0.3f * std::sin(0.8f * x - 1.1f * z));
}

struct Slope { float h, x, z; };
Slope lie_of(float x, float z) {
    auto corner = [](int i, int j) { return calm(s_high[std::clamp(j, 0, N)][std::clamp(i, 0, N)]); };
    const int i0 = (int)std::floor(x), j0 = (int)std::floor(z), R = SPREAD;
    auto spline = [](float t, float (&w)[4], float (&d)[4]) {
        const float u = 1 - t;
        w[0] = u * u * u / 6; w[1] = (3 * t * t * t - 6 * t * t + 4) / 6; w[2] = (3 * u * u * u - 6 * u * u + 4) / 6; w[3] = t * t * t / 6;
        d[0] = -u * u / 2; d[1] = (3 * t * t - 4 * t) / 2; d[2] = -(3 * u * u - 4 * u) / 2; d[3] = t * t / 2;
    };
    auto spread = [&](const float (&w)[4], float* o) { // the weights after R rounds of 1 2 1
        float a[12] = {}, b[12];
        for (int k = 0; k < 4; k++) a[k + R] = w[k];
        for (int n = 0; n < R; n++) { for (int k = 0; k < 4 + 2 * R; k++) b[k] = (k ? a[k - 1] : 0) / 4 + a[k] / 2 + a[k + 1] / 4; std::copy(b, b + 4 + 2 * R, a); }
        std::copy(a, a + 4 + 2 * R, o);
    };
    float wx[4], dx[4], wz[4], dz[4], WX[12], DX[12], WZ[12], DZ[12];
    spline(x - i0, wx, dx); spline(z - j0, wz, dz);
    spread(wx, WX); spread(dx, DX); spread(wz, WZ); spread(dz, DZ);
    Slope s{};
    for (int j = 0; j < 4 + 2 * R; j++) for (int i = 0; i < 4 + 2 * R; i++) {
        const float h = corner(i0 - 1 - R + i, j0 - 1 - R + j);
        s.h += h * WX[i] * WZ[j]; s.x += h * DX[i] * WZ[j]; s.z += h * WX[i] * DZ[j];
    }
    return s;
}

float rim(float v) { return std::clamp(std::min(v, (float)N - v) / 1.5f, 0.f, 1.f); } // nothing rises off the wall around the map

void smooth_tile(int x, int z, Tile& t) {
    t.kind = s_stuff[z][x][0];
    t.plain = true;
    const float h = s_high[z][x];
    for (int j = std::max(0, z - 2); j <= std::min(N, z + 3); j++) for (int i = std::max(0, x - 2); i <= std::min(N, x + 3); i++) t.plain &= s_high[j][i] == h;
    for (bool& b : t.has) b = false;
    for (int j = std::max(0, z - 2); j <= std::min(N - 1, z + 2); j++)
        for (int i = std::max(0, x - 2); i <= std::min(N - 1, x + 2); i++) for (u8 k : s_stuff[j][i]) { t.has[k] = true; t.plain &= k == t.kind; }
    const int M = W + 2 * K;
    float game[W][W] = {}, soft[W][W] = {}, open[W][W] = {}, even[W][W] = {}, low[W][W] = {};
    if (!t.plain) {
        float ws[4][2 * K + 1];
        for (int n = 0; n < 4; n++) {
            float sum = 0;
            for (int k = -K; k <= K; k++) sum += ws[n][k + K] = bump((float)k / S, WIDTHS[n]);
            for (float& v : ws[n]) v /= sum;
        }
        static float a[M][M], b[W][M];
        auto blur = [&](float (&to)[W][W], int width) {
            const float* w = ws[width];
            for (int j = 0; j < W; j++) for (int i = 0; i < M; i++) { float v = 0; for (int k = 0; k <= 2 * K; k++) v += w[k] * a[j + k][i]; b[j][i] = v; }
            for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) { float v = 0; for (int k = 0; k <= 2 * K; k++) v += w[k] * b[j][i + k]; to[j][i] = v; }
        };
        for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) a[j][i] = high_at(x + (float)(i - K - 1) / S, z + (float)(j - K - 1) / S, [](float v) { return v; });
        for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) game[j][i] = a[j + K][i + K];
        // hollows are shallow: they may go down more gently than a hill, feet stay where they are all the same
        bool hollow = false;
        for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) hollow |= a[j][i] < 0;
        if (hollow) {
            static float all[M][M];
            std::memcpy(all, a, sizeof all);
            for (auto& row : a) for (float& v : row) v = std::min(v, 0.f);
            blur(low, HOLLOW);
            for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) a[j][i] = std::max(all[j][i], 0.f);
        }
        blur(soft, SURFACE);
        for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) soft[j][i] += low[j][i];
        for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) a[j][i] = high_at(x + (float)(i - K - 1) / S, z + (float)(j - K - 1) / S, calm);
        blur(even, SURFACE);
        static u8 kind[M][M][4]; // around each node, a little to each side: a node may lie on an edge
        for (int j = 0; j < M; j++)
            for (int i = 0; i < M; i++)
                for (int k = 0; k < 4; k++) {
                    const float px = std::clamp(x + (float)(i - K - 1) / S + (k == 0 ? 0.03f : k == 1 ? -0.03f : k == 2 ? 0.01f : -0.01f), 0.f, N - 0.001f);
                    const float pz = std::clamp(z + (float)(j - K - 1) / S + (k == 0 ? 0.01f : k == 1 ? -0.01f : k == 2 ? -0.03f : 0.03f), 0.f, N - 0.001f);
                    kind[j][i][k] = s_stuff[(int)pz][(int)px][half_at((int)px, (int)pz, px - (int)px, pz - (int)pz)];
                }
        for (int m = 0; m < KINDS; m++) {
            if (!t.has[m]) continue;
            for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) { int n = 0; for (u8 k : kind[j][i]) n += k == m; a[j][i] = (float)n / 4; }
            blur(t.part[m], FINE);
            if (m == 0) blur(open, OUTLINE);
        }
        // an outline on the ground bends wider than what is on the land: the grass takes its wide share, the others keep theirs of the rest
        if (t.has[0])
            for (int j = 0; j < W; j++)
                for (int i = 0; i < W; i++) {
                    const float land = 1 - t.part[0][j][i];
                    float most = 0;
                    int best = -1;
                    for (int m = 1; m < KINDS; m++) if (t.has[m] && t.part[m][j][i] > most) { most = t.part[m][j][i]; best = m; }
                    if (land > 1e-3f) { for (int m = 1; m < KINDS; m++) if (t.has[m]) t.part[m][j][i] *= (1 - open[j][i]) / land; }
                    else if (best > 0) t.part[best][j][i] = 1 - open[j][i];
                    t.part[0][j][i] = open[j][i];
                }
    }
    for (int m : {4, 6}) // the shores of water and the floors of hollows are wavy too
        if (!t.plain && t.has[m])
            for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) { float& v = t.part[m][j][i]; v += 0.13f * 4 * v * (1 - v) * wave(x + (float)(i - 1) / S, z + (float)(j - 1) / S); }
    for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) { t.up[j][i] = round_by(soft[j][i] - game[j][i]); if (t.up[j][i] > 0) t.up[j][i] *= rim(x + (float)(i - 1) / S) * rim(z + (float)(j - 1) / S); t.high[j][i] = t.plain ? h : game[j][i] + t.up[j][i]; }
    for (int j = 0; j < W; j++)
        for (int i = 0; i < W; i++) {
            const float px = x + (float)(i - 1) / S, pz = z + (float)(j - 1) / S;
            const Slope lie = lie_of(px, pz);
            const float sx = lie.x, sz = lie.z;
            // one sun, where the game's own light comes from (measured on its colours), its shade a little lighter;
            // hollows darker, edges lighter
            // a low slope counts for more than it is, or a shallow hollow would look level
            const float gain = 1 + 1.3f / (1 + 1.5f * (sx * sx + sz * sz)), ax = sx * gain, az = sz * gain;
            const float l = std::sqrt(ax * ax + az * az + 1);
            float s = 0.61f + (0.32f * ax + 0.39f + 0.39f * az) / l;
            s = s < 1 ? 1 - (1 - s) * 0.62f : 1 + (s - 1) * 0.4f;
            const float in = lie.h - (t.plain ? calm(h) : even[j][i]);
            s *= in > 0 ? 1 - 0.18f * (1 - std::exp(-in / 0.16f)) : 1 + 0.10f * (1 - std::exp(in / 0.2f));
            // the grass is level: one colour, but for a dark edge where land rises from it
            const float near = 1 - 0.36f * (1 - std::exp(-std::pow(std::max(0.f, lie.h) / 0.6f, 1.6f)));
            const float bx = std::clamp(x + (float)(i - 1) / S, 0.f, (float)N), bz = std::clamp(z + (float)(j - 1) / S, 0.f, (float)N);
            const float burn = bilinear(bx, bz, [](int p, int q) { return s_burn[q][p]; });
            t.light[j][i] = s * burn;
            t.grass[j][i] = near * burn;
        }
}

float on_tile(const float (&f)[W][W], V2 q) {
    const float x = std::clamp(q.x, 0.f, 1.f) * S + 1, z = std::clamp(q.z, 0.f, 1.f) * S + 1;
    const int i = std::min((int)x, S), j = std::min((int)z, S);
    const float a = x - i, b = z - j;
    return (f[j][i] * (1 - a) + f[j][i + 1] * a) * (1 - b) + (f[j + 1][i] * (1 - a) + f[j + 1][i + 1] * a) * b;
}

// land below the ground around it: its sides grow darker on the way down, its floor is a little darker
Rgb lie(int kind, const Tile& t, V2 q) {
    const float deep = std::clamp(on_tile(t.high, q) / -0.5f, 0.f, 1.f);
    return lit(colour_of(kind), on_tile(t.light, q) * (1 - (kind == 1 || kind == 2 ? 0.38f : 0.12f) * deep));
}

struct Painter {
    HdPiece& out;
    const Tile& tile;
    V2 t[3];
    bool other;
    // cut to the triangle, then along a grid, so that a colour may change inside it
    template <class F> void add(Poly p, F colour) {
        for (int k = 0; k < 3 && p.size() >= 3; k++) cut_half(p, t[k], t[(k + 1) % 3]);
        if (p.size() < 3) return;
        const int R = tile.plain ? 4 : S;
        const float G = 1.f / R;
        float x0 = 1, x1 = 0, z0 = 1, z1 = 0;
        for (const V2& q : p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
        for (int j = std::max(0, (int)(z0 / G)); j < R && j * G < z1; j++)
            for (int i = std::max(0, (int)(x0 / G)); i < R && i * G < x1; i++) {
                const V2 a = {i * G, j * G}, b = {(i + 1) * G, j * G}, c = {(i + 1) * G, (j + 1) * G}, d = {i * G, (j + 1) * G};
                Poly q = p;
                cut_half(q, a, b); if (q.size() >= 3) cut_half(q, b, c);
                if (q.size() >= 3) cut_half(q, c, d);
                if (q.size() >= 3) cut_half(q, d, a);
                put(q, colour);
            }
    }
    template <class F> void put(const Poly& p, F colour) {
        if (p.size() < 3) return;
        float area = 0;
        for (size_t i = 0; i < p.size(); i++) { const V2 a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.z - b.x * a.z; }
        if (std::fabs(area) < 1e-6f) return;
        out.shapes.push_back({(u16)out.pts.size(), (u16)p.size()});
        for (const V2& q : p) {
            const Rgb c = colour(q);
            auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); };
            out.pts.push_back({q.x, q.z, tile.plain ? 0.f : on_tile(tile.up, q), u(c.r), u(c.g), u(c.b)});
        }
    }
};

const Poly SQUARE = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

Poly capsule(V2 a, V2 b, float r) { // a line of half width r with round ends
    const float ang = std::atan2(b.z - a.z, b.x - a.x);
    Poly p;
    for (int k = 0; k <= 6; k++) { const float t = ang + 1.5707963f + 3.1415927f * k / 6; p.push_back({a.x + r * std::cos(t), a.z + r * std::sin(t)}); }
    for (int k = 0; k <= 6; k++) { const float t = ang - 1.5707963f + 3.1415927f * k / 6; p.push_back({b.x + r * std::cos(t), b.z + r * std::sin(t)}); }
    return p;
}

// the two greens: a border runs half way between a dark corner and a light one, bent and a little wavy
float darkness(float x, float z) {
    auto share = [](float d) { return 0.5f * std::erf(d / (0.30f * 1.4142136f)); };
    const int i0 = (int)std::floor(x + 0.5f), j0 = (int)std::floor(z + 0.5f);
    float v = 0;
    for (int j = j0 - 1; j <= j0 + 1; j++)
        for (int i = i0 - 1; i <= i0 + 1; i++)
            if (s_plan.dark[std::clamp(j, 0, N)][std::clamp(i, 0, N)]) v += (share(i + 0.5f - x) - share(i - 0.5f - x)) * (share(j + 0.5f - z) - share(j - 0.5f - z));
    return v + 1.33f * 0.19f * wave(x, z); // 1.33: how fast it changes across a border, per square
}

void paint_grass(Painter& p, int x, int z) {
    auto green = [&](Rgb c) { return [&p, c](V2 q) { return lit(c, on_tile(p.tile.grass, q)); }; };
    const int n = s_plan.dark[z][x] + s_plan.dark[z][x + 1] + s_plan.dark[z + 1][x] + s_plan.dark[z + 1][x + 1];
    p.add(SQUARE, green(n == 4 ? DARK : LIGHT));
    if (n == 0 || n == 4) return;
    float f[W][W];
    for (int j = 0; j < W; j++) for (int i = 0; i < W; i++) f[j][i] = darkness(x + (float)(i - 1) / S, z + (float)(j - 1) / S) - 0.5f;
    struct P { V2 q; float f, d; };
    auto clip = [](std::vector<P>& a, auto side) {
        std::vector<P> o;
        for (size_t i = 0; i < a.size(); i++) {
            const P &s = a[i], &e = a[(i + 1) % a.size()];
            const float ds = side(s), de = side(e);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float u = ds / (ds - de); o.push_back({{s.q.x + (e.q.x - s.q.x) * u, s.q.z + (e.q.z - s.q.z) * u}, s.f + (e.f - s.f) * u, s.d + (e.d - s.d) * u}); }
        }
        a.swap(o);
    };
    auto poly = [](const std::vector<P>& a) { Poly o; for (const P& q : a) o.push_back(q.q); return o; };
    for (int pass = 0; pass < 2; pass++)
        for (int j = 0; j < S; j++)
            for (int i = 0; i < S; i++)
                for (int h = 0; h < 2; h++) {
                    const int out = p.other ? (h ? 0 : 3) : (h ? 1 : 2);
                    float mx = 0, mz = 0;
                    std::vector<P> a;
                    for (int k = 0; k < 4; k++) {
                        if (k == out) continue;
                        const int u = i + (k & 1) + 1, v = j + (k >> 1) + 1;
                        const float g = std::hypot(f[v][u + 1] - f[v][u - 1], f[v + 1][u] - f[v - 1][u]) * S / 2;
                        a.push_back({{(float)(u - 1) / S, (float)(v - 1) / S}, f[v][u], f[v][u] / std::max(0.4f, g)});
                        mx += a.back().q.x / 3; mz += a.back().q.z / 3;
                    }
                    bool in = true;
                    for (int k = 0; k < 3; k++) { const V2 s = p.t[k], e = p.t[(k + 1) % 3]; in &= (e.x - s.x) * (mz - s.z) - (e.z - s.z) * (mx - s.x) >= 0; }
                    if (!in) continue;
                    if (pass == 0) { clip(a, [](const P& q) { return q.f; }); p.put(poly(a), green(DARK)); continue; }
                    clip(a, [](const P& q) { return LINE - q.d; });
                    clip(a, [](const P& q) { return LINE + q.d; });
                    p.put(poly(a), [](V2) { return INK; });
                }
}

// what lies on a rounded square, over its grass: every kind where there is most of it, and a line where two meet
void paint_kinds(Painter& p) {
    const Tile& t = p.tile;
    std::vector<int> kinds;
    for (int k = 0; k < KINDS; k++) if (t.has[k]) kinds.push_back(k);
    struct P { V2 q; float f[KINDS]; float d[KINDS]; };
    auto clip = [](std::vector<P>& a, auto side) {
        std::vector<P> o;
        for (size_t i = 0; i < a.size(); i++) {
            const P &s = a[i], &e = a[(i + 1) % a.size()];
            const float ds = side(s), de = side(e);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) {
                const float u = ds / (ds - de);
                P m = s;
                m.q = {s.q.x + (e.q.x - s.q.x) * u, s.q.z + (e.q.z - s.q.z) * u};
                for (int k = 0; k < KINDS; k++) { m.f[k] = s.f[k] + (e.f[k] - s.f[k]) * u; m.d[k] = s.d[k] + (e.d[k] - s.d[k]) * u; }
                o.push_back(m);
            }
        }
        a.swap(o);
    };
    auto node = [&](int i, int j, int m) { // d: how far the point is from where m ends, along the surface, against each other kind
        const float hx = (t.high[j + 1][i + 2] - t.high[j + 1][i]) * S / 2, hz = (t.high[j + 2][i + 1] - t.high[j][i + 1]) * S / 2;
        P o{};
        o.q = {(float)i / S, (float)j / S};
        for (int k : kinds) {
            auto f = [&](int a, int b) { return t.part[m][b][a] - t.part[k][b][a]; };
            o.f[k] = t.part[k][j + 1][i + 1];
            const float gx = f(i + 2, j + 1) - f(i, j + 1), gz = f(i + 1, j + 2) - f(i + 1, j);
            const float g = std::hypot(gx, gz), rise = g > 0 ? (gx * hx + gz * hz) / g : 0.f;
            o.d[k] = f(i + 1, j + 1) / std::max(0.02f, g * S / 2) * std::sqrt(1 + rise * rise);
        }
        return o;
    };
    auto poly = [](const std::vector<P>& a) { Poly o; for (const P& q : a) o.push_back(q.q); return o; };
    for (int pass = 0; pass < 2; pass++)
        for (int m : kinds)
            for (int j = 0; j < S; j++)
                for (int i = 0; i < S; i++)
                    for (int h = 0; h < 2; h++) {
                        const int c[4][2] = {{i, j}, {i + 1, j}, {i, j + 1}, {i + 1, j + 1}};
                        const int out = p.other ? (h ? 0 : 3) : (h ? 1 : 2);
                        float mx = 0, mz = 0;
                        std::vector<P> a;
                        for (int k = 0; k < 4; k++) if (k != out) { a.push_back(node(c[k][0], c[k][1], m)); mx += a.back().q.x / 3; mz += a.back().q.z / 3; }
                        bool in = true;
                        for (int k = 0; k < 3; k++) { const V2 s = p.t[k], e = p.t[(k + 1) % 3]; in &= (e.x - s.x) * (mz - s.z) - (e.z - s.z) * (mx - s.x) >= 0; }
                        if (!in) continue;
                        if (pass == 0) {
                            if (m == 0) continue; // the grass is there already
                            for (int k : kinds) if (k != m) clip(a, [&](const P& q) { return q.f[m] - q.f[k]; });
                            p.put(poly(a), [&](V2 q) { return lie(m, t, q); });
                            continue;
                        }
                        for (int k : kinds) {
                            if (k <= m || (k == 6 && m == 0)) continue; // a pad on the grass has its own edge
                            std::vector<P> b = a;
                            const float half = LINE;
                            clip(b, [&](const P& q) { return half - q.d[k]; });
                            clip(b, [&](const P& q) { return half + q.d[k]; });
                            for (int o : kinds) if (o != m && o != k) clip(b, [&](const P& q) { return (q.f[m] + q.f[k]) / 2 - q.f[o]; });
                            p.put(poly(b), [](V2) { return INK; });
                        }
                    }
}

void forget(int x, int z) { // made again when next drawn
    s_tiles[(size_t)z * N + x] = nullptr;
    for (HdPiece& p : s_pieces[(size_t)z * N + x]) p = {};
}

void build() {
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) s_cross[z][x].clear();
    for (const V2& c : s_plan.crosses) {
        for (int z = std::max(0, (int)c.z - 1); z <= std::min(N - 1, (int)c.z + 1); z++)
            for (int x = std::max(0, (int)c.x - 1); x <= std::min(N - 1, (int)c.x + 1); x++) s_cross[z][x].push_back(c);
    }
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int k = 0; k < 2; k++) {
                const Tri t = tri_of(x, z, s_other_cut[z][x] ? (k ? 0 : 3) : (k ? 1 : 2));
                s_stuff[z][x][k] = (u8)(t.grass ? 0 : kind_of(t.level ? s_plan.top[z][x] : s_plan.side[z][x]));
            }
    plog("hd: ground laid out\n");
}

// one triangle's shapes, made when it is first drawn (all of a map's at once took a sixth of a second)
void paint(int x, int z, int out) {
    const Tri t = tri_of(x, z, out);
    auto& tile = s_tiles[(size_t)z * N + x];
    if (!tile) { tile = std::make_shared<Tile>(); smooth_tile(x, z, *tile); }
    HdPiece& piece = s_pieces[(size_t)z * N + x][out];
    Painter p{piece, *tile, {}, s_other_cut[z][x]};
    for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
    if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
    auto shade = [&](Rgb c) { return [&, c](V2 q) { return lit(c, on_tile(tile->light, q)); }; };
    if (tile->has[0]) paint_grass(p, x, z);
    if (tile->plain) { if (tile->kind) p.add({p.t[0], p.t[1], p.t[2]}, [&](V2 q) { return lie(tile->kind, *tile, q); }); }
    else paint_kinds(p);
    if (t.level && s_plan.top[z][x] == 'g')
        for (const V2& m : s_cross[z][x]) {
            if (!flat_around(m)) continue; // bumpy ground: it would come out bent
            const V2 q = {m.x - x, m.z - z};
            p.add(capsule({q.x - 0.3f, q.z}, {q.x + 0.3f, q.z}, 0.13f), shade(CROSS));
            p.add(capsule({q.x, q.z - 0.3f}, {q.x, q.z + 0.3f}, 0.13f), shade(CROSS));
        }
    piece.made = true;
}

void load() {
    static bool done;
    if (done) return;
    done = true;
    const std::string path = std::string(getenv("TB_HD")) + "/ground.txt";
    std::ifstream f(path);
    std::string word;
    int version = 0, n = 0;
    f >> word >> version;
    if (word != "HDGROUND" || version != 1) { plog("hd: no plan of the ground (%s)\n", path.c_str()); return; }
    for (auto& row : s_plan.height) for (int& h : row) f >> h;
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++) {
            f >> word;
            if (word.size() != 2) return;
            s_plan.top[z][x] = word[0];
            s_plan.side[z][x] = word[1];
        }
    for (auto& row : s_plan.dark) {
        f >> word;
        if (word.size() != (size_t)C) return;
        for (int x = 0; x < C; x++) row[x] = word[x] == '1';
    }
    f >> n;
    for (int i = 0; i < n && f; i++) { V2 c{}; f >> c.x >> c.z; s_plan.crosses.push_back(c); }
    f >> n;
    for (int i = 0; i < n && f; i++) { int x = 0, z = 0; f >> x >> z; s_plan.pads.push_back(z * N + x); }
    s_plan.ok = (bool)f;
    plog("hd: plan of the ground read: %s\n", s_plan.ok ? "ok" : "broken");
}

// the plan's rows the other way
void flip_plan() {
    s_flip = !s_flip;
    for (int z = 0; z < C / 2; z++) for (int x = 0; x < C; x++) { std::swap(s_plan.height[z][x], s_plan.height[C - 1 - z][x]); std::swap(s_plan.dark[z][x], s_plan.dark[C - 1 - z][x]); }
    for (int z = 0; z < N / 2; z++) for (int x = 0; x < N; x++) { std::swap(s_plan.top[z][x], s_plan.top[N - 1 - z][x]); std::swap(s_plan.side[z][x], s_plan.side[N - 1 - z][x]); }
    for (V2& c : s_plan.crosses) c.z = (float)N - c.z;
    for (int& p : s_plan.pads) p = (N - 1 - p / N) * N + p % N;
}

// the share of corners whose height in RAM is the plan's, in one scale for all
float agreement(const std::vector<s16>& ram) {
    double hh = 0, hr = 0;
    for (int i = 0; i < C * C; i++) { const double h = s_plan.height[i / C][i % C]; hh += h * h; hr += h * ram[(size_t)i]; }
    if (hh == 0 || hr == 0) return 0;
    const double k = hr / hh;
    int ok = 0;
    for (int i = 0; i < C * C; i++) ok += std::fabs(s_plan.height[i / C][i % C] * k - ram[(size_t)i]) <= std::fabs(k) * 0.6;
    return (float)ok / (C * C);
}

// An explosion darkens the game's colours of the ground for good: how much, against what they were at first. Only the
// squares near a change are made again. `moved`: the heights are new, and with them the light of the corners around.
void read_burns(u32 vertices, const std::vector<s16>* moved) {
    static float first[C][C];
    for (int i = 0; i < C * C; i++) {
        const int x = i % C, z = i / C;
        const u32 c = mem_read32(vertices + (u32)i * 8 + 4);
        const float l = (float)((c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255));
        if (moved) {
            bool same = first[z][x] > 0;
            for (int b = std::max(0, z - 1); b <= std::min(N, z + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(N, x + 1); a++) same &= s_high[b][a] == (float)(*moved)[(size_t)b * C + a] / -512.f;
            if (!same) first[z][x] = std::max(1.f, l);
        }
        const float burn = std::clamp(l / first[z][x], 0.3f, 1.f);
        if (burn == s_burn[z][x]) continue;
        s_burn[z][x] = burn;
        for (int b = std::max(0, z - 1); b <= std::min(N - 1, z); b++)
            for (int a = std::max(0, x - 1); a <= std::min(N - 1, x); a++) forget(a, b);
    }
    if (moved) for (int i = 0; i < C * C; i++) s_high[i / C][i % C] = (float)(*moved)[(size_t)i] / -512.f;
}

} // namespace

bool hd_ground_ready(u32 tiles, u32 vertices) {
    load();
    if (!s_plan.ok || !tiles || !vertices) return false;
    static std::vector<s16> ram((size_t)C * C);
    static std::vector<u8> cut((size_t)N * N);
    u64 h = 0xCBF29CE484222325ull;
    for (int i = 0; i < C * C; i++) { ram[(size_t)i] = (s16)mem_read16(vertices + (u32)i * 8); h = (h ^ (u16)ram[(size_t)i]) * 0x100000001B3ull; }
    for (int i = 0; i < N * N; i++) { cut[(size_t)i] = (u8)(mem_read16(tiles + (u32)i * 16 + 10) & 3); h = (h ^ cut[(size_t)i]) * 0x100000001B3ull; }
    if (h == s_seen) { if (s_fits) read_burns(vertices, nullptr); return s_fits; }
    s_seen = h;
    float a = agreement(ram);
    if (a < 0.9f) {
        flip_plan();
        s_pieces.clear();
        const float b = agreement(ram);
        if (b < a) flip_plan(); else a = b;
    }
    s_fits = a >= 0.9f;
    plog("hd: the plan matches %.1f%% of this map's heights%s: %s\n", a * 100, s_flip ? " (rows turned)" : "", s_fits ? "drawn" : "left out");
    if (!s_fits) return false;
    // a change of the ground in a battle is a small one: only the squares it reaches are made again
    if (s_pieces.empty()) { s_pieces.assign(N * N, {}); s_tiles.assign(N * N, nullptr); }
    for (int i = 0; i < C * C; i++) {
        const int x = i % C, z = i / C;
        if (s_high[z][x] == (float)ram[(size_t)i] / -512.f) continue;
        for (int b = std::max(0, z - 5); b <= std::min(N - 1, z + 4); b++) for (int a = std::max(0, x - 5); a <= std::min(N - 1, x + 4); a++) forget(a, b);
    }
    for (int i = 0; i < N * N; i++) {
        const bool other = (cut[(size_t)i] & 2) != 0;
        if (s_other_cut[i / N][i % N] == other) continue;
        s_other_cut[i / N][i % N] = other;
        for (int b = std::max(0, i / N - 2); b <= std::min(N - 1, i / N + 2); b++) for (int a = std::max(0, i % N - 2); a <= std::min(N - 1, i % N + 2); a++) forget(a, b);
    }
    read_burns(vertices, &ram);
    build();
    return true;
}

bool hd_ground_has(int tile) { return std::find(s_plan.pads.begin(), s_plan.pads.end(), tile) == s_plan.pads.end(); }

bool hd_ground_other_cut(int tile) { return s_other_cut[tile / N][tile % N]; }

float hd_ground_height(int x, int z) { return s_high[std::clamp(z, 0, N)][std::clamp(x, 0, N)]; }

const HdPiece& hd_ground_piece(int tile, int a, int b, int c) {
    static const HdPiece none;
    const int out = 6 - a - b - c;
    if (tile < 0 || (size_t)tile >= s_pieces.size() || out < 0 || out > 3) return none;
    if (!s_pieces[(size_t)tile][(size_t)out].made) paint(tile % N, tile / N, out);
    return s_pieces[(size_t)tile][(size_t)out];
}
