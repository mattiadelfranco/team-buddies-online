// hd_effect.cpp - trial of the HD look (TB_HD): power-ups, shield, sight, explosions, smoke and dust drawn as shapes of the
// port's own, in the place, size and time the game gives them.
//
// As hd_source.cpp does for the models: the game's routines that draw them are hooked (recomp/region_pal.inc), what they
// draw and where they write it is noted, nothing is written into the game's memory. When the list goes out the game's
// packets are left out and the port's shapes are drawn at the last of them. What lies on the ground (shadows, the marks of
// explosions, the sight's ring) is cut into the ground's squares, each piece drawn right after its square, so that hills and models cover it as they do the
// ground.
// European build: where things are in memory is in NOTE-EFFETTI.md.
#include "hd_solid.h"
#include "hd_paint.h"
#include "hd_world.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <unordered_map>

extern u64 g_dbg_frames; // sched.cpp: vblanks

using namespace hd;

namespace {

const float PI = 3.14159265f, TAU = 2 * PI;
const V3 LIGHT = unit({-0.683f, 0.75f, -0.347f}); // the mock-up's, fixed in the world (hd_model.cpp)
const float PX = 0.8f / 4.4f;                     // lines of a 240 line picture for a pixel of the drawings, whose ink was 4.4 wide

const u32 DRAW_BUF = ra(0x80042F50u), VERTICES = ra(0x800BB3E4u);
u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

// the camera as the game's own matrix has it. The world's height runs down: here it is turned over, up is +y
struct View {
    double m[3][3], t[3];
    float ox, oy, h, wide;
    V3 eye;
    bool place(V3 p, HdVertex& o) const {
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = m[r][0] * p.x - m[r][1] * p.y + m[r][2] * p.z + t[r];
        if (c[2] < 16) return false;
        o.x = (float)(ox + c[0] * h / c[2] * wide); o.y = (float)(oy + c[1] * h / c[2]); o.w = (float)(c[2] / 4096);
        return true;
    }
    float line(V3 p, float lines) const { // that many lines (of 240) at p, in the world's units
        const double z = m[2][0] * p.x - m[2][1] * p.y + m[2][2] * p.z + t[2], up = std::sqrt(m[1][0] * m[1][0] + m[1][1] * m[1][1] + m[1][2] * m[1][2]);
        return (float)(lines * gpu_display().h / 240.0 * std::max(16.0, z) / (h * up));
    }
};
View view_now() {
    View v;
    auto half = [](int k) { return (double)(s16)mem_read16(0x1F800384u + (u32)k * 2) / 4096; };
    for (int k = 0; k < 9; k++) v.m[k / 3][k % 3] = half(k);
    for (int k = 0; k < 3; k++) v.t[k] = (s32)mem_read32(0x1F800398u + (u32)k * 4);
    v.ox = (float)((s32)gte_read_ctrl(24) / 65536.0); v.oy = (float)((s32)gte_read_ctrl(25) / 65536.0);
    v.h = (float)(gte_read_ctrl(26) & 0xFFFF);
    v.wide = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
    const double (&m)[3][3] = v.m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    double e[3] = {};
    if (std::fabs(det) > 1e-9)
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, f = (r + 2) % 3;
            e[r] -= (m[a][d] * m[b][f] - m[a][f] * m[b][d]) / det * v.t[c];
        }
    v.eye = {(float)e[0], (float)-e[1], (float)e[2]};
    return v;
}
V3 at_pos(u32 a) { return {(float)(s16)mem_read16(a), (float)-(s16)mem_read16(a + 2), (float)(s16)mem_read16(a + 4)}; }
float ground(float x, float z) { // its height there
    const float u = std::clamp(32 + x / 512, 0.f, 63.99f), w = std::clamp(32 + z / 512, 0.f, 63.99f);
    const int i = (int)u, j = (int)w;
    auto y = [](int a, int b) { return (float)-(s16)mem_read16(mem_read32(VERTICES) + (u32)(b * 65 + a) * 8); };
    const float f = u - (float)i, g = w - (float)j;
    return (y(i, j) * (1 - f) + y(i + 1, j) * f) * (1 - g) + (y(i, j + 1) * (1 - f) + y(i + 1, j + 1) * f) * g;
}

enum Kind { ITEM, DOME, SIGHT, BLAST, SMOKE, DUST, FLAMES, STARS, ICE, WAVE, SHOT, FIREBALL, MUZZLE, BEAM, EDGE, LEFT_OUT };
struct Fx {
    Kind kind;
    View view;
    int views;               // the view's number
    V3 at;
    float size = 0, t = 0;
    int what = 0;            // which power-up; sight: 1 locked, 2 one's own; smoke: 1 dark
    float heat = 0;
    float high = 0;
    V3 to{};                 // where it flies; a beam: its end
    int seed = 0;            // smoke: its own shape, the same as long as it lives
    u32 lo = 0, hi = 0;
    int obj = 0;             // drawn round that model: its number (hd_source.cpp)
    int age = 0;             // 100: in the list going out
    u32 last = 0;            // its last packet there
    std::vector<int> with;   // smoke: the puffs drawn with this one; the others have `led`
    bool led = false;
    std::vector<int> inside;  // the units who stand in it, by their models' numbers: drawn after it
};
std::vector<Fx> s_built, s_sent; // noted; in the list going out
bool s_view, s_open;
int s_views;
Fx s_now;

void open(Kind k, V3 at) {
    s_now = Fx{};
    s_now.kind = k; s_now.view = view_now(); s_now.views = s_views; s_now.at = at; s_now.lo = prim_pos();
    s_open = g_pgxp_skip = true;
}
void close() {
    if (!s_open) return;
    s_open = g_pgxp_skip = false;
    s_now.hi = prim_pos();
    if (s_now.hi > s_now.lo && s_built.size() < 1024) s_built.push_back(s_now);
}

std::unordered_map<u32, int> s_drawn;    // the view's objects, their numbers
enum State { BURNS = 1, STUNNED = 2, FROZEN = 4 };
std::map<u32, int> s_states;             // units seen so, by the sprites the game gives them
struct Landing { u32 crate; u64 since; };
std::vector<Landing> s_landings;
const int DUST_TIME = 34; // vblanks

// ---------------------------------------------------------------- drawing
std::vector<HdVertex> s_out;
std::vector<HdEffectPart> s_parts;
struct Flat { V3 p[3]; Rgb c[3]; int how; float a; const View* v; }; // on the ground, before it is cut into squares
std::vector<Flat> s_flat;
bool s_lay;             // what is drawn goes there
int s_how; float s_cover;
void part(int how, float a = 1) { // from here on: 0 plain, 1 added, 2 taken away, 3 see-through (a = how much of it covers)
    s_how = how; s_cover = a;
    if (s_lay) return;
    const int n = (int)s_out.size();
    if (!s_parts.empty()) { s_parts.back().n = n - s_parts.back().from; if (!s_parts.back().n) s_parts.pop_back(); }
    s_parts.push_back({n, 0, how, a});
}
void paint(HdVertex& o, Rgb c) { auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); }; o.r = u(c.r); o.g = u(c.g); o.b = u(c.b); }
bool put(const View& v, V3 p, Rgb c) { HdVertex o{}; if (!v.place(p, o)) return false; paint(o, c); s_out.push_back(o); return true; }
void tri(const View& v, V3 a, Rgb ca, V3 b, Rgb cb, V3 c, Rgb cc) {
    if (s_lay) { s_flat.push_back({{a, b, c}, {ca, cb, cc}, s_how, s_cover, &v}); return; }
    const size_t n = s_out.size(); if (!put(v, a, ca) || !put(v, b, cb) || !put(v, c, cc)) s_out.resize(n); }
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
float lin(float a, float b, float t) { return a + (b - a) * t; }
float ease(float t) { const float k = 1 - std::clamp(t, 0.f, 1.f); return 1 - k * k * k; }
Rgb bright(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }
Rgb ramp(const Rgb (&c)[4], float t) { return t < .33f ? mix(c[0], c[1], smooth(0, .33f, t)) : t < .66f ? mix(c[1], c[2], smooth(.33f, .66f, t)) : mix(c[2], c[3], smooth(.66f, 1, t)); }
struct Rnd { int s; explicit Rnd(int n) : s(n * 9301 + 7) {} float operator()() { s = (s * 9301 + 49297) % 233280; return (float)s / 233280; } }; // the drawings' own

const Rgb FIRE[4] = {hex(0xc22a08), hex(0xf4681a), hex(0xffb01e), hex(0xfff0a2)}, EARTH[4] = {hex(0x8a7564), hex(0xb9a690), hex(0xddcfb8), hex(0xfff5e0)},
          CLOUD[4] = {hex(0x8f8a86), hex(0xc3bdb6), hex(0xe6e0d6), hex(0xfffaf0)}, SOOT[4] = {hex(0x3a3634), hex(0x5a5552), hex(0x78726e), hex(0x989088)},
          HOT[4] = {hex(0xffa51c), hex(0xffc22e), hex(0xffdc5c), hex(0xfff3b0)}, SAND[4] = {hex(0xa8743e), hex(0xd2a062), hex(0xecc68c), hex(0xfff0cc)};

// balls that touch, as one body: a dark line and a light band around all of them, then each ball where it is outside the others
// (two of them meet in a plane). flat: how low they are pressed
struct Ball { V3 c; float r; };
// a corner worked out once for all the triangles that meet there; w 0: not in front of the camera
HdVertex corner(const View& v, V3 p, Rgb c) { HdVertex o{}; if (!v.place(p, o)) o.w = 0; paint(o, c); return o; }
void tri(const HdVertex& a, const HdVertex& b, const HdVertex& c) { if (a.w > 0 && b.w > 0 && c.w > 0) { const HdVertex q[3] = {a, b, c}; s_out.insert(s_out.end(), q, q + 3); } }

template <class Paint> // colour of a place and where it faces
void balls(const View& v, std::vector<Ball> b, float flat, const Paint& colour, Rgb dark, Rgb light, float wd, float wl) {
    if (b.empty()) return;
    const V3 eye = {v.eye.x, v.eye.y / flat, v.eye.z};
    auto back = [&](V3 p) { return V3{p.x, p.y * flat, p.z}; };
    for (Ball& k : b) k.c.y /= flat;
    std::sort(b.begin(), b.end(), [&](const Ball& p, const Ball& q) { return len(p.c - eye) > len(q.c - eye); });
    struct Axes { V3 e; float away; int n, turn; }; // turn: where its directions around the eye's begin
    static std::vector<V3> turns;
    static std::vector<Axes> axes;
    turns.clear(); axes.clear();
    for (const Ball& k : b) {
        const V3 e = unit(eye - k.c), u = unit(cross(e, {0, 1, 0.01f})), w = cross(u, e);
        const int n = std::clamp((int)(k.r / v.line(back(k.c), 1) * 2.2f) + 8, 12, 40);
        axes.push_back({e, std::acos(std::clamp(k.r / std::max(k.r + 1, len(eye - k.c)), 0.f, 1.f)), n, (int)turns.size()});
        for (int i = 0; i < n; i++) { const float f = TAU * (float)i / (float)n; turns.push_back(u * std::cos(f) + w * std::sin(f)); }
    }
    static std::vector<HdVertex> rim;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < b.size(); i++) {
            const Axes& a = axes[i];
            const float r = b[i].r + v.line(back(b[i].c), (pass ? wl : wd) * PX), co = std::cos(a.away) * r, si = std::sin(a.away) * r;
            const Rgb c = pass ? light : dark;
            const HdVertex mid = corner(v, back(b[i].c), c);
            rim.clear();
            for (int k = 0; k < a.n; k++) rim.push_back(corner(v, back(b[i].c + a.e * co + turns[(size_t)(a.turn + k)] * si), c));
            for (int k = 0; k < a.n; k++) tri(mid, rim[(size_t)k], rim[(size_t)((k + 1) % a.n)]);
        }
    struct Cut { V3 n; float d; };
    struct Spot { V3 p; unsigned out; HdVertex o; bool made; }; // out: beyond which cuts
    static std::vector<Cut> cuts;
    static std::vector<Spot> spots;
    static std::vector<V3> p, q;
    for (size_t i = 0; i < b.size(); i++) {
        const Axes& a = axes[i];
        cuts.clear(); spots.clear();
        for (size_t j = 0; j < b.size() && cuts.size() < 32; j++) {
            const V3 d = b[j].c - b[i].c;
            const float l = len(d);
            if (j == i || l >= b[i].r + b[j].r || (l < 1e-3f && j < i)) continue;
            cuts.push_back({d, (dot(d, d) + b[i].r * b[i].r - b[j].r * b[j].r) / 2});
        }
        const int rings = std::max(3, a.n / 4);
        for (int r = 0; r <= rings; r++) {
            const float off = a.away * (float)r / (float)rings, co = std::cos(off) * b[i].r, si = std::sin(off) * b[i].r;
            for (int k = 0; k < a.n; k++) {
                Spot s{a.e * co + turns[(size_t)(a.turn + k)] * si, 0, {}, false};
                for (size_t c = 0; c < cuts.size(); c++) if (dot(s.p, cuts[c].n) > cuts[c].d) s.out |= 1u << c;
                spots.push_back(s);
            }
        }
        auto drawn = [&](V3 s) { V3 n = s; n.y /= flat; const V3 at = back(b[i].c + s); return corner(v, at, colour(at, unit(n))); };
        auto seen = [&](Spot& s) -> const HdVertex& { if (!s.made) { s.o = drawn(s.p); s.made = true; } return s.o; };
        for (int r = 0; r < rings; r++) for (int k = 0; k < a.n; k++) {
            const size_t o = (size_t)(r * a.n), k1 = (size_t)((k + 1) % a.n);
            Spot* s[4] = {&spots[o + (size_t)k], &spots[o + (size_t)(a.n + k)], &spots[o + (size_t)a.n + k1], &spots[o + k1]};
            const int m = r ? 4 : 3;
            unsigned all = ~0u, any = 0;
            for (int c = 0; c < m; c++) { all &= s[c]->out; any |= s[c]->out; }
            if (all) continue; // within another ball
            if (!any) {
                for (int c = 2; c < m; c++) { const HdVertex x = seen(*s[0]), y = seen(*s[c - 1]); tri(x, y, seen(*s[c])); }
                continue;
            }
            p.clear();
            for (int c = 0; c < m; c++) p.push_back(s[c]->p);
            for (size_t c = 0; c < cuts.size() && p.size() > 2; c++) {
                if (!(any >> c & 1)) continue;
                q.clear();
                for (size_t g = 0; g < p.size(); g++) {
                    const V3 f = p[g], h = p[(g + 1) % p.size()];
                    const float df = dot(f, cuts[c].n) - cuts[c].d, dh = dot(h, cuts[c].n) - cuts[c].d;
                    if (df <= 0) q.push_back(f);
                    if ((df < 0 && dh > 0) || (df > 0 && dh < 0)) q.push_back(f + (h - f) * (df / (df - dh)));
                }
                p.swap(q);
            }
            if (p.size() < 3) continue;
            const HdVertex first = drawn(p[0]);
            HdVertex last = drawn(p[1]);
            for (size_t c = 2; c < p.size(); c++) { const HdVertex next = drawn(p[c]); tri(first, last, next); last = next; }
        }
    }
}
auto cloud(const Rgb (&c)[4], float heat) {
    return [&c, heat](V3, V3 n) {
        const float t = .5f + .5f * dot(n, LIGHT);
        if (heat <= 0) return ramp(c, t * .92f);
        static const Rgb hot[4] = {FIRE[0], bright(FIRE[0], 1.15f), FIRE[1], bright(FIRE[1], 1.12f)};
        return mix(ramp(c, t * .92f), ramp(hot, std::clamp(t * .85f + .12f, 0.f, 1.f)), std::clamp(heat, 0.f, 1.f));
    };
}

// a solid at p, k units for one of its own, turned
struct Pose {
    V3 p; float k;
    V3 x, y, z; // the world is seen in a mirror (up for down), so the third is not x cross y but its opposite
    Pose(V3 at, float size, float c, float s) : p(at), k(size), x{c, 0, s}, y{0, 1, 0}, z{s, 0, -c} {} // upright, its front turned
    Pose(V3 at, float size, V3 up) : p(at), k(size), x(unit(cross(up, std::fabs(up.y) < .95f ? V3{0, 1, 0} : V3{1, 0, 0}))), y(up), z(cross(up, x)) {} // its top that way
    V3 out(V3 a) const { return x * a.x + y * a.y + z * a.z; }
    V3 to(V3 a) const { return p + out(a) * k; }
    V3 from(V3 w) const { const V3 a = (w - p) * (1 / k); return {dot(a, x), dot(a, y), dot(a, z)}; }
};
void solid(const View& v, const Solid& s, const Pose& at) {
    const V3 eye = at.from(v.eye);
    const float w = v.line(at.p, hd_ink()) / at.k;
    const Rgb ink = {13, 13, 14};
    for (const Hull& h : s.hulls) // the line around all of it
        for (size_t i = 0; i < h.t.size(); i++) {
            const auto& t = h.t[i];
            const V3 a = h.p[(size_t)t[0]] + h.out[(size_t)t[0]] * w;
            if (dot(h.face[i], eye - a) >= 0) continue;
            tri(v, at.to(a), ink, at.to(h.p[(size_t)t[1]] + h.out[(size_t)t[1]] * w), ink, at.to(h.p[(size_t)t[2]] + h.out[(size_t)t[2]] * w), ink);
        }
    static std::vector<int> order;
    order.clear();
    s.order(eye, order);
    for (int i : order) {
        const Tri& t = s.t[(size_t)i];
        if ((dot(t.face, eye - t.p[0]) > 0) == t.ink) continue;
        Rgb c[3] = {ink, ink, ink};
        if (!t.ink) for (int k = 0; k < 3; k++) { const Part& q = s.parts[(size_t)t.part]; c[k] = bright(q.c, q.low + (1.03f - q.low) * smooth(-.35f, .85f, dot(at.out(unit(t.n[k])), LIGHT))); }
        tri(v, at.to(t.p[0]), c[0], at.to(t.p[1]), c[1], at.to(t.p[2]), c[2]);
    }
}

V3 on_ground(float x, float z) { return {x, ground(x, z) + 3, z}; }
void shade(const View& v, V3 p, float rx, float rz) { // hd_model_shade()'s, round
    static const float FAR_[4] = {0, 0.16f, 0.62f, 1}, DARK[4] = {1, 1, 0.655f, 0};
    part(2);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 24; k++) {
        auto at = [&](int ring, int a) { const float f = (float)a * TAU / 24; return on_ground(p.x + rx * FAR_[ring] * std::cos(f), p.z + rz * FAR_[ring] * std::sin(f)); };
        auto c = [&](int ring) { return Rgb{52 * DARK[ring], 58 * DARK[ring], 40 * DARK[ring]}; };
        tri(v, at(r, k), c(r), at(r + 1, k), c(r + 1), at(r + 1, k + 1), c(r + 1));
        if (r) tri(v, at(r, k), c(r), at(r + 1, k + 1), c(r + 1), at(r, k + 1), c(r));
    }
}
void band(const View& v, V3 p, float r0, float r1, Rgb c) { // on the ground
    const int n = 48;
    for (int k = 0; k < n; k++) {
        auto at = [&](float r, int a) { const float f = (float)a * TAU / n; return on_ground(p.x + r * std::cos(f), p.z + r * std::sin(f)); };
        tri(v, at(r0, k), c, at(r1, k), c, at(r1, k + 1), c);
        if (r0 > 0) tri(v, at(r0, k), c, at(r1, k + 1), c, at(r0, k + 1), c);
    }
}

// round bodies about a line, straight or bent: flames, balls of fire, beams
struct Tube { std::vector<V3> c; std::vector<float> r; V3 axis; };
template <class Paint>
void tubes(const View& v, const std::vector<Tube>& all, int n, const Paint& colour, Rgb dark, Rgb light, float wd, float wl) {
    struct Spot { V3 p, n; HdVertex o; };
    static std::vector<Spot> p, q;
    static std::vector<V3> sides;
    for (int pass = 0; pass < 3; pass++) for (const Tube& t : all) {
        const V3 u = unit(cross(t.axis, std::fabs(t.axis.y) < .9f ? V3{0, 1, 0} : V3{1, 0, 0})), w = cross(t.axis, u);
        const size_t m = t.c.size();
        const float grow = pass == 2 ? 0 : v.line(t.c[m / 2], (pass ? wl : wd) * PX);
        sides.clear();
        for (int k = 0; k < n; k++) { const float f = TAU * (float)k / (float)n; sides.push_back(u * std::cos(f) + w * std::sin(f)); }
        for (size_t i = 0; i < m; i++) {
            const size_t a = i ? i - 1 : 0, b = std::min(m - 1, i + 1);
            const float along = dot(t.c[b] - t.c[a], t.axis), out = t.r[b] - t.r[a], l = std::max(1e-6f, std::hypot(along, out));
            q.clear();
            for (const V3& side : sides) {
                const V3 normal = side * (along / l) + t.axis * (-out / l), at = t.c[i] + side * t.r[i] + normal * grow;
                q.push_back({at, normal, corner(v, at, pass == 2 ? colour(at, normal) : pass ? light : dark)});
            }
            if (i) for (size_t j = 0; j < q.size(); j++) {
                const size_t o = (j + 1) % q.size();
                const V3 face = p[j].n + p[o].n + q[j].n + q[o].n;
                if ((dot(face, v.eye - q[j].p) > 0) != (pass == 2)) continue; // of the outline the far side is enough
                tri(p[j].o, p[o].o, q[o].o);
                tri(p[j].o, q[o].o, q[j].o);
            }
            p.swap(q);
        }
    }
}

// ---------------------------------------------------------------- the effects
const float ITEM_K = 122; // the game's icon is 256 high
float turning() { return (float)(g_dbg_frames % 400) * TAU / 400; }

void draw_item(const Fx& f) {
    // it turns before the camera, slower while its front is seen (big slap's back is a star like any other)
    const float t = turning(), a = std::atan2(f.view.eye.x - f.at.x, f.at.z - f.view.eye.z) + t - .7f * std::sin(t);
    part(0);
    solid(f.view, power_up(f.what), {f.at, ITEM_K, std::cos(a), std::sin(a)});
}

void draw_blast(const Fx& f) {
    const float k = f.size, t = f.t;
    Rnd q(11);
    const V3 c = f.at + V3{0, k * lin(.45f, .95f, ease(t)), 0};
    std::vector<Ball> l;
    for (int i = 0; i < 8; i++) {
        const float a = (float)i * TAU / 8 + .3f + (q() - .5f) * .7f, s = .66f + q() * .62f, e = .78f + q() * .22f, g = t < .18f ? t / .18f : 1, u = (t - .5f) / .5f / e;
        const float r = k * lin(.30f, .56f, ease(t * 2.2f)) * s * (t < .5f ? 1 : std::clamp(1 - u * u, 0.f, 1.f)), d = k * lin(.12f, .78f, ease(t * 1.3f)) * (i % 2 ? 1 : .72f);
        if (r <= .02f * k) continue;
        const float up = i % 2 ? -.26f + q() * .24f : .22f + q() * .42f;
        l.push_back({c + V3{std::cos(a) * d, up * k * ease(t * 2) + t * .25f * k, std::sin(a) * d}, r * g});
    }
    const float u = (t - .45f) / .45f, r0 = k * lin(.45f, .72f, ease(t * 2)) * (t < .45f ? 1 : std::clamp(1 - u * u, 0.f, 1.f));
    if (r0 > .02f * k) l.push_back({c + V3{0, .15f * k, 0}, r0});
    const float h = std::clamp(1 - (t - .44f) / .10f, 0.f, 1.f);
    part(0);
    balls(f.view, l, 1, cloud(EARTH, h), hex(h > .5f ? 0x7a1606 : 0x5a4636), hex(h > .5f ? 0xffb23e : 0xfff3dc), 9, 5.5f);
    const float z = t < .1f ? .72f : lin(.80f, 0, std::pow(std::clamp((t - .1f) / .55f, 0.f, 1.f), 1.7f)); // the hot heart, before it
    if (z <= .06f) return;
    const V3 e = unit(f.view.eye - c), m = c + e * (k * 1.15f);
    const float R = k * lin(.4f, .95f, ease(t * 2)) * z;
    for (Ball& b : l) b = {c + (b.c - c) * (.86f * z) + e * (k * 1.15f) + V3{0, -.04f * k, 0}, b.r * z};
    balls(f.view, l, 1, [&](V3 p, V3) { const V3 r = p - m; return ramp(HOT, std::clamp(1.02f - len(r - e * dot(r, e)) / R * .92f, 0.f, 1.f)); }, hex(0xc23c06), hex(0xfff0a0), 6.6f, 3.6f);
}
void draw_scorch(const Fx& f) {
    static const struct { float r; unsigned c; } S[3] = {{1, 0x3a2413}, {.955f, 0xb98352}, {.89f, 0x6e4526}};
    const float u = (f.t - .72f) / .28f, k = f.size * 1.15f * ease(f.t * 4) * (f.t < .72f ? 1 : std::max(0.f, 1 - u * u));
    part(0);
    for (const auto& s : S) for (int r = 0; r < 3; r++) band(f.view, f.at, s.r * k * (float)r / 3, s.r * k * (float)(r + 1) / 3, hex(s.c)); // rings: it follows the ground
}

float puff_size(const Fx& f) { const float u = (f.t - .3f) / .7f; return f.size * (f.t < .3f ? 1 : std::clamp(1 - u * u, 0.f, 1.f)); }
void puff(const Fx& f, std::vector<Ball>& l) { // each is a small cloud; its balls go one after the other
    Rnd q(f.seed);
    for (int i = 0; i < 5; i++) {
        const float a = (float)i * TAU / 5 + q() * 1.2f, e = .72f + q() * .28f, u = (f.t - .3f) / .7f / e, d = f.size * lin(.34f, .56f, ease(f.t)), up = (q() - .4f) * .5f * f.size;
        const float r = f.size * .58f * (.8f + q() * .4f) * (f.t < .3f ? 1 : std::clamp(1 - u * u, 0.f, 1.f));
        if (r > 3) l.push_back({f.at + V3{std::cos(a) * d, up, std::sin(a) * d}, r});
    }
}
void draw_smoke(const Fx& f) {
    std::vector<Ball> l;
    float heat = 0;
    for (int i : f.with) { const Fx& p = s_sent[(size_t)i]; const float r = puff_size(p); if (r > 4) { puff(p, l); heat = std::max(heat, p.heat); } }
    const Rgb line = mix(hex(f.what ? 0x1e1b1a : 0x66605c), hex(0x7a1606), heat), light = mix(hex(f.what ? 0xa8a098 : 0xffffff), hex(0xffb23e), heat);
    part(0);
    balls(f.view, l, 1, cloud(f.what ? SOOT : CLOUD, heat), line, light, 7, 4);
}

void draw_dust(const Fx& f, bool front) { // the half behind the crate, or before it
    Rnd q(6);
    const float k = f.size, t = f.t;
    std::vector<Ball> l;
    for (int i = 0; i < 10; i++) {
        const float a = (float)i * TAU / 10, e = .7f + q() * .3f, u = (t - .25f) / .75f / e;
        const float r = k * lin(.12f, .26f, ease(t * 2)) * (.8f + q() * .4f) * (t < .25f ? 1 : std::clamp(1 - u * u, 0.f, 1.f)), d = k * lin(.45f, 1.05f, ease(t));
        const V3 o = {std::cos(a) * d, 0, std::sin(a) * d}, e2 = f.view.eye - f.at;
        if (r > .015f * k && (o.x * e2.x + o.z * e2.z >= 0) == front) l.push_back({f.at + o + V3{0, r * .7f, 0}, r});
    }
    part(0);
    balls(f.view, l, .85f, cloud(SAND, 0), hex(0x7a4e24), hex(0xfff0cc), 6.4f, 3.6f);
}

struct Tongue { float x, back, y, r, h, bend, phase; };
void draw_flames(const Fx& f, bool front) { // tongues behind the unit, before it, and one on its head
    static const Tongue BACK[4] = {{-.98f, .35f, 0, .62f, 2.7f, -.30f, 0}, {-.48f, .95f, 0, .72f, 4.0f, .34f, .35f}, {.40f, .95f, 0, .76f, 4.5f, -.36f, .7f}, {1.02f, .35f, 0, .62f, 3.1f, .32f, .15f}},
                        FRONT[4] = {{-1.24f, -1.00f, 0, .40f, 2.30f, -.26f, .5f}, {-.44f, -1.75f, 0, .34f, 1.75f, .22f, .05f}, {.50f, -1.72f, 0, .36f, 1.90f, -.22f, .6f}, {1.26f, -1.00f, 0, .41f, 2.35f, .28f, .85f}},
                        HEAD[1] = {{.04f, 0, 3.02f, .34f, 1.25f, .26f, .4f}};
    const float k = f.size, t = (float)(g_dbg_frames % 100) / 50;
    const V3 e = unit(f.view.eye - f.at), away = unit({-e.x, 0, -e.z}), side = unit(cross(e, {0, 1, 0})) * -1;
    // the drawings look down by 39 degrees, the game's camera by more: they lean back by the rest and are seen as drawn
    const float lean = std::clamp(std::asin(e.y) - .68f, 0.f, .7f);
    const V3 up = V3{0, std::cos(lean), 0} + away * std::sin(lean);
    auto set = [&](const Tongue* l, int n, float tall) { // tall: those behind have to show over the head
        std::vector<Tube> outer, heart;
        for (int i = 0; i < n; i++) {
            const Tongue& q = l[i];
            const float w = std::sin(TAU * (t * 2 + q.phase)), h = q.h * tall * (1 + .13f * w) * f.heat, r = q.r * std::sqrt(tall * f.heat), al = std::asin(std::min(.95f, r / std::max(r * 1.1f, h - r))), bend = q.bend + .10f * std::sin(TAU * (t * 2 + q.phase + .3f));
            std::vector<P2> p;
            for (int s = 0; s <= 6; s++) { const float a = lin(-PI / 2, al, (float)s / 6); p.push_back({r * std::cos(a), r + r * std::sin(a)}); }
            for (int s = 1; s <= 5; s++) p.push_back({std::max(.012f, r * std::cos(al) * (1 - (float)s / 5)), lin(r + r * std::sin(al), h, (float)s / 5)});
            const V3 foot = f.at + side * (q.x * std::sqrt(tall) * k) + away * (q.back * k) + V3{0, q.y * k, 0};
            for (int in = 0; in < 2; in++) {
                const float z = in ? .60f : 1;
                const V3 c = in ? foot + e * (r * 1.05f * k) - up * (r * .10f * k) : foot;
                Tube b;
                b.axis = up;
                for (const P2& s : p) {
                    const float u = std::clamp((s[1] - r) / (h - r), 0.f, 1.f), d = bend * z * std::sin(u * PI * .9f) * u * 1.6f;
                    b.c.push_back(c + side * (d * k) + up * (s[1] * z * k)); b.r.push_back(s[0] * z * k);
                }
                (in ? heart : outer).push_back(b);
            }
        }
        tubes(f.view, outer, 14, [&](V3 p, V3) { return mix(mix(FIRE[1], FIRE[2], .25f), mix(FIRE[0], FIRE[1], .35f), smooth(0, .9f, dot(p - f.at, up) / (k * 4.4f))); }, hex(0x8a1c06), hex(0xffb23e), 7, 4);
        tubes(f.view, heart, 12, [&](V3 p, V3) { return ramp(HOT, std::clamp(1 - dot(p - f.at, up) / (k * 3.2f), 0.f, 1.f)); }, hex(0xd2500c), hex(0xfff0a0), 5.4f, 3);
    };
    part(0);
    if (!front) { set(BACK, 4, 1.4f); return; }
    set(FRONT, 4, 1);
    set(HEAD, 1, 1);
}

void draw_stars(const Fx& f, bool front) {
    const float k = f.size, t = turning() * 4;
    const V3 e = f.view.eye - f.at;
    const float yaw = std::atan2(e.x, -e.z);
    part(0);
    for (int i = 0; i < 5; i++) {
        const float a = (float)i * TAU / 5 + t, y = yaw + .35f * std::sin(a);
        const V3 o = {std::cos(a) * 1.02f * k, 0, std::sin(a) * 1.02f * k};
        if ((o.x * e.x + o.z * e.z >= 0) != front) continue;
        solid(f.view, power_up(STAR), {f.at + o + V3{0, k * (3.65f + .10f * std::sin(a * 2)), 0}, k * f.heat, std::cos(y), std::sin(y)});
    }
}

void draw_ice(const Fx& f) { // a clear block with flat sides
    static const float R[4][2] = {{1.55f, -.02f}, {1.72f, .5f}, {1.5f, 2.5f}, {.95f, 3.75f}};
    const float k = f.size;
    auto at = [&](int r, int i) { const float a = -((float)(i & 7) + .5f) * PI / 4, q = R[r][0] * (i & 1 ? 1.06f : .96f) * k; return f.at + V3{q * std::cos(a), R[r][1] * k, q * std::sin(a)}; };
    const V3 mid = f.at + V3{0, 1.9f * k, 0};
    bool seen[4][8];
    auto face = [&](std::initializer_list<V3> p) {
        const V3* q = p.begin();
        V3 n = unit(cross(q[1] - q[0], q[2] - q[0]));
        if (dot(n, q[0] - mid) < 0) n = n * -1;
        if (dot(n, f.view.eye - q[0]) <= 0) return false;
        const float l = .5f + .5f * dot(n, LIGHT);
        const Rgb c = mix({26, 117, 204}, mix({115, 209, 250}, {237, 252, 255}, smooth(.55f, 1, l)), smooth(.1f, .6f, l));
        part(3, lin(.62f, .34f, smooth(.2f, .6f, l)) + .22f * smooth(.8f, 1, l));
        for (size_t i = 2; i < p.size(); i++) tri(f.view, q[0], c, q[i - 1], c, q[i], c);
        return true;
    };
    for (int r = 0; r < 3; r++) for (int i = 0; i < 8; i++) seen[r][i] = face({at(r, i), at(r, i + 1), at(r + 1, i + 1), at(r + 1, i)});
    const bool top = face({at(3, 0), at(3, 1), at(3, 2), at(3, 3), at(3, 4), at(3, 5), at(3, 6), at(3, 7)});
    part(0);
    for (int pass = 0; pass < 2; pass++) {
        auto edge = [&](V3 a, V3 b) {
            const V3 s = unit(cross(b - a, f.view.eye - a)) * ((pass ? .034f : .058f) * k), d = unit(b - a) * ((pass ? .02f : .04f) * k);
            const Rgb c = hex(pass ? 0xeafaff : 0x1a6cae);
            tri(f.view, a + s - d, c, b + s + d, c, b - s + d, c);
            tri(f.view, a + s - d, c, b - s + d, c, a - s - d, c);
        };
        for (int i = 0; i < 8; i++) {
            for (int r = 0; r < 3; r++) if (seen[r][i] || seen[r][(i + 7) & 7]) edge(at(r, i), at(r + 1, i));
            for (int r = 0; r < 4; r++) if ((r < 3 && seen[r][i]) || (r && seen[r - 1][i]) || (r == 3 && top)) edge(at(r, i), at(r, i + 1));
        }
    }
}

// a clear dome: paler and thicker towards its border. Triangles are cut where the border's bands begin; the rest is laid on
// in steps of thickness
void draw_dome(const Fx& f) {
    const float k = f.size, Yk = k * .30f, R = k * .88f, top = k * 1.10f, hit = f.heat;
    std::vector<P2> prof;
    for (int i = 0; i <= 8; i++) { const float a = -.34f * (1 - (float)i / 8); prof.push_back({R * std::cos(a), Yk + Yk / std::sin(.34f) * std::sin(a)}); }
    for (int i = 1; i <= 26; i++) { const float a = (float)i / 26 * PI / 2; prof.push_back({R * std::cos(a), Yk + top * std::sin(a)}); }
    struct C { V3 p; float f; };
    const int N = 72, STEPS = 24;
    std::vector<std::array<C, 3>> level[STEPS + 1], rim[2];
    std::vector<std::vector<C>> g(prof.size());
    for (size_t i = 0; i < prof.size(); i++) {
        const P2 a = prof[i ? i - 1 : 0], b = prof[std::min(prof.size() - 1, i + 1)];
        for (int j = 0; j < N; j++) {
            const float t = TAU * (float)j / N;
            const V3 p = f.at + V3{prof[i][0] * std::cos(t), prof[i][1], prof[i][0] * std::sin(t)}, n = unit({(b[1] - a[1]) * std::cos(t), a[0] - b[0] + (i + 1 == prof.size() ? 1.f : 0.f), (b[1] - a[1]) * std::sin(t)});
            g[i].push_back({p, dot(n, unit(f.view.eye - p))});
        }
    }
    const float F1 = std::sqrt(1 - .95f * .95f), F2 = std::sqrt(1 - .986f * .986f);
    auto thick = [&](const C& c) {
        const float s = smooth(.50f, 1, std::sqrt(std::max(0.f, 1 - c.f * c.f)));
        return std::clamp(std::max(lin(.16f, .62f, s) + hit * .35f, lin(.62f, .16f, smooth(.10f, .62f, (c.p.y - f.at.y) / k))), 0.f, 1.f);
    };
    auto cut = [](const std::vector<C>& p, float at, bool above) {
        std::vector<C> o;
        for (size_t i = 0; i < p.size(); i++) {
            const C a = p[i], b = p[(i + 1) % p.size()];
            const float x = (a.f - at) * (above ? 1.f : -1.f), y = (b.f - at) * (above ? 1.f : -1.f);
            if (x >= 0) o.push_back(a);
            if ((x < 0) != (y < 0)) { const float t = x / (x - y); o.push_back({a.p + (b.p - a.p) * t, a.f + (b.f - a.f) * t}); }
        }
        return o;
    };
    auto fan = [](std::vector<std::array<C, 3>>& to, const std::vector<C>& p) { for (size_t i = 2; i < p.size(); i++) to.push_back({p[0], p[i - 1], p[i]}); };
    for (size_t i = 0; i + 1 < prof.size(); i++) for (int j = 0; j < N; j++) for (int h = 0; h < 2; h++) {
        const C &a = g[i][(size_t)j], &b = g[i][(size_t)((j + 1) % N)], &c = g[i + 1][(size_t)((j + 1) % N)], &d = g[i + 1][(size_t)j];
        const std::vector<C> t = h ? std::vector<C>{a, c, d} : std::vector<C>{a, b, c}, in = cut(t, 0, true);
        if (in.size() < 3) continue;
        for (const std::vector<C>& m = cut(in, F1, true); m.size() >= 3;) { float s = 0; for (const C& e : m) s += thick(e); fan(level[(int)(s / (float)m.size() * STEPS + .5f)], m); break; }
        const std::vector<C> r = cut(in, F1, false);
        if (r.size() >= 3) { fan(rim[0], cut(r, F2, true)); fan(rim[1], cut(r, F2, false)); }
    }
    auto colour = [&](const C& c) { const float s = smooth(.50f, 1, std::sqrt(std::max(0.f, 1 - c.f * c.f))); return mix(mix({76, 189, 247}, {13, 107, 219}, s), {191, 242, 255}, hit * .6f); };
    for (int i = 1; i <= STEPS; i++) if (!level[i].empty()) { part(3, (float)i / STEPS); for (const auto& t : level[i]) tri(f.view, t[0].p, colour(t[0]), t[1].p, colour(t[1]), t[2].p, colour(t[2])); }
    part(3, .95f);
    const Rgb pale = {158, 230, 255}, deep = {8, 56, 143};
    for (const auto& t : rim[0]) tri(f.view, t[0].p, pale, t[1].p, pale, t[2].p, pale);
    part(0);
    for (const auto& t : rim[1]) tri(f.view, t[0].p, deep, t[1].p, deep, t[2].p, deep);
}
void draw_dome_foot(const Fx& f) {
    part(3, .22f); band(f.view, f.at, .30f * f.size, .83f * f.size, hex(0x2f9df0));
    part(0); band(f.view, f.at, .83f * f.size, .90f * f.size, hex(0xa6e6ff)); band(f.view, f.at, .90f * f.size, .94f * f.size, hex(0x083a8c));
}

// the sight: four pieces and four arrows on the ground round the target, a pointer over a locked one
const Rgb (&sight_colours(int what))[4] {
    static const Rgb C[3][4] = {{hex(0xa05c04), hex(0xf5b01c), hex(0xffd22e), hex(0xfff3ae)}, {hex(0x9a4204), hex(0xf58a14), hex(0xffb01e), hex(0xffeaa0)},
                                {hex(0x0a4a94), hex(0x1f97e6), hex(0x62c6f6), hex(0xd8f6ff)}};
    return C[what & 2 ? 2 : what & 1];
}
void bodies(const View& v, const std::vector<std::pair<const Solid*, std::function<V3(V3)>>>& all, const Rgb (&c)[4], float unit_size) { // one line around all, then each
    for (int pass = 0; pass < 2; pass++) for (const auto& [s, to] : all) for (const Hull& h : s->hulls) {
        const V3 mid = to({0, 0, 0});
        const float w = v.line(mid, (pass ? 3.4f : 6.5f) * PX) / unit_size;
        for (size_t i = 0; i < h.t.size(); i++) {
            const auto& t = h.t[i];
            V3 p[3];
            for (int k = 0; k < 3; k++) p[k] = to(h.p[(size_t)t[(size_t)k]] + h.out[(size_t)t[(size_t)k]] * w);
            if (dot(to(h.face[i]) - mid, v.eye - p[0]) >= 0) continue;
            const Rgb q = c[pass ? 3 : 0];
            tri(v, p[0], q, p[1], q, p[2], q);
        }
    }
    std::vector<int> order;
    for (const auto& [s, to] : all) {
        const V3 mid = to({0, 0, 0});
        std::vector<std::pair<float, int>> far_;
        for (int i = 0; i < (int)s->t.size(); i++) {
            const Tri& t = s->t[(size_t)i];
            const V3 p = to(t.p[0]);
            if (!t.ink && dot(to(t.face) - mid, v.eye - p) > 0) far_.push_back({-len(v.eye - to((t.p[0] + t.p[1] + t.p[2]) * (1 / 3.f))), i});
        }
        std::sort(far_.begin(), far_.end());
        for (const auto& k : far_) {
            const Tri& t = s->t[(size_t)k.second];
            const float l = .5f + .5f * dot(unit(to(t.face) - mid), LIGHT);
            const Rgb q = bright(mix(c[1], c[2], smooth(.45f, .95f, l)), lin(.72f, 1, smooth(.2f, .7f, l)));
            tri(v, to(t.p[0]), q, to(t.p[1]), q, to(t.p[2]), q);
        }
    }
}
void draw_sight_ring(const Fx& f) {
    static const Solid arc_ = [] {
        std::vector<P2> q;
        const float A = .52f;
        for (int i = 0; i <= 16; i++) { const float a = PI / 2 - A + 2 * A * (float)i / 16; q.push_back({std::cos(a), std::sin(a)}); }
        for (int i = 0; i <= 16; i++) { const float a = PI / 2 + A - 2 * A * (float)i / 16; q.push_back({.8f * std::cos(a), .8f * std::sin(a)}); }
        return slab(q, .12f, .03f);
    }(), tip = slab({{0, .60f}, {.19f, .92f}, {-.19f, .92f}}, .12f, .03f);
    std::vector<std::pair<const Solid*, std::function<V3(V3)>>> all;
    const float y = ground(f.at.x, f.at.z), turn = f.what & 1 ? turning() : 0;
    for (int i = 0; i < 8; i++) {
        const float a = (float)i * PI / 4 + turn, c = std::cos(a), s = std::sin(a);
        all.push_back({i % 2 ? &tip : &arc_, [=, &f](V3 p) { return V3{f.at.x + (c * p.x - s * p.y) * f.size, y + 6 + (p.z + .08f) * f.size, f.at.z + (s * p.x + c * p.y) * f.size}; }});
    }
    part(0);
    bodies(f.view, all, sight_colours(f.what), f.size);
}
void draw_sight_pointer(const Fx& f) {
    static const Solid drop = [] { // four sides, a point below: two pyramids' worth of a turned profile
        Solid s;
        Hull h;
        const float P[2] = {.06f, .20f};
        h.p = {{0, -.40f, 0}};
        for (float y : P) for (int i = 0; i < 4; i++) { const float a = (float)i * PI / 2; h.p.push_back({.30f * std::sin(a), y, .30f * std::cos(a)}); }
        for (int i = 0; i < 4; i++) { const int a = 1 + i, b = 1 + (i + 1) % 4; h.t.push_back({0, b, a}); h.t.push_back({a, b, b + 4}); h.t.push_back({a, b + 4, a + 4}); }
        h.t.push_back({5, 6, 7}); h.t.push_back({5, 7, 8});
        for (auto& t : h.t) {
            V3 n = unit(cross(h.p[(size_t)t[1]] - h.p[(size_t)t[0]], h.p[(size_t)t[2]] - h.p[(size_t)t[0]]));
            if (dot(n, h.p[(size_t)t[0]] + h.p[(size_t)t[1]] + h.p[(size_t)t[2]]) < 0) n = n * -1;
            h.face.push_back(n);
            Tri q{};
            for (int k = 0; k < 3; k++) { q.p[k] = h.p[(size_t)t[(size_t)k]]; q.n[k] = n; }
            q.face = n;
            s.t.push_back(q);
        }
        for (V3 p : h.p) h.out.push_back(unit(p));
        s.parts.push_back({{255, 255, 255}, 1});
        s.hulls.push_back(h);
        return s;
    }();
    const float t = turning(), c = std::cos(t + .6f), s = std::sin(t + .6f), k = f.size, y = f.high + k * (.52f + .09f * std::sin((float)(g_dbg_frames % 50) * TAU / 50));
    part(0);
    bodies(f.view, {{&drop, [=, &f](V3 p) { return V3{f.at.x + (c * p.x - s * p.z) * k, y + p.y * k, f.at.z + (s * p.x + c * p.z) * k}; }}}, sight_colours(f.what), k);
}

// a wave: a ring that runs along the ground, a ball in its colours, bolts or splinters that run with it
const Rgb WAVES[5][3] = {{hex(0x0a3f9c), hex(0x2f8df2), hex(0xa8e4ff)}, {hex(0x4a158a), hex(0xa24cf0), hex(0xeac4ff)}, {hex(0x1b6a12), hex(0x5fd02c), hex(0xd4ff9a)},
                         {hex(0x1666a4), hex(0x6fd0f4), hex(0xeefcff)}, {hex(0x8a8478), hex(0xe8e2d2), hex(0xffffff)}};
enum { ELECTRIC, TELEPORT, POISON, COLD, WHITE };
float wave_ring(const Fx& f) { return f.high > 0 ? f.high : f.size * lin(.25f, 1.35f, ease(f.t)); }
void draw_wave_ring(const Fx& f) {
    const float r = wave_ring(f), w = f.size * (.42f * std::pow(1 - f.t, 1.2f) + .004f);
    const Rgb (&c)[3] = WAVES[f.what];
    part(0);
    band(f.view, f.at, std::max(0.f, r - w), r + w * .22f, c[0]);
    band(f.view, f.at, std::max(0.f, r - w * .80f), r, c[2]);
    band(f.view, f.at, std::max(0.f, r - w * .58f), std::max(0.f, r - w * .18f), c[1]);
}
void draw_wave(const Fx& f) {
    const Rgb (&c)[3] = WAVES[f.what];
    const float k = f.size, u = (f.t - .4f) / .45f, q = k * f.heat * lin(.35f, .85f, ease(f.t * 2)) * (f.t < .4f ? 1 : std::clamp(1 - u * u, 0.f, 1.f)), r = wave_ring(f) * 1.02f, h = k * .62f * (1 - f.t * f.t);
    const V3 e = f.view.eye - f.at;
    const float yaw = std::atan2(e.x, -e.z);
    const int n = f.what == ELECTRIC ? 6 : f.what == COLD ? 7 : 0;
    part(0);
    for (int front = 0; front < 2; front++) {
        for (int i = 0; i < n && h > .03f * k; i++) {
            const float a = (float)i * TAU / (float)n + .4f;
            const V3 o = {std::cos(a) * r, h * .8f, std::sin(a) * r};
            if ((o.x * e.x + o.z * e.z >= 0) == (front != 0)) solid(f.view, power_up(f.what == COLD ? SPIKE : BOLT), {f.at + o, h, std::cos(yaw), std::sin(yaw)});
        }
        if (!front && q > .03f * k)
            balls(f.view, {{f.at + V3{0, q * .62f, 0}, q}}, .86f, [&](V3, V3 m) { const float l = .5f + .5f * dot(m, LIGHT); return mix(mix(c[0], c[1], smooth(0, .55f, l)), c[2], smooth(.6f, 1, l) * .8f); }, c[0], c[2], 8, 4.6f);
    }
}

// ---------------------------------------------------------------- what is shot
void draw_shot(const Fx& f) { // a grenade turns over as it flies
    V3 up = f.to;
    if (f.what == GRENADE) {
        const V3 side = unit(cross(f.to, {0, 1, 0.01f}));
        const float a = (float)(g_dbg_frames % 60) * TAU / 60;
        up = unit(f.to * std::cos(a) + cross(side, f.to) * std::sin(a));
    }
    part(0);
    solid(f.view, power_up(f.what), Pose(f.at, f.size, up));
}

Tube drop(V3 p, V3 dir, float r, float h) { // a ball with a tail behind it
    Tube b;
    b.axis = dir * -1;
    const float al = std::asin(r / (h - r));
    for (int i = 0; i <= 12; i++) {
        const float a = i < 12 ? lin(-PI / 2, al, (float)i / 11) : 0;
        b.c.push_back(p + b.axis * (i < 12 ? r * std::sin(a) : h - r));
        b.r.push_back(i < 12 ? std::max(r * std::cos(a), .01f * r) : .02f * r);
    }
    return b;
}
void draw_fireball(const Fx& f) {
    const float k = f.size, w = std::sin((float)(g_dbg_frames % 24) * TAU / 24);
    const V3 e = unit(f.view.eye - f.at), side = unit(cross(f.to, e));
    part(0);
    tubes(f.view, {drop(f.at, f.to, .42f * k, (1.9f + .2f * w) * k), drop(f.at + side * (.24f * k) - f.to * (.2f * k), f.to, .28f * k, (1.35f - .15f * w) * k), drop(f.at - side * (.24f * k) - f.to * (.2f * k), f.to, .28f * k, (1.35f + .15f * w) * k)},
          16, [](V3, V3) { return bright(FIRE[1], 1.03f); }, hex(0x8a1c06), hex(0xffb23e), 8, 4.6f);
    const V3 c = f.at + e * (.5f * k);
    tubes(f.view, {drop(c, f.to, .27f * k, 1.05f * k)}, 14, [&](V3 p, V3) { return ramp(HOT, std::clamp(1 - len(p - c) / (.6f * k), 0.f, 1.f)); }, hex(0xd2500c), hex(0xfff0a0), 5.4f, 3);
}

void draw_muzzle(const Fx& f) { // a star of straight sides that faces the camera
    const V3 e = unit(f.view.eye - f.at), u = unit(cross(e, {0, 1, 0.01f})), w = cross(u, e);
    const float turn = (float)(f.seed % 7) * .15f;
    auto star = [&](V3 p, float r, Rgb fill, Rgb dark, Rgb light) {
        P2 q[12];
        for (int i = 0; i < 12; i++) { const float a = turn + (float)i * PI / 6, d = i % 2 ? r * .46f : r; q[i] = {d * std::cos(a), d * std::sin(a)}; }
        for (int pass = 0; pass < 3; pass++) {
            const float grow = pass == 2 ? 0 : f.view.line(p, (pass ? 3.f : 6.f) * PX);
            V3 o[12];
            for (int i = 0; i < 12; i++) { // each corner out by the line's width, measured from the sides
                const P2 &a = q[(i + 11) % 12], &b = q[i], &c = q[(i + 1) % 12];
                float nx = b[1] - a[1], ny = a[0] - b[0], mx = c[1] - b[1], my = b[0] - c[0];
                const float l = std::hypot(nx, ny), m = std::hypot(mx, my);
                nx /= l; ny /= l; mx /= m; my /= m;
                const float d = grow / std::max(.35f, 1 + nx * mx + ny * my);
                o[i] = p + u * (b[0] + (nx + mx) * d) + w * (b[1] + (ny + my) * d);
            }
            const Rgb c = pass == 2 ? fill : pass ? light : dark;
            for (int i = 0; i < 12; i++) tri(f.view, p, c, o[i], c, o[(i + 1) % 12], c);
        }
    };
    part(0);
    star(f.at, .8f * f.size, hex(0xff8f1c), hex(0x8a1c06), hex(0xffc24e));
    star(f.at + e * (.3f * f.size), .42f * f.size, hex(0xffe27a), hex(0xd2500c), hex(0xfff6c8));
}

enum { LASER, FREEZE, LIGHTNING, GREEN, PULSE };
void draw_beam(const Fx& f) { // a rod with the borders of a patch; lightning is the same rod in straight pieces
    static const Rgb C[5][3] = {{hex(0x8c0a78), hex(0xff48dc), hex(0xffd6f8)}, {hex(0x1666a4), hex(0x6fd0f4), hex(0xf2fdff)}, {hex(0x0a3f9c), hex(0x48a8ff), hex(0xecfaff)},
                                {hex(0x1b6a12), hex(0x5fd02c), hex(0xd4ff9a)}, {hex(0x8a2404), hex(0xff7a1c), hex(0xffe6a0)}};
    const Rgb (&c)[3] = C[f.what];
    const float r = f.size * f.heat;
    if (r < 2 || len(f.to - f.at) < 1) return;
    const V3 d = unit(f.to - f.at), side = unit(cross(d, f.view.eye - f.at));
    std::vector<V3> p = {f.at};
    if (f.seed) {
        Rnd q(f.seed);
        for (int i = 1; i < 7; i++) p.push_back(f.at + (f.to - f.at) * ((float)i / 7) + side * ((i % 2 ? 1.f : -1.f) * f.size * (1.6f + q() * 2.4f)));
    }
    p.push_back(f.to);
    std::vector<Tube> all;
    for (size_t i = 1; i < p.size(); i++) {
        Tube t;
        t.axis = unit(p[i] - p[i - 1]);
        for (int k = 0; k <= 4; k++) { const float a = (float)k * PI / 8; t.c.push_back(p[i - 1] - t.axis * (r * std::cos(a))); t.r.push_back(std::max(.02f * r, r * std::sin(a))); }
        for (int k = 4; k >= 0; k--) { const float a = (float)k * PI / 8; t.c.push_back(p[i] + t.axis * (r * std::cos(a))); t.r.push_back(std::max(.02f * r, r * std::sin(a))); }
        all.push_back(t);
    }
    part(0);
    tubes(f.view, all, 14, [&](V3 at, V3 n) { return mix(c[1], c[2], smooth(.72f, .90f, dot(n, unit(f.view.eye - at)))); }, c[0], c[2], 6, 2.6f);
}

// The map's rim hit by a unit or a shot: one thin ring on the plane of that side, as wide as the middle of the game's band,
// that fades as it grows. Pale on dark and on colours; between two bluish lines, to be seen on snow and on a pale sky too.
void draw_edge(const Fx& f) {
    const float fade = 1 - smooth(.25f, 1.05f, f.t), one = f.view.line(f.at, 1);
    const bool snow = hd_back_world() == HD_SNOW;
    const Rgb white = snow ? hex(0x86ccf6) : hex(0xffffff), blue = snow ? hex(0x2f8fd6) : hex(0x7dbbe6);
    const float half_ = std::max(20.f, one), line = std::max(10.f, one * .6f);
    const struct { float in, out; Rgb c; float a; } BANDS[] = {{-half_ - line, -half_, blue, .6f}, {-half_, half_, white, .75f}, {half_, half_ + line, blue, .6f}};
    const int n = 128;
    for (const auto& b : BANDS) {
        part(3, b.a * fade);
        auto at = [&](float off, int k) { // what would be under the ground's edge lies on it
            const float a = (float)k * TAU / n, r = f.size + off;
            V3 p = f.at + (f.what ? V3{0, 0, r * std::cos(a)} : V3{r * std::cos(a), 0, 0});
            p.y = std::max(p.y + r * std::sin(a), ground(p.x, p.z));
            return p;
        };
        for (int k = 0; k < n; k++) {
            tri(f.view, at(b.in, k), b.c, at(b.out, k), b.c, at(b.out, k + 1), b.c);
            tri(f.view, at(b.in, k), b.c, at(b.out, k + 1), b.c, at(b.in, k + 1), b.c);
        }
    }
}

// what is drawn after a packet: the effect itself, or what of it lies on the ground
enum { WHOLE = 0, BEHIND = 1 };
struct Due { int fx, how; };
std::unordered_map<u32, std::vector<Due>> s_before, s_after;
std::unordered_map<u32, std::vector<Flat>> s_pieces; // by the packet of their square

void lay(const Fx& f) { // the part of it on the ground
    switch (f.kind) {
    case ITEM: shade(f.view, f.at + V3{30, 0, -6}, 158, 140); break;
    case DOME: draw_dome_foot(f); break;
    case SIGHT: draw_sight_ring(f); break;
    case BLAST: if (f.at.y - ground(f.at.x, f.at.z) < f.size) draw_scorch(f); break; // in the air: no mark
    case WAVE: if (f.at.y - ground(f.at.x, f.at.z) < f.size) draw_wave_ring(f); break;
    default: break;
    }
}
void cut_squares(int views, bool under, const std::function<u32(int, int)>& square) {
    struct C { V3 p; Rgb c; };
    std::vector<C> p, q;
    for (const Flat& t : s_flat) {
        auto cell = [](float a, float b, float c, bool top) { return std::clamp((int)std::floor((top ? std::max({a, b, c}) : std::min({a, b, c})) / 512) + 32, 0, 63); };
        const int x0 = cell(t.p[0].x, t.p[1].x, t.p[2].x, false), x1 = cell(t.p[0].x, t.p[1].x, t.p[2].x, true), z0 = cell(t.p[0].z, t.p[1].z, t.p[2].z, false), z1 = cell(t.p[0].z, t.p[1].z, t.p[2].z, true);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
            const u32 at = square(views, z * 64 + x);
            if (!at || (under && !hd_ground_has(z * 64 + x))) continue;
            p.clear();
            for (int k = 0; k < 3; k++) p.push_back({t.p[k], t.c[k]});
            for (int side = 0; side < 4 && p.size() > 2; side++) {
                const float edge = (float)((side < 2 ? x : z) + side % 2 - 32) * 512, way = side % 2 ? -1.f : 1.f;
                auto in = [&](const C& c) { return ((side < 2 ? c.p.x : c.p.z) - edge) * way; };
                q.clear();
                for (size_t i = 0; i < p.size(); i++) {
                    const C &a = p[i], &b = p[(i + 1) % p.size()];
                    const float da = in(a), db = in(b);
                    if (da >= 0) q.push_back(a);
                    if ((da < 0) != (db < 0)) q.push_back({a.p + (b.p - a.p) * (da / (da - db)), mix(a.c, b.c, da / (da - db))});
                }
                p.swap(q);
            }
            for (size_t i = 2; i < p.size(); i++) s_pieces[at].push_back({{p[0].p, p[i - 1].p, p[i].p}, {p[0].c, p[i - 1].c, p[i].c}, t.how, t.a, t.v});
        }
    }
}

} // namespace

// ---------------------------------------------------------------- the game draws
void hd_fx_view(bool on) {
    if (s_view && !on)
        for (Fx& f : s_built) {
            if (f.views != s_views || (f.kind != BLAST && f.kind != WAVE && f.kind != SMOKE && f.kind != EDGE)) continue;
            const float r = f.kind == SMOKE ? f.size : f.size * 1.3f * (f.kind == WAVE ? f.heat : 1);
            for (const auto& o : s_drawn) {
                const u32 kind = mem_read32(o.first + 120);
                if (kind != 1 && !(kind == 3 && mem_read32(o.first + 184) == 100)) continue; // a buddy or a vehicle
                const V3 d = at_pos(o.first + 8) - f.at;
                if (f.kind == EDGE && (f.what ? d.x * (f.view.eye.x - f.at.x) : d.z * (f.view.eye.z - f.at.z)) < 0) continue; // seen from outside: behind it
                if (std::hypot(d.x, d.z) < r && std::fabs(d.y) < r + 300) f.inside.push_back(o.second);
            }
        }
    if (s_view && !on) { // its units are all drawn, and so are the sprites that tell how they are
        for (const auto& u : s_states) {
            const auto d = s_drawn.find(u.first);
            if (d == s_drawn.end()) continue;
            Fx f{};
            f.view = view_now(); f.views = s_views; f.obj = d->second;
            f.at = at_pos(u.first + 8);
            const u32 box = u.first + 104;
            f.size = 135 * (mem_read32(box + 16) == 1 ? 1.f : std::clamp((float)(s16)mem_read16(box + 52) / 170, 1.f, 4.f)); // a vehicle is larger
            for (int k = 0; k < 3; k++) {
                if (!(u.second & 1 << k)) continue;
                f.kind = k == 0 ? FLAMES : k == 1 ? STARS : ICE;
                f.heat = k == 0 ? lin(.55f, 1, std::clamp((float)((s32)mem_read32(u.first + 168) - 3200) / 1600, 0.f, 1.f)) : k == 1 ? std::clamp((float)mem_read16(u.first + 852) / 12, .1f, 1.f) : 1;
                if (s_built.size() < 1024) s_built.push_back(f);
            }
        }
    }
    s_view = on && hd_on();
    s_open = g_pgxp_skip = false;
    if (on) { s_views++; s_drawn.clear(); s_states.clear(); }
}

// A unit that walks against the rim makes a new wave every few steps. One ring at a time in a place: a wave that begins while
// another near it is still seen is left out, for as long as it lasts.
void hd_fx_edge(u32 r) {
    if (!s_view || s_open) return;
    struct Seen { V3 at; int step; bool drawn; u64 when; };
    static std::map<u32, Seen> waves;
    const V3 at = at_pos(r);
    const int step = mem_read16(r + 12);
    const float wide = (float)mem_read16(r + 16);
    for (auto w = waves.begin(); w != waves.end();) w = g_dbg_frames - w->second.when > 6 || g_dbg_frames < w->second.when ? waves.erase(w) : std::next(w);
    auto w = waves.find(r);
    if (w == waves.end() || w->second.step > step || len(w->second.at - at) > 1) {
        bool drawn = true;
        for (const auto& o : waves) if (o.first != r && o.second.drawn && len(o.second.at - at) < wide * 2) drawn = false;
        waves[r] = {at, step, drawn, g_dbg_frames};
        w = waves.find(r);
    }
    w->second.step = step; w->second.when = g_dbg_frames;
    open(w->second.drawn ? EDGE : LEFT_OUT, at);
    s_now.size = wide * ((float)step / 8 + .25f); // the game's band: from step / 8 to half more
    s_now.t = std::min(1.f, (float)step / 10.7f); // its colour, 128 - 12 a step, is gone then
    s_now.what = mem_read16(r + 14);              // the plane: 0 along x, 1 along z
}
void hd_fx_edge_end() { if (s_open && (s_now.kind == EDGE || s_now.kind == LEFT_OUT)) close(); }

void hd_fx_item(u32 object) { // a thing lying on the ground, with an icon (not a weapon)
    if (!s_view) return;
    close();
    const u32 what = mem_read32(object + 184);
    if (mem_read32(what + 4) != 0) return;
    static const s8 WHICH[23] = {HEART, AMMO, SPEED_UP, GUN_FRENZY, PUMPED_UP, AMMO_CACHE, SHIELD, JET_PACK, ROCKET_BOOTS, ROUND, BASE_REPAIR, TELEPORTER, GUN_FRENZY, SUPER_VISION, -1, -1, -1, BIG_SLAP, -1, -1, -1, RANDOM, BELL};
    const u32 item = mem_read32(what) - 62;
    if (item >= 23 || WHICH[item] < 0) return;
    open(ITEM, at_pos(object + 8) + V3{0, 128, 0});
    s_now.what = WHICH[item];
}
void hd_fx_item_end() { if (s_view) close(); }

void hd_fx_sprite(CPU* c) { // a sprite at a place: the shield is one, told by the picture, the way it is laid on and its size
    if (!s_view || s_open || c->r[6] != 3 || c->r[7] != 1 || (s32)c->r[5] < 600) return;
    const u32 col = mem_read32(c->r[29] + 16);
    open(DOME, at_pos(c->r[4]) + V3{0, -300, 0});
    s_now.size = 385 + (float)(c->r[5] - 600) * 0.06f;
    s_now.heat = (col & 0xFFFFFF) == 0x707070 ? 1.f : 0.f; // hit
}
void hd_fx_sprite_end(CPU*) { if (s_open && s_now.kind == DOME) close(); }

void hd_fx_sight(CPU* c) { // round the target a1; a2: 0 it can be locked, 1 it is, 2 no target
    if (!s_view || s_open || !c->r[5] || (c->r[6] & 0xFFFF) > 1) return;
    const u32 box = c->r[5] + 104, kind = mem_read32(box + 16);
    auto half = [&](u32 o) { return (float)(s16)mem_read16(box + o); };
    const V3 mid = {half(4), -half(6), half(8)};
    const float up = kind == 0 ? half(52) : kind == 1 ? half(54) / 2 : kind == 3 ? half(50) / 2 : 128, wide = kind <= 1 ? half(52) : std::max(half(48), half(52)) * .6f;
    open(SIGHT, mid);
    s_now.size = std::clamp(wide * 1.55f + 90, 200.f, 900.f);
    s_now.high = mid.y + up;
    s_now.what = (int)(c->r[6] & 1);
}
void hd_fx_sight_end(CPU*) {
    if (!s_open || s_now.kind != SIGHT) return;
    if (prim_pos() > s_now.lo && (mem_read32(0x80000000u | (s_now.lo + 4)) & 0xFF0000) > (mem_read32(0x80000000u | (s_now.lo + 4)) & 0xFF) << 16) s_now.what |= 2; // blue: one's own side
    close();
}

void hd_fx_wave(CPU* c) { // a wave of pressure: kinds 0 and 4 are explosions, the others see WAVES
    static const s8 WHICH[8] = {-1, ELECTRIC, TELEPORT, WHITE, -1, WHITE, POISON, COLD}, LIFE[8] = {25, 14, 25, 13, 25, 33, 16, 25};
    const u32 r = c->r[4], kind = mem_read16(r + 14);
    if (!s_view || s_open || kind > 7) return;
    open(WHICH[kind] < 0 ? BLAST : WAVE, at_pos(r));
    // how wide the game draws each, and how much of it is the ball in the middle; a kick's ring (3) runs at one speed
    static const float WIDE[8] = {.5f, .5f, 1.25f, 0, .5f, 1, .5f, .65f}, BALL[8] = {1, 1, .4f, 0, 1, .6f, 1, 1};
    const int frame = mem_read16(r + 12);
    s_now.t = std::min(1.f, (float)((kind == 7 ? std::max(0, LIFE[7] - frame) : frame) + 1) / (float)(LIFE[kind] + 1)); // the ice's frame runs down
    s_now.size = kind == 3 ? 770 : (float)mem_read16(r + 16) * WIDE[kind];
    s_now.heat = BALL[kind];
    if (kind == 3) s_now.high = (float)(frame + 1) * 192 + 200;
    s_now.what = WHICH[kind];
}
void hd_fx_wave_end(CPU*) { if (s_open && (s_now.kind == BLAST || s_now.kind == WAVE)) close(); }

static V3 flies(u32 object) { // its way
    const V3 v = at_pos(object + 60);
    return len(v) > 1 ? unit(v) : V3{0, 1, 0};
}
void hd_fx_puff(CPU* c) { // a sprite of the game's list of them: the two pictures of smoke
    const u32 r = c->r[4];
    if (!s_view || s_open) return;
    // the flames, stars and sparks a unit has while it burns, is stunned or frozen are told by their class
    const u32 kind = mem_read32(r + 28), pic = mem_read8(r + 26);
    const int state = kind == ra(0x80053D64u) && pic >= 33 && pic <= 40 ? BURNS : kind == ra(0x80053CC4u) ? STUNNED : kind == ra(0x80053CECu) ? FROZEN : 0;
    if (const u32 unit_ = state ? mem_read32(r + (state == BURNS ? 32 : 40)) : 0) {
        s_states[unit_] |= state;
        open(LEFT_OUT, {0, 0, 0});
        return;
    }
    const u32 col = mem_read32(r + 12);
    const float wide = (float)(s16)mem_read16(r + 8);
    const bool shot = kind == ra(0x80053D64u) && mem_read32(r + 32); // it goes with a thing that flies
    if (pic == 73 || (pic >= 24 && pic <= 31)) {
        open(pic == 73 ? SHOT : FIREBALL, at_pos(r));
        s_now.what = BULLET;
        s_now.size = wide * (pic == 73 ? .8f : .42f);
        s_now.to = shot ? flies(mem_read32(r + 32)) : V3{0, -1, 0};
        return;
    }
    if (shot && pic == 3) { open(LEFT_OUT, {0, 0, 0}); return; } // a ball of fire's glow
    if (pic == 4 && kind == ra(0x80053A84u)) {
        open(MUZZLE, at_pos(r));
        s_now.seed = (int)(r >> 2 & 255) + 3;
        s_now.size = wide * .42f * std::min(1.f, (float)std::max({col & 255, col >> 8 & 255, col >> 16 & 255}) / 0x60);
        return;
    }
    if (pic > 1) return;
    open(SMOKE, at_pos(r));
    s_now.size = wide * 0.36f;
    s_now.seed = (int)(r >> 2 & 255) + 3;
    s_now.what = mem_read8(r + 19) == 2;
    s_now.t = 1 - std::min(1.f, (float)std::max({col & 255, col >> 8 & 255, col >> 16 & 255}) / (s_now.what ? 80 : 128));
    s_now.heat = !s_now.what && (col & 255) > 2 * (col >> 16 & 255) ? 1.f : 0.f;
}
void hd_fx_puff_end(CPU*) { if (s_open && s_now.obj == 0) close(); }

void hd_fx_beam(CPU* c) { // from one place, or a thing that moves, to another
    static const s8 WHICH[9] = {LASER, FREEZE, LIGHTNING, GREEN, -1, FREEZE, GREEN, PULSE, FREEZE}, LIFE[9] = {6, 20, 8, 8, 1, 4, 5, 8, 14}; // 4: the flamethrower's
    const u32 r = c->r[4], kind = mem_read16(r + 14), n = mem_read16(r + 12);
    if (!s_view || s_open || !n || kind > 8 || WHICH[kind] < 0) return;
    const u32 follow = mem_read32(r + 8);
    open(BEAM, at_pos(follow ? mem_read32(follow) : r));
    s_now.to = at_pos(r + 20);
    if (kind == 1 || kind == 8) s_now.to = s_now.at + (s_now.to - s_now.at) * std::min(1.f, (float)n / (kind == 1 ? 16 : 6)); // it reaches out
    s_now.what = WHICH[kind];
    s_now.size = (float)mem_read16(r + 16) * .4f;
    const float t = (float)n / (float)LIFE[kind];
    s_now.heat = t < .5f ? 1 : std::clamp(1 - (t - .5f) * (t - .5f) * 4, .15f, 1.f);
    if (kind == 2 || kind == 3 || kind == 7) s_now.seed = (int)(r >> 5 & 63) + (int)n * 7 + 1;
}
void hd_fx_beam_end(CPU*) { if (s_open && s_now.kind == BEAM) close(); }
void hd_fx_shots_end(CPU*) { if (s_open && s_now.kind == SHOT) close(); }

void hd_fx_landed(u32 crate) { // a crate comes to rest on the ground
    if (!hd_on()) return;
    s_landings.erase(std::remove_if(s_landings.begin(), s_landings.end(), [&](const Landing& l) { return l.crate == crate || g_dbg_frames - l.since > DUST_TIME; }), s_landings.end());
    s_landings.push_back({crate, g_dbg_frames});
}
void hd_fx_object(u32 object, int number) { // that crate drawn, as model `number`
    if (!s_view) return;
    if (s_open && s_now.kind == SHOT) close();
    s_drawn[object] = number;
    if (mem_read32(object + 120) == 0) { // rockets, grenades and shells that fly, by their model's name
        static const struct { const char* name; int what; float k; } SHOTS[] = {{"P_BAZOOKA_SHEL", ROCKET, 150}, {"P_MED_ROCKET", ROCKET, 130}, {"P_SMALL_ROCKET", ROCKET, 100},
                                                                                {"P_GRENADE", GRENADE, 85}, {"P_MED_SHELL", BULLET, 150}, {"P_SMALL_SHELL", BULLET, 110}};
        auto ram = [](u32 a) { a &= 0x1FFFFFFF; return a >= 0x10000 && a < 0x200000 - 64 && !(a & 3); };
        const u32 entry = mem_read32(object + 100), model = ram(entry) ? mem_read32(entry) : 0;
        if (ram(model))
            for (const auto& s : SHOTS) {
                size_t k = 0;
                while (s.name[k] && (char)mem_read8(model + (u32)k) == s.name[k]) k++;
                if (s.name[k]) continue;
                open(SHOT, at_pos(object + 8));
                s_now.obj = number;
                s_now.what = s.what; s_now.size = s.k; s_now.to = flies(object);
            }
    }
    if (mem_read32(object + 120) == 1 && (mem_read32(object + 80) & 0x400) && (s32)mem_read32(object + 168) < 0) s_states[object] |= FROZEN; // before its first spark
    for (const Landing& l : s_landings) {
        if (l.crate != object || g_dbg_frames - l.since >= DUST_TIME) continue;
        Fx f{};
        f.kind = DUST; f.view = view_now(); f.views = s_views; f.obj = number;
        f.at = at_pos(object + 8);
        f.at.y = ground(f.at.x, f.at.z);
        f.t = (float)(g_dbg_frames - l.since) / DUST_TIME;
        f.size = 330;
        if (s_built.size() < 1024) s_built.push_back(f);
    }
}

// ---------------------------------------------------------------- the list goes out
void hd_fx_forget(u32 lo, u32 hi) { // the packets there are written over
    s_built.erase(std::remove_if(s_built.begin(), s_built.end(), [&](const Fx& f) { return f.lo >= lo && f.lo < hi; }), s_built.end());
}
void hd_fx_list() {
    s_sent.clear(); s_before.clear(); s_after.clear(); s_pieces.clear();
    s_sent.swap(s_built);
    std::sort(s_sent.begin(), s_sent.end(), [](const Fx& a, const Fx& b) { return a.lo < b.lo; });
}
void hd_fx_inside(const std::function<void(u32, int)>& wait) { // a unit in an effect waits until that has its place
    for (const Fx& f : s_sent) if (f.age == 100 && f.kind != EDGE) for (int o : f.inside) wait(f.last, o);
}
int hd_fx_packet(u32 addr) { // one of an effect's: the port draws it
    auto f = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Fx& b) { return a < b.lo; });
    if (f == s_sent.begin() || addr >= (--f)->hi) return 0;
    f->age = 100;
    f->last = addr;
    return f->views;
}
// all packets are known: `first_last` gives those of a model; `square` that of a square of the ground in a view; `after` the
// packet to draw an effect after that covers a box and has its last packet there: a model behind it may have to wait
void hd_fx_sent(const std::function<std::pair<u32, u32>(int)>& first_last, const std::function<u32(int, int)>& square, const std::function<u32(u32, const int (&)[4])>& after, const std::function<u32(const std::vector<int>&)>& first_of) {
    auto due = [&](int i) { // before the first of those who stand in it, or in its place
        const Fx& f = s_sent[(size_t)i];
        std::vector<int> in = f.inside;
        for (int k : f.with) in.insert(in.end(), s_sent[(size_t)k].inside.begin(), s_sent[(size_t)k].inside.end());
        const u32 at = in.empty() ? 0 : first_of(in);
        if (at) s_before[at].push_back({i, WHOLE});
        else s_after[f.last].push_back({i, WHOLE});
    };
    std::vector<int> smoke;
    for (int i = 0; i < (int)s_sent.size(); i++) {
        Fx& f = s_sent[(size_t)i];
        if (f.kind == LEFT_OUT) continue;
        if (f.kind == DUST || f.kind == FLAMES || f.kind == STARS || f.kind == ICE) {
            const auto p = first_last(f.obj);
            if (p.first) { f.age = 100; s_before[p.first].push_back({i, BEHIND}); s_after[p.second].push_back({i, WHOLE}); }
            continue;
        }
        if (f.age != 100) continue;
        const float r = f.kind == BEAM ? len(f.to - f.at) * .5f : f.kind == ITEM ? 150 : f.kind == WAVE ? f.size * f.heat : f.kind == BLAST ? f.size * 1.4f : f.size * 1.1f;
        if (f.kind == EDGE) { due(i); continue; } // units before it are drawn after it: it does not wait for those that wait
        const V3 mid = f.kind == BEAM ? (f.at + f.to) * .5f : f.kind == SIGHT ? V3{f.at.x, f.high + f.size * .5f, f.at.z} : f.at;
        HdVertex o;
        if (f.view.place(mid, o)) {
            const float w = r / f.view.line(mid, 1) * (float)gpu_display().h / 240;
            f.last = after(f.last, {(int)(o.x - w * f.view.wide), (int)(o.y - w), (int)(o.x + w * f.view.wide), (int)(o.y + w)});
        }
        if (f.kind == SMOKE) { smoke.push_back(i); continue; }
        if (f.kind != SIGHT || (f.what & 1)) due(i);
        s_flat.clear();
        s_lay = true;
        lay(f);
        s_lay = false;
        cut_squares(f.views, f.kind == BLAST, square); // a blast's mark is on the ground, a pad lies over it
    }
    // puffs that touch are one cloud
    std::vector<int> lead(s_sent.size(), -1);
    std::function<int(int)> top = [&](int i) { while (lead[(size_t)i] != i) i = lead[(size_t)i]; return i; };
    for (int i : smoke) lead[(size_t)i] = i;
    for (size_t a = 0; a < smoke.size(); a++) for (size_t b = 0; b < a; b++) {
        const Fx &p = s_sent[(size_t)smoke[a]], &q = s_sent[(size_t)smoke[b]];
        if (p.views == q.views && p.what == q.what && p.heat == q.heat && len(p.at - q.at) < puff_size(p) + puff_size(q)) lead[(size_t)top(smoke[a])] = top(smoke[b]);
    }
    std::map<int, std::pair<float, int>> nearest;
    for (int i : smoke) { const Fx& p = s_sent[(size_t)i]; const float d = len(p.at - p.view.eye); auto r = nearest.insert({top(i), {d, i}}); if (!r.second && d < r.first->second.first) r.first->second = {d, i}; }
    for (int i : smoke) s_sent[(size_t)nearest[top(i)].second].with.push_back(i);
    for (const auto& n : nearest) due(n.second.second);
    for (Fx& f : s_sent) if (f.age != 100 && ++f.age <= 2) s_built.push_back(f); // of the next list, built meanwhile, or never sent
}

bool hd_fx_due(u32 addr, bool before) {
    if (before) return !s_before.empty() && s_before.count(addr);
    return (!s_after.empty() && s_after.count(addr)) || (!s_pieces.empty() && s_pieces.count(addr));
}

const std::vector<HdEffectPart>& hd_fx_draw(u32 addr, bool before, const HdVertex*& v) {
    s_out.clear(); s_parts.clear();
    if (auto p = s_pieces.find(addr); !before && p != s_pieces.end())
        for (const Flat& t : p->second) {
            if (s_parts.empty() || s_how != t.how || s_cover != t.a) part(t.how, t.a);
            tri(*t.v, t.p[0], t.c[0], t.p[1], t.c[1], t.p[2], t.c[2]);
        }
    auto& m = before ? s_before : s_after;
    if (auto d = m.find(addr); d != m.end())
        for (const Due& k : d->second) {
            const Fx& f = s_sent[(size_t)k.fx];
            switch (f.kind) {
            case ITEM: draw_item(f); break;
            case DOME: draw_dome(f); break;
            case SIGHT: draw_sight_pointer(f); break;
            case BLAST: draw_blast(f); break;
            case SMOKE: draw_smoke(f); break;
            case DUST: draw_dust(f, k.how != BEHIND); break;
            case FLAMES: draw_flames(f, k.how != BEHIND); break;
            case STARS: draw_stars(f, k.how != BEHIND); break;
            case ICE: if (k.how != BEHIND) draw_ice(f); break;
            case WAVE: draw_wave(f); break;
            case SHOT: draw_shot(f); break;
            case FIREBALL: draw_fireball(f); break;
            case MUZZLE: draw_muzzle(f); break;
            case BEAM: draw_beam(f); break;
            case EDGE: draw_edge(f); break;
            case LEFT_OUT: break;
            }
        }
    part(0);
    s_parts.pop_back();
    v = s_out.data();
    return s_parts;
}
