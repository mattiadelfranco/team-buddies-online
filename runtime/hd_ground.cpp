// hd_ground.cpp - trial of the HD look (TB_HD=<folder>): the ground as shapes painted by the port, for the one map
// whose plan is in <folder>/ground.txt.
//
// The look follows the screenshots of the unreleased PC version (unseen64.net): everything lies there like icing. A border
// is a dark line in the colour's own hue, a thread of light inside it where it faces the light, and then a soft change
// to the plain colour. Hills are dark green with fringes of leaves from the lighter grass above and below them; the
// grass runs down the cliffs in drops. No black lines.
// Every triangle the game draws becomes a list of convex polygons cut to it, made when it is first drawn.
#include "hd_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <atomic>
#include <chrono>
#include <thread>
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
struct Tree { float x, z, size; }; // of its shadow
std::vector<Tree> s_trees; // those seen so far on this map
bool s_other_cut[N][N];   // a square's diagonal runs from x + 1, z to x, z + 1
bool s_flip;              // the plan's rows run the other way than the game's
std::vector<std::array<HdPiece, 4>> s_pieces; // per square, by the corner a triangle leaves out

const Rgb INK = {13, 13, 14}, DARK = {0, 98, 47}, CROSS = {0, 112, 62};
const V3 SUN = {-0.420f, 0.700f, 0.579f};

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

Rgb top_of(char c) { return c == 'b' ? Rgb{6, 140, 208} : c == 'o' ? Rgb{222, 150, 24} : c == 'p' ? DARK : Rgb{4, 166, 100}; }
Rgb side_of(char c) { return c == 's' ? Rgb{200, 106, 36} : c == 'c' ? Rgb{122, 70, 40} : Rgb{4, 166, 100}; }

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

struct Painter {
    HdPiece& out;
    V2 t[3];
    template <class F> void add(Poly p, F colour) {
        for (int k = 0; k < 3 && p.size() >= 3; k++) cut_half(p, t[k], t[(k + 1) % 3]);
        if (p.size() < 3) return;
        float area = 0;
        for (size_t i = 0; i < p.size(); i++) { const V2 a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.z - b.x * a.z; }
        if (std::fabs(area) < 1e-5f) return;
        out.shapes.push_back({(u16)out.pts.size(), (u16)p.size()});
        for (const V2& q : p) {
            const Rgb c = colour(q);
            auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); };
            out.pts.push_back({q.x, q.z, u(c.r), u(c.g), u(c.b)});
        }
    }
    // a polygon that lies inside the triangle, turned like it
    void put(const Poly& p, const std::vector<Rgb>& c) {
        auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); };
        out.shapes.push_back({(u16)out.pts.size(), (u16)p.size()});
        for (size_t i = 0; i < p.size(); i++) out.pts.push_back({p[i].x, p[i].z, u(c[i].r), u(c[i].g), u(c[i].b)});
    }
    template <class F> void put(const Poly& p, F colour) {
        std::vector<Rgb> c;
        for (const V2& q : p) c.push_back(colour(q));
        put(p, c);
    }
    void flat(const Poly& p, Rgb c) { add(p, [&](V2) { return c; }); }
};

const Poly SQUARE = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};

Poly capsule(V2 a, V2 b, float r) { // a line of half width r with round ends
    const float ang = std::atan2(b.z - a.z, b.x - a.x);
    Poly p;
    for (int k = 0; k <= 6; k++) { const float t = ang + 1.5707963f + 3.1415927f * k / 6; p.push_back({a.x + r * std::cos(t), a.z + r * std::sin(t)}); }
    for (int k = 0; k <= 6; k++) { const float t = ang - 1.5707963f + 3.1415927f * k / 6; p.push_back({b.x + r * std::cos(t), b.z + r * std::sin(t)}); }
    return p;
}

struct Stroke { V2 a, b, c; float r; bool arc, in; float len() const { return arc ? r * turn() : std::hypot(b.x - a.x, b.z - a.z); } float turn() const { const V2 p = {a.x - c.x, a.z - c.z}, q = {b.x - c.x, b.z - c.z}; return std::atan2(std::fabs(p.x * q.z - p.z * q.x), p.x * q.x + p.z * q.z); } }; // the inside is left of a -> b; an arc's middle, and if that is inside
enum { PATCH, HILL, CLIFF, CLAY, POOL, TOP, LAYERS }; // dark green; land of the three kinds; a rise's water or sand; level tops
u8 s_land[N][N][2], s_flat[N][N][2]; // per triangle: the land's kind (0 grass), and if it is level
const float REACH = 1.0f, TURN = 0.5f; // how far off a border is still measured; how far from a corner its arc begins: a right angle's has that radius
std::vector<Stroke> s_strokes[LAYERS];
std::vector<u16> s_near[LAYERS][N][N];

int half_at(int i, int j, float a, float b) { return s_other_cut[j][i] ? a + b > 1 : a <= b; } // the square's triangle
bool in_layer(int m, int x, int z, int half) {
    const int l = s_land[z][x][half];
    if (m == TOP) return (l == HILL || l == CLIFF) && s_flat[z][x][half];
    if (m == POOL) return l == CLAY && s_flat[z][x][half];
    return l == m;
}
bool side_in(int m, int x, int z, int c0, int c1) { // the triangle of a square with both corners
    x = std::clamp(x, 0, N - 1); z = std::clamp(z, 0, N - 1);
    const int out1 = s_other_cut[z][x] ? 0 : 1; // what the second one leaves out
    return in_layer(m, x, z, out1 == c0 || out1 == c1 ? 0 : 1);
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
        if (m == PATCH) {
            for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) {
                const bool d = s_plan.dark[z][x];
                const float X = (float)x, Z = (float)z;
                if (x < N && d != s_plan.dark[z][x + 1]) add({X + 0.5f, Z - 0.5f}, {X + 0.5f, Z + 0.5f}, {X + (d ? 0.f : 1.f), Z});
                if (z < N && d != s_plan.dark[z + 1][x]) add({X - 0.5f, Z + 0.5f}, {X + 0.5f, Z + 0.5f}, {X, Z + (d ? 0.f : 1.f)});
            }
        } else {
            for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
                const float X = (float)x, Z = (float)z;
                const bool k0 = in_layer(m, x, z, 0), k1 = in_layer(m, x, z, 1), other = s_other_cut[z][x];
                if (k0 != k1) { // the first triangle has corner 0 (other cut) or 1
                    const V2 in = other ? (k0 ? V2{X, Z} : V2{X + 1, Z + 1}) : (k0 ? V2{X + 1, Z} : V2{X, Z + 1});
                    if (other) add({X + 1, Z}, {X, Z + 1}, in); else add({X, Z}, {X + 1, Z + 1}, in);
                }
                const bool a = side_in(m, x, z, 1, 3), b = side_in(m, x + 1, z, 0, 2);
                if (x + 1 < N && a != b) add({X + 1, Z}, {X + 1, Z + 1}, {X + (a ? 0.5f : 1.5f), Z + 0.5f});
                const bool c = side_in(m, x, z, 2, 3), d = side_in(m, x, z + 1, 0, 1);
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

struct Off { float f; V2 n; float at = 0, len = 1; const Stroke* by = nullptr; }; // `at`: how far along the border, of its piece's length
// // how far inside a layer (negative: outside, no further than REACH), and the way in
Off off(int m, float x, float z) {
    const int tx = std::clamp((int)x, 0, N - 1), tz = std::clamp((int)z, 0, N - 1);
    Off o{REACH, {0, 0}};
    bool found = false;
    for (u16 i : s_near[m][tz][tx]) {
        const Stroke& s = s_strokes[m][i];
        float f, at;
        V2 n;
        if (s.arc) {
            const V2 p = {x - s.c.x, z - s.c.z}, a = {s.a.x - s.c.x, s.a.z - s.c.z}, b = {s.b.x - s.c.x, s.b.z - s.c.z};
            const float w = a.x * b.z - a.z * b.x > 0 ? 1.f : -1.f, l = std::hypot(p.x, p.z);
            if ((a.x * p.z - a.z * p.x) * w < 0 || (p.x * b.z - p.z * b.x) * w < 0 || l < 1e-5f) continue;
            f = s.in ? s.r - l : l - s.r;
            n = s.in ? V2{-p.x / l, -p.z / l} : V2{p.x / l, p.z / l};
            at = s.r * std::atan2(std::fabs(a.x * p.z - a.z * p.x), a.x * p.x + a.z * p.z);
        } else {
            const V2 d = {s.b.x - s.a.x, s.b.z - s.a.z};
            const float l = std::hypot(d.x, d.z), u = ((x - s.a.x) * d.x + (z - s.a.z) * d.z) / l;
            const float side = (d.x * (z - s.a.z) - d.z * (x - s.a.x)) / l, over = u < 0 ? -u : u > l ? u - l : 0;
            f = over > 0 ? std::copysign(std::hypot(side, over), side) : side;
            n = {-d.z / l, d.x / l};
            at = std::clamp(u, 0.f, l);
        }
        if (std::fabs(f) < std::fabs(o.f)) { o = {f, n, at, 1, &s}; found = true; }
    }
    if (found) { o.len = std::max(1e-3f, o.by->len()); return o; }
    bool in; // no border near: what the unrounded land says
    if (m == PATCH) in = s_plan.dark[std::clamp((int)std::lround(z), 0, N)][std::clamp((int)std::lround(x), 0, N)];
    else in = in_layer(m, tx, tz, half_at(tx, tz, x - tx, z - tz));
    return {in ? REACH : -REACH, {0, 0}};
}

// ---------------------------------------------------------------- colours, measured on the screenshots
const Rgb LIME = {112, 172, 42}, LIME_LOW = {84, 146, 30}, GREEN = {20, 144, 20}, GREEN_LINE = {24, 96, 6}, GREEN_GLOW = {122, 214, 100};
const Rgb MINT = {78, 178, 106}, MINT_LINE = {38, 104, 34}, MINT_GLOW = {158, 232, 160}, MINT_LOW = {52, 146, 82};
const Rgb LEAF_TOP = {42, 152, 56}, LEAF_LOW = {10, 98, 26};
const Rgb TOFFEE_TOP = {196, 122, 34}, TOFFEE_LOW = {128, 74, 14}, TOFFEE = {166, 100, 26}, TOFFEE_LINE = {88, 48, 8}, TOFFEE_GLOW = {236, 180, 96};

Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Rgb mul(Rgb a, float k) { return {a.r * k, a.g * k, a.b * k}; }
float smooth(float a, float b, float v) { // also from high to low
    const float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
V2 glow_from() { return {-0.8f, s_flip ? 0.6f : -0.6f}; } // where the light on borders comes from: the left and the front

struct Stop { float at; Rgb c; };
struct Ramp { // colours across a border, by how far inside
    Stop s[8];
    int n;
    Rgb of(float v) const {
        if (v <= s[0].at) return s[0].c;
        for (int i = 1; i < n; i++) if (v <= s[i].at) return mix(s[i - 1].c, s[i].c, (v - s[i - 1].at) / (s[i].at - s[i - 1].at));
        return s[n - 1].c;
    }
};
// outside, line, thread of light, soft change, plain colour; `glow` 0 .. 1 how much the border faces the light
Ramp icing(Rgb line, Rgb light, Rgb plain, float glow, float w = 1) {
    const Rgb thread = mix(mul(plain, 0.9f), light, glow), after = mix(mul(plain, 0.93f), mix(plain, light, 0.3f), glow);
    return {{{-0.032f * w, line}, {0.026f * w, line}, {0.044f * w, thread}, {0.082f * w, thread}, {0.115f * w, after}, {0.34f * w, plain}}, 6};
}

struct Around { float d[LAYERS]; V2 n[LAYERS]; };

// The slopes' colours follow the round borders, not the triangles: for each kind of land how far up a point is, between
// its outer border (0) and its top's (1), and the light from that; both smoothed, eight points to a square.
const int Q = 8, G = N * Q + 1;
float s_raw[3][G][G], s_rise[3][G][G], s_light[3][G][G];

struct P { V2 q; float f, g; }; // a point of a small polygon: how far inside the layer being painted, how much its border faces the light
template <class F> void clip(std::vector<P>& a, F side) {
    std::vector<P> o;
    for (size_t i = 0; i < a.size(); i++) {
        const P &s = a[i], &e = a[(i + 1) % a.size()];
        const float ds = side(s), de = side(e);
        if (ds >= 0) o.push_back(s);
        if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float u = ds / (ds - de); o.push_back({{s.q.x + (e.q.x - s.q.x) * u, s.q.z + (e.q.z - s.q.z) * u}, s.f + (e.f - s.f) * u, s.g + (e.g - s.g) * u}); }
    }
    a.swap(o);
}
// the part of `a` inside `from`, cut at every stop so that the colours between them are exact
template <class R, class L> void across(Painter& p, const std::vector<P>& a, float from, const float* stops, int n, R ramp, L light) {
    float lo = 1e9f, hi = -1e9f;
    for (const P& q : a) { lo = std::min(lo, q.f); hi = std::max(hi, q.f); }
    if (hi <= from) return;
    for (int i = -1; i < n; i++) {
        const float s0 = i < 0 ? from : std::max(from, stops[i]), s1 = i + 1 < n ? stops[i + 1] : 1e9f;
        if (s1 <= s0 || hi <= s0 || lo >= s1) continue;
        std::vector<P> b = a;
        if (lo < s0) clip(b, [&](const P& q) { return q.f - s0; });
        if (hi > s1) clip(b, [&](const P& q) { return s1 - q.f; });
        if (b.size() < 3) continue;
        Poly o;
        std::vector<Rgb> c;
        for (const P& q : b) { o.push_back(q.q); c.push_back(mul(ramp(q), light(q.q))); }
        p.put(o, c);
    }
}

float tree_shade(V2 w) {
    float left = 1;
    for (const Tree& t : s_trees) if (t.size > 0) left *= 1 - 0.40f * (1 - smooth(0.25f, 1.35f, std::hypot(w.x - t.x - 0.4f * t.size, w.z - t.z) / t.size));
    return left;
}
bool tree_near(int x, int z) { for (const Tree& t : s_trees) if (t.size > 0 && std::fabs(t.x + 0.4f - x - 0.5f) < 1.9f && std::fabs(t.z - z - 0.5f) < 1.9f) return true; return false; }

float apron(int k) { return k == HILL ? 0.34f : 0.17f; } // how far a kind of land goes on over the grass at its foot

void flower(Painter& p, V2 m, int kind) {
    static const Rgb PETAL[3] = {{240, 116, 158}, {250, 206, 66}, {250, 240, 246}}, EDGE[3] = {{150, 40, 84}, {170, 110, 10}, {128, 116, 160}};
    auto disc = [&](V2 c, float r, Rgb in, Rgb out, V2 lit) {
        const int M = 14;
        for (int i = 0; i < M; i++) {
            auto on = [&](int k) { const float a = 6.2831853f * k / M; return V2{c.x + r * std::cos(a), c.z + r * std::sin(a)}; };
            const V2 h = {c.x + lit.x, c.z + lit.z};
            p.add({h, on(i), on(i + 1)}, [&](V2 q) { return mix(in, out, std::min(1.f, std::hypot(q.x - h.x, q.z - h.z) / (r * 1.1f))); });
        }
    };
    const V2 g = glow_from();
    auto petal = [&](int i) { const float a = 6.2831853f * i / 5 + 0.3f; return V2{m.x + 0.2f * std::cos(a), m.z + 0.2f * std::sin(a)}; };
    disc({m.x + 0.05f, m.z}, 0.44f, mul(MINT, 0.72f), MINT, {});
    for (int i = 0; i < 5; i++) disc(petal(i), 0.185f, EDGE[kind], EDGE[kind], {});
    for (int i = 0; i < 5; i++) disc(petal(i), 0.15f, mix(PETAL[kind], {255, 255, 255}, 0.55f), PETAL[kind], {g.x * 0.06f, g.z * 0.06f});
    disc(m, 0.13f, EDGE[1], EDGE[1], {});
    disc(m, 0.10f, {255, 246, 190}, kind == 1 ? Rgb{238, 130, 40} : Rgb{250, 200, 50}, {g.x * 0.03f, g.z * 0.03f});
}

void star(Painter& p, V2 m, float turn) {
    V2 v[10];
    for (int i = 0; i < 10; i++) { const float a = turn + 6.2831853f * i / 10, r = i & 1 ? 0.17f : 0.40f; v[i] = {m.x + r * std::cos(a), m.z + r * std::sin(a)}; }
    auto put = [&](Poly q, Rgb c) {
        float area = 0;
        for (size_t i = 0; i < q.size(); i++) { const V2 a = q[i], b = q[(i + 1) % q.size()]; area += a.x * b.z - b.x * a.z; }
        if (area < 0) std::reverse(q.begin(), q.end());
        p.flat(q, c);
    };
    for (int i = 0; i < 10; i++) put(capsule(v[i], v[(i + 1) % 10], 0.045f), GREEN_LINE);
    for (int i = 0; i < 10; i++) put({m, v[i], v[(i + 1) % 10]}, mix(GREEN, GREEN_GLOW, i & 1 ? 0.12f : 0.f));
    const V2 g = glow_from();
    for (int i = 0; i < 10; i++) {
        const V2 a = v[i], b = v[(i + 1) % 10];
        const V2 out = {(a.x + b.x) / 2 - m.x, (a.z + b.z) / 2 - m.z}, e = {b.x - a.x, b.z - a.z};
        V2 n = {e.z, -e.x};
        if (n.x * out.x + n.z * out.z < 0) n = {-n.x, -n.z};
        if (n.x * g.x + n.z * g.z <= 0.05f * std::hypot(n.x, n.z)) continue;
        auto in = [&](V2 q, float u) { return V2{q.x + (m.x - q.x) * u, q.z + (m.z - q.z) * u}; };
        const V2 a1 = in(a, 0.2f), b1 = in(b, 0.2f);
        put(capsule({a1.x + (b1.x - a1.x) * 0.15f, a1.z + (b1.z - a1.z) * 0.15f}, {a1.x + (b1.x - a1.x) * 0.85f, a1.z + (b1.z - a1.z) * 0.85f}, 0.018f), GREEN_GLOW);
    }
}

u32 dice(int x, int z) { u32 h = (u32)x * 374761393u + (u32)z * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

std::vector<V2> s_stars;

bool hollow_at(int x, int z) { // the ground goes down in or beside this square
    for (int j = -1; j <= 2; j++) for (int i = -1; i <= 2; i++) if (hgt(std::clamp(x + i, 0, N), std::clamp(z + j, 0, N)) < -0.1f) return true;
    return false;
}
int inner(int k) { return k == CLAY ? POOL : TOP; }
void lay_rise(int x0, int z0, int x1, int z1) { // squares x0 .. x1 - 1
    x0 = std::max(0, x0); z0 = std::max(0, z0); x1 = std::min(N, x1); z1 = std::min(N, z1);
    static float tmp[G][G];
    for (int k : {HILL, CLIFF, CLAY}) {
        const int n = k - HILL, m = inner(k);
        const int a0 = x0 * Q, a1 = x1 * Q, b0 = z0 * Q, b1 = z1 * Q;
        for (int b = b0; b <= b1; b++)
            for (int a = a0; a <= a1; a++) {
                const float x = (float)a / Q, z = (float)b / Q;
                const float in = std::max(0.f, off(k, x, z).f + apron(k)), left = std::max(0.f, -off(m, x, z).f);
                s_raw[n][b][a] = off(k, x, z).f <= -REACH && off(m, x, z).f <= -REACH ? 0 : in / std::max(1e-3f, in + left);
            }
        auto smear = [&](float (*from)[G], float (*to)[G], int dx, int dz) {
            for (int b = b0; b <= b1; b++)
                for (int a = a0; a <= a1; a++) {
                    float v = 0;
                    static const float W[5] = {0.1f, 0.24f, 0.32f, 0.24f, 0.1f};
                    for (int i = -2; i <= 2; i++) v += W[i + 2] * from[std::clamp(b + i * dz, 0, G - 1)][std::clamp(a + i * dx, 0, G - 1)];
                    to[b][a] = v;
                }
        };
        smear(s_raw[n], tmp, 1, 0);
        smear(tmp, s_rise[n], 0, 1);
        for (int b = b0; b <= b1; b++)
            for (int a = a0; a <= a1; a++) {
                const int l = std::max(a - 1, 0), r = std::min(a + 1, G - 1), d = std::max(b - 1, 0), u = std::min(b + 1, G - 1);
                float high = k == HILL ? 1.3f : k == CLIFF ? 3.f : 0.9f;
                if (k == CLAY && hollow_at(a / Q, b / Q)) high = -1.1f; // steeper than it is: seen from above little else tells its depth
                const float gx = -(s_rise[n][b][r] - s_rise[n][b][l]) * Q / (r - l) * high, gz = -(s_rise[n][u][a] - s_rise[n][d][a]) * Q / (u - d) * high;
                s_light[n][b][a] = 0.79f + 0.30f * (gx * SUN.x + SUN.y + (s_flip ? 1.f : -1.f) * gz * SUN.z) / std::sqrt(gx * gx + 1 + gz * gz);
            }
    }
}
float read(const float (*f)[G], float x, float z) {
    const float a = std::clamp(x * Q, 0.f, (float)G - 1.001f), b = std::clamp(z * Q, 0.f, (float)G - 1.001f);
    const int i = (int)a, j = (int)b;
    const float u = a - i, v = b - j;
    return (f[j][i] * (1 - u) + f[j][i + 1] * u) * (1 - v) + (f[j + 1][i] * (1 - u) + f[j + 1][i + 1] * u) * v;
}

// where along a border's piece a point is, with a whole number of cells to every piece so that all fit where they meet
struct Cell { float u, wide; u32 luck; };
Cell cell_of(const Off& o, float per) {
    if (!o.by) return {0, 1, 0};
    const int n = std::max(1, (int)std::lround(o.len * per));
    const float v = std::clamp(o.at / o.len, 0.f, 1.f) * n;
    const int i = std::min(n - 1, (int)v);
    return {v - i, o.len / n, dice((int)std::lround((o.by->a.x + o.by->b.x) * 8) + i * 7, (int)std::lround((o.by->a.z + o.by->b.z) * 8) + i * 3)};
}
float leaf(const Off& o) { const Cell c = cell_of(o, 4); return (1 - std::fabs(2 * c.u - 1)) * (0.6f + 0.4f * (c.luck % 100) / 100.f); }
// The grass that runs down: how far inside it a point is, `d` below the top's edge. Round drops, long and short.
float poured(const Off& o, float d) {
    const Cell c = cell_of(o, 2);
    const bool big = c.luck % 5 < 2;
    const float w = (big ? 0.32f : 0.25f) * std::min(c.wide, 0.6f), l = big ? 0.80f + (c.luck >> 8) % 100 * 0.002f : 0.50f + (c.luck >> 8) % 100 * 0.0015f;
    const float a = 0.40f - d, b = w - std::hypot((c.u - 0.5f) * c.wide, std::max(0.f, d - l)), h = std::max(0.16f - std::fabs(a - b), 0.f) / 0.16f;
    return std::max(a, b) + h * h * 0.04f;
}

float from_pad(V2 w) { // how far from the nearest pad's square
    float d = 1e9f;
    for (int p : s_plan.pads) { const float a = w.x - (p % N) - 0.5f, b = w.z - (p / N) - 0.5f; d = std::min(d, std::hypot(std::max(0.f, std::fabs(a) - 0.5f), std::max(0.f, std::fabs(b) - 0.5f))); }
    return d;
}

void paint(int x, int z, int out, HdPiece& piece) {
    piece = {};
    piece.made = true;
    const Tri t = tri_of(x, z, out);
    Painter p{piece, {}};
    for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
    if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
    const bool trees = tree_near(x, z), pads = from_pad({x + 0.5f, z + 0.5f}) < 1;
    const V2 g = glow_from();
    auto facing = [&](V2 in) { return std::clamp(-(in.x * g.x + in.z * g.z), 0.f, 1.f); };
    auto under = [&](V2 q) { return trees ? tree_shade({x + q.x, z + q.z}) : 1.f; };
    const int half = s_other_cut[z][x] ? (out == 0 ? 1 : 0) : (out == 1 ? 1 : 0), own = t.grass ? 0 : s_land[z][x][half];

    // the game's own height here: 0 on the ground, 1 on the top, and how much longer the slope is than on the map
    float h[3], top = 0;
    V2 at3[3];
    for (int k = 0; k < 3; k++) {
        at3[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
        h[k] = t.grass ? 0 : hgt(t.cx[k], t.cz[k]);
        if (std::fabs(h[k]) > std::fabs(top)) top = h[k];
    }
    const float det = (at3[1].x - at3[0].x) * (at3[2].z - at3[0].z) - (at3[1].z - at3[0].z) * (at3[2].x - at3[0].x), more = std::sqrt(1 + top * top) - 1;
    auto up = [&](V2 q) {
        if (top == 0) return 0.f;
        const float b = ((q.x - at3[0].x) * (at3[2].z - at3[0].z) - (q.z - at3[0].z) * (at3[2].x - at3[0].x)) / det, c = ((at3[1].x - at3[0].x) * (q.z - at3[0].z) - (at3[1].z - at3[0].z) * (q.x - at3[0].x)) / det;
        return std::clamp((h[0] * (1 - b - c) + h[1] * b + h[2] * c) / top, 0.f, 1.f);
    };
    int lands[3], count = 0, of = own; // `of`: the land whose slope is measured; on the grass all of it lies above
    auto down = [&](V2 q) { return own ? (1 - up(q)) * more : of == CLIFF ? 2.1f : 0.41f; };
    if (own) lands[count++] = own;
    else for (int k : {CLAY, CLIFF, HILL}) if (!s_near[k][z][x].empty()) lands[count++] = k;

    // the points of the pieces lie 32 to a square: each border is measured once there
    static thread_local Off known[LAYERS][33 * 33];
    static thread_local u32 when[LAYERS][33 * 33], now;
    now++;
    auto foot = [&](int k, V2 q) -> Off {
        const float a = q.x * 32, b = q.z * 32;
        const int i = (int)a, j = (int)b;
        if ((float)i != a || (float)j != b || i < 0 || j < 0 || i > 32 || j > 32) return off(k, x + q.x, z + q.z);
        const int n = j * 33 + i;
        if (when[k][n] != now) { when[k][n] = now; known[k][n] = off(k, x + q.x, z + q.z); }
        return known[k][n];
    };
    auto fringe_low = [&](V2 q) { const Off o = foot(HILL, q); return o.f + up(q) * more - (0.03f + 0.26f * leaf(o)); };
    auto fringe_high = [&](V2 q) { const Off o = foot(TOP, q); return 0.07f + 0.27f * leaf(o) + o.f - down(q); };
    auto pour = [&](V2 q) { const Off o = foot(TOP, q); return poured(o, -o.f + down(q)); };
    static const float AS[] = {-0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f};
    const char stuff = s_plan.top[z][x];
    char pool = stuff;
    if (stuff != 'b' && stuff != 'o' && stuff != 'p') // beside one: what lies there
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const char c = s_plan.top[std::clamp(z + j, 0, N - 1)][std::clamp(x + i, 0, N - 1)]; if (c == 'b' || c == 'o' || c == 'p') pool = c; }

    const bool hollow = hollow_at(x, z);
    auto land = [&](int k, const std::vector<V2>& a) {
        of = k;
        const int n = k - HILL;
        auto light = [&](V2 q) { return read(s_light[n], x + q.x, z + q.z) * under(q); };
        auto wall = [&](V2 q) {
            const float v = read(s_rise[n], x + q.x, z + q.z);
            if (k == HILL) return mul(MINT, 1 - 0.2f * smooth(0.1f, 0.4f, v));
            if (k == CLAY && hollow) return mul(mix(TOFFEE_TOP, TOFFEE_LOW, smooth(0.15f, 1.f, v)), 1.06f - 0.22f * smooth(0.5f, 1.f, v)); // darker the deeper
            float flute = 1;
            if (k == CLIFF) { const Off o = foot(TOP, q); flute = 1 + 0.06f * std::cos(6.2831853f * cell_of(o, 2).u) * (1 - smooth(0.35f, 0.8f, -o.f)); }
            return mul(mix(TOFFEE_LOW, TOFFEE_TOP, 0.2f + 0.8f * v), flute);
        };
        std::vector<P> e;
        float lo = 1e9f;
        for (const V2& q : a) { const Off o = foot(k, q); e.push_back({q, o.f + apron(k), k == CLAY && hollow ? 0.3f + 0.7f * facing({-o.n.x, -o.n.z}) : facing(o.n)}); lo = std::min(lo, e.back().f); }
        if (lo >= 0.34f) p.put(a, [&](V2 q) { return mul(wall(q), light(q)); });
        else across(p, e, -0.032f, AS, 6, [&](const P& q) { return (k == HILL ? icing(MINT_LINE, MINT_GLOW, wall(q.q), q.g) : icing(TOFFEE_LINE, TOFFEE_GLOW, wall(q.q), q.g)).of(q.f); }, light);
        if (k == CLAY) {
            const Rgb plain = pool == 'b' ? Rgb{66, 150, 220} : pool == 'o' ? Rgb{236, 170, 28} : GREEN, glow = pool == 'b' ? Rgb{206, 240, 255} : pool == 'o' ? Rgb{255, 230, 140} : GREEN_GLOW;
            const Rgb line = pool == 'b' ? Rgb{18, 66, 122} : pool == 'o' ? Rgb{140, 82, 4} : GREEN_LINE;
            e.clear();
            for (const V2& q : a) { const Off o = foot(POOL, q); e.push_back({q, o.f, facing(o.n)}); }
            if (hollow) { // a floor below: no thread of light, the walls' shade lies on it, wider where they keep the light off
                static const float FS[] = {-0.026f, 0.026f, 0.05f, 0.2f, 0.4f, 0.6f, 0.8f};
                across(p, e, -0.032f, FS, 7, [&](const P& q) {
                    if (q.f <= 0.0261f) return mul(line, 0.8f);
                    const float d = q.f - 0.026f, away = off(POOL, x + q.q.x + g.x * 0.3f, z + q.q.z + g.z * 0.3f).f; // the wall's shadow: from the point moved towards the light, so that it turns the corners
                    return mul(plain, 0.93f - 0.20f * (1 - smooth(0.f, 0.3f, d)) - 0.24f * (1 - smooth(-0.3f, 0.45f, away)));
                }, under);
                return;
            }
            across(p, e, -0.032f, AS, 6, [&](const P& q) { return icing(line, glow, plain, q.g).of(q.f); }, under);
            return;
        }
        const Rgb high = mix(MINT, MINT_GLOW, 0.55f);
        auto crest = [&](V2 q) { return mix(high, MINT, smooth(-0.05f, 0.5f, foot(TOP, q).f)); };
        if (k == HILL) {
            static const float S[] = {0.f, 0.045f, 0.09f};
            e.clear();
            for (const V2& q : a) e.push_back({q, fringe_low(q), 0});
            across(p, e, 0.f, S, 3, [&](const P& q) { return mul(mix(LEAF_LOW, LEAF_TOP, smooth(0.15f, 0.95f, read(s_rise[n], x + q.q.x, z + q.q.z))), 0.82f + 0.18f * std::clamp(q.f / 0.045f, 0.f, 1.f)); }, light);
            e.clear();
            for (const V2& q : a) e.push_back({q, fringe_high(q), 0});
            across(p, e, -0.045f, S, 3, [&](const P& q) { return q.f < -1e-4f ? mul(LEAF_LOW, 0.85f) : mix(MINT, crest(q.q), smooth(0.f, 0.3f, q.f)); }, light);
            return;
        }
        static const float S[] = {-0.12f, -0.032f, -0.024f, 0.024f, 0.045f, 0.085f, 0.13f, 0.3f};
        e.clear();
        for (const V2& q : a) {
            const Off o = foot(TOP, q);
            const float d = -o.f + down(q), v = poured(o, d);
            Off b = o;
            b.at += 0.01f;
            e.push_back({q, v, std::clamp(0.35f + 0.65f * (poured(b, d) - v) / 0.01f - 0.15f * (poured(o, d + 0.01f) - v) / 0.01f, 0.f, 1.f)}); // light comes from one side
        }
        across(p, e, -0.12f, S, 8, [&](const P& q) {
            const Rgb w = wall(q.q), thread = mix(mul(MINT, 0.9f), MINT_GLOW, q.g), c = crest(q.q);
            const Rgb body = mix(mix(MINT_LOW, MINT, 0.75f), c, smooth(0.55f, 0.f, -foot(TOP, q.q).f + down(q.q)));
            const Ramp m = {{{-0.12f, w}, {-0.032f, mul(w, 0.55f)}, {-0.024f, MINT_LINE}, {0.024f, MINT_LINE}, {0.045f, thread}, {0.085f, thread}, {0.13f, mix(body, thread, 0.25f)}, {0.3f, body}}, 8};
            return m.of(q.f);
        }, light);
    };

    // soft shade on the grass at the foot of what rises, more on the side away from the light, and under trees
    auto shade = [&](V2 q) {
        float l = under(q);
        if (pads) l *= 1 - 0.28f * (1 - smooth(-0.04f, 0.30f, from_pad({x + q.x + g.x * 0.07f, z + q.z + g.z * 0.07f}))); // a pad stands on it
        for (int i = 0; i < count; i++) {
            const int k = lands[i];
            if (k == CLAY && hollow) continue;
            const Off f = foot(k, q);
            const float away = 0.5f + 0.5f * (f.n.x * g.x + f.n.z * g.z);
            l *= 1 - (k == CLAY ? 0.10f : 0.16f + 0.16f * away) * (1 - smooth(0.f, k == CLAY ? 0.35f : 0.8f, -f.f - apron(k)));
        }
        return l;
    };
    auto small = [&](const std::vector<V2>& a) {
        if (!own) {
            static const float PS[] = {-0.12f, -0.034f, -0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f};
            static const Ramp OUT = {{{-0.12f, LIME}, {-0.034f, mix(LIME, LIME_LOW, 0.7f)}, {-0.026f, GREEN_LINE}}, 3}; // a soft dark seam outside, then the line
            std::vector<P> e;
            for (const V2& q : a) { const Off o = foot(PATCH, q); e.push_back({q, o.f, facing(o.n)}); }
            across(p, e, -1e9f, PS, 8, [&](const P& q) { return q.f < -0.026f ? OUT.of(q.f) : icing(GREEN_LINE, GREEN_GLOW, GREEN, q.g).of(q.f); }, shade);
        }
        for (int i = 0; i < count; i++) land(lands[i], a);
    };
    // Cut small only where a border runs: `size` is a piece's side.
    auto busy = [&](V2 m, float size) {
        const float r = size * 0.8f;
        if (pads && size > 1 / 17.f && from_pad({x + m.x, z + m.z}) < 0.32f + r) return true;
        auto by = [&](float f, float lo, float hi) { return f > lo - r && f < hi + r; };
        if (size > 1 / 17.f) {
            if (!own && by(foot(PATCH, m).f, -0.12f, 0.12f)) return true;
            for (int i = 0; i < count; i++) {
                if (by(foot(lands[i], m).f + apron(lands[i]), -0.04f, 0.12f)) return true;
                if (lands[i] == CLAY && by(foot(POOL, m).f, -0.04f, hollow && size > 1 / 9.f ? 0.8f : 0.12f)) return true;
            }
        }
        for (int i = 0; i < count; i++) { // leaves and drops change quickly: by where they can be, then by where they are
            const float k = 1 + more;
            of = lands[i];
            if (lands[i] == HILL) {
                const float a = foot(HILL, m).f + up(m) * more, b = -foot(TOP, m).f + down(m);
                if (size > 1 / 9.f ? a > -r && a < 0.32f + r * k : std::fabs(fringe_low(m)) < 0.03f + r * 1.6f) return true;
                if (size > 1 / 9.f ? b > -r && b < 0.38f + r * k : std::fabs(fringe_high(m)) < 0.03f + r * 1.6f) return true;
            }
            if (lands[i] == CLIFF) {
                const float b = -foot(TOP, m).f + down(m);
                if (size > 1 / 9.f ? b > 0.1f - r * k && b < 1.2f + r * k : by(pour(m), -0.12f - r, 0.13f + r)) return true;
            }
        }
        return false;
    };
    auto cut = [&](auto& self, V2 a, V2 b, V2 c, float size) -> void {
        const V2 m = {(a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3};
        if (size > 1 / 3.f || (size > 1 / 31.f && busy(m, size))) {
            const V2 ab = {(a.x + b.x) / 2, (a.z + b.z) / 2}, bc = {(b.x + c.x) / 2, (b.z + c.z) / 2}, ca = {(c.x + a.x) / 2, (c.z + a.z) / 2};
            self(self, a, ab, ca, size / 2); self(self, ab, b, bc, size / 2); self(self, ca, bc, c, size / 2); self(self, ab, bc, ca, size / 2);
            return;
        }
        small({a, b, c});
    };
    bool plain = !trees && !pads;
    if (own) plain &= t.level && own != CLAY && s_near[inner(own)][z][x].empty(); else plain &= !count && s_near[PATCH][z][x].empty();
    if (plain) p.flat({p.t[0], p.t[1], p.t[2]}, own ? MINT : off(PATCH, x + 0.5f, z + 0.5f).f > 0 ? GREEN : LIME);
    else cut(cut, p.t[0], p.t[1], p.t[2], 1);

    if (!own) for (const V2& s : s_stars) if (std::fabs(s.x - x - 0.5f) < 1 && std::fabs(s.z - z - 0.5f) < 1) star(p, {s.x - x, s.z - z}, (float)(dice((int)s.x, (int)s.z) % 100) * 0.0628f);
    if ((own == HILL || own == CLIFF) && t.level) for (const V2& c : s_plan.crosses) if (std::fabs(c.x - x - 0.5f) < 1.1f && std::fabs(c.z - z - 0.5f) < 1.1f && flat_around(c)) flower(p, {c.x - x, c.z - z}, (int)(dice((int)c.x, (int)c.z) % 3));
}

void forget(int x, int z) { // made again when next drawn
    for (int j = std::max(0, z - 2); j <= std::min(N - 1, z + 2); j++) for (int i = std::max(0, x - 2); i <= std::min(N - 1, x + 2); i++) for (HdPiece& q : s_pieces[(size_t)j * N + i]) q.stale = true;
}

// what lies where, for a map cut like this
void lay_land() {
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int k = 0; k < 2; k++) {
                const Tri t = tri_of(x, z, s_other_cut[z][x] ? (k ? 0 : 3) : (k ? 1 : 2));
                const char side = s_plan.side[z][x], top = s_plan.top[z][x];
                const int l = t.grass ? 0 : t.level ? (top == 'b' || top == 'o' || top == 'p' ? CLAY : hgt(t.cx[0], t.cz[0]) > 2 ? CLIFF : HILL) : side == 's' ? CLIFF : side == 'c' ? CLAY : HILL;
                s_land[z][x][k] = (u8)l;
                s_flat[z][x][k] = t.level;
            }
    lay_borders();
    s_stars.clear();
    for (int z = 2; z < N - 2; z++)
        for (int x = 2; x < N - 2; x++) {
            if (dice(x, z) % 100 >= 9 || off(PATCH, x + 0.5f, z + 0.5f).f > -0.7f) continue;
            bool free = true;
            for (int k : {HILL, CLIFF, CLAY}) free &= off(k, x + 0.5f, z + 0.5f).f < -0.9f;
            for (int p : s_plan.pads) free &= std::abs(p % N - x) > 1 || std::abs(p / N - z) > 1;
            for (const V2& s : s_stars) free &= std::hypot(s.x - x, s.z - z) > 2.5f;
            if (free) s_stars.push_back({x + 0.5f, z + 0.5f});
        }
}

// TB_HD_ABOVE=file.ppm: the painted map from straight above, 32 points to a square, and every piece of every border in the log
void from_above(const char* path) {
    const int M = 32, W = N * M;
    std::vector<u8> px((size_t)W * W * 3);
    for (int i = 0; i < N * N; i++)
        for (const HdPiece& piece : s_pieces[(size_t)i])
            for (const HdShape& sh : piece.shapes)
                for (int k = 2; k < sh.n; k++) {
                    const HdPoint* q[3] = {&piece.pts[sh.first], &piece.pts[(size_t)sh.first + k - 1], &piece.pts[(size_t)sh.first + k]};
                    float x[3], z[3];
                    for (int c = 0; c < 3; c++) { x[c] = (i % N + q[c]->x) * M; z[c] = (i / N + q[c]->z) * M; }
                    const float det = (x[1] - x[0]) * (z[2] - z[0]) - (z[1] - z[0]) * (x[2] - x[0]);
                    if (std::fabs(det) < 1e-9f) continue;
                    for (int b = std::max(0, (int)std::min({z[0], z[1], z[2]})); b <= std::min(W - 1, (int)std::max({z[0], z[1], z[2]})); b++)
                        for (int a = std::max(0, (int)std::min({x[0], x[1], x[2]})); a <= std::min(W - 1, (int)std::max({x[0], x[1], x[2]})); a++) {
                            const float u = ((a + 0.37f - x[0]) * (z[2] - z[0]) - (b + 0.59f - z[0]) * (x[2] - x[0])) / det, v = ((x[1] - x[0]) * (b + 0.59f - z[0]) - (z[1] - z[0]) * (a + 0.37f - x[0])) / det;
                            if (u < -1e-4f || v < -1e-4f || u + v > 1.0001f) continue;
                            u8* o = &px[((size_t)b * W + a) * 3];
                            const float w = 1 - u - v;
                            o[0] = (u8)(q[0]->r * w + q[1]->r * u + q[2]->r * v); o[1] = (u8)(q[0]->g * w + q[1]->g * u + q[2]->g * v); o[2] = (u8)(q[0]->b * w + q[1]->b * u + q[2]->b * v);
                        }
                }
    if (FILE* f = fopen(path, "wb")) { fprintf(f, "P6 %d %d 255\n", W, W); fwrite(px.data(), 1, px.size(), f); fclose(f); }
    for (int m = 0; m < LAYERS; m++) for (const Stroke& s : s_strokes[m]) plog("border %d %s %.3f %.3f %.3f %.3f r %.4f turn %.2f in %d\n", m, s.arc ? "arc" : "line", s.a.x, s.a.z, s.b.x, s.b.z, s.r, s.arc ? s.turn() * 57.29578f : 0.f, s.in);
}

// The map's explosions may change how squares are cut: those and the ones beside them are made again.
void repaint(const std::vector<u8>& cut) {
    bool any = s_pieces.empty();
    if (any) s_pieces.resize(N * N);
    std::vector<int> changed;
    for (int i = 0; i < N * N; i++) {
        const bool now = (cut[(size_t)i] & 2) != 0;
        if (s_other_cut[i / N][i % N] != now) { s_other_cut[i / N][i % N] = now; changed.push_back(i); }
    }
    if (!any && changed.empty()) return;
    lay_land();
    if (any) { // all of it at once, on every core
        const auto t0 = std::chrono::steady_clock::now();
        lay_rise(0, 0, N, N);
        std::atomic<int> next{0};
        auto work = [&] { for (int i; (i = next++) < N * N;) for (int k = 0; k < 2; k++) { const int out = s_other_cut[i / N][i % N] ? (k ? 0 : 3) : (k ? 1 : 2); paint(i % N, i / N, out, s_pieces[(size_t)i][(size_t)out]); } };
        std::vector<std::thread> team;
        for (u32 k = 1; k < std::clamp(std::thread::hardware_concurrency(), 1u, 8u); k++) team.emplace_back(work);
        work();
        for (std::thread& t : team) t.join();
        plog("hd: ground painted in %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    } else for (int i : changed) lay_rise(i % N - 2, i / N - 2, i % N + 3, i / N + 3);
    if (any && getenv("TB_HD_ABOVE")) from_above(getenv("TB_HD_ABOVE"));
    if (!any) for (int i : changed) { forget(i % N, i / N); for (HdPiece& q : s_pieces[(size_t)i]) q.made = false; }
    plog("hd: ground laid, %d squares cut anew, %d stars\n", (int)changed.size(), (int)s_stars.size());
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
    s_pieces.clear();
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

} // namespace

double s_spent; // ms of painting in this picture

bool hd_ground_ready(u32 tiles, u32 vertices) {
    s_spent = 0;
    load();
    if (!s_plan.ok || !tiles || !vertices) return false;
    static std::vector<s16> ram((size_t)C * C);
    static std::vector<u8> cut((size_t)N * N);
    u64 h = 0xCBF29CE484222325ull;
    for (int i = 0; i < C * C; i++) { ram[(size_t)i] = (s16)mem_read16(vertices + (u32)i * 8); h = (h ^ (u16)ram[(size_t)i]) * 0x100000001B3ull; }
    for (int i = 0; i < N * N; i++) { cut[(size_t)i] = (u8)(mem_read16(tiles + (u32)i * 16 + 10) & 3); h = (h ^ cut[(size_t)i]) * 0x100000001B3ull; }
    if (h == s_seen) return s_fits;
    s_seen = h;
    float a = agreement(ram);
    if (a < 0.9f) {
        flip_plan();
        const float b = agreement(ram);
        if (b < a) flip_plan(); else a = b;
    }
    s_fits = a >= 0.9f;
    plog("hd: the plan matches %.1f%% of this map's heights%s: %s\n", a * 100, s_flip ? " (rows turned)" : "", s_fits ? "drawn" : "left out");
    if (!s_fits) return false;
    repaint(cut);
    return true;
}

void hd_ground_tree(float x, float z, float size) {
    Tree* t = nullptr;
    for (Tree& o : s_trees) if (o.x == x && o.z == z) t = &o;
    if (t ? t->size == size : size <= 0) return;
    if (t) t->size = size; else s_trees.push_back({x, z, size});
    forget((int)x, (int)z);
}

void hd_ground_glow(float& x, float& z) { const V2 g = glow_from(); x = g.x; z = g.z; }
bool hd_ground_has(int tile) { return std::find(s_plan.pads.begin(), s_plan.pads.end(), tile) == s_plan.pads.end(); }

const HdPiece& hd_ground_piece(int tile, int a, int b, int c) {
    static const HdPiece none;
    const int out = 6 - a - b - c;
    if (tile < 0 || (size_t)tile >= s_pieces.size() || out < 0 || out > 3) return none;
    HdPiece& piece = s_pieces[(size_t)tile][(size_t)out];
    if (!piece.made || (piece.stale && s_spent < 1.5)) { // what only needs new shades may wait for a later picture
        const auto t0 = std::chrono::steady_clock::now();
        paint(tile % N, tile / N, out, piece);
        s_spent += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    }
    return piece;
}
