// hd_emblem.h - trial of the HD look (TB_HD): the emblems on the game's ground pictures, each drawn by hand: faces, numbers,
// lamps, buttons, carved signs. hd_emblem.inc tells which picture shows which. Where a picture comes in several colours or
// is animated by them, they are read from the picture itself. Included by hd_land.cpp alone.
#pragma once
#include "hd_paint.h"
#include <array>

namespace hdp {

enum EmblemKind : u8 { E_SKULL, E_STONE_FACE, E_STONE_GRIN, E_STONE_MOUTH, E_PIG, E_COW, E_DOG, E_PENGUIN, E_GOLD_FACE, E_BUTTON, E_LAMP, E_LAMP_CORNER, E_FAN, E_RADAR,
    E_BIRD, E_HEAD, E_BOAT, E_CRAB, E_PIPES, E_BARREL, E_NUMBER, E_RIVETS, E_RING, E_ALIEN, E_ARROW, E_ROAD_ARROW, E_BIKE_BACK, E_BIKE_FRONT,
    E_RAIL, E_RAIL_END, E_RAIL_CORNER, E_RAIL_SLANT, E_SLANT_PIPES, E_SLANT_BARREL, E_KERB, E_KERB_CORNER, E_KERB_SLANT, E_KERB_TWICE, E_METAL_HALF, E_STEPS, E_STONE_STEPS, E_FRAME, // from E_RAIL on, with pipes to alien: a station's decks and walls
    E_STONES, E_COPING, E_OCTAGON, E_CLAY, E_CLAY_FLOOR, E_PAD_RING, E_PAD_H, E_HOUSE, E_GOLD, E_COUNTRY, E_SNOW_BRIDGE }; // masonry and a bridge, in hd_wall.h
struct Emblem { u64 hash; EmblemKind what; int frame; char kind; }; // frame: of an animation, or which one; kind: as in hd_cells.inc
inline bool built(EmblemKind k) { return k <= E_GOLD_FACE || (k >= E_PIPES && k <= E_RIVETS) || k == E_ALIEN || k >= E_RAIL; } // walls, a station's decks, stairs
inline bool covers(EmblemKind k) { return (k >= E_BUTTON && k <= E_CRAB) || k == E_RING || k == E_ARROW || built(k); } // its whole square
inline int half_ground(const Emblem& e) { // but at these corners of its picture (bit 0 the first) is what the ground there is; 0: nowhere
    const int f = e.frame;
    switch (e.what) {
    case E_SLANT_PIPES: case E_SLANT_BARREL: case E_METAL_HALF: return 14;
    case E_STONES: return f == 1 || f == 2 ? 13 : f == 3 ? 2 : 0;
    case E_COPING: return f == 0 ? 3 : f == 1 ? 2 : f == 2 ? 11 : 9;
    case E_CLAY: return f & 1 ? 14 : 0;
    case E_HOUSE: return f == 1 ? 14 : f == 4 ? 3 : 0;
    case E_GOLD: return f == 1 ? 13 : 0;
    case E_COUNTRY: return f == 2 ? 7 : f == 3 ? 11 : 3;
    case E_SNOW_BRIDGE: return f == 4 ? 11 : f == 5 ? 13 : 0;
    default: return 0;
    }
}
inline int ground_corner(const Emblem& e) { const int m = half_ground(e); return m == 14 ? 3 : m == 13 ? 2 : m == 11 || m == 2 ? 1 : 0; } // the one that is nothing else
inline bool slants(const Emblem& e) { // its two halves may fall apart
    const int m = half_ground(e);
    return m == 14 || m == 13 || m == 11 || (e.what == E_SNOW_BRIDGE && e.frame > 1) || e.what == E_RAIL_CORNER || e.what == E_RAIL_SLANT || (e.what == E_STONES && (e.frame == 3 || e.frame == 4)) || (e.what == E_CLAY_FLOOR && e.frame & 1) || (e.what == E_PAD_RING && e.frame == 2) || (e.what == E_HOUSE && e.frame == 2);
}
const Rgb DECK = {240, 244, 251}, METAL = {198, 206, 224}; // a station's white floor, and its metal
struct Picture { u8 t[64][64]; Rgb pal[16]; Rgb at(int u, int v) const { return richer(pal[t[v][u]], 1.1f, 0); }
    Rgb most(int v) const { int n[16] = {}; for (; v < 64; v++) for (u8 i : t[v]) n[i & 15] += pal[i].r + pal[i].g + pal[i].b > 30; return richer(pal[std::max_element(n, n + 16) - n], 1.1f, 0); } }; // what there is most of from row v down, but for the black of an opening

inline float turn_of(V2 a, V2 b, V2 c) { return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x); }
inline std::vector<std::array<V2, 3>> faces_of(Poly p) { // a polygon without holes, in triangles
    std::vector<std::array<V2, 3>> out;
    float area = 0;
    for (size_t i = 0; i < p.size(); i++) area += p[i].x * p[(i + 1) % p.size()].z - p[(i + 1) % p.size()].x * p[i].z;
    if (area < 0) std::reverse(p.begin(), p.end());
    while (p.size() > 3) {
        size_t ear = p.size();
        float best = -1;
        for (size_t i = 0; i < p.size(); i++) { // the ear with the widest smallest side
            const V2 a = p[(i + p.size() - 1) % p.size()], b = p[i], c = p[(i + 1) % p.size()];
            const float t = turn_of(a, b, c);
            if (t < 0) continue;
            bool free = true;
            for (const V2& q : p) if (free && !((q.x == a.x && q.z == a.z) || (q.x == b.x && q.z == b.z) || (q.x == c.x && q.z == c.z))) free = !(turn_of(a, b, q) >= 0 && turn_of(b, c, q) >= 0 && turn_of(c, a, q) >= 0);
            if (!free) continue;
            const float s = t / std::max(1e-6f, std::max({std::hypot(a.x - b.x, a.z - b.z), std::hypot(b.x - c.x, b.z - c.z), std::hypot(c.x - a.x, c.z - a.z)}));
            if (s > best) { best = s; ear = i; }
        }
        if (ear == p.size()) break;
        out.push_back({p[(ear + p.size() - 1) % p.size()], p[ear], p[(ear + 1) % p.size()]});
        p.erase(p.begin() + (long)ear);
    }
    if (p.size() == 3) out.push_back({p[0], p[1], p[2]});
    return out;
}
inline Poly soft(const Poly& p, float r) { // its corners as arcs of a circle
    Poly o;
    for (size_t i = 0; i < p.size(); i++) {
        const V2 a = p[(i + p.size() - 1) % p.size()], b = p[i], c = p[(i + 1) % p.size()];
        const float l = std::hypot(a.x - b.x, a.z - b.z), m = std::hypot(c.x - b.x, c.z - b.z);
        const V2 u = {(a.x - b.x) / l, (a.z - b.z) / l}, w = {(c.x - b.x) / m, (c.z - b.z) / m};
        const float half = std::acos(std::clamp(u.x * w.x + u.z * w.z, -1.f, 1.f)) / 2;
        const float cut = std::min({r / std::tan(half), l / 2, m / 2}), k = cut * std::tan(half), far = std::hypot(cut, k);
        if (half > 1.5f || cut < 0.05f) { o.push_back(b); continue; }
        const V2 mid = {u.x + w.x, u.z + w.z};
        const float n = std::hypot(mid.x, mid.z);
        const V2 e = {b.x + mid.x / n * far, b.z + mid.z / n * far};
        const float from = std::atan2(b.z + u.z * cut - e.z, b.x + u.x * cut - e.x);
        float by = std::atan2(b.z + w.z * cut - e.z, b.x + w.x * cut - e.x) - from;
        if (by > 3.1415927f) by -= 6.2831853f; else if (by < -3.1415927f) by += 6.2831853f;
        for (int s = 0; s <= 5; s++) o.push_back({e.x + k * std::cos(from + by * s / 5), e.z + k * std::sin(from + by * s / 5)});
    }
    return o;
}

struct Tone { Rgb a, b; V2 from, to; // one colour, or from one to the other along a line
    Tone(Rgb c) : a(c), b(c), from{0, 0}, to{0, 0} {}
    Tone(Rgb c, Rgb d, V2 f, V2 t) : a(c), b(d), from(f), to(t) {}
    Rgb of(V2 q) const { const V2 d = {to.x - from.x, to.z - from.z}; const float l = d.x * d.x + d.z * d.z; return l > 0 ? mix(a, b, std::clamp(((q.x - from.x) * d.x + (q.z - from.z) * d.z) / l, 0.f, 1.f)) : a; } };

// draws in the picture's 64 x 64, down and to the right; `turn` and `by` move what is drawn next, `within` keeps only what is inside it
template <class L> struct Pen {
    Painter& p;
    V2 o, ux, uz;
    L light;
    float turn = 0;
    V2 about = {32, 32}, by = {0, 0};
    Poly within = {{0, 0}, {64, 0}, {64, 64}, {0, 64}};

    V2 at(V2 q) const { const float c = std::cos(turn), s = std::sin(turn), x = q.x - about.x, z = q.z - about.z; return {about.x + x * c - z * s + by.x, about.z + x * s + z * c + by.z}; }
    void convex(Poly q, const Tone& c) {
        Tone t = c;
        t.from = at(c.from); t.to = at(c.to);
        for (V2& e : q) e = at(e);
        float area = 0;
        for (size_t i = 0; i < q.size(); i++) area += q[i].x * q[(i + 1) % q.size()].z - q[(i + 1) % q.size()].x * q[i].z;
        if (area < 0) std::reverse(q.begin(), q.end());
        for (size_t i = 0; i < within.size() && q.size() > 2; i++) cut_half(q, within[i], within[(i + 1) % within.size()]);
        if (q.size() < 3) return;
        auto to = [&](V2 e) { return V2{o.x + (ux.x * e.x + uz.x * e.z) / 64, o.z + (ux.z * e.x + uz.z * e.z) / 64}; };
        std::vector<V2> flat = q;
        for (V2& e : q) e = to(e);
        const float d = (ux.x * uz.z - ux.z * uz.x) / 4096; // back into the picture
        p.add(q, [&](V2 e) { const V2 r = {e.x - o.x, e.z - o.z}; return mul(t.of({(r.x * uz.z - r.z * uz.x) / 64 / d, (r.z * ux.x - r.x * ux.z) / 64 / d}), light(e)); });
    }
    void poly(const Poly& q, const Tone& c) {
        int left = 0, right = 0;
        for (size_t i = 0; i < q.size(); i++) { const float t = turn_of(q[i], q[(i + 1) % q.size()], q[(i + 2) % q.size()]); left += t > 1e-4f; right += t < -1e-4f; }
        if (!left || !right) return convex(q, c);
        for (const auto& f : faces_of(q)) convex({f[0], f[1], f[2]}, c);
    }
    void box(float x0, float z0, float x1, float z1, float r, const Tone& c) { const Poly q = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}; convex(r > 0 ? soft(q, r) : q, c); }
    void oval(float x, float z, float a, float b, const Tone& c, float lean = 0) {
        Poly q;
        const float cl = std::cos(lean), sl = std::sin(lean);
        for (int k = 0; k < 32; k++) { const float e = k * 0.19634954f, i = a * std::cos(e), j = b * std::sin(e); q.push_back({x + i * cl - j * sl, z + i * sl + j * cl}); }
        convex(q, c);
    }
    void disc(float x, float z, float r, const Tone& c) { oval(x, z, r, r, c); }
    void ring(float x, float z, float r0, float r1, const Tone& c, float from = 0, float to = 360, float flat = 1) { // in degrees, clockwise from the right
        const int n = std::max(4, (int)std::ceil((to - from) / 11.25f));
        for (int k = 0; k < n; k++) {
            const float e = (from + (to - from) * k / n) * 0.0174533f, f = (from + (to - from) * (k + 1) / n) * 0.0174533f;
            convex({{x + r0 * std::cos(e), z + flat * r0 * std::sin(e)}, {x + r1 * std::cos(e), z + flat * r1 * std::sin(e)}, {x + r1 * std::cos(f), z + flat * r1 * std::sin(f)}, {x + r0 * std::cos(f), z + flat * r0 * std::sin(f)}}, c);
        }
    }
    void line(V2 a, V2 b, float w, const Tone& c) { convex(capsule(a, b, w / 2), c); }
    void path(const Poly& q, float w, const Tone& c) { for (size_t i = 1; i < q.size(); i++) line(q[i - 1], q[i], w, c); }
    void moon(float x0, float z0, float x1, float up, float down, const Tone& c) { // between two arcs through its ends, x1 its middle, deepest there
        const float d = x1 - x0, r = (d * d + up * up) / (2 * up), s = (d * d + down * down) / (2 * down);
        auto z = [&](float x, float k, float deep) { return z0 + deep - k + std::sqrt(std::max(0.f, k * k - (x - x1) * (x - x1))); };
        for (int k = 0; k < 24; k++) { const float a = x0 + d * k / 12, b = x0 + d * (k + 1) / 12; convex({{a, z(a, r, up)}, {b, z(b, r, up)}, {b, z(b, s, down)}, {a, z(a, s, down)}}, c); }
    }
};

} // namespace hdp
#include "hd_wall.h"
namespace hdp {

template <class L> void emblem(Painter& painter, const Emblem& e, const Picture& pic, Rgb stone, const V2 (&v)[4], L light, int fine = 1) { // stone: the wall it is on, or the ground beside it; v: the picture's corners; fine: how many pieces across a white floor its shade needs
    Pen<L> d{painter, v[0], {v[1].x - v[0].x, v[1].z - v[0].z}, {v[2].x - v[0].x, v[2].z - v[0].z}, light};
    const Rgb white = {250, 248, 240}, black = {40, 34, 38}, brown = {62, 38, 18};
    auto lighter = [&](Rgb c, float k) { return mix(c, {255, 252, 236}, k); };
    auto mirror = [](Poly q) { for (V2& a : q) a.x = 64 - a.x; return q; };
    auto moved = [](Poly q, float x, float z) { for (V2& a : q) { a.x += x; a.z += z; } return q; };
    auto lamp = [&](float x, float z, float k, int u, int w) { // rings of light, their colours along the picture's row w from u to the right
        d.disc(x, z, 25 * k, black);
        static const float R[] = {24.2f, 19.3f, 14.3f, 9.3f, 4.6f}, W[] = {3.7f, 3.7f, 3.7f, 3.5f, 4.6f};
        for (int i = 0; i < 5; i++) {
            Rgb c = {};
            float most = -1;
            for (float r = R[i] - W[i] + 0.6f; r < R[i]; r += 0.6f) if (const int a = u + (int)std::lround(r * k); a < 64) { const Rgb q = pic.at(a, w); if (q.r + q.g > most) { most = q.r + q.g; c = q; } }
            d.disc(x, z, R[i] * k, mul(c, 0.94f)); // each disc covers the middle of the one before
            if (i == 4) { d.disc(x, z, 2.9f * k, lighter(c, 0.35f)); break; }
            d.disc(x, z, (R[i] - W[i] * 0.22f) * k, lighter(c, 0.26f));
            d.disc(x, z, (R[i] - W[i] * 0.68f) * k, mul(c, 0.94f));
            d.disc(x, z, (R[i] - W[i]) * k, black);
        }
    };
    auto well = [&](Rgb rim) { // a round hole in a square plate, with a screw in each corner
        d.box(0, 0, 64, 64, 0, Rgb{52, 52, 58});
        d.box(1.6f, 1.6f, 62.4f, 62.4f, 3.5f, Tone(Rgb{178, 178, 186}, Rgb{104, 104, 114}, {0, 0}, {0, 64}));
        d.box(3, 3.4f, 61, 61, 3, Tone(Rgb{134, 134, 142}, Rgb{112, 112, 122}, {0, 0}, {0, 64}));
        for (int k = 0; k < 4; k++) { const float x = k & 1 ? 56.6f : 7.4f, z = k & 2 ? 56.6f : 7.4f; d.disc(x, z, 2.7f, Rgb{70, 70, 78}); d.disc(x, z, 2.1f, Rgb{196, 198, 206}); d.line({x - 1.3f, z + 1.3f}, {x + 1.3f, z - 1.3f}, 0.7f, Rgb{84, 84, 92}); }
        d.disc(32, 32, 30.6f, Rgb{66, 66, 74});
        d.disc(32, 32, 29.6f, Tone(lighter(rim, 0.55f), mul(rim, 0.72f), {20, 4}, {44, 60}));
        d.disc(32, 32, 27, Tone(mul(rim, 0.62f), lighter(rim, 0.3f), {20, 4}, {44, 60}));
        d.disc(32, 32, 25.6f, Rgb{34, 34, 40});
    };
    auto tube = [&](float x, float w, float z0, float z1) { // standing, round
        const Rgb edge = {62, 78, 90}, mid = {164, 180, 194}, shine = {250, 252, 255};
        d.box(x - w - 0.8f, z0, x + w + 0.8f, z1, 0, Rgb{46, 48, 66});
        d.box(x - w, z0, x - w * 0.55f, z1, 0, Tone(edge, mid, {x - w, 0}, {x - w * 0.55f, 0}));
        d.box(x - w * 0.55f, z0, x - w * 0.2f, z1, 0, Tone(mid, shine, {x - w * 0.55f, 0}, {x - w * 0.2f, 0}));
        d.box(x - w * 0.2f, z0, x + w * 0.1f, z1, 0, shine);
        d.box(x + w * 0.1f, z0, x + w * 0.5f, z1, 0, Tone(shine, mid, {x + w * 0.1f, 0}, {x + w * 0.5f, 0}));
        d.box(x + w * 0.5f, z0, x + w, z1, 0, Tone(mid, edge, {x + w * 0.5f, 0}, {x + w, 0}));
    };
    auto slab = [&](float x0, float z0, float x1, float z1) { // a cut stone in the wall
        d.box(x0 - 1.5f, z0 - 1.5f, x1 + 1.5f, z1 + 1.5f, 3.4f, mul(stone, 0.34f));
        d.box(x0, z0, x1, z1, 2.6f, lighter(stone, 0.62f));
        d.box(x0 + 1.2f, z0 + 1.4f, x1, z1, 2.4f, mul(stone, 0.7f));
        d.box(x0 + 1.2f, z0 + 1.4f, x1 - 1.3f, z1 - 1.4f, 2.2f, Tone(lighter(stone, 0.24f), mul(stone, 0.92f), {0, z0}, {0, z1}));
    };
    auto teeth = [&](float x0, float x1, int n, float z0, float z1) {
        const float w = (x1 - x0) / (float)n;
        for (int i = 0; i < n; i++) {
            const float a = x0 + w * (float)i + 0.35f, b = a + w - 0.7f;
            d.box(a, z0, b, z1, 1.2f, Rgb{190, 172, 146});
            d.box(a, z0, b - 0.8f, z1 - 1, 1, Rgb{255, 250, 232});
        }
    };
    auto carve = [&](auto shape) { // cut into the stone: lit below, dark above
        const Rgb ground = {240, 216, 136};
        d.by = {0.75f, 0.85f}; shape(Tone(lighter(ground, 0.75f)));
        d.by = {-0.35f, -0.4f}; shape(Tone(Rgb{104, 96, 56}));
        d.by = {0.2f, 0.3f}; shape(Tone(Rgb{158, 148, 96}));
        d.by = {0, 0};
    };
    auto plate = [&](int shine) { // the stone of a carved sign: in a frame, or on four tiles of glass that glint
        const Rgb sand = {240, 216, 136};
        if (shine < 0) {
            const Rgb rim = pic.at(32, 5);
            d.box(0, 0, 64, 64, 0, Rgb{64, 72, 40});
            d.box(1, 1, 63, 63, 3, Rgb{104, 148, 100});
            d.box(2.2f, 2.2f, 61.8f, 61.8f, 3, lighter(rim, 0.75f));
            d.box(4, 4.4f, 61.8f, 61.8f, 2.6f, mul(rim, 0.8f));
            d.box(4, 4.4f, 60, 60, 2.4f, Tone(lighter(rim, 0.15f), mul(rim, 0.95f), {0, 4}, {0, 60}));
            d.box(8.6f, 8.8f, 55.4f, 55.4f, 2.4f, lighter(rim, 0.7f));
            d.box(8.6f, 8.8f, 54.2f, 54, 2.2f, Rgb{98, 138, 100});
            d.box(10.4f, 10.4f, 53.6f, 53.6f, 1.8f, Rgb{66, 74, 44});
            d.box(14, 12.6f, 50.4f, 50, 1, lighter(sand, 0.7f));
            d.box(14, 14.4f, 50.4f, 50, 1, Tone(sand, mul(sand, 0.93f), {0, 14}, {0, 50}));
        } else {
            d.box(0, 0, 64, 64, 0, Rgb{0, 74, 42});
            const Poly all = d.within;
            for (int k = 0; k < 4; k++) {
                const float x = k & 1 ? 33.2f : 2.2f, z = k & 2 ? 33.2f : 2.2f;
                const Rgb glass = {104, 184, 184};
                d.box(x, z, x + 28.6f, z + 28.6f, 3, mul(glass, 0.72f));
                d.within = soft({{x + 0.9f, z + 0.9f}, {x + 27.7f, z + 0.9f}, {x + 27.7f, z + 27.7f}, {x + 0.9f, z + 27.7f}}, 2.6f);
                d.box(x, z, x + 28.6f, z + 28.6f, 0, Tone(lighter(glass, 0.2f), mul(glass, 0.86f), {x, z}, {x + 28, z + 28}));
                for (int i = 0; i < 2; i++) { // panes of light, further along in every picture
                    const float at = x + 28.6f * std::fmod(0.18f + 0.31f * (float)k + 0.5f * (float)shine, 1.f) + (i ? 8.f : 0.f), w = i ? 1.6f : 4.6f;
                    for (float s : {0.f, 38.f, -38.f}) d.convex({{at + s - 14, z}, {at + s - 14 + w, z}, {at + s + 14.6f + w, z + 28.6f}, {at + s + 14.6f, z + 28.6f}}, lighter(glass, i ? 0.5f : 0.78f));
                }
                d.within = all;
            }
            d.poly(soft({{15, 12}, {49, 12}, {52, 15}, {52, 49}, {49, 52}, {15, 52}, {12, 49}, {12, 15}}, 1), Rgb{88, 84, 20});
            d.box(13.2f, 13.2f, 50.8f, 50.8f, 3.2f, Tone(Rgb{178, 158, 98}, Rgb{136, 128, 70}, {13, 0}, {51, 0}));
            d.box(15.4f, 13.4f, 48.4f, 48.4f, 2.6f, lighter(sand, 0.75f));
            d.box(15.4f, 14.9f, 48.4f, 48.4f, 2.6f, Tone(sand, mul(sand, 0.93f), {0, 15}, {0, 48}));
        }
    };
    auto digit = [&](int n, float x, Rgb c, Rgb ground) { // 14.5 high from 40.6, broad
        const float a = 40.6f, b = 55.1f, m = (a + b) / 2;
        switch (n) {
        case 0: d.oval(x, m, 11.2f, 7.25f, c); d.oval(x, m, 4.6f, 3.4f, ground); break;
        case 1: d.poly({{x - 5.5f, a}, {x + 5, a}, {x + 5, b}, {x - 3, b}, {x - 3, a + 5}, {x - 5.5f, a + 5}}, c); break;
        case 3: d.path({{x - 8, a + 2}, {x + 3.8f, a + 2}}, 4, c); d.path({{x - 5, m}, {x + 4, m}}, 3.8f, c); d.path({{x - 8, b - 2}, {x + 3.8f, b - 2}}, 4, c);
            d.oval(x + 4.2f, m - 3.3f, 5.6f, 3.95f, c); d.oval(x + 4.2f, m + 3.3f, 5.6f, 3.95f, c); break;
        case 5: d.poly({{x - 9, a}, {x + 8.5f, a}, {x + 8.5f, a + 3.9f}, {x - 2.6f, a + 3.9f}, {x - 2.6f, a + 5}, {x + 2, a + 5}, {x + 2, a + 9.2f}, {x - 9, a + 9.2f}}, c);
            d.ring(x + 1.5f, b - 4.95f, 1.5f, 4.95f, c, -90, 90); d.ring(x + 1.5f, b - 4.95f, 1.5f, 8.2f, c, -76, 76, 0.61f); d.poly({{x - 9, b - 3.4f}, {x + 2, b - 3.4f}, {x + 2, b}, {x - 9, b}}, c); break;
        default: d.oval(x, b - 5.1f, 10.6f, 5.1f, c); d.poly(soft({{x - 3.5f, a}, {x + 3.6f, a}, {x + 1.6f, a + 5}, {x - 4, a + 10}, {x - 10.4f, a + 9}}, 1), c); d.oval(x, b - 5.1f, 3.4f, 1.9f, ground);
        }
    };
    auto muzzle = [&](Rgb face, Rgb top, Rgb patch, Rgb line) { // the left half of an animal's face on its plate; the next square has the other
        masonry(d, E_HOUSE, 0, pic, stone);
        d.box(0, 15.4f, 70, 64, 0, brown);
        d.box(1.2f, 16.6f, 70, 62.8f, 1.5f, Rgb{128, 120, 118});
        d.box(1.2f, 16.6f, 70, 61.2f, 1.5f, Rgb{252, 252, 250});
        d.box(2.8f, 18.4f, 70, 61.2f, 1, Tone(Rgb{212, 212, 214}, Rgb{190, 190, 194}, {0, 18}, {0, 61}));
        auto oval = [&](float r) { // its end is half a circle; the picture's own edge ends the straight part
            Poly q;
            for (int k = 0; k <= 16; k++) { const float a = (90 + 11.25f * (float)k) * 0.0174533f; q.push_back({36.4f + r * std::cos(a), 39.4f + r * std::sin(a)}); }
            q.push_back({70, 39.4f - r}); q.push_back({70, 39.4f + r});
            return q;
        };
        d.convex(moved(oval(18.4f), -0.5f, 1.5f), white);
        d.convex(oval(18.4f), line);
        const Poly all = d.within;
        d.within = oval(17);
        d.box(0, 0, 70, 64, 0, top);
        d.convex(moved(oval(17), 0.6f, 3.4f), face); // its brow is darker
        d.box(0, 37.6f, 70, 60, 0, patch);
        d.oval(66, 34, 38.6f, 25.4f, face);
        d.within = all;
    };
    auto pie = [&](float x, float z, float a, float b) { // an eye as in old cartoons, a slice cut out
        d.oval(x, z, a, b, brown);
        d.convex({{x + 1, z + 0.6f}, {x - a * 1.02f, z + 0.6f}, {x - a * 0.92f, z - b * 0.42f}, {x - a * 0.55f, z - b * 0.86f}}, white);
    };

    // A station's walls and floors are strips side by side that run on from square to square: drawn level, and laid over a slant by moving the pen.
    const Rgb ink = {50, 52, 72}, steel = mul(METAL, 0.8f), bright = {255, 255, 255};
    const Pen<L> square = d;
    auto lay = [&](V2 c, V2 a, V2 b) { // where the strips' 0, 0 lies in the picture, and which way they run and follow each other
        auto go = [&](V2 q) { return V2{square.ux.x * q.x + square.uz.x * q.z, square.ux.z * q.x + square.uz.z * q.z}; };
        const V2 m = go(c);
        d.o = {square.o.x + m.x / 64, square.o.z + m.z / 64}; d.ux = go(a); d.uz = go(b);
        d.within = {{-64, -64}, {128, -64}, {128, 128}, {-64, 128}};
    };
    const float K = 0.70710678f;
    auto slant = [&](bool far) { const float m = far ? 32 : 0; lay({m - 32 * K, m + 32 * K}, {K, -K}, {0.5f, 0.5f}); }; // from the picture's first corner, or from the diagonal on
    auto strip = [&](float z0, float z1, const Tone& c, float x0 = -64, float x1 = 128) { d.box(x0, z0, x1, z1, 0, c); };
    auto fade = [](float z0, float z1, Rgb a, Rgb b) { return Tone(a, b, {0, z0}, {0, z1}); };
    auto deck = [&] { const float w = 64.f / (float)fine; for (int k = 0; k < fine * fine; k++) { const float x = (float)(k % fine) * w, z = (float)(k / fine) * w; d.box(x, z, x + w, z + w, 0, DECK); } };
    auto tubes = [&](Rgb c, float x0 = -64, float x1 = 128) { // the coloured pipe along a wall
        strip(8, 25.6f, ink, x0, x1);
        strip(9.2f, 11.4f, fade(9.2f, 11.4f, mul(c, 0.62f), c), x0, x1);
        strip(11.4f, 14.2f, lighter(c, 0.62f), x0, x1);
        strip(14.2f, 18, fade(14.2f, 18, lighter(c, 0.16f), c), x0, x1);
        strip(18, 24.4f, fade(18, 24.4f, c, mul(c, 0.62f)), x0, x1);
    };
    auto panel = [&](float x0, float z0, float x1, float z1, float r = 2.6f) { // a rounded sheet of metal on the dark
        d.box(x0, z0, x1, z1, r, steel);
        d.box(x0, z0, x1, z1 - 1.4f, r, bright);
        d.box(x0, z0 + 1.9f, x1, z1 - 1.4f, r, fade(z0 + 2, z1 - 1, lighter(METAL, 0.25f), mul(METAL, 0.94f)));
    };
    auto ledge = [&] { strip(-1, 8.4f, fade(3, 8, METAL, mul(METAL, 0.86f))); strip(0.4f, 3, bright); };
    auto foot = [&] { strip(56.4f, 64, ink); strip(57.8f, 61.2f, fade(57.8f, 61.2f, bright, METAL)); };
    auto rail = [&](Rgb pipe) { // a wall from its ledge to its foot
        ledge(); tubes(pipe);
        strip(25.4f, 58, ink);
        panel(-70, 26.4f, 134, 39.6f, 0); panel(-70, 41.8f, 134, 55.8f, 0);
        foot();
    };
    auto recess = [&] { // with a bay between its panels
        d.poly({{14.4f, 25}, {49.6f, 25}, {49.6f, 31.6f}, {58.6f, 40.6f}, {58.6f, 57}, {5.4f, 57}, {5.4f, 40.6f}, {14.4f, 31.6f}}, ink);
        d.poly({{17, 25.4f}, {47, 25.4f}, {47, 32.4f}, {56.2f, 41.6f}, {56.2f, 56.4f}, {7.8f, 56.4f}, {7.8f, 41.6f}, {17, 32.4f}}, fade(25, 57, Rgb{84, 100, 112}, Rgb{136, 154, 158}));
    };
    auto kerb = [&](float first, float every) { // between the white floor and the metal round it, its lights in a groove
        strip(29.2f, 64, METAL);
        strip(29.2f, 31.8f, Rgb{92, 100, 122});
        strip(31.8f, 39, fade(32, 39, mul(METAL, 0.9f), METAL));
        strip(39, 42.4f, bright);
        strip(43, 54.4f, Rgb{110, 122, 140});
        strip(44, 53.6f, ink);
        for (int k = -4; k < 9; k++) { const float x = first + every * (float)k; d.box(x - 2.7f, 45.2f, x + 2.7f, 52.4f, 1.2f, Rgb{128, 164, 142}); d.box(x - 2, 45.8f, x + 2, 48, 0.8f, Rgb{190, 220, 196}); }
        strip(55, 64, fade(55, 64, mul(METAL, 0.95f), METAL));
    };
    const bool white_beyond = std::min({pic.at(62, 62).r, pic.at(62, 62).g, pic.at(62, 62).b}) > 230;
    const float LIGHTS = 25.6f * K; // five of them between two corners of a slant's stairs

    switch (e.what) {
    case E_SKULL: {
        const Rgb gold = {222, 172, 40}, deep = {146, 98, 22}, bright = {255, 222, 60}, cream = {255, 248, 214};
        masonry(d, E_STONES, 7, pic, stone);
        stone = pic.at(10, 54);
        d.box(8.5f, 14.5f, 55.5f, 63.5f, 6, lighter(stone, 0.45f)); // its niche in the wall
        d.box(8.5f, 13.6f, 55.5f, 62.4f, 6, mul(stone, 0.4f));
        d.box(9.9f, 15, 54.1f, 61.6f, 5, Tone(Rgb{30, 24, 30}, Rgb{58, 48, 52}, {0, 15}, {0, 62}));
        for (int side = 0; side < 2; side++) { // teeth, from the jaw down
            static const float T[3][5] = {{15.4f, 21.2f, 48, 15.8f, 57}, {21, 26.8f, 50.4f, 21.8f, 60}, {26.6f, 31.7f, 51, 28.2f, 61.6f}};
            for (const auto& t : T) {
                const Poly q = {{t[0], t[2] - 5}, {t[1], t[2] - 5}, {t[1], t[2]}, {t[3], t[4]}, {t[0], t[2]}}, l = {{t[0] + 0.7f, t[2] - 5}, {(t[0] + t[1]) / 2, t[2] - 5}, {(t[0] + t[1]) / 2, t[2] + 1}, {t[3] + 0.2f, t[4] - 1.6f}, {t[0] + 0.7f, t[2]}};
                d.poly(side ? mirror(q) : q, Tone(gold, Rgb{250, 206, 70}, {0, t[2]}, {0, t[4]}));
                d.poly(side ? mirror(l) : l, cream);
            }
        }
        const Poly head = soft({{20, 16.6f}, {44, 16.6f}, {52.6f, 25}, {52.6f, 43}, {43, 52.4f}, {21, 52.4f}, {11.4f, 43}, {11.4f, 25}}, 9);
        auto inset = [&](float k, float z) { Poly q = head; for (V2& a : q) a = {32 + (a.x - 32) * k, 34.5f + (a.z - 34.5f) * k + z}; return q; };
        d.convex(inset(1.06f, 0.2f), black);
        d.convex(head, deep);
        d.convex(inset(0.97f, -0.7f), bright);
        d.convex(inset(0.94f, 0.1f), Tone(Rgb{238, 192, 58}, Rgb{196, 142, 32}, {0, 19}, {0, 52}));
        for (int side = 0; side < 2; side++) {
            auto draw = [&](Poly q, float r, const Tone& c) { d.poly(soft(side ? mirror(q) : q, r), c); };
            const float x = side ? 41 : 23;
            draw({{16.4f, 26.4f}, {19, 24}, {30.8f, 32.6f}, {30.6f, 37.6f}, {27, 42.6f}, {20, 42.6f}, {16, 38.4f}}, 3.4f, bright); // the socket's lit rim
            draw({{16.4f, 25.4f}, {19.2f, 23}, {30.8f, 31.6f}, {30, 36.8f}, {26.6f, 41.2f}, {20, 41.2f}, {16.4f, 37.6f}}, 3.4f, black);
            d.disc(x, 34, 5.2f, Rgb{150, 84, 16});
            d.disc(x, 34, 4.5f, Rgb{255, 206, 50});
            d.disc(x, 34, 3.3f, cream);
            draw({{15.6f, 25}, {18.4f, 21.8f}, {31.6f, 31}, {31, 34.4f}}, 0.6f, black); // the angry brow lies over the eye
            draw({{17.6f, 20.4f}, {24, 18.6f}, {32, 18.6f}, {32, 33.4f}, {31, 30.6f}}, 0.4f, Tone(Rgb{246, 202, 62}, Rgb{206, 152, 36}, {0, 19}, {0, 33}));
            draw({{17, 21.6f}, {17.8f, 20.2f}, {31.7f, 29.6f}, {31.5f, 31.4f}}, 0.3f, bright);
            draw({{30.9f, 40}, {30.9f, 47}, {25.4f, 47}, {26, 44.2f}}, 1.1f, black); // the nose
            draw({{25.4f, 47.6f}, {30.9f, 47.6f}, {30.9f, 48.6f}, {26, 48.6f}}, 0.3f, bright);
        }
        d.box(22.6f, 17.9f, 41.4f, 19.2f, 0.6f, cream);
        d.convex({{31.2f, 33}, {32.8f, 33}, {33.1f, 47.6f}, {30.9f, 47.6f}}, bright);
        break;
    }
    case E_STONE_FACE: case E_STONE_GRIN: case E_STONE_MOUTH: {
        masonry(d, E_STONES, 0, pic, stone);
        stone = pic.most(44);
        const bool grin = e.what == E_STONE_GRIN, mouth = e.what == E_STONE_MOUTH;
        const Rgb deep = mul(stone, 0.24f);
        const float foot = mouth ? 33.6f : 41.4f;
        slab(16, 14.5f, 48, foot);
        for (int side = 0; side < 2; side++) {
            auto draw = [&](Poly q, float r, const Tone& c) { d.poly(soft(side ? mirror(q) : q, r), c); };
            if (grin) { // eyes wide open
                draw({{20.4f, 17.6f}, {28.4f, 17.6f}, {28.4f, 27.4f}, {20.4f, 27.4f}}, 3, lighter(stone, 0.7f));
                draw({{20.4f, 16.8f}, {28.4f, 16.8f}, {28.4f, 26.4f}, {20.4f, 26.4f}}, 3, deep);
                draw({{22, 18.6f}, {26.8f, 18.6f}, {26.8f, 25}, {22, 25}}, 2, Rgb{226, 178, 0});
                draw({{22.6f, 19.2f}, {26.2f, 19.2f}, {26.2f, 23.6f}, {22.6f, 23.6f}}, 1.6f, Rgb{255, 232, 50});
            } else { // slanted under a heavy brow
                draw({{19, 18.4f}, {30, 23.4f}, {28, 28.4f}, {21.4f, 28.4f}}, 2, lighter(stone, 0.7f));
                draw({{18.8f, 17.4f}, {30.2f, 22.8f}, {28, 27.4f}, {21.2f, 27.4f}}, 2, deep);
                draw({{21, 20.4f}, {28, 23.8f}, {26.6f, 26.4f}, {22.6f, 26.4f}}, 1.2f, Rgb{226, 178, 0});
                draw({{21.8f, 21.4f}, {26.9f, 23.9f}, {25.8f, 25.4f}, {22.8f, 25.4f}}, 0.8f, Rgb{255, 232, 50});
                draw({{18, 15.8f}, {20.4f, 15.8f}, {31, 20.8f}, {30.4f, 22.6f}}, 0.4f, lighter(stone, 0.6f));
            }
            d.disc(side ? 41 - (grin ? 2.f : 1.6f) : 23 + (grin ? 0.6f : 1.4f), grin ? 21 : 23.9f, grin ? 1.1f : 0.9f, white);
            draw({{30.8f, 26.6f}, {30.8f, 29}, {28.8f, 29}}, 0.4f, deep); // nostrils
        }
        if (mouth) { // open down to the water that comes out of it
            d.poly({{17, 30.4f}, {47, 30.4f}, {48.6f, 38}, {48.6f, 55}, {51.6f, 64}, {11, 64}, {17, 54}}, mul(stone, 0.34f));
            d.poly({{18.6f, 32}, {45.4f, 32}, {47, 39}, {47, 55.4f}, {50, 64}, {13, 64}, {18.6f, 54.6f}}, Rgb{12, 10, 12});
            teeth(19.6f, 44.4f, 4, 31.4f, 39);
            break;
        }
        if (grin) {
            d.by = {0, 1}; d.poly(soft({{18.6f, 30.4f}, {45.4f, 30.4f}, {45.4f, 34}, {41, 39.4f}, {23, 39.4f}, {18.6f, 34}}, 2), lighter(stone, 0.7f)); d.by = {0, 0};
            d.poly(soft({{18.6f, 30.4f}, {45.4f, 30.4f}, {45.4f, 34}, {41, 39.4f}, {23, 39.4f}, {18.6f, 34}}, 2), deep);
            teeth(21, 43, 4, 30.9f, 35.4f);
        } else {
            const Poly q = {{23, 30.2f}, {41, 30.2f}, {45.6f, 34.4f}, {45.6f, 39.2f}, {18.4f, 39.2f}, {18.4f, 34.4f}};
            d.poly(soft(moved(q, 0, 1), 2), lighter(stone, 0.7f));
            d.poly(soft(q, 2), deep);
            teeth(21, 43, 4, 33.6f, 38.6f);
        }
        break;
    }
    case E_PIG:
        muzzle({250, 150, 150}, {248, 104, 108}, white, brown);
        pie(41.6f, 34.4f, 5.4f, 6);
        d.oval(64, 44.4f, 14.6f, 8.2f, Rgb{248, 104, 108});
        d.oval(64, 43, 14.6f, 7.8f, brown);
        d.oval(64, 43, 13.2f, 6.5f, Tone(Rgb{255, 172, 170}, Rgb{246, 128, 130}, {0, 36}, {0, 50}));
        d.oval(57.4f, 43.2f, 4.2f, 3.4f, brown);
        break;
    case E_COW:
        muzzle(white, {232, 230, 226}, {92, 56, 26}, brown);
        d.oval(42, 36.4f, 4.6f, 5.6f, brown);
        d.disc(40.4f, 34, 1.7f, white);
        d.line({37.4f, 28.4f}, {47.6f, 27.4f}, 2, brown);
        d.oval(64, 43.6f, 13.4f, 7.8f, brown);
        d.oval(61, 39.8f, 5.6f, 1.7f, Rgb{150, 110, 76});
        break;
    case E_DOG:
        muzzle({252, 226, 40}, {240, 186, 24}, {84, 50, 22}, brown);
        d.line({46, 36.4f}, {64, 36.4f}, 1.8f, Rgb{204, 116, 0});
        pie(41.6f, 34.4f, 5.4f, 6.4f);
        d.oval(64, 43.6f, 13.4f, 7.2f, brown);
        d.oval(61, 40, 5.6f, 1.6f, Rgb{150, 110, 76});
        break;
    case E_PENGUIN:
        muzzle({74, 46, 24}, {88, 58, 34}, {62, 38, 18}, brown);
        d.oval(41.6f, 33.8f, 7.6f, 8.2f, white);
        pie(41.6f, 33.8f, 5.4f, 6);
        d.poly({{49.6f, 39.4f}, {64, 31.4f}, {70, 34.7f}, {70, 49.8f}, {64, 54.2f}}, Rgb{196, 108, 0});
        d.poly({{52, 39.5f}, {64, 32.9f}, {64, 40.6f}}, Rgb{255, 236, 70});
        d.poly({{52, 39.7f}, {64, 40.6f}, {64, 52.2f}}, Rgb{246, 200, 24});
        d.poly({{61.6f, 34.4f}, {64, 33}, {64, 52}, {61.6f, 49.4f}}, Rgb{255, 250, 214});
        break;
    case E_GOLD_FACE: {
        const Rgb gold = {222, 176, 34}, bright = {255, 236, 60}, deep = {112, 70, 16};
        masonry(d, E_GOLD, 3, pic, stone);
        d.box(3.4f, 11.6f, 90, 57.6f, 9, bright); // its niche
        d.box(3.4f, 10.4f, 90, 56.4f, 9, deep);
        const Poly all = d.within;
        d.within = soft({{5, 12.6f}, {90, 12.6f}, {90, 55}, {5, 55}}, 8);
        d.box(5, 12, 32, 56, 0, Tone(gold, Rgb{246, 214, 40}, {5, 0}, {32, 0}));
        d.box(32, 12, 64, 56, 0, Tone(Rgb{246, 214, 40}, Rgb{255, 246, 184}, {32, 0}, {64, 0}));
        d.within = all;
        d.oval(21.4f, 27.6f, 12.4f, 10.4f, Rgb{255, 248, 190});
        d.oval(21.4f, 26.2f, 12.4f, 10.4f, deep);
        d.oval(21.4f, 26.4f, 10.8f, 8.8f, Tone(Rgb{82, 48, 10}, Rgb{154, 104, 26}, {0, 18}, {0, 35}));
        d.oval(16, 22, 3.8f, 2.9f, Rgb{255, 240, 120}, -0.5f);
        d.oval(15.6f, 21.8f, 2.1f, 1.6f, white, -0.5f);
        d.moon(23, 39.2f, 64, 8.6f, 13.6f, Rgb{255, 250, 196});
        d.moon(23, 38.4f, 64, 7.4f, 12.8f, deep);
        break;
    }
    case E_BUTTON: {
        const Rgb frame = pic.at(5, 32), main = mix(pic.at(20, 20), pic.at(40, 40), 0.4f), low = pic.at(51, 40), top = mix(pic.at(30, 13), pic.at(15, 30), 0.5f), hot = pic.at(38, 46);
        d.box(0, 0, 64, 64, 0, Rgb{56, 56, 62});
        d.box(1.4f, 1.4f, 62.6f, 62.6f, 4, lighter(frame, 0.6f));
        d.box(3, 3.4f, 62.6f, 62.6f, 3.6f, mul(frame, 0.66f));
        d.box(3, 3.4f, 60.6f, 60.4f, 3.2f, Tone(lighter(frame, 0.12f), mul(frame, 0.94f), {0, 3}, {0, 60}));
        d.box(9, 9, 56, 56.6f, 4, lighter(frame, 0.5f));
        d.box(9, 9, 55, 55.2f, 4, Rgb{40, 40, 46});
        d.box(10.6f, 10.6f, 53.4f, 53.6f, 3.6f, Tone(mul(low, 0.9f), mul(low, 0.62f), {0, 11}, {0, 54})); // its side
        d.box(11.6f, 11.2f, 52.4f, e.frame ? 52.6f : 49.4f, 3.4f, lighter(top, 0.35f)); // pressed: no side to be seen
        d.box(12.6f, 12.6f, 51.6f, e.frame ? 51.8f : 48.6f, 3, Tone(main, mix(main, hot, 0.75f), {14, 14}, {50, 48}));
        d.box(15, 14.4f, 40, 17, 1.3f, lighter(top, 0.68f));
        d.disc(44.4f, 15.7f, 1.3f, lighter(top, 0.68f));
        break;
    }
    case E_LAMP: well(pic.at(32, 4)); lamp(32, 32, 1, 32, 32); break;
    case E_LAMP_CORNER: {
        const Rgb metal = {196, 202, 218};
        const float in = -40;
        d.box(0, 0, 64, 64, 0, metal);
        d.box(in, in, 54.5f, 54.5f, 1.2f, Rgb{92, 94, 104});
        d.box(in, in, 53.3f, 53.3f, 0.8f, Rgb{128, 134, 142});
        for (int k = 0; k < 3; k++) for (int way = 0; way < 2; way++) { const float a = (float)k * 16 - 5, b = a + 10; if (way) d.box(a, 45.2f, b, 52.4f, 0.8f, black); else d.box(45.2f, a, 52.4f, b, 0.8f, black); }
        d.box(43, 43, 52.4f, 52.4f, 0.8f, black);
        d.box(in, in, 43.4f, 43.4f, 2, Rgb{98, 104, 118});
        d.box(in, in, 42.4f, 42.4f, 2, Rgb{252, 252, 255});
        d.box(in, in, 40.2f, 40.2f, 1.6f, Tone(metal, mul(metal, 0.92f), {0, 0}, {40, 40}));
        d.box(in, in, 33.4f, 33.4f, 3, Rgb{250, 250, 252});
        d.box(in, in, 32.4f, 32.4f, 3, black);
        d.box(in, in, 30.4f, 30.4f, 2.4f, Tone(Rgb{148, 152, 160}, Rgb{122, 126, 136}, {0, 0}, {30, 30}));
        d.disc(27, 27, 1.9f, Rgb{82, 84, 94}); d.disc(27, 27, 1.4f, Rgb{214, 216, 224});
        d.disc(0, 0, 30.6f, Rgb{74, 76, 86});
        d.disc(0, 0, 29.4f, Tone(Rgb{242, 244, 250}, Rgb{168, 174, 190}, {0, 0}, {21, 21}));
        if (e.frame == 4) { d.disc(0, 0, 26, black); d.disc(0, 0, 25, Tone(lighter(pic.at(10, 10), 0.14f), mul(pic.at(10, 10), 0.86f), {0, 0}, {18, 18})); } // switched off
        else lamp(0, 0, 1.04f, 0, 1);
        break;
    }
    case E_FAN: {
        const Rgb dark = {44, 74, 122}, blue = {92, 146, 196}, light = {174, 220, 246};
        well({200, 200, 208});
        for (int k = 0; k < 4; k++) {
            d.turn = (float)(k * 90 + e.frame * 38) * 0.0174533f;
            d.poly(soft({{34.8f, 33}, {34.8f, 7.2f}, {19.2f, 7.2f}, {19.2f, 20}, {30, 33}}, 7), Rgb{24, 38, 66});
            d.poly(soft({{34, 32}, {34, 8.2f}, {20.2f, 8.2f}, {20.2f, 19.6f}, {31, 32}}, 6.4f), Tone(blue, dark, {24, 10}, {32, 32}));
            d.ring(27.6f, 14.6f, 5, 6.4f, light, -90, 0);
            d.box(32.6f, 14.4f, 34, 32, 0, light);
        }
        d.turn = 0;
        d.disc(32, 32, 4.4f, Rgb{24, 38, 66}); d.disc(32, 32, 3.5f, Tone(light, blue, {30, 29}, {34, 35})); d.disc(31.2f, 31, 1.3f, white);
        break;
    }
    case E_RADAR: {
        const Rgb deep = {0, 88, 8}, on = {84, 172, 40};
        well({176, 176, 184});
        d.disc(32, 32, 25, Rgb{0, 56, 8}); d.disc(32, 32, 24.2f, deep);
        for (float q : {16.5f, 8.5f}) { d.disc(32, 32, q, Rgb{0, 112, 16}); d.disc(32, 32, q - 0.5f, deep); }
        const Poly all = d.within, arrow = {{32, 9}, {55.5f, 32.5f}, {43, 32.5f}, {43, 51}, {21, 51}, {21, 32.5f}, {8.5f, 32.5f}};
        auto sign = [&](Rgb c) { for (size_t i = 0; i < arrow.size(); i++) d.line(arrow[i], arrow[(i + 1) % arrow.size()], 2.8f, c); };
        sign(on);
        const float first = (float)(e.frame * 45 - 135);
        for (int k = 5; k >= 0; k--) { // the beam, fading behind its edge
            const float a = (first + (float)k * 22.5f) * 0.0174533f, b = a + 0.3926991f, f = (float)k / 6;
            Poly w = {{32, 32}};
            for (int i = 0; i <= 3; i++) { const float q = a + (b - a) * (float)i / 3; w.push_back({32 + 24.2f * std::cos(q), 32 + 24.2f * std::sin(q)}); }
            d.convex(w, mix({206, 250, 128}, deep, std::sqrt(f)));
            d.within = w;
            sign(mix({255, 255, 240}, on, std::min(1.f, f * 1.1f)));
            d.within = all;
        }
        const float a = first * 0.0174533f;
        d.line({32, 32}, {32 + 23.4f * std::cos(a), 32 + 23.4f * std::sin(a)}, 1.8f, white);
        d.disc(32, 32, 2, white);
        break;
    }
    case E_BIRD:
        plate(e.frame);
        carve([&](const Tone& c) {
            d.poly({{17.6f, 17}, {25.4f, 18}, {29.4f, 26.4f}, {19, 28.6f}, {22.6f, 23.4f}}, c); // tail
            d.convex({{27, 24}, {32, 27}, {29, 31}, {26.6f, 26}}, c);
        });
        carve([&](const Tone& c) { d.oval(33, 33.6f, 7, 6.8f, c); });
        carve([&](const Tone& c) { d.oval(39, 27.4f, 6.8f, 6.4f, c); d.convex({{42, 32}, {45.8f, 27.6f}, {45, 39.2f}}, c); });
        d.line({32.6f, 26.6f}, {42.6f, 36.4f}, 1.1f, Rgb{255, 244, 196}); // the wing's edge
        d.disc(41.4f, 27.6f, 2, Rgb{255, 244, 196}); d.disc(41.4f, 27.6f, 1.1f, Rgb{92, 82, 48});
        for (int k = 0; k < 3; k++) carve([&](const Tone& c) { d.box(27.2f + (float)k * 4.2f, 42, 30.2f + (float)k * 4.2f, 45.6f, 0.4f, c); });
        break;
    case E_HEAD:
        plate(e.frame);
        carve([&](const Tone& c) { d.convex({{22.8f, 16.6f}, {28.8f, 26.8f}, {16.8f, 26.8f}}, c); });
        for (int k = 0; k < 2; k++) carve([&](const Tone& c) { d.ring(22.8f, 29.4f + (float)k * 6.6f, 1.4f, 6, c, 0, 180, 0.86f); });
        carve([&](const Tone& c) { d.ring(41, 25.4f, 0, 6.2f, c, 180, 360); d.box(41.6f, 25.2f, 47.2f, 27.8f, 0, c); d.box(35.6f, 25.2f, 37.4f, 27.8f, 0, c); });
        d.disc(38.6f, 23.6f, 1.2f, Rgb{255, 244, 196});
        carve([&](const Tone& c) { d.box(34.8f, 29.4f, 47.2f, 32, 0, c); d.ring(41, 32, 0, 6.2f, c, 0, 180); });
        carve([&](const Tone& c) { d.poly({{29.6f, 45.6f}, {31.4f, 40.6f}, {34, 38.6f}, {37, 40.4f}, {39.6f, 41.6f}, {43, 40.2f}, {45.6f, 41}, {45.6f, 45.6f}}, c); });
        break;
    case E_BOAT:
        plate(e.frame);
        carve([&](const Tone& c) { d.ring(29.4f, 29.4f, 9.8f, 11.4f, c, 180, 352); d.box(18, 28.4f, 25, 30, 0.3f, c); d.ring(43.6f, 28.4f, 1.6f, 3.1f, c, -60, 190); });
        carve([&](const Tone& c) { d.ring(30, 27, 0, 4.6f, c, -120, 180); });
        carve([&](const Tone& c) { d.line({19.6f, 40}, {37, 40}, 1.5f, c); for (int k = 0; k < 3; k++) d.disc(20.4f + (float)k * 5.8f, 40, 2.4f, c); });
        carve([&](const Tone& c) { d.box(36.4f, 35.2f, 46.6f, 37, 0, c); d.box(36.4f, 43.6f, 46.6f, 45.4f, 0, c); d.box(36.4f, 35.2f, 38.2f, 45.4f, 0, c); d.box(44.8f, 35.2f, 46.6f, 45.4f, 0, c); });
        break;
    case E_CRAB:
        plate(e.frame);
        for (int side = 0; side < 2; side++) carve([&](const Tone& c) {
            auto half = [&](Poly q) { d.poly(side ? mirror(q) : q, c); };
            half(soft({{20.4f, 16.6f}, {25.4f, 18}, {25.4f, 23}, {29, 23}, {27, 27}, {20.6f, 27}, {18, 23.2f}, {22.6f, 23.2f}, {22.6f, 19.4f}}, 0.5f));
        });
        carve([&](const Tone& c) { d.poly(soft({{27.4f, 19.6f}, {36.6f, 19.6f}, {38, 23}, {38, 33}, {26, 33}, {26, 23}}, 3), c); });
        for (float x : {29.4f, 34.6f}) { d.disc(x, 25, 2, Rgb{255, 244, 196}); d.disc(x, 25, 0.9f, Rgb{92, 82, 48}); }
        for (int k = 0; k < 3; k++) carve([&](const Tone& c) { const float z = 34 + (float)k * 4.4f; d.ring(25, z + 6.4f, 6.6f, 8.2f, c, 208, 332); d.ring(39, z - 1.1f, 6.6f, 8.2f, c, 28, 152); });
        break;
    case E_PIPES:
        rail(pic.at(32, 17)); recess();
        d.box(29.6f, 30, 34.4f, 54, 0.8f, Rgb{58, 72, 84}); d.box(30.6f, 31, 34.4f, 54, 0.8f, Rgb{140, 162, 158});
        for (float x : {15.4f, 23.6f, 40.4f, 48.6f}) { tube(x, 3, x > 20 && x < 45 ? 24.5f : 32.4f, 60.4f); d.box(x - 3.9f, 58, x + 3.9f, 61, 0.8f, Rgb{46, 48, 66}); d.box(x - 3.2f, 58.6f, x + 3.2f, 60.2f, 0.6f, Rgb{206, 216, 226}); }
        break;
    case E_BARREL:
        rail(pic.at(32, 17)); recess();
        tube(32, 13, 31, 61);
        tube(32, 14.4f, 24.5f, 30.6f);
        d.box(17.6f, 30.2f, 46.4f, 31.2f, 0, Rgb{46, 48, 66});
        break;
    case E_NUMBER: {
        const Rgb ground = {252, 252, 252};
        rail(pic.at(32, 17)); recess();
        const Poly q = {{20.4f, 29.6f}, {43.6f, 29.6f}, {54, 40}, {54, 56}, {10, 56}, {10, 40}};
        d.poly(q, Rgb{46, 48, 66});
        d.poly(moved({{20.8f, 30.6f}, {43.2f, 30.6f}, {53, 40.4f}, {53, 55}, {11, 55}, {11, 40.4f}}, 0, 0), ground);
        d.poly({{11, 55}, {53, 55}, {53, 56}, {11, 56}}, Rgb{170, 178, 196});
        d.within = {{10, 29}, {54, 29}, {54, 56}, {10, 56}};
        if (e.frame == 69) { digit(6, 21.4f, ink, ground); d.turn = 3.1415927f; d.about = {32, 47.85f}; digit(6, 21.4f, ink, ground); }
        else if (e.frame == 30) { digit(3, 20.4f, ink, ground); digit(0, 42, ink, ground); }
        else { digit(5, 22, ink, ground); digit(1, 43, ink, ground); }
        break;
    }
    case E_RIVETS:
        d.box(0, 0, 64, 64, 0, METAL);
        d.box(5.6f, 6, 58.4f, 58.6f, 4.6f, Rgb{232, 236, 246});
        d.box(5.6f, 5.4f, 58, 57.6f, 4.4f, Rgb{66, 82, 90});
        d.box(6.8f, 6.8f, 57, 56.6f, 3.8f, Rgb{164, 186, 176});
        d.box(8, 8, 57, 56.6f, 3.4f, Tone(Rgb{136, 162, 146}, Rgb{76, 92, 104}, {10, 10}, {54, 54}));
        for (int k = 0; k < 4; k++) {
            const float x = k & 1 ? 46.4f : 17.6f, z = k & 2 ? 46.4f : 17.6f;
            d.disc(x + 0.6f, z + 0.9f, 7.6f, Rgb{52, 60, 74});
            d.disc(x, z, 6.8f, Rgb{120, 146, 146});
            d.disc(x - 0.4f, z - 0.5f, 5.8f, Rgb{168, 188, 194});
            d.disc(x - 0.9f, z - 1, 4.4f, Rgb{214, 222, 236});
            d.disc(x - 1.7f, z - 1.8f, 2.2f, Rgb{255, 255, 255});
        }
        break;
    case E_RING: {
        const Rgb ring = pic.at(32, 7), hole = pic.at(32, 32), ground = pic.at(1, 1);
        d.box(0, 0, 64, 64, 0, ground);
        d.disc(32, 32.8f, 28.8f, mul(ground, 0.86f));
        d.disc(32, 32, 28, mul(hole, 0.8f));
        d.disc(32, 32, 26.6f, mul(ring, 0.8f));
        d.disc(32, 31.7f, 26.2f, Tone(lighter(ring, 0.45f), ring, {0, 6}, {0, 30}));
        d.disc(32, 32, 22.8f, mul(hole, 0.5f));
        d.disc(32, 33, 21.8f, Tone(mul(hole, 0.62f), lighter(hole, 0.1f), {0, 12}, {0, 54}));
        break;
    }
    case E_ALIEN: {
        const Rgb green = {74, 222, 48}, dark = {0, 134, 16}, light = {168, 255, 120}, night = {48, 48, 66};
        const Rgb pipe = pic.at(8, 17);
        rail(pipe);
        d.poly({{17, 8}, {64, 8}, {64, 57}, {5.4f, 57}, {5.4f, 40.6f}, {17, 30}}, ink); // the pipe ends beside its niche
        d.poly({{7.8f, 41.6f}, {12, 37.4f}, {12, 56.4f}, {7.8f, 56.4f}}, Rgb{118, 134, 142});
        d.poly(soft({{18, 9}, {64, 9}, {64, 56.4f}, {18, 56.4f}}, 3), Tone(mul(night, 0.7f), night, {0, 9}, {0, 58}));
        d.poly({{-1, 8}, {30.6f, 8}, {30.6f, 14.6f}, {20.4f, 25.6f}, {-1, 25.6f}}, ink);
        d.within = {{-1, 0}, {29.4f, 0}, {29.4f, 14}, {19.4f, 24.6f}, {-1, 24.6f}};
        tubes(pipe);
        d.within = square.within;
        tube(15.4f, 3, 32.4f, 60.4f);
        auto head = [&](float k, const Tone& c) { // broad above, narrow at the chin
            Poly q;
            for (int i = 0; i < 40; i++) { const float a = (float)i * 0.15707963f; q.push_back({64 + (35.2f - k) * std::cos(a), 28.6f + (std::sin(a) < 0 ? 11.8f - k : 28.2f - k) * std::sin(a)}); }
            d.convex(q, c);
        };
        head(0, dark); head(1.4f, Tone(light, green, {40, 9}, {46, 26})); d.by = {0.8f, 1}; head(2.8f, Tone(green, Rgb{46, 196, 34}, {0, 26}, {0, 54})); d.by = {0, 2.4f};
        d.oval(47.4f, 28.2f, 6.8f, 9.2f, light, -0.62f);
        d.oval(47, 27.2f, 6.8f, 9.2f, Rgb{28, 28, 44}, -0.62f);
        d.oval(46.4f, 24.6f, 2.5f, 2.5f, white); d.disc(50.6f, 31.6f, 1.1f, Rgb{140, 150, 190});
        d.oval(60.4f, 38.4f, 1.3f, 2.9f, Rgb{0, 92, 16}, 0.45f);
        if (e.frame) { // angry: its brow comes down, its mouth is shut
            d.poly(soft({{38, 14}, {47, 14}, {60.6f, 29.4f}, {58.4f, 32.4f}, {37.4f, 21.6f}}, 1.6f), green);
            d.line({38.4f, 22}, {58.4f, 32.4f}, 1.6f, dark);
            d.line({46, 45.8f}, {66, 45.8f}, 1.4f, light); d.line({46, 44.2f}, {66, 44.2f}, 2, Rgb{20, 62, 34});
        } else {
            d.moon(42.6f, 40, 64, 8, 9.4f, light); d.moon(42.4f, 39, 64, 7.4f, 9.4f, Rgb{20, 62, 34});
        }
        d.ring(64, 26.2f, 30.4f, 31.8f, white, 148, 166, 0.8f);
        break;
    }
    case E_ARROW: {
        const Rgb line = pic.at(8, 30), fill = pic.at(24, 26), light = pic.at(20, 12), side = pic.at(39, 22);
        const Poly a = {{7, 7}, {56, 7}, {42.8f, 20.2f}, {59, 36.4f}, {36.4f, 59}, {20.2f, 42.8f}, {7, 56}}, b = {{9.6f, 9.6f}, {49.8f, 9.6f}, {39.2f, 20.2f}, {55.4f, 36.4f}, {36.4f, 55.4f}, {20.2f, 39.2f}, {9.6f, 49.8f}}, c = {{11.4f, 11.4f}, {45.4f, 11.4f}, {36.6f, 20.2f}, {52.8f, 36.4f}, {36.4f, 52.8f}, {20.2f, 36.6f}, {11.4f, 45.4f}};
        d.box(0, 0, 64, 64, 0, pic.at(1, 1));
        d.poly(moved(a, 1.6f, 2), mul(pic.at(1, 1), 0.72f));
        d.poly(a, line); d.poly(b, side); d.poly(c, Tone(lighter(fill, 0.12f), mul(fill, 0.96f), {14, 14}, {44, 44}));
        d.box(12.6f, 12.4f, 40, 14.2f, 0.9f, light); d.box(12.4f, 12.6f, 14.2f, 38, 0.9f, light);
        break;
    }
    case E_ROAD_ARROW:
        d.poly({{0.6f, 0}, {64, 0}, {64, 2.8f}, {25.4f, 41.4f - 4}, {25.4f, 12.6f}, {0.6f, 12.6f}}, Rgb{38, 32, 30});
        d.poly({{3.6f, 0}, {61.8f, 0}, {28, 33.8f}, {28, 9.8f}, {3.6f, 9.8f}}, white);
        break;
    case E_RAIL: rail(pic.at(32, 17)); break;
    case E_RAIL_END: { // the pipe turns down and ends
        const Rgb pipe = pic.at(40, 17);
        d.box(0, 0, 64, 64, 0, METAL);
        rail(pipe);
        d.poly({{0, 3}, {40, 3}, {40, 8}, {22, 8}, {-1, 31}, {-1, 3}}, fade(3, 26, METAL, mul(METAL, 0.92f)));
        d.box(-1, 25, 44, 57, 0, ink);
        d.poly({{34, 34}, {41.4f, 41.4f}, {41.4f, 56}, {34, 56}}, fade(34, 56, Rgb{98, 114, 126}, Rgb{136, 154, 158}));
        panel(34.6f, 26.4f, 70, 39.6f); d.poly({{33, 32}, {43, 42}, {33, 42}}, ink); d.poly({{34, 35}, {41, 42}, {34, 42}}, Rgb{104, 120, 132});
        d.poly({{21, 8}, {34, 8}, {34, 57}, {-1, 57}, {-1, 30}}, ink);
        const Poly body = {{21.6f, 9.4f}, {32.4f, 9.4f}, {32.4f, 24.4f}, {30.6f, 26}, {30.6f, 55.4f}, {0.8f, 55.4f}, {0.8f, 30.2f}};
        d.poly(body, mul(pipe, 0.72f));
        d.poly({{22.2f, 11.4f}, {32.4f, 11.4f}, {32.4f, 23}, {28.6f, 25}, {28.6f, 53.4f}, {2.8f, 53.4f}, {2.8f, 31}}, Tone(lighter(pipe, 0.14f), pipe, {8, 20}, {26, 40}));
        d.path({{32.4f, 12.8f}, {22.8f, 12.8f}, {4.6f, 31}, {4.6f, 51}}, 2.6f, lighter(pipe, 0.62f));
        d.box(32, 8, 40, 25.6f, 0, ink);
        tubes(pipe, 32, 70);
        break;
    }
    case E_RAIL_CORNER: // the floor's edge, and a wall with one tube on a slant
    case E_RAIL_SLANT: { // the same without the tube
        deck();
        slant(false); kerb(32 - LIGHTS / 2, LIGHTS);
        slant(true); rail(pic.at(41, 41));
        if (e.what == E_RAIL_CORNER) { d.box(25.4f, 25.6f, 38.6f, 57.4f, 0, ink); tube(32, 3.4f, 26.4f, 60.4f); }
        break;
    }
    case E_SLANT_PIPES:
        if (white_beyond) deck();
        slant(false); rail(pic.at(9, 9)); recess();
        for (float x : {22.6f, 41.4f}) { d.box(x - 5, 25.6f, x + 5, 57.2f, 0, ink); tube(x, 3.4f, 26.4f, 60.4f); }
        break;
    case E_SLANT_BARREL:
        if (white_beyond) deck();
        slant(false); rail(pic.at(9, 9)); recess();
        tube(32, 12, 31, 61); tube(32, 13.2f, 25.4f, 30.6f); d.box(18.8f, 30.2f, 45.2f, 31.2f, 0, ink);
        break;
    case E_KERB: deck(); lay({0, 64}, {0, -1}, {1, 0}); kerb(8, 16); break;
    case E_KERB_CORNER:
        deck();
        lay({0, 64}, {0, -1}, {1, 0}); kerb(8, 16);
        lay({0, 0}, {1, 0}, {0, 1}); d.within = {{0, 0}, {64, 64}, {0, 64}}; kerb(8, 16);
        d.within = square.within;
        d.box(44, 44, 53.6f, 53.6f, 1, ink);
        d.poly({{29.4f, 25}, {29.4f, 29.4f}, {25, 29.4f}}, Rgb{92, 100, 122});
        break;
    case E_KERB_SLANT: deck(); slant(true); kerb(32, LIGHTS); break;
    case E_KERB_TWICE:
        deck();
        slant(true); kerb(32, LIGHTS);
        lay({32 + 32 * K, 32 - 32 * K}, {-K, K}, {-0.5f, -0.5f}); kerb(32, LIGHTS);
        break;
    case E_METAL_HALF: if (white_beyond) deck(); slant(false); strip(-1, 64, METAL); strip(59.6f, 64, ink); strip(55.6f, 59.6f, bright); break;
    case E_STEPS: { // two of a station's stairs; frame 1: with their end
        for (int k = 0; k < 2; k++) {
            const float z = 32 * (float)k;
            strip(z, z + 32, Rgb{128, 156, 146});
            strip(z + 25.4f, z + 32, ink);
            for (int i = 0; i < 2; i++) d.box(10.6f + 32 * (float)i, z + 24.6f, 21.6f + 32 * (float)i, z + 32, 0, Rgb{112, 134, 134});
            strip(z + 18, z + 21, fade(z + 18, z + 21, Rgb{84, 104, 108}, Rgb{128, 156, 146}));
            strip(z + 0.8f, z + 18.4f, mul(METAL, 0.84f));
            strip(z + 0.8f, z + 14, fade(z, z + 14, lighter(METAL, 0.1f), lighter(METAL, 0.42f)));
            strip(z + 13.6f, z + 16.8f, bright);
            if (!e.frame) continue;
            d.disc(20.6f, z + 7.8f, 3.6f, ink); d.disc(20.6f, z + 7.8f, 2.5f, METAL); d.disc(19.9f, z + 7.1f, 1.3f, bright);
        }
        if (e.frame) { d.box(-1, -1, 11.8f, 65, 0, ink); d.box(-1, -1, 8.6f, 65, 0, METAL); d.box(4, -1, 6.6f, 65, 0, bright); }
        break;
    }
    case E_STONE_STEPS: { // the same of stone; frame 1: with an end, 2: with both, 3: with none and other hollows
        const Rgb top = pic.at(40, 3), low = pic.at(40, 25), edge = pic.at(40, 16);
        const float x0 = e.frame == 1 || e.frame == 2 ? 11 : -1, x1 = e.frame == 2 ? 53 : 65;
        static const V2 HOLLOWS[2][8] = {{{18, 4.6f}, {33, 8.4f}, {53, 15}, {35.5f, 37}, {47.5f, 39.6f}, {23.6f, 47.4f}, {55.5f, 47.4f}, {-9, 0}}, {{3.6f, 4.6f}, {15, 7.4f}, {23.4f, 15}, {53, 15}, {35, 37}, {47, 39.6f}, {21, 47.4f}, {55, 47.4f}}};
        d.box(0, 0, 64, 64, 0, mul(low, 0.5f));
        for (int k = 0; k < 2; k++) {
            const float z = 32 * (float)k;
            d.box(x0, z + 18, x1, z + 31.2f, 0, fade(z + 18, z + 31, low, mul(low, 0.62f)));
            d.box(x0 + 0.6f, z + 1, x1 - 0.6f, z + 18.6f, x0 > 0 ? 2.4f : 0, mul(top, 0.8f));
            d.box(x0 + 0.6f, z + 1, x1 - 0.6f, z + 16.8f, x0 > 0 ? 2.4f : 0, lighter(edge, 0.55f));
            d.box(x0 + 0.6f, z + 1, x1 - 0.6f, z + 14.2f, x0 > 0 ? 2.4f : 0, fade(z + 1, z + 14, top, lighter(top, 0.16f)));
        }
        for (const V2& q : HOLLOWS[e.frame == 0 || e.frame == 3]) if (q.x > x0 + 4 && q.x < x1 - 4) { d.oval(q.x, q.z + 0.9f, 3.9f, 2.7f, lighter(top, 0.7f)); d.oval(q.x, q.z, 3.9f, 2.6f, mul(low, 0.8f)); d.oval(q.x, q.z + 0.8f, 2.9f, 1.7f, mul(top, 0.86f)); }
        for (int side = 0; side < 2; side++) if (side ? x1 < 64 : x0 > 0) {
            auto bar = [&](float a, float b, Rgb c) { side ? d.box(64 - b, -1, 64 - a, 65, 0, c) : d.box(a, -1, b, 65, 0, c); };
            bar(-1, 11, mul(low, 0.6f)); bar(-1, 9.4f, mul(top, 0.94f)); bar(-1, 1, mul(top, 0.8f)); bar(2.2f, 4.6f, lighter(top, 0.6f)); bar(7.6f, 9.4f, mul(top, 0.8f));
        }
        break;
    }
    case E_FRAME: { // striped yellow and black round a plate; frame: 0 its left side, 1 its top, 2 and 3 its upper corners, 4 its lower left one
        const Rgb yellow = {252, 214, 32}, dark = {44, 42, 48}, sheet = {220, 212, 196}, cream = {250, 243, 228};
        auto in = [&](float m, float r, const Tone& c) { // what lies that far in from its sides
            const int f = e.frame;
            d.box(f == 1 || f == 3 ? -20 : m, f == 0 || f == 4 ? -20 : m, f == 3 ? 64 - m : 84, f == 4 ? 64 - m : 84, r, c);
        };
        d.box(0, 0, 64, 64, 0, dark);
        const Poly all = d.within;
        for (int k = -2; k < 2; k++) for (int light = 0; light < 2; light++) {
            const float a = 32 * (float)k + (light ? 3.6f : 1), b = 32 * (float)k + (light ? 6.4f : 16.4f);
            d.convex({{a, 0}, {b, 0}, {b + 64, 64}, {a + 64, 64}}, light ? Tone(lighter(yellow, 0.55f)) : Tone(yellow));
        }
        d.within = all;
        in(25.4f, 2.4f, Rgb{122, 112, 100}); in(27, 2, lighter(sheet, 0.6f)); in(28.8f, 1.6f, sheet);
        in(44.6f, 2, Rgb{126, 118, 110}); in(46.6f, 1.6f, mul(cream, 0.9f)); in(48, 1.4f, cream);
        break;
    }
    case E_BIKE_BACK: case E_BIKE_FRONT:
        for (int pass = 0; pass < 4; pass++) { // white paint with a thin dark border: the wheel, then the frame over it
            const bool paint = pass & 1, back = e.what == E_BIKE_BACK;
            const Rgb c = paint ? Rgb{250, 250, 248} : Rgb{74, 68, 58};
            const float w = paint ? 7 : 9.6f, r = paint ? 0 : 1.3f;
            if (pass < 2) d.ring(back ? 32.8f : 31.4f, 41, 15.6f - r, 21.6f + r, c);
            else if (back) {
                d.path({{31.6f, 14}, {31.6f, 40.2f}, {8.4f, 40.2f}, {-6, 25.8f}}, w, c);
                d.poly(soft({{16 - r, 11 - r}, {34, 3.6f - r}, {41 + r, 5 - r}, {41 + r, 17.4f + r}, {16 - r, 17.4f + r}}, 3.4f), c);
            } else {
                d.line({58.4f, 26.2f}, {70, 37.8f}, w, c);
                d.path({{31.4f, 40.6f}, {60, 12}}, w, c);
                d.path({{60, 11}, {46, 11}, {42, 7}, {42, -6}}, w, c);
            }
        }
        break;
    default: masonry(d, e.what, e.frame, pic, stone);
    }
}

} // namespace hdp
