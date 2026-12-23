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
#include <unordered_map>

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
const float WIDTHS[2] = {0.48f, 0.80f}; // the surface, hollows
enum { SURFACE, HOLLOW };

// The land the light falls on: the corners' heights spread over their neighbours, with a cubic spline through them. It
// has no edge anywhere, so that one side of a hill passes into the next without a ray.
#ifndef SPREAD
#define SPREAD 2
#endif
const float LINE = 0.032f; // half the width of every line on the ground, in squares: as in the screenshots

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
    for (int j = std::max(0, z - 2); j <= std::min(N - 1, z + 2); j++)
        for (int i = std::max(0, x - 2); i <= std::min(N - 1, x + 2); i++) for (u8 k : s_stuff[j][i]) t.plain &= k == t.kind;
    const int M = W + 2 * K;
    float game[W][W] = {}, soft[W][W] = {}, even[W][W] = {}, low[W][W] = {};
    if (!t.plain) {
        float ws[2][2 * K + 1];
        for (int n = 0; n < 2; n++) {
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
    }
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

// how far the rounded surface is above the game's: that one is bent along the square's diagonal, so this is too
float lift_at(const Tile& t, bool other, V2 q) {
    const float x = std::clamp(q.x, 0.f, 1.f) * S + 1, z = std::clamp(q.z, 0.f, 1.f) * S + 1;
    const int i = std::min((int)x, S), j = std::min((int)z, S);
    const float a = x - i, b = z - j, h0 = t.up[j][i], h1 = t.up[j][i + 1], h2 = t.up[j + 1][i], h3 = t.up[j + 1][i + 1];
    if (other) return a + b <= 1 ? h0 + (h1 - h0) * a + (h2 - h0) * b : h3 + (h2 - h3) * (1 - a) + (h1 - h3) * (1 - b);
    return a > b ? h0 + (h1 - h0) * a + (h3 - h1) * b : h0 + (h2 - h0) * b + (h3 - h2) * a;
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
    u8 lift = 0;
    template <class F> void put(const Poly& p, F colour) {
        if (p.size() < 3) return;
        float area = 0;
        for (size_t i = 0; i < p.size(); i++) { const V2 a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.z - b.x * a.z; }
        if (std::fabs(area) < 1e-6f) return;
        out.shapes.push_back({(u16)out.pts.size(), (u16)p.size(), lift});
        for (const V2& q : p) {
            const Rgb c = colour(q);
            auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); };
            out.pts.push_back({q.x, q.z, tile.plain ? 0.f : lift_at(tile, other, q), u(c.r), u(c.g), u(c.b)});
        }
    }
};

Poly capsule(V2 a, V2 b, float r) { // a line of half width r with round ends
    const float ang = std::atan2(b.z - a.z, b.x - a.x);
    Poly p;
    for (int k = 0; k <= 6; k++) { const float t = ang + 1.5707963f + 3.1415927f * k / 6; p.push_back({a.x + r * std::cos(t), a.z + r * std::sin(t)}); }
    for (int k = 0; k <= 6; k++) { const float t = ang - 1.5707963f + 3.1415927f * k / 6; p.push_back({b.x + r * std::cos(t), b.z + r * std::sin(t)}); }
    return p;
}

// Borders: only straight lines, on the grid or along a square's diagonal, and arcs of a circle where they turn. Layer 0
// is the dark green; layer k the land made of kind k or a higher one, so that each border has two sides only.
struct Stroke { V2 a, b, c; float r; bool arc, in; }; // the inside is left of a -> b; an arc's middle, and if that is inside
const int LAYERS = KINDS;
const float REACH = 0.3f, TURN = 0.5f; // how far off a border is still measured; how far from a corner its arc begins: a right angle's has that radius
std::vector<Stroke> s_strokes[LAYERS];
std::vector<u16> s_near[LAYERS][N][N];

int kind_at(int x, int z, int c0, int c1) { // the triangle of a square with both corners
    x = std::clamp(x, 0, N - 1); z = std::clamp(z, 0, N - 1);
    const int out1 = s_other_cut[z][x] ? 0 : 1; // what the second one leaves out
    return s_stuff[z][x][out1 == c0 || out1 == c1 ? 0 : 1];
}

struct Edge { V2 a, b; };
void round_off(const std::vector<Edge>& edges, std::vector<Stroke>& to) {
    auto key = [](V2 p) { return (int)std::lround(p.z * 2 + 4) * 1000 + (int)std::lround(p.x * 2 + 4); };
    std::unordered_map<int, std::vector<int>> from;
    for (size_t i = 0; i < edges.size(); i++) from[key(edges[i].a)].push_back((int)i);
    std::vector<float> ta(edges.size(), 0.f), tb(edges.size(), 0.f);
    auto dir = [&](int i, float& len) { const Edge& e = edges[(size_t)i]; len = std::hypot(e.b.x - e.a.x, e.b.z - e.a.z); return V2{(e.b.x - e.a.x) / len, (e.b.z - e.a.z) / len}; };
    std::vector<Stroke> arcs;
    for (size_t i = 0; i < edges.size(); i++) {
        auto f = from.find(key(edges[i].b));
        if (f == from.end()) continue; // the map's end
        float l0, l1, best = 1e9f;
        const V2 d = dir((int)i, l0);
        int next = -1;
        for (int j : f->second) { // two borders through one point: each turns around its own piece of land
            const V2 e = dir(j, l1);
            float ang = std::atan2(e.x * -d.z - e.z * -d.x, -e.x * d.x - e.z * d.z);
            if (ang <= 1e-3f) ang += 6.2831853f;
            if (ang < best) { best = ang; next = j; }
        }
        const V2 e = dir(next, l1);
        const float side = d.x * e.z - d.z * e.x, turn = std::atan2(std::fabs(side), d.x * e.x + d.z * e.z);
        if (turn < 0.01f) continue;
        const float t = std::min({TURN, l0 / 2, l1 / 2}), r = t / std::tan(turn / 2), s = side > 0 ? 1.f : -1.f;
        const V2 p = edges[i].b, p1 = {p.x - d.x * t, p.z - d.z * t}, p2 = {p.x + e.x * t, p.z + e.z * t};
        arcs.push_back({p1, p2, {p1.x - d.z * s * r, p1.z + d.x * s * r}, r, true, side > 0});
        tb[i] = t; ta[(size_t)next] = t;
    }
    for (size_t i = 0; i < edges.size(); i++) {
        float l;
        const V2 d = dir((int)i, l);
        if (ta[i] + tb[i] > l - 1e-4f) continue;
        to.push_back({{edges[i].a.x + d.x * ta[i], edges[i].a.z + d.z * ta[i]}, {edges[i].b.x - d.x * tb[i], edges[i].b.z - d.z * tb[i]}, {}, 0, false, true});
    }
    to.insert(to.end(), arcs.begin(), arcs.end());
}

void lay_borders() {
    for (int m = 0; m < LAYERS; m++) {
        std::vector<Edge> edges;
        auto add = [&](V2 a, V2 b, V2 inside) { // turned so that `inside` is on the left
            if ((b.x - a.x) * (inside.z - a.z) - (b.z - a.z) * (inside.x - a.x) < 0) std::swap(a, b);
            edges.push_back({a, b});
        };
        if (m == 0) {
            for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) {
                const bool d = s_plan.dark[z][x];
                const float X = (float)x, Z = (float)z;
                if (x < N && d != s_plan.dark[z][x + 1]) add({X + 0.5f, Z - 0.5f}, {X + 0.5f, Z + 0.5f}, {X + (d ? 0.f : 1.f), Z});
                if (z < N && d != s_plan.dark[z + 1][x]) add({X - 0.5f, Z + 0.5f}, {X + 0.5f, Z + 0.5f}, {X, Z + (d ? 0.f : 1.f)});
            }
        } else {
            for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
                const float X = (float)x, Z = (float)z;
                const bool k0 = s_stuff[z][x][0] >= m, k1 = s_stuff[z][x][1] >= m, other = s_other_cut[z][x];
                if (k0 != k1) { // the first triangle has corner 0 (other cut) or 1
                    const V2 in = other ? (k0 ? V2{X, Z} : V2{X + 1, Z + 1}) : (k0 ? V2{X + 1, Z} : V2{X, Z + 1});
                    if (other) add({X + 1, Z}, {X, Z + 1}, in); else add({X, Z}, {X + 1, Z + 1}, in);
                }
                const bool a = kind_at(x, z, 1, 3) >= m, b = kind_at(x + 1, z, 0, 2) >= m;
                if (x + 1 < N && a != b) add({X + 1, Z}, {X + 1, Z + 1}, {X + (a ? 0.5f : 1.5f), Z + 0.5f});
                const bool c = kind_at(x, z, 2, 3) >= m, d = kind_at(x, z + 1, 0, 1) >= m;
                if (z + 1 < N && c != d) add({X, Z + 1}, {X + 1, Z + 1}, {X + 0.5f, Z + (c ? 0.5f : 1.5f)});
            }
        }
        s_strokes[m].clear();
        round_off(edges, s_strokes[m]);
        for (auto& row : s_near[m]) for (auto& v : row) v.clear();
        for (size_t i = 0; i < s_strokes[m].size(); i++) {
            const Stroke& s = s_strokes[m][i];
            const float g = REACH + 0.25f; // an arc bulges off its chord by less than 0.15
            for (int z = std::max(0, (int)std::floor(std::min(s.a.z, s.b.z) - g)); z <= std::min(N - 1, (int)std::floor(std::max(s.a.z, s.b.z) + g)); z++)
                for (int x = std::max(0, (int)std::floor(std::min(s.a.x, s.b.x) - g)); x <= std::min(N - 1, (int)std::floor(std::max(s.a.x, s.b.x) + g)); x++) s_near[m][z][x].push_back((u16)i);
        }
    }
}

struct Off { float f; V2 n; }; // how far inside a layer (negative: outside, no further than REACH), and the way in
Off off(int m, float x, float z) {
    const int tx = std::clamp((int)x, 0, N - 1), tz = std::clamp((int)z, 0, N - 1);
    Off o{REACH, {0, 0}};
    bool found = false;
    for (u16 i : s_near[m][tz][tx]) {
        const Stroke& s = s_strokes[m][i];
        float f;
        V2 n;
        if (s.arc) {
            const V2 p = {x - s.c.x, z - s.c.z}, a = {s.a.x - s.c.x, s.a.z - s.c.z}, b = {s.b.x - s.c.x, s.b.z - s.c.z};
            const float w = a.x * b.z - a.z * b.x > 0 ? 1.f : -1.f, l = std::hypot(p.x, p.z);
            if ((a.x * p.z - a.z * p.x) * w < 0 || (p.x * b.z - p.z * b.x) * w < 0 || l < 1e-5f) continue;
            f = s.in ? s.r - l : l - s.r;
            n = s.in ? V2{-p.x / l, -p.z / l} : V2{p.x / l, p.z / l};
        } else {
            const V2 d = {s.b.x - s.a.x, s.b.z - s.a.z};
            const float l = std::hypot(d.x, d.z), u = ((x - s.a.x) * d.x + (z - s.a.z) * d.z) / l;
            const float side = (d.x * (z - s.a.z) - d.z * (x - s.a.x)) / l, over = u < 0 ? -u : u > l ? u - l : 0;
            f = over > 0 ? std::copysign(std::hypot(side, over), side) : side;
            n = {-d.z / l, d.x / l};
        }
        if (std::fabs(f) < std::fabs(o.f)) { o = {f, n}; found = true; }
    }
    if (found) return o;
    bool in; // no border near: what the unrounded land says
    if (m == 0) in = s_plan.dark[std::clamp((int)std::lround(z), 0, N)][std::clamp((int)std::lround(x), 0, N)];
    else in = s_stuff[tz][tx][half_at(tx, tz, x - tx, z - tz)] >= m;
    return {in ? REACH : -REACH, {0, 0}};
}

// A triangle's colours and lines. Away from borders one colour, in steps of 1/8; near one, steps of 1/16, every layer cut
// where it ends and the line over it. Neighbours measure the same borders at the same points, so that lines go on.
void paint_land(Painter& p, int x, int z) {
    const Tile& t = p.tile;
    auto green = [&](Rgb c) { return [&t, c](V2 q) { return lit(c, on_tile(t.grass, q)); }; };
    auto near_border = [&](int i, int j) { // cell i, j of this square, or one beside it
        const float cx = x + (i + 0.5f) / S, cz = z + (j + 0.5f) / S;
        if (cx < 0 || cz < 0 || cx > N || cz > N) return false;
        for (int m = 0; m < LAYERS; m++) if (std::fabs(off(m, cx, cz).f) < 0.14f) return true;
        return false;
    };
    bool fine[S + 2][S + 2], any = false;
    bool empty = true; // no border comes near this square
    for (int m = 0; m < LAYERS; m++) empty &= s_near[m][z][x].empty();
    for (int j = 0; j < S + 2; j++) for (int i = 0; i < S + 2; i++) any |= fine[j][i] = near_border(i - 1, j - 1);
    struct P { V2 q; float f[LAYERS], d[LAYERS]; };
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
                for (int k = 0; k < LAYERS; k++) { m.f[k] = s.f[k] + (e.f[k] - s.f[k]) * u; m.d[k] = s.d[k] + (e.d[k] - s.d[k]) * u; }
                o.push_back(m);
            }
        }
        a.swap(o);
    };
    auto poly = [](const std::vector<P>& a) { Poly o; for (const P& q : a) o.push_back(q.q); return o; };
    auto rise = [&](V2 q) { // of the rounded surface, per square
        auto g = [&](int i, int j) { return V2{(t.high[j + 1][i + 2] - t.high[j + 1][i]) * S / 2, (t.high[j + 2][i + 1] - t.high[j][i + 1]) * S / 2}; };
        const float a = q.x * S, b = q.z * S;
        const int i = std::min((int)a, S - 1), j = std::min((int)b, S - 1);
        const float u = a - i, v = b - j;
        const V2 g0 = g(i, j), g1 = g(i + 1, j), g2 = g(i, j + 1), g3 = g(i + 1, j + 1);
        return V2{(g0.x * (1 - u) + g1.x * u) * (1 - v) + (g2.x * (1 - u) + g3.x * u) * v, (g0.z * (1 - u) + g1.z * u) * (1 - v) + (g2.z * (1 - u) + g3.z * u) * v};
    };
    const int T = 2 * S;
    std::vector<P> nodes((size_t)(T + 1) * (T + 1));
    std::vector<char> known(nodes.size(), 0);
    auto node = [&](int i, int j) -> const P& { // on the 1/16 grid
        const size_t n = (size_t)j * (T + 1) + i;
        if (known[n]) return nodes[n];
        known[n] = 1;
        P& o = nodes[n];
        o.q = {(float)i / T, (float)j / T};
        const V2 g = t.plain ? V2{0, 0} : rise(o.q);
        for (int k = 0; k < LAYERS; k++) {
            const Off f = off(k, x + o.q.x, z + o.q.z);
            const float up = f.n.x * g.x + f.n.z * g.z;
            o.f[k] = f.f; o.d[k] = f.f * std::sqrt(1 + up * up);
            if (k > 1 && o.f[k - 1] < o.f[k]) { o.f[k] = o.f[k - 1]; o.d[k] = o.d[k - 1]; }
        }
        return o;
    };
    auto whole = [&](const P& c) { int k = 0; for (int m = 1; m < LAYERS; m++) if (c.f[m] > 0) k = m; return k; };
    auto fill = [&](const Poly& q, int k, bool dark) { if (k) p.put(q, [&](V2 v) { return lie(k, t, v); }); else p.put(q, green(dark ? DARK : LIGHT)); };
    auto line = [&](std::vector<P> b, int k) { // over both colours beside it; what lies on the grass covers the grass's own
        clip(b, [&](const P& q) { return LINE - q.d[k]; });
        clip(b, [&](const P& q) { return LINE + q.d[k]; });
        p.lift = k ? 4 : 2;
        p.put(poly(b), [](V2) { return INK; });
        p.lift = 0;
    };
    auto triangle = [&](const std::vector<P>& a) { // a small one, near a border
        int base = 0;
        std::vector<int> over;
        for (int k = 1; k < LAYERS; k++) {
            bool all = true, some = false;
            for (const P& q : a) { all &= q.f[k] >= 0; some |= q.f[k] > 0; }
            if (all) { base = k; over.clear(); } else if (some) over.push_back(k);
        }
        bool all = true, some = false, by = false;
        for (const P& q : a) { all &= q.f[0] >= 0; some |= q.f[0] > 0; by |= std::fabs(q.d[0]) < LINE; }
        fill(poly(a), base, all);
        if (!base) {
            p.lift = 1;
            if (some && !all) { std::vector<P> b = a; clip(b, [](const P& q) { return q.f[0]; }); fill(poly(b), 0, true); }
            if ((some && !all) || by) line(a, 0);
        }
        for (int k : over) { std::vector<P> b = a; clip(b, [&](const P& q) { return q.f[k]; }); p.lift = 3; fill(poly(b), k, false); }
        p.lift = 0;
        for (int k = 1; k < LAYERS; k++) {
            bool lo = true, hi = true, same = k > 1; // all on one side, further than the line; the line below is this one
            for (const P& q : a) { lo &= q.d[k] < -LINE; hi &= q.d[k] > LINE; same &= std::fabs(q.d[k] - q.d[k - 1]) < 1e-4f; }
            if (lo || hi || same) continue;
            bool pad = true; // a pad on the grass has its own edge
            for (const P& q : a) pad &= std::fabs(q.d[6] - q.d[1]) < 1e-4f;
            if (!pad) line(a, k);
        }
    };
    if (empty && !any) { // wide and even: few triangles, with a point wherever a neighbour has one
        float lo = 9, hi = -9;
        const P mid = node(S, S);
        const int k = whole(mid);
        if (t.plain) for (int j = 1; j < W - 1; j++) for (int i = 1; i < W - 1; i++) { const float l = k ? t.light[j][i] : t.grass[j][i]; lo = std::min(lo, l); hi = std::max(hi, l); }
        if (t.plain && hi - lo < 0.012f) {
            const V2 c = {(p.t[0].x + p.t[1].x + p.t[2].x) / 3, (p.t[0].z + p.t[1].z + p.t[2].z) / 3};
            for (int e = 0; e < 3; e++) {
                Poly q = {c};
                for (int n = 0; n <= S; n++) q.push_back({p.t[e].x + (p.t[(e + 1) % 3].x - p.t[e].x) * n / S, p.t[e].z + (p.t[(e + 1) % 3].z - p.t[e].z) * n / S});
                fill(q, k, mid.f[0] > 0);
            }
            return;
        }
    }
    auto inside = [&](V2 m) { for (int k = 0; k < 3; k++) { const V2 s = p.t[k], e = p.t[(k + 1) % 3]; if ((e.x - s.x) * (m.z - s.z) - (e.z - s.z) * (m.x - s.x) < 0) return false; } return true; };
    for (int j = 0; j < S; j++)
        for (int i = 0; i < S; i++)
            for (int h = 0; h < 2; h++) {
                const int out = p.other ? (h ? 0 : 3) : (h ? 1 : 2);
                int c[3][2], n = 0;
                for (int k = 0; k < 4; k++) if (k != out) { c[n][0] = i + (k & 1); c[n][1] = j + (k >> 1); n++; }
                if (!inside({(c[0][0] + c[1][0] + c[2][0]) / 3.f / S, (c[0][1] + c[1][1] + c[2][1]) / 3.f / S})) continue;
                if (fine[j + 1][i + 1]) {
                    int a[3][2], m[3][2];
                    for (int k = 0; k < 3; k++) for (int d = 0; d < 2; d++) { a[k][d] = 2 * c[k][d]; m[k][d] = c[k][d] + c[(k + 1) % 3][d]; }
                    auto P3 = [&](const int* u, const int* v, const int* w) { triangle({node(u[0], u[1]), node(v[0], v[1]), node(w[0], w[1])}); };
                    P3(a[0], m[0], m[2]); P3(a[1], m[1], m[0]); P3(a[2], m[2], m[1]); P3(m[0], m[1], m[2]);
                    continue;
                }
                Poly q;
                for (int k = 0; k < 3; k++) {
                    const int *a = c[k], *b = c[(k + 1) % 3];
                    q.push_back({(float)a[0] / S, (float)a[1] / S});
                    int ni = i, nj = j; // the cell on the other side of this edge
                    if (a[0] == b[0]) ni = a[0] == i ? i - 1 : i + 1; else if (a[1] == b[1]) nj = a[1] == j ? j - 1 : j + 1; else continue;
                    if (fine[nj + 1][ni + 1]) q.push_back({(a[0] + b[0]) / 2.f / S, (a[1] + b[1]) / 2.f / S});
                }
                const P& mid = node(2 * i + 1, 2 * j + 1);
                fill(q, whole(mid), mid.f[0] > 0);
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
    lay_borders();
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
    paint_land(p, x, z);
    p.lift = 1;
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
