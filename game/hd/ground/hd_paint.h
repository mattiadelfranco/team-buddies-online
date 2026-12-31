// hd_paint.h - trial of the HD look (TB_HD): what both painters of the ground use (hd_ground.cpp, hd_land.cpp): convex
// polygons cut to a triangle of a square, pieces of round borders, and the colours across a border.
#pragma once
#include "hd_world.h"
#include "shared/ground/colours.h"
#include <algorithm>
#include <cmath>

namespace hdp {

using ground::Rgb, ground::V2, ground::apart, ground::mul, ground::richer;
struct V3 { float x, y, z; };
using Poly = std::vector<V2>;

// A map's ground is millions of small polygons: what is needed for a moment keeps its room from one to the next (thread_local
// below), and is empty again when it is asked for
template <class T> std::vector<T>& emptied(std::vector<T>& room) { room.clear(); return room; }

inline void cut_half(Poly& p, V2 a, V2 b) { // keeps what is left of a -> b
    static thread_local Poly room;
    Poly& o = emptied(room);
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

inline Poly capsule(V2 a, V2 b, float r) { // a line of half width r with round ends
    const float ang = std::atan2(b.z - a.z, b.x - a.x);
    Poly p;
    for (int k = 0; k <= 6; k++) { const float t = ang + 1.5707963f + 3.1415927f * k / 6; p.push_back({a.x + r * std::cos(t), a.z + r * std::sin(t)}); }
    for (int k = 0; k <= 6; k++) { const float t = ang - 1.5707963f + 3.1415927f * k / 6; p.push_back({b.x + r * std::cos(t), b.z + r * std::sin(t)}); }
    return p;
}

struct Stroke { V2 a, b, c; float r; bool arc, in; float len() const { return arc ? r * turn() : std::hypot(b.x - a.x, b.z - a.z); } float turn() const { const V2 p = {a.x - c.x, a.z - c.z}, q = {b.x - c.x, b.z - c.z}; return std::atan2(std::fabs(p.x * q.z - p.z * q.x), p.x * q.x + p.z * q.z); } }; // the inside is left of a -> b; an arc's middle, and if that is inside

inline Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline float smooth(float a, float b, float v) { // also from high to low
    const float t = std::clamp((v - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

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
inline Ramp icing(Rgb line, Rgb light, Rgb plain, float glow, float w = 1) {
    const Rgb thread = mix(mul(plain, 0.9f), light, glow), after = mix(mul(plain, 0.93f), mix(plain, light, 0.3f), glow);
    return {{{-0.032f * w, line}, {0.026f * w, line}, {0.044f * w, thread}, {0.082f * w, thread}, {0.115f * w, after}, {0.34f * w, plain}}, 6};
}

struct P { V2 q; float f, g; }; // a point of a small polygon: how far inside the layer being painted, how much its border faces the light
template <class F> void clip(std::vector<P>& a, F side) {
    static thread_local std::vector<P> room;
    std::vector<P>& o = emptied(room);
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
        static thread_local std::vector<P> b;
        b = a;
        if (lo < s0) clip(b, [&](const P& q) { return q.f - s0; });
        if (hi > s1) clip(b, [&](const P& q) { return s1 - q.f; });
        if (b.size() < 3) continue;
        static thread_local Poly room;
        static thread_local std::vector<Rgb> colours;
        Poly& o = emptied(room);
        std::vector<Rgb>& c = emptied(colours);
        for (const P& q : b) { o.push_back(q.q); c.push_back(mul(ramp(q), light(q.q))); }
        p.put(o, c);
    }
}

inline u32 dice(int x, int z) { u32 h = (u32)x * 374761393u + (u32)z * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

} // namespace hdp

// hd_land.cpp: the ground of any map, worked out from what the game has loaded
bool hd_land_ready(u32 tiles, u32 vertices);
enum { HD_GREEN, HD_WOODS, HD_SNOW, HD_DESERT, HD_JUNGLE, HD_TEMPLE, HD_SPACE, HD_WORLDS, HD_VIRTUAL = HD_WORLDS };
int hd_land_world(u32 tiles);          // which of these the map loaded is, by its ground's colours; -1: none
bool hd_land_virtual();                 // it is one of the two virtual maps
bool hd_land_has(int tile);             // false: a pad, which keeps its picture
HdPiece* hd_land_piece(int tile, int out); // the triangle without corner `out`; null: no map
void hd_land_paint(int tile, int out);
void hd_land_forget(int x, int z);      // the shades around there have changed
// hd_ground.cpp: the shade of the trees that stand
float hd_tree_shade(float x, float z);
bool hd_tree_near(int x, int z);
void hd_trees_anew(); // the map is another one: forgets the trees of the last and finds its own
// hd_neon.cpp: the virtual maps
bool hd_neon_pad(int x, int z); // one of its pads, which stays the game's
bool hd_neon_read(u32 tiles, u32 vertices, int side = 64); // of a map that many squares wide; false: this is not one
void hd_neon_paint(int x, int z, int out, HdPiece& piece);
