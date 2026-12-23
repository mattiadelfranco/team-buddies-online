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
struct Tree { float x, z; bool stands; };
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

struct Stroke { V2 a, b, c; float r; bool arc, in; }; // the inside is left of a -> b; an arc's middle, and if that is inside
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
V3 s_facing[C][C][4]; // per corner and kind of land: where its slopes look, together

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
    for (const Tree& t : s_trees) if (t.stands) left *= 1 - 0.40f * (1 - smooth(0.25f, 1.35f, std::hypot(w.x - t.x - 0.4f, w.z - t.z)));
    return left;
}
bool tree_near(int x, int z) { for (const Tree& t : s_trees) if (t.stands && std::fabs(t.x + 0.4f - x - 0.5f) < 1.9f && std::fabs(t.z - z - 0.5f) < 1.9f) return true; return false; }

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

void paint(int x, int z, int out, HdPiece& piece) {
    piece = {};
    piece.made = true;
    const Tri t = tri_of(x, z, out);
    Painter p{piece, {}};
    for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
    if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
    const bool other = out == 0 || out == 3, trees = tree_near(x, z);
    const V2 g = glow_from();
    auto facing = [&](V2 in) { return std::clamp(-(in.x * g.x + in.z * g.z), 0.f, 1.f); };

    // the triangle in small ones, n to a square's side
    auto cells = [&](int n, auto f) {
        for (int j = 0; j < n; j++)
            for (int i = 0; i < n; i++)
                for (int h = 0; h < 2; h++) {
                    const int skip = other ? (h ? 0 : 3) : (h ? 1 : 2);
                    std::vector<V2> a;
                    V2 m = {0, 0};
                    for (int c : {0, 1, 3, 2}) if (c != skip) { a.push_back({(float)(i + (c & 1)) / n, (float)(j + (c >> 1)) / n}); m.x += a.back().x / 3; m.z += a.back().z / 3; }
                    bool in = true;
                    for (int k = 0; k < 3; k++) { const V2 s = p.t[k], e = p.t[(k + 1) % 3]; in &= (e.x - s.x) * (m.z - s.z) - (e.z - s.z) * (m.x - s.x) >= 0; }
                    if (in) f(a, m);
                }
    };
    auto field = [&](const std::vector<V2>& a, int layer, float add) {
        std::vector<P> o;
        for (const V2& q : a) { const Off f = off(layer, x + q.x, z + q.z); o.push_back({q, f.f + add, facing(f.n)}); }
        return o;
    };

    if (t.grass) {
        // soft shade at the foot of what rises, more on the side away from the light, and under trees
        auto light = [&](V2 q) {
            float l = trees ? tree_shade({x + q.x, z + q.z}) : 1.f;
            for (int k : {HILL, CLIFF, CLAY}) {
                if (s_near[k][z][x].empty()) continue;
                const Off f = off(k, x + q.x, z + q.z);
                const float away = 0.5f + 0.5f * (f.n.x * g.x + f.n.z * g.z);
                l *= 1 - (k == CLAY ? 0.10f : 0.16f + 0.16f * away) * (1 - smooth(0.f, k == CLAY ? 0.35f : 0.8f, -f.f - apron(k)));
            }
            return l;
        };
        bool edge = !s_near[PATCH][z][x].empty(), land = false;
        for (int k : {HILL, CLIFF, CLAY}) land |= !s_near[k][z][x].empty();
        const Rgb plain = off(PATCH, x + 0.5f, z + 0.5f).f > 0 ? GREEN : LIME;
        static const float PS[] = {-0.12f, -0.034f, -0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f}, AS[] = {-0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f};
        auto patch = [&](const P& q) {
            if (q.f < -0.026f) { // a soft dark seam outside, then the line
                static const Ramp OUT = {{{-0.12f, LIME}, {-0.034f, mix(LIME, LIME_LOW, 0.7f)}, {-0.026f, GREEN_LINE}}, 3};
                return OUT.of(q.f);
            }
            return icing(GREEN_LINE, GREEN_GLOW, GREEN, q.g).of(q.f);
        };
        auto small = [&](const std::vector<V2>& a) {
            const std::vector<P> e = field(a, PATCH, 0);
            across(p, e, -1e9f, PS, 8, [&](const P& q) { return q.f < -0.12f ? LIME : patch(q); }, light);
            for (int k : {CLAY, CLIFF, HILL}) {
                if (s_near[k][z][x].empty()) continue;
                const std::vector<P> l = field(a, k, apron(k));
                across(p, l, -0.032f, AS, 6, [&](const P& q) {
                    const Rgb c = (k == HILL ? icing(MINT_LINE, MINT_GLOW, MINT, q.g) : icing(TOFFEE_LINE, TOFFEE_GLOW, TOFFEE, q.g)).of(q.f);
                    return mul(c, 1 - 0.22f * smooth(apron(k) * 0.35f, apron(k), q.f)); // darker where the slope begins
                }, [&](V2 q) { return trees ? tree_shade({x + q.x, z + q.z}) : 1.f; });
            }
        };
        if (!edge && !land && !trees) p.flat({p.t[0], p.t[1], p.t[2]}, plain);
        else cells(4, [&](const std::vector<V2>& a, V2 m) {
            float by = std::fabs(off(PATCH, x + m.x, z + m.z).f);
            for (int k : {HILL, CLIFF, CLAY}) if (!s_near[k][z][x].empty()) by = std::min(by, std::fabs(off(k, x + m.x, z + m.z).f + apron(k)));
            if (by > 0.36f) { small(a); return; }
            const V2 c = {std::floor(m.x * 4) / 4, std::floor(m.z * 4) / 4}; // finer: 1/16
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) for (int h = 0; h < 2; h++) {
                const int skip = other ? (h ? 0 : 3) : (h ? 1 : 2);
                std::vector<V2> b;
                V2 n = {0, 0};
                for (int k : {0, 1, 3, 2}) if (k != skip) { b.push_back({c.x + (i + (k & 1)) / 16.f, c.z + (j + (k >> 1)) / 16.f}); n.x += b.back().x / 3; n.z += b.back().z / 3; }
                bool in = true;
                for (int k = 0; k < 3; k++) { const V2 s = a[(size_t)k], e = a[(size_t)(k + 1) % 3]; in &= (e.x - s.x) * (n.z - s.z) - (e.z - s.z) * (n.x - s.x) >= 0; }
                if (in) small(b);
            }
        });
        for (const V2& s : s_stars) if (std::fabs(s.x - x - 0.5f) < 1 && std::fabs(s.z - z - 0.5f) < 1) star(p, {s.x - x, s.z - z}, (float)(dice((int)s.x, (int)s.z) % 100) * 0.0628f);
        return;
    }

    const int half = s_other_cut[z][x] ? (out == 0 ? 1 : 0) : (out == 1 ? 1 : 0), kind = s_land[z][x][half];
    auto under = [&](V2 q) { return trees ? tree_shade({x + q.x, z + q.z}) : 1.f; };
    if (t.level) {
        if (kind == CLAY) {
            const char c = s_plan.top[z][x];
            const Rgb plain = c == 'b' ? Rgb{66, 150, 220} : c == 'o' ? Rgb{236, 170, 28} : GREEN, glow = c == 'b' ? Rgb{206, 240, 255} : c == 'o' ? Rgb{255, 230, 140} : GREEN_GLOW;
            const Rgb line = c == 'b' ? Rgb{18, 66, 122} : c == 'o' ? Rgb{140, 82, 4} : GREEN_LINE;
            static const float S[] = {-0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f};
            cells(16, [&](const std::vector<V2>& a, V2) {
                const std::vector<P> e = field(a, POOL, -0.05f);
                float lo = 1e9f;
                for (const P& q : e) lo = std::min(lo, q.f);
                if (lo < 0) p.put(a, [&](V2 q) { return mul(TOFFEE_TOP, under(q)); });
                across(p, e, -0.032f, S, 6, [&](const P& q) { return icing(line, glow, plain, q.g).of(q.f); }, under);
            });
            return;
        }
        // a top: lighter towards its edge, where it bends over
        auto colour = [&](V2 q) { const float d = off(TOP, x + q.x, z + q.z).f; return mul(mix(mix(MINT, MINT_GLOW, 0.55f), MINT, smooth(-0.05f, 0.5f, d)), under(q)); };
        if (s_near[TOP][z][x].empty() && !trees) p.flat({p.t[0], p.t[1], p.t[2]}, MINT);
        else cells(8, [&](const std::vector<V2>& a, V2) { p.put(a, colour); });
        for (const V2& c : s_plan.crosses) if (std::fabs(c.x - x - 0.5f) < 1.1f && std::fabs(c.z - z - 0.5f) < 1.1f && flat_around(c)) flower(p, {c.x - x, c.z - z}, (int)(dice((int)c.x, (int)c.z) % 3));
        return;
    }

    // a slope: how far up (0 the foot, 1 the top), its light from corner to corner
    float h[3], l[3], top = 0;
    V2 at3[3];
    for (int k = 0; k < 3; k++) {
        at3[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
        h[k] = hgt(t.cx[k], t.cz[k]);
        if (std::fabs(h[k]) > std::fabs(top)) top = h[k];
        const V3 m = s_facing[t.cz[k]][t.cx[k]][kind];
        const float ln = std::max(1e-6f, std::sqrt(m.x * m.x + m.y * m.y + m.z * m.z));
        const V3 n = {m.x / ln * 0.6f + t.n.x * 0.4f, m.y / ln * 0.6f + t.n.y * 0.4f, m.z / ln * 0.6f + t.n.z * 0.4f};
        l[k] = 0.80f + 0.30f * ((n.x * SUN.x + n.y * SUN.y + (s_flip ? 1.f : -1.f) * n.z * SUN.z) / std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z));
    }
    if (top == 0) top = 1;
    const float det = (at3[1].x - at3[0].x) * (at3[2].z - at3[0].z) - (at3[1].z - at3[0].z) * (at3[2].x - at3[0].x), len = std::sqrt(1 + top * top);
    auto lerp = [&](const float (&v)[3], V2 q) {
        const float b = ((q.x - at3[0].x) * (at3[2].z - at3[0].z) - (q.z - at3[0].z) * (at3[2].x - at3[0].x)) / det, c = ((at3[1].x - at3[0].x) * (q.z - at3[0].z) - (at3[1].z - at3[0].z) * (q.x - at3[0].x)) / det;
        return v[0] * (1 - b - c) + v[1] * b + v[2] * c;
    };
    // Along the slope. On a straight side the grid; where one turns a corner, what lies above on its edge, so that
    // nothing is squeezed into a point.
    const float q0 = hgt(x, z), q1 = hgt(x + 1, z), q2 = hgt(x, z + 1), q3 = hgt(x + 1, z + 1);
    auto near = [&](float a, float b) { return std::fabs(a - b) < std::fabs(top) * 0.3f; };
    const bool straight = (near(q0, q1) && near(q2, q3)) || (near(q0, q2) && near(q1, q3)), by_z = std::fabs(t.n.x) > std::fabs(t.n.z) * 1.01f;
    float above[3], grid[3];
    for (int k = 0; k < 3; k++) { above[k] = std::fabs(h[k]) > std::fabs(top) * 0.5f ? 1.f : 0.f; grid[k] = above[k] * (float)(by_z ? t.cz[k] : t.cx[k]); }
    auto along = [&](V2 q) { return straight ? (by_z ? z + q.z : x + q.x) : lerp(grid, q) / std::max(1e-3f, lerp(above, q)); };
    auto up = [&](V2 q) { return lerp(h, q) / top; };
    auto light = [&](V2 q) { return lerp(l, q) * under(q); };
    if (kind == HILL) {
        auto leaf = [&](float s, int seed) { // pointed, four to a square, of different lengths
            const float u = s * 4;
            const int i = (int)std::floor(u + 1e-4f);
            const float w = u - i;
            return (1 - std::fabs(2 * w - 1)) * (0.55f + 0.45f * ((dice(i & 3, seed) >> 4) % 100) / 100.f);
        };
        static const float S[] = {0.f, 0.035f, 0.09f};
        cells(8, [&](const std::vector<V2>& a, V2) {
            p.put(a, [&](V2 q) { return mul(mix(LEAF_LOW, LEAF_TOP, smooth(0.f, 1.f, up(q))), light(q)); });
            for (int side = 0; side < 2; side++) {
                std::vector<P> e;
                for (const V2& q : a) {
                    const float v = up(q), s = along(q);
                    e.push_back({q, side ? 0.07f + 0.27f * leaf(s, 7) - (1 - v) * len : 0.03f + 0.26f * leaf(s, 3) - v * len, 0});
                }
                across(p, e, -0.045f, S, 3, [&](const P& q) {
                    const Rgb base = side ? mix(MINT, MINT_GLOW, 0.55f) : mul(MINT, 0.80f), tip = side ? MINT : mix(MINT, MINT_GLOW, 0.25f);
                    if (q.f < 0) return mul(LEAF_LOW, 0.85f);
                    return mix(tip, base, smooth(0.f, 0.3f, q.f));
                }, light);
            }
        });
        return;
    }
    const bool cliff = kind == CLIFF;
    // The grass that runs down: how far inside it a point is, `d` below the top's edge. Two round drops to a square, a
    // long and a short one, joined softly to what hangs everywhere; the borders of all this have one width.
    auto poured = [&](float s, float d) {
        auto join = [](float a, float b) { const float k = 0.16f, h = std::max(k - std::fabs(a - b), 0.f) / k; return std::max(a, b) + h * h * k * 0.25f; };
        const float u = s - std::floor(s);
        float f = 0.40f - d;
        static const float AT[4] = {-0.25f, 0.31f, 0.75f, 1.31f}, LONG[4] = {0.55f, 0.84f, 0.55f, 0.84f}, WIDE[4] = {0.125f, 0.165f, 0.125f, 0.165f}; // none near a square's side: corners have that all along
        for (int k = 0; k < 4; k++) f = join(f, WIDE[k] - std::hypot(u - AT[k], std::max(0.f, d - LONG[k])));
        return f;
    };
    static const float S[] = {-0.12f, -0.032f, -0.024f, 0.024f, 0.045f, 0.085f, 0.13f, 0.3f};
    cells(cliff ? 20 : 4, [&](const std::vector<V2>& a, V2) {
        p.put(a, [&](V2 q) {
            const float v = std::clamp(up(q), 0.f, 1.f), flute = cliff ? 1 + 0.07f * std::cos(6.2831853f * along(q) + 0.6f) : 1.f;
            return mul(mix(TOFFEE_LOW, TOFFEE_TOP, top < 0 ? 1 - v : v), light(q) * flute * (1 - 0.12f * (1 - smooth(0.f, 0.12f, v))));
        });
        if (!cliff) return;
        std::vector<P> e;
        for (const V2& q : a) {
            const float sa = along(q), d = (1 - up(q)) * len, v = poured(sa, d), gs = (poured(sa + 0.01f, d) - v) / 0.01f, gd = (poured(sa, d + 0.01f) - v) / 0.01f;
            e.push_back({q, v, std::clamp(0.35f + 0.65f * (straight ? gs : 0) - 0.15f * gd, 0.f, 1.f)}); // light comes from one side
        }
        across(p, e, -0.12f, S, 8, [&](const P& q) {
            const float v = std::clamp(up(q.q), 0.f, 1.f);
            const Rgb wall = mix(TOFFEE_LOW, TOFFEE_TOP, v), thread = mix(mul(MINT, 0.9f), MINT_GLOW, q.g), high = mix(MINT, MINT_GLOW, 0.55f);
            const Rgb body = mix(mix(MINT_LOW, MINT, 0.75f), high, smooth(0.55f, 0.f, (1 - v) * len));
            const Ramp c = {{{-0.12f, wall}, {-0.032f, mul(wall, 0.55f)}, {-0.024f, MINT_LINE}, {0.024f, MINT_LINE}, {0.045f, thread}, {0.085f, thread}, {0.13f, mix(body, thread, 0.25f)}, {0.3f, body}}, 8};
            return c.of(q.f);
        }, light);
    });
}

void forget(int x, int z) { // made again when next drawn
    for (int j = std::max(0, z - 2); j <= std::min(N - 1, z + 2); j++) for (int i = std::max(0, x - 2); i <= std::min(N - 1, x + 2); i++) for (HdPiece& q : s_pieces[(size_t)j * N + i]) q.made = false;
}

// what lies where, for a map cut like this
void lay_land() {
    std::memset(s_facing, 0, sizeof s_facing);
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int k = 0; k < 2; k++) {
                const Tri t = tri_of(x, z, s_other_cut[z][x] ? (k ? 0 : 3) : (k ? 1 : 2));
                const char side = s_plan.side[z][x], top = s_plan.top[z][x];
                const int l = t.grass ? 0 : t.level ? (top == 'b' || top == 'o' || top == 'p' ? CLAY : hgt(t.cx[0], t.cz[0]) > 2 ? CLIFF : HILL) : side == 's' ? CLIFF : side == 'c' ? CLAY : HILL;
                s_land[z][x][k] = (u8)l;
                s_flat[z][x][k] = t.level;
                if (l && !t.level) for (int c = 0; c < 3; c++) { V3& n = s_facing[t.cz[c]][t.cx[c]][l]; n.x += t.n.x; n.y += t.n.y; n.z += t.n.z; }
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
    for (int i : changed) forget(i % N, i / N);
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

bool hd_ground_ready(u32 tiles, u32 vertices) {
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

void hd_ground_tree(float x, float z, bool stands) {
    Tree* t = nullptr;
    for (Tree& o : s_trees) if (o.x == x && o.z == z) t = &o;
    if (t ? t->stands == stands : !stands) return;
    if (t) t->stands = stands; else s_trees.push_back({x, z, stands});
    forget((int)x, (int)z);
}

bool hd_ground_has(int tile) { return std::find(s_plan.pads.begin(), s_plan.pads.end(), tile) == s_plan.pads.end(); }

const HdPiece& hd_ground_piece(int tile, int a, int b, int c) {
    static const HdPiece none;
    const int out = 6 - a - b - c;
    if (tile < 0 || (size_t)tile >= s_pieces.size() || out < 0 || out > 3) return none;
    HdPiece& piece = s_pieces[(size_t)tile][(size_t)out];
    if (!piece.made) paint(tile % N, tile / N, out, piece);
    return piece;
}
