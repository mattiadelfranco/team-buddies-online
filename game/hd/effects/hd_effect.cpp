// hd_effect.cpp - trial of the HD look (TB_HD): power-ups, shield, sight, explosions, smoke and dust drawn as shapes of the
// port's own, in the place, size and time the game gives them.
//
// As hd_source.cpp does for the models: the game's routines that draw them are hooked (recomp/region_pal.inc), what they
// draw and where they write it is noted, nothing is written into the game's memory. When the list goes out the game's
// packets are left out and the port's shapes are drawn at the last of them. What lies on the ground (shadows, the marks of
// explosions, the sight's ring) is cut into the ground's squares, each piece drawn right after its square, so that hills and models cover it as they do the
// ground.
// European build: where things are in memory is in NOTE-EFFETTI.md on the branch hd-tutto.
#include "game/hd/models/hd_kept.h"
#include "game/hd/models/hd_solid.h"
#include "game/hd/ground/hd_paint.h"
#include "game/hd/ground/hd_world.h"
#include "game/hud/hud_hd.h"
#include "shared/keys.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/region.h"
#include "game/tests/scene_check.h"
#include <algorithm>
#include <cstdlib>
#include <functional>
#include <deque>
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
    double back[3][3] = {}; // what undoes m
    float ox, oy, h, wide;
    V3 eye;
    bool place(V3 p, HdVertex& o) const {
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = m[r][0] * p.x - m[r][1] * p.y + m[r][2] * p.z + t[r];
        if (c[2] < 16) return false;
        o.x = (float)(ox + c[0] * h / c[2] * wide); o.y = (float)(oy + c[1] * h / c[2]); o.w = (float)(c[2] / 4096);
        return true;
    }
    V3 through(float x, float y) const { // from the eye through that point of the picture
        const double c[3] = {(x - ox) / (h * wide), (y - oy) / h, 1};
        auto along = [&](int r) { return (float)(back[r][0] * c[0] + back[r][1] * c[1] + back[r][2] * c[2]); };
        return {along(0), -along(1), along(2)};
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
    for (int k = 0; k < 3; k++) v.t[k] = pgxp_word(0x1F800398u + (u32)k * 4);
    v.ox = (float)((s32)gte_read_ctrl(24) / 65536.0); v.oy = (float)((s32)gte_read_ctrl(25) / 65536.0);
    v.h = (float)(gte_read_ctrl(26) & 0xFFFF);
    v.wide = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
    const double (&m)[3][3] = v.m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    double e[3] = {};
    if (std::fabs(det) > 1e-9)
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, f = (r + 2) % 3;
            v.back[r][c] = (m[a][d] * m[b][f] - m[a][f] * m[b][d]) / det;
            e[r] -= v.back[r][c] * v.t[c];
        }
    v.eye = {(float)e[0], (float)-e[1], (float)e[2]};
    return v;
}
V3 at_pos(u32 a) { return {(float)(s16)mem_read16(a), (float)-(s16)mem_read16(a + 2), (float)(s16)mem_read16(a + 4)}; }
float ground(float x, float z) { return -hd_ground_height(x, z); } // up is more

enum Kind { ITEM, DOME, SIGHT, DUST, SHOT, AURA, GLOW, RING, HALO, BANNER, DART, CHOSEN, NEXT_CRATE, TRACER, PROPELLER, SHADE, SHINE, LEFT_OUT };   // SHINE: a spot of light the port's buddies do not have
struct Fx {
    Kind kind;
    View view;
    int views;               // the view's number
    V3 at;
    float size = 0, t = 0;
    int what = 0;            // which power-up; sight: 1 locked, 2 one's own, 4 nobody's, 8 over the target; smoke: 1 dark
    float heat = 0;
    float high = 0;
    V3 to{};                 // where it flies; a beam: its end
    V3 up{};                 // a ring: its other way out
    V3 over{};               // a flag: across it
    int step = 0;            // a shard: how long it has flown
    int seed = 0;            // smoke: its own shape, the same as long as it lives
    u32 lo = 0, hi = 0;
    int obj = 0;             // drawn round that model: its number (hd_source.cpp)
    float reach = 0;         // how far from its place it goes: it is drawn flat, but nothing within that is before it
    int age = 0;             // 100: in the list going out
    u32 last = 0;            // its last packet there
};
std::vector<Fx> s_built, s_sent; // noted; in the list going out
bool s_view, s_open;
int s_views;
Fx s_now;
int s_unit = 0; // the model being drawn: its number
V3 s_unit_mid{};
std::map<int, View> s_cameras; // of the last views

void open(Kind k, V3 at) {
    s_now = Fx{};
    s_now.kind = k; s_now.view = view_now(); s_now.views = s_views; s_now.at = at; s_now.lo = prim_pos();
    s_open = true;
    s_cameras[s_views] = s_now.view;
}
void close() {
    if (!s_open) return;
    s_open = false;
    s_now.hi = prim_pos();
    if (s_now.hi > s_now.lo && s_built.size() < 1024) s_built.push_back(s_now);
}

struct Landing { u32 crate; u64 since; };
std::vector<Landing> s_landings;
struct Shaded { int view = 0; V3 at{}, came{}; }; // where the ground under it was in that view, and how far it had come
std::unordered_map<u32, Shaded> s_shaded; // by the address of its place, which is in its record
const int DUST_TIME = 34; // vblanks

// ---------------------------------------------------------------- drawing
std::vector<HdVertex> s_out;
std::vector<HdEffectPart> s_parts;
std::vector<HdVertex> s_was; // s_out's as they were in the frame before, for the parts on the ground
struct Flat { V3 p[3]; Rgb c[3]; int how; float a; const View* v; float al[3]; const View* was; V3 came{}; }; // on the ground, before it is cut into squares; came: how far, since `was`
std::vector<Flat> s_flat;
bool s_lay;             // what is drawn goes there
int s_how; float s_cover;
void part(int how, float a = 1) { // from here on: 0 plain, 1 added, 2 taken away, 3 see-through (a = how much of it covers), 4 what is there times it
    s_how = how; s_cover = a;
    if (s_lay) return;
    const int n = (int)s_out.size();
    if (!s_parts.empty() && s_parts.back().solid < 0) { s_parts.back().n = n - s_parts.back().from; if (!s_parts.back().n) s_parts.pop_back(); }
    s_parts.push_back({n, 0, how, a, false});
}
void paint(HdVertex& o, Rgb c) { auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); }; o.r = u(c.r); o.g = u(c.g); o.b = u(c.b); }
bool put(const View& v, V3 p, Rgb c) { HdVertex o{}; if (!v.place(p, o)) return false; paint(o, c); s_out.push_back(o); return true; }
void tri(const View& v, V3 a, Rgb ca, V3 b, Rgb cb, V3 c, Rgb cc) {
    if (s_lay) { s_flat.push_back({{a, b, c}, {ca, cb, cc}, s_how, s_cover, &v, {}, nullptr}); return; }
    const size_t n = s_out.size(); if (!put(v, a, ca) || !put(v, b, cb) || !put(v, c, cc)) s_out.resize(n); }
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
float lin(float a, float b, float t) { return a + (b - a) * t; }
float ease(float t) { const float k = 1 - std::clamp(t, 0.f, 1.f); return 1 - k * k * k; }
Rgb bright(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }
Rgb ramp(const Rgb (&c)[4], float t) { return t < .33f ? mix(c[0], c[1], smooth(0, .33f, t)) : t < .66f ? mix(c[1], c[2], smooth(.33f, .66f, t)) : mix(c[2], c[3], smooth(.66f, 1, t)); }
struct Rnd { int s; explicit Rnd(int n) : s(n * 9301 + 7) {} float operator()() { s = (s * 9301 + 49297) % 233280; return (float)s / 233280; } }; // the drawings' own

const Rgb FIRE[4] = {hex(0xc22a08), hex(0xf4681a), hex(0xffb01e), hex(0xfff0a2)}, EARTH[4] = {hex(0x8a7564), hex(0xb9a690), hex(0xddcfb8), hex(0xfff5e0)},
          CLOUD[4] = {hex(0x8f8a86), hex(0xc3bdb6), hex(0xe6e0d6), hex(0xfffaf0)}, SOOT[4] = {hex(0x0e0d0d), hex(0x1c1a19), hex(0x2e2b29), hex(0x46423f)},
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
std::deque<HdShown> s_solids; // of the parts
void solid(const View& v, const Solid& s, const Pose& at) {
    const V3 eye = at.from(v.eye);
    const float w = v.line(at.p, hd_ink()) / at.k;
    HdBodySeen seen = {};
    const V3 axes[3] = {at.x, at.y, at.z};
    for (int r = 0; r < 3; r++) {
        double l = 0;
        const double row[3] = {v.m[r][0], -v.m[r][1], v.m[r][2]}; // the world's height runs down
        for (int c = 0; c < 3; c++) { const double q = (row[0] * axes[c].x + row[1] * axes[c].y + row[2] * axes[c].z) * at.k; seen.m[r][c] = (float)q; l += q * q; }
        seen.m[r][3] = (float)(row[0] * at.p.x + row[1] * at.p.y + row[2] * at.p.z + v.t[r]);
        seen.row[r] = (float)(1 / std::sqrt(l + 1e-12));
        const double len_ = std::sqrt(row[0] * row[0] + row[1] * row[1] + row[2] * row[2] + 1e-12);
        seen.light[r] = (float)((row[0] * LIGHT.x + row[1] * LIGHT.y + row[2] * LIGHT.z) / len_);
    }
    seen.screen[0] = v.ox; seen.screen[1] = v.oy; seen.screen[2] = v.h; seen.screen[3] = v.wide;
    seen.row[3] = w;
    HdShown shown;
    if (!solid_show(s, seen, eye, shown)) return;
    part(0);
    s_solids.push_back(std::move(shown));
    s_parts.back().n = 1; // so that part() keeps it
    s_parts.back().solid = (int)s_solids.size() - 1;
    s_parts.push_back({(int)s_out.size(), 0, 0, 1, false});
}

V3 on_ground(float x, float z) { return {x, ground(x, z) + 3, z}; }
template <class Place> // of a point of the shade: along its two ways out from the middle, 1 at its edge
void shade_at(const View& v, const Place& place) {
    static const float FAR_[4] = {0, 0.16f, 0.62f, 1}, DARK[4] = {1, 1, 0.655f, 0};
    part(2);
    for (int r = 0; r < 3; r++) for (int k = 0; k < 24; k++) {
        auto at = [&](int ring, int a) { const float f = (float)a * TAU / 24; return place(FAR_[ring] * std::cos(f), FAR_[ring] * std::sin(f)); };
        auto c = [&](int ring) { return Rgb{52 * DARK[ring], 58 * DARK[ring], 40 * DARK[ring]}; };
        tri(v, at(r, k), c(r), at(r + 1, k), c(r + 1), at(r + 1, k + 1), c(r + 1));
        if (r) tri(v, at(r, k), c(r), at(r + 1, k + 1), c(r + 1), at(r, k + 1), c(r));
    }
}
void shade(const View& v, V3 p, float rx, float rz) { // round
    shade_at(v, [&](float x, float z) { return on_ground(p.x + rx * x, p.z + rz * z); });
}
void band(const View& v, V3 p, float r0, float r1, Rgb c) { // on the ground
    const int n = 48;
    for (int k = 0; k < n; k++) {
        auto at = [&](float r, int a) { const float f = (float)a * TAU / n; return on_ground(p.x + r * std::cos(f), p.z + r * std::sin(f)); };
        tri(v, at(r0, k), c, at(r1, k), c, at(r1, k + 1), c);
        if (r0 > 0) tri(v, at(r0, k), c, at(r1, k + 1), c, at(r0, k + 1), c);
    }
}

// See-through with an opacity of each corner's own. The renderers blend a batch with one opacity, so it is drawn twice: what is
// there times 1 - opacity, then colour times opacity added. No two of a body's triangles may cover the same place.
struct Soft { Rgb c; float a; }; // the colour times the opacity
Soft layer(Rgb c, float a) { a = std::clamp(a, 0.f, 1.f); return {{c.r * a, c.g * a, c.b * a}, a}; }
Soft over(Soft top, Soft low) { const float k = 1 - top.a; return {{top.c.r + low.c.r * k, top.c.g + low.c.g * k, top.c.b + low.c.b * k}, top.a + low.a * k}; }
const int SOFT = 5; // Flat::how
int off_screen(const View& v, V3 p) { // by which sides of the view's picture it is out
    HdVertex o;
    if (!v.place(p, o)) return 0;
    const DisplayInfo d = gpu_display();
    const float w = (float)d.w / 2 + 4, h = (float)d.h / 2 + 4;
    return (o.x < v.ox - w) | (o.x > v.ox + w) << 1 | (o.y < v.oy - h) << 2 | (o.y > v.oy + h) << 3;
}
struct SoftVertex { HdVertex times, plus, was; };
std::vector<SoftVertex> s_soft; // triangles
SoftVertex soft(const View& v, V3 p, Soft s) {
    SoftVertex o{};
    o.times = corner(v, p, {255 * (1 - s.a), 255 * (1 - s.a), 255 * (1 - s.a)});
    o.plus = o.times;
    paint(o.plus, s.c);
    return o;
}
void soft_out() {
    if (s_soft.empty()) return;
    s_out.reserve(s_out.size() + 2 * s_soft.size());
    const bool ground_ = s_soft[0].was.w > 0;
    for (int add = 0; add < 2; add++) {
        part(add ? 1 : 4);
        s_parts.back().ground = ground_;
        for (size_t i = 0; i + 2 < s_soft.size(); i += 3) {
            const SoftVertex* q = &s_soft[i];
            const size_t n = s_out.size();
            if (add) tri(q[0].plus, q[1].plus, q[2].plus);
            else tri(q[0].times, q[1].times, q[2].times);
            if (!ground_ || s_out.size() == n) continue;
            s_was.resize(n);
            for (int k = 0; k < 3; k++) s_was.push_back(q[k].was.w > 0 ? q[k].was : q[k].times);
        }
    }
    s_soft.clear();
}

// on the ground: a disc that ends softly, a thin ring over it
struct Mark { float disc; Rgb dc; float da; float ring, w; Rgb rc; float ra; };
void draw_mark(const View& v, V3 p, const Mark& m) {
    std::vector<float> r;
    if (m.da > .004f) for (float k : {0.f, .45f, .6f, .725f, .86f, 1.f}) r.push_back(k * m.disc);
    if (m.ra > .004f) for (float k : {-3.2f, -2.1f, -1.1f, 0.f, .5f, 1.f}) r.push_back(std::max(0.f, m.ring + k * m.w));
    std::sort(r.begin(), r.end());
    auto look = [&](float x) {
        const float d = (x - m.ring) / m.w;
        const Soft low = layer(m.dc, m.disc > 0 ? m.da * (1 - smooth(.45f, 1, x / m.disc)) : 0);
        return over(layer(m.rc, m.ra * (d > 0 ? 1 - smooth(0, 1, d) : 1 - smooth(0, 3.2f, -d))), low);
    };
    const int n = 48;
    struct Spot { V3 p; int off; };
    auto line = [&](float x) { // the ring at x
        std::vector<Spot> l;
        for (int k = 0; k <= n; k++) {
            const float f = (float)(k % n) * TAU / n;
            const V3 q = on_ground(p.x + x * std::cos(f), p.z + x * std::sin(f));
            l.push_back({q, off_screen(v, q)});
        }
        return l;
    };
    std::vector<Spot> in, out;
    float have = -1;
    for (size_t i = 1; i < r.size(); i++) {
        const float a = r[i - 1], b = r[i];
        const Soft ca = look(a), cb = look(b);
        if (b - a < .5f || (ca.a < .002f && cb.a < .002f)) continue;
        if (have == a) in.swap(out);
        else in = line(a);
        out = line(b);
        have = b;
        auto at = [&](float x, int k) { return (x == b ? out : in)[(size_t)k].p; };
        for (int k = 0; k < n; k++) {
            if (in[(size_t)k].off & in[(size_t)k + 1].off & out[(size_t)k].off & out[(size_t)k + 1].off) continue;
            s_flat.push_back({{at(a, k), at(b, k), at(b, k + 1)}, {ca.c, cb.c, cb.c}, SOFT, 0, &v, {ca.a, cb.a, cb.a}, nullptr});
            if (a > 0) s_flat.push_back({{at(a, k), at(b, k + 1), at(a, k + 1)}, {ca.c, cb.c, ca.c}, SOFT, 0, &v, {ca.a, cb.a, ca.a}, nullptr});
        }
    }
}

// ---------------------------------------------------------------- the effects
const float ITEM_K = 122; // the game's icon is 256 high
float turning() { return (float)(g_dbg_frames % 400) * TAU / 400; }

// round what can be picked up, in place of the game's hard white ring: one that lies on the ground, with a soft light inside; it swells and sinks
void draw_halo(const Fx& f, Rgb c, float size) {
    const float b = .5f + .5f * std::sin((float)(g_dbg_frames % 100) * TAU / 100 + (f.at.x + f.at.z) * .004f), ring = size * (.95f + .05f * b);
    draw_mark(f.view, f.at, {ring, c, .34f + .12f * b, ring, 17, mix(c, hex(0xffffff), .45f), .88f + .12f * b});
}
const Rgb OF_WEAPON = hex(0xffe9a0);
Rgb of_item(int what) { return what == HEART || what == BASE_REPAIR ? hex(0xff9fb0) : what == SHIELD || what == TELEPORTER || what == SUPER_VISION ? hex(0x9fe4ff) : hex(0xffe27a); }

void draw_item(const Fx& f) {
    // it turns before the camera, slower while its front is seen (big slap's back is a star like any other)
    const float t = turning(), a = std::atan2(f.view.eye.x - f.at.x, f.at.z - f.view.eye.z) + t - .7f * std::sin(t);
    part(0);
    solid(f.view, power_up(f.what), {f.at, ITEM_K, std::cos(a), std::sin(a)});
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
    static const Rgb C[3][4] = {{hex(0x8c1206), hex(0xe62c16), hex(0xff5c34), hex(0xffc2a4)}, {hex(0x0a4a94), hex(0x1f97e6), hex(0x62c6f6), hex(0xd8f6ff)},
                                {hex(0xa05c04), hex(0xf5b01c), hex(0xffd22e), hex(0xfff3ae)}};
    return C[what & 2 ? 1 : what & 4 ? 2 : 0]; // as in the game: another side's red, one's own blue, nobody's yellow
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
    const float turn = f.what & 1 ? turning() : 0;
    const float y = ground(f.at.x, f.at.z);
    for (int i = 0; i < 8; i++) {
        const float a = (float)i * PI / 4 + turn, c = std::cos(a), s = std::sin(a);
        all.push_back({i % 2 ? &tip : &arc_, [=, &f](V3 p) { return V3{f.at.x + (c * p.x - s * p.y) * f.size, y + 6 + (p.z + .08f) * f.size, f.at.z + (s * p.x + c * p.y) * f.size}; }});
    }
    part(0);
    bodies(f.view, all, sight_colours(f.what), f.size);
}
// The same ring at the middle of a target that would hide it, facing the screen and in front of all. Flat, its triangles always in
// one order, which the pictures between two of the game's need (interp.cpp).
void draw_sight_over(const Fx& f) {
    const V3 z = unit(f.view.eye - f.at), x = unit(cross({0, 1, 0}, z)), up = cross(z, x);
    const Rgb (&c)[4] = sight_colours(f.what);
    const float turn = f.what & 1 ? turning() : 0;
    const size_t from = s_out.size();
    part(0);
    auto spot = [&](float a, float r, int pass) {
        const float s = std::sin(a) * r;
        put(f.view, f.at + (x * (std::cos(a) * r) + up * s) * f.size, pass == 0 ? c[0] : pass == 1 ? c[3] : mix(c[1], c[2], smooth(-.6f, .9f, s)));
    };
    for (int pass = 0; pass < 3; pass++) {
        const float w = pass < 2 ? f.view.line(f.at, (pass ? 3.4f : 6.5f) * PX) / f.size : 0;
        for (int i = 0; i < 4; i++) {
            const float a = PI / 2 + turn + (float)i * PI / 2, A = .52f + w, in = .8f - w, out = 1 + w;
            for (int k = 0; k < 12; k++) {
                const float p = a - A + 2 * A * (float)k / 12, q = p + 2 * A / 12;
                spot(p, in, pass); spot(p, out, pass); spot(q, out, pass);
                spot(p, in, pass); spot(q, out, pass); spot(q, in, pass);
            }
            const float b = a + PI / 4, low = .60f - 1.96f * w, high = .92f + w, side = .19f + 1.58f * w, r = std::hypot(high, side), d = std::atan2(side, high);
            spot(b, low, pass); spot(b - d, r, pass); spot(b + d, r, pass);
        }
    }
    for (size_t i = from; i < s_out.size(); i++) s_out[i].w = .05f;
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

void draw_aura(const Fx& f) { // the light behind a Mega buddy: the shape of the game's SPARK, a round glow with a ray up and one down, without its square
    static const float TURN[8] = {0, 4, 9, 15, 23, 36, 53, 72}; // from the ray, degrees
    static const float FAR_[9] = {0, .19f, .25f, .31f, .375f, .44f, .53f, .63f, .72f}, LIT[9] = {31, 30, 28, 24, 18, 12, 6, 2, 0};
    const V3 e = unit(f.view.eye - f.at), u = unit(cross(e, {0, 1, 0.01f})), w = cross(u, e);
    if (off_screen(f.view, f.at + (u + w) * f.size) & off_screen(f.view, f.at + (u - w) * f.size) & off_screen(f.view, f.at - (u + w) * f.size) & off_screen(f.view, f.at + (w - u) * f.size)) return;
    const float col[3] = {(float)(f.what & 255), (float)(f.what >> 8 & 255), (float)(f.what >> 16 & 255)};
    V3 way[32];
    for (int k = 0; k < 32; k++) {
        const int q = k / 8, i = k % 8;
        const float a = q % 2 ? (i ? TURN[8 - i] : 90) : TURN[i], r = (float)q * 90 + (q % 2 ? 90 - a : a), g = a / 9, b = (90 - a) / 9;
        way[k] = (u * std::sin(r * PI / 180) + w * std::cos(r * PI / 180)) * (f.size * (1 + .36f * std::exp(-g * g) + .06f * std::exp(-b * b)));
    }
    part(1);
    auto light = [&](int r) { return Rgb{LIT[r] * col[0] / 16, LIT[r] * col[1] / 16, LIT[r] * col[2] / 16}; };
    for (int r = 0; r < 8; r++) for (int k = 0; k < 32; k++) {
        const V3 &a = way[k], &b = way[(k + 1) % 32];
        tri(f.view, f.at + a * FAR_[r], light(r), f.at + a * FAR_[r + 1], light(r + 1), f.at + b * FAR_[r + 1], light(r + 1));
        if (r) tri(f.view, f.at + a * FAR_[r], light(r), f.at + b * FAR_[r + 1], light(r + 1), f.at + b * FAR_[r], light(r));
    }
}

// ---- lights and small pieces: what = the game's colour (blue high), heat 2: taken away instead of added, t = turned by so much
Rgb lit(const Fx& f, float k) { k *= 2; return {std::min(255.f, (float)(f.what & 255) * k), std::min(255.f, (float)(f.what >> 8 & 255) * k), std::min(255.f, (float)(f.what >> 16 & 255) * k)}; }
struct Facing { V3 u, w; }; // to the right and up, as the picture is seen
Facing facing(const Fx& f) {
    const V3 e = unit(f.view.eye - f.at);
    V3 u = unit(cross(e, {0, 1, 0.01f})), up = cross(u, e);
    HdVertex o, p, q;
    if (f.view.place(f.at, o) && f.view.place(f.at + u * 20, p) && f.view.place(f.at + up * 20, q)) {
        if (p.x < o.x) u = u * -1;
        if (q.y > o.y) up = up * -1;
    }
    return {u * std::cos(f.t) + up * std::sin(f.t), up * std::cos(f.t) - u * std::sin(f.t)};
}
bool unseen(const Fx& f, const Facing& a, float r) {
    const V3 u = a.u * r, w = a.w * r;
    return off_screen(f.view, f.at + u + w) & off_screen(f.view, f.at + u - w) & off_screen(f.view, f.at - u + w) & off_screen(f.view, f.at - u - w);
}
// a disc of light, `n` steps from the middle (far_ 0) to nothing
void disc(const Fx& f, const Facing& a, float r, const float* far_, const float* bright_, int n, float k, int sides) {
    for (int i = 0; i + 1 < n; i++) for (int s = 0; s < sides; s++) {
        auto at = [&](int ring, int q) { const float g = (float)q * TAU / (float)sides; return f.at + (a.u * std::cos(g) + a.w * std::sin(g)) * (r * far_[ring]); };
        const Rgb in = lit(f, bright_[i] * k), out = lit(f, bright_[i + 1] * k);
        tri(f.view, at(i, s), in, at(i + 1, s), out, at(i + 1, s + 1), out);
        if (i) tri(f.view, at(i, s), in, at(i + 1, s + 1), out, at(i, s + 1), in);
    }
}
// Blue light added to green ground looks green: such a light covers what is behind it, white in the middle
bool cold(int colour) { const int blue = colour >> 16 & 255; return blue > 1.3f * (float)(colour & 255) && blue * 1.2f >= (float)(colour >> 8 & 255); }
Soft cold_lit(const Fx& f, float k) {
    const Rgb c = lit(f, .5f);
    const float most = std::max({c.r, c.g, c.b, 1.f});
    const float up = 255 / most;
    const Rgb hue = mix({c.r * up, c.g * up, c.b * up}, {120, 190, 255}, .5f);
    return layer(mix(hue, {255, 255, 255}, smooth(.6f, 1, k)), 1.3f * k * std::min(1.f, 2 * most / 255));
}
void cold_disc(const Fx& f, const Facing& a, float r, const float* far_, const float* bright_, int n, int sides) {
    for (int i = 0; i + 1 < n; i++) for (int s = 0; s < sides; s++) {
        auto at = [&](int ring, int q) { const float g = (float)q * TAU / (float)sides; return soft(f.view, f.at + (a.u * std::cos(g) + a.w * std::sin(g)) * (r * far_[ring]), cold_lit(f, bright_[ring])); };
        s_soft.insert(s_soft.end(), {at(i, s), at(i + 1, s), at(i + 1, s + 1)});
        if (i) s_soft.insert(s_soft.end(), {at(i, s), at(i + 1, s + 1), at(i, s + 1)});
    }
    soft_out();
}
void draw_glow(const Fx& f) { // PUFF: a round light, bright for half of its way
    static const float FAR_[7] = {0, .30f, .48f, .62f, .76f, .89f, 1}, LIT[7] = {1, .95f, .80f, .58f, .30f, .09f, 0};
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    if (f.heat == 1 && cold(f.what)) { cold_disc(f, a, f.size, FAR_, LIT, 7, 24); return; }
    part(f.heat == 2 ? 2 : 1);
    disc(f, a, f.size, FAR_, LIT, 7, 1, 24);
}
void draw_chosen(const Fx& f) { // round the story map's chosen crate, on the picture itself: four round corners
    const float px = (float)gpu_display().w / 1440 * f.view.wide, py = (float)gpu_display().h / 1080; // drawn as 1440 x 1080
    const float w = (f.to.x - f.at.x) / px, h = (f.to.y - f.at.y) / py, r = std::min({34.f, w * .25f, h * .25f}), arm = std::max(r, std::min({92.f, w * .3f, h * .3f}));
    part(0);
    auto line = [&](float width, Rgb c, float off) {
        for (int k = 0; k < 4; k++) {
            const float sx = k & 1 ? -1.f : 1.f, sy = k & 2 ? -1.f : 1.f;
            // its middle from one end to the other, and which way is out there, both turned to the top left corner
            struct Step { float x, y, nx, ny; };
            std::vector<Step> way = {{0, arm, -1, 0}};
            for (int i = 0; i <= 12; i++) { const float a = PI / 2 * (float)i / 12, u = std::cos(a), v = std::sin(a); way.push_back({r - r * u, r - r * v, -u, -v}); }
            way.push_back({arm, 0, 0, -1});
            auto at = [&](float x, float y) {
                HdVertex o{};
                o.x = (sx > 0 ? f.at.x : f.to.x) + (sx * x + off) * px; o.y = (sy > 0 ? f.at.y : f.to.y) + (sy * y + off) * py; o.w = f.high;
                paint(o, c);
                return o;
            };
            const float q = width / 2;
            for (size_t i = 0; i + 1 < way.size(); i++) {
                const Step &a = way[i], &b = way[i + 1];
                const HdVertex a0 = at(a.x + a.nx * q, a.y + a.ny * q), a1 = at(a.x - a.nx * q, a.y - a.ny * q), b0 = at(b.x + b.nx * q, b.y + b.ny * q), b1 = at(b.x - b.nx * q, b.y - b.ny * q);
                tri(a0, a1, b0); tri(a1, b1, b0);
            }
            for (int end = 0; end < 2; end++) for (int i = 0; i < 12; i++) {
                auto round = [&](int n) { const float a = PI * (float)n / 12, u = q * std::cos(a), v = q * std::sin(a); return end ? at(arm + v, u) : at(u, arm + v); };
                tri(end ? at(arm, 0) : at(0, arm), round(i), round(i + 1));
            }
        }
    };
    line(34, hex(0x0d0d0e), 0);
    line(22, hex(0xe58a0a), 0);
    line(17, hex(0xffd84a), -1.5f);
    line(4, hex(0xfff3b0), -5);
}
void draw_banner(const Fx& f) { // a base's flag: the game's cloth and wave, without its corners. to: up the pole, up: away from it, seed: the clock
    const int N = 20, M = 6;
    static V3 p[N + 1][M + 1], n[N + 1][M + 1];
    const V3 along = unit(f.up), side = f.over;
    auto at = [&](float j, float i) { // j of 7 away from the pole, i of 2 up it
        const float turn = std::sin((((float)f.seed + j * 2) * 128 + ((float)f.seed + i) * 60) * TAU / 4096) * PI / 8, r = 60 + 50 * j;
        return f.at + f.to * (f.size + 140 * i) + (along * std::cos(turn) + side * std::sin(turn)) * r;
    };
    V3 mid{};
    for (int j = 0; j <= N; j++) for (int i = 0; i <= M; i++) {
        const float x = 7 * (float)j / N, y = 2 * (float)i / M;
        p[j][i] = at(x, y);
        n[j][i] = unit(cross(at(x + .1f, y) - at(x - .1f, y), at(x, y + .1f) - at(x, y - .1f)));
        if (dot(n[j][i], f.view.eye - p[j][i]) < 0) n[j][i] = n[j][i] * -1;
        mid = mid + p[j][i] * (1.f / ((N + 1) * (M + 1)));
    }
    part(0);
    const float w = f.view.line(mid, hd_ink());
    const Rgb ink = {13, 13, 14}, c = lit(f, .43f);
    auto line = [&](V3 a, V3 b) {
        const V3 d = unit(b - a) * w, s = unit(cross(b - a, f.view.eye - a)) * w;
        tri(f.view, a - d - s, ink, a - d + s, ink, b + d + s, ink);
        tri(f.view, a - d - s, ink, b + d + s, ink, b + d - s, ink);
    };
    for (int j = 0; j < N; j++) { line(p[j][0], p[j + 1][0]); line(p[j][M], p[j + 1][M]); }
    for (int i = 0; i < M; i++) { line(p[0][i], p[0][i + 1]); line(p[N][i], p[N][i + 1]); }
    auto shade_ = [&](int j, int i) { const float l = .5f + .5f * dot(n[j][i], LIGHT); return mix({c.r * .58f, c.g * .58f, c.b * .62f}, bright(c, 1.12f), smooth(.18f, .88f, l)); };
    // the far part first where it folds over itself
    const bool away = len(f.view.eye - p[N][M / 2]) > len(f.view.eye - p[0][M / 2]);
    for (int k = 0; k < N; k++) for (int i = 0; i < M; i++) {
        const int j = away ? N - 1 - k : k;
        tri(f.view, p[j][i], shade_(j, i), p[j + 1][i], shade_(j + 1, i), p[j + 1][i + 1], shade_(j + 1, i + 1));
        tri(f.view, p[j][i], shade_(j, i), p[j + 1][i + 1], shade_(j + 1, i + 1), p[j][i + 1], shade_(j, i + 1));
    }
}
void draw_dart(const Fx& f) { // a needle, a poison dart: a streak of light with a white heart, widest near its front
    const V3 d = f.to - f.at, side = unit(cross(d, f.view.eye - f.at)) * f.size;
    if (len(d) < 1) return;
    static const float R[5] = {0, .30f, .55f, .80f, 1.10f}, LIT[5] = {0, .9f, .62f, .24f, 0};
    const Rgb c = {(float)(f.what & 255), (float)(f.what >> 8 & 255), (float)(f.what >> 16 & 255)};
    const V3 front = f.at + d * .82f;
    auto rim = [&](int k, float r) { // a kite with round shoulders
        const float a = (float)k * TAU / 16, x = std::cos(a), y = std::sin(a);
        return front + d * ((x > 0 ? .18f : .82f) * x * r) + side * (std::copysign(std::pow(std::fabs(y), x > 0 ? 1.f : 1.7f), y) * r);
    };
    part(1);
    for (int i = 0; i < 4; i++) for (int k = 0; k < 16; k++) {
        const Rgb in = i ? Rgb{c.r * LIT[i], c.g * LIT[i], c.b * LIT[i]} : Rgb{255, 255, 255}, out = {c.r * LIT[i + 1], c.g * LIT[i + 1], c.b * LIT[i + 1]};
        tri(f.view, rim(k, R[i]), in, rim(k, R[i + 1]), out, rim(k + 1, R[i + 1]), out);
        if (i) tri(f.view, rim(k, R[i]), in, rim(k + 1, R[i + 1]), out, rim(k + 1, R[i]), in);
    }
}

void draw_ring(const Fx& f, bool front) { // round a body, across it: the half behind it, or before it
    const int n = 40;
    const V3 e = f.view.eye - f.at;
    const int near_ = (int)std::lround(std::atan2(dot(f.up, e), dot(f.to, e)) * n / TAU), from = near_ + (front ? -n / 4 : n / 4); // always as many pieces
    static const float R[5] = {.70f, .80f, .92f, .97f, 1.02f}, LIT[5] = {0, .22f, .50f, .42f, 0}; // the game's: 180 dim to 240 bright
    part(1);
    for (int i = from; i < from + n / 2; i++) {
        auto way = [&](int q) { const float g = (float)q * TAU / n; return f.to * std::cos(g) + f.up * std::sin(g); };
        for (int r = 0; r < 4; r++) {
            const V3 a = f.at + way(i) * R[r], b = f.at + way(i) * R[r + 1], c = f.at + way(i + 1) * R[r + 1], d = f.at + way(i + 1) * R[r];
            tri(f.view, a, lit(f, LIT[r]), b, lit(f, LIT[r + 1]), c, lit(f, LIT[r + 1]));
            tri(f.view, a, lit(f, LIT[r]), c, lit(f, LIT[r + 1]), d, lit(f, LIT[r]));
        }
    }
}

// A crate still missing from what a pad is asked to build: a box of the team's colour seen through, with a paler line along
// the edges that no other box of the same thing touches.
struct Side { int axis; bool far_; }; // of a box: across which of its three ways, and at which end of it
const Side BOX_SIDES[6] = {{0, false}, {0, true}, {1, false}, {1, true}, {2, false}, {2, true}};
int side_bit(int axis, bool far_) { return 1 << (axis * 2 + far_); }
void draw_next_crate(const Fx& f) {
    const float COVER = .42f, LINE_COVER = .60f, LINE_WIDE = 1.1f; // lines of 240
    const V3 way[3] = {f.to, f.up, f.over}, middle = f.at + (f.to + f.up + f.over) * .5f;
    const Rgb body = lit(f, .5f), pale = mix(body, {255, 255, 255}, .45f);
    const float line = f.view.line(middle, LINE_WIDE) / len(f.to);
    for (const Side& s : BOX_SIDES) {
        if (!(f.seed & side_bit(s.axis, s.far_))) continue;
        const int across = (s.axis + 1) % 3, along = (s.axis + 2) % 3;
        const V3 out = way[s.axis] * (s.far_ ? 1.f : -1.f), from = s.far_ ? f.at + way[s.axis] : f.at;
        if (dot(out, f.view.eye - from) <= 0) continue; // its back
        auto quad = [&](float u0, float v0, float u1, float v1, Rgb c) {
            auto at = [&](float u, float v) { return from + way[across] * u + way[along] * v; };
            tri(f.view, at(u0, v0), c, at(u1, v0), c, at(u1, v1), c);
            tri(f.view, at(u0, v0), c, at(u1, v1), c, at(u0, v1), c);
        };
        const float light = .80f + .25f * std::max(0.f, dot(unit(out), LIGHT));
        part(3, COVER);
        quad(0, 0, 1, 1, bright(body, light));
        part(3, LINE_COVER);
        if (f.seed & side_bit(across, false)) quad(0, 0, line, 1, pale);
        if (f.seed & side_bit(across, true)) quad(1 - line, 0, 1, 1, pale);
        if (f.seed & side_bit(along, false)) quad(0, 0, 1, line, pale);
        if (f.seed & side_bit(along, true)) quad(0, 1 - line, 1, 1, pale);
    }
}

void draw_tracer(const Fx& f) { // a shot without a model: a thin dark red line from where it is to where it was, where it is gone
    const Rgb RED = hex(0xb01408);
    const float WIDE = .9f, COVER = .95f; // half of it, in lines of 240
    const V3 way = f.to - f.at;
    if (len(way) < 1) return;
    const V3 side = unit(cross(way, f.view.eye - f.at));
    auto at = [&](V3 p, float across, float cover) { return soft(f.view, p + side * (across * f.view.line(p, WIDE)), layer(RED, cover)); };
    for (float edge : {-1.f, 1.f}) s_soft.insert(s_soft.end(), {at(f.at, 0, COVER), at(f.at, edge, 0), at(f.to, 0, 0)});
    soft_out();
}

// A vehicle's propeller, flat as the game has it: three blades and the hub. Turning slowly it is solid, with thin blades and the
// ink of the models round it; turning fast its blades are wide smears of green that let the ground through.
struct BladeRow { float out, half, cover; }; // of a blade from the hub to its tip: how far, half as wide as that, how much it covers
const int BLADES = 3, HUB_SIDES = 16;
const float HUB_WIDE = .16f;
V3 on_propeller(const Fx& f, float x, float y) { return f.at + f.to * x + f.up * y; } // y runs down the picture
V3 on_blade(const Fx& f, float first, int which, float out, float across) {
    const float turn = first + (float)which * TAU / BLADES;
    return on_propeller(f, out * std::cos(turn) - across * std::sin(turn), out * std::sin(turn) + across * std::cos(turn));
}
V3 on_hub(const Fx& f, float wide, int k) { return on_propeller(f, wide * std::cos((float)k * TAU / HUB_SIDES), wide * std::sin((float)k * TAU / HUB_SIDES)); }

void draw_propeller_slow(const Fx& f) {
    static const BladeRow ROWS[] = {{.10f, .08f, 1}, {.30f, .115f, 1}, {.60f, .135f, 1}, {.82f, .12f, 1}, {.93f, .08f, 1}, {.97f, .03f, 1}};
    const Rgb INK = hex(0x0e0d0d), LOW = hex(0x84a414), LIT = hex(0xa8d024), HUB = hex(0x465e08), HUB_LIT = hex(0x64840c);
    const float FIRST = -78 * PI / 180, ink = f.view.line(f.at, hd_ink()) / f.size;
    auto blades = [&](float grow, Rgb left, Rgb right) {
        for (int b = 0; b < BLADES; b++) for (size_t i = 0; i + 1 < std::size(ROWS); i++) {
            const BladeRow &r = ROWS[i], &o = ROWS[i + 1];
            const float tip = i + 2 == std::size(ROWS) ? grow : 0;
            for (float side : {-1.f, 1.f}) {
                const Rgb c = side < 0 ? left : right;
                const V3 in = on_blade(f, FIRST, b, r.out, 0), out = on_blade(f, FIRST, b, o.out + tip, 0);
                const V3 edge = on_blade(f, FIRST, b, r.out, side * (r.half + grow)), far_ = on_blade(f, FIRST, b, o.out + tip, side * (o.half + grow));
                tri(f.view, in, c, out, c, far_, c);
                tri(f.view, in, c, far_, c, edge, c);
            }
        }
    };
    auto hub = [&](float wide, Rgb c) { for (int k = 0; k < HUB_SIDES; k++) tri(f.view, f.at, c, on_hub(f, wide, k), c, on_hub(f, wide, k + 1), c); };
    part(0);
    blades(ink, INK, INK);
    blades(0, LOW, LIT);
    hub(HUB_WIDE + ink, INK);
    hub(HUB_WIDE, HUB);
    hub(HUB_WIDE * .6f, HUB_LIT);
}

void draw_propeller_fast(const Fx& f) {
    static const BladeRow ROWS[] = {{.12f, .11f, .80f}, {.35f, .19f, .78f}, {.62f, .28f, .62f}, {.84f, .32f, .40f}, {.97f, .27f, 0}};
    const Rgb LIT = hex(0xe0f870), DEEP = hex(0xb0d848), HUB = hex(0xd0ec5c);
    const float FIRST = -20 * PI / 180, HUB_COVER = .70f;
    static const struct { float side, cover; } ACROSS[] = {{-1, 0}, {-.45f, .85f}, {0, 1}, {.45f, .85f}, {1, 0}};
    for (int b = 0; b < BLADES; b++) for (size_t i = 0; i + 1 < std::size(ROWS); i++) {
        const float share = (float)i / (float)(std::size(ROWS) - 1), next = (float)(i + 1) / (float)(std::size(ROWS) - 1);
        auto at = [&](const BladeRow& r, float along, size_t k) { return soft(f.view, on_blade(f, FIRST, b, r.out, ACROSS[k].side * r.half), layer(mix(LIT, DEEP, along), ACROSS[k].cover * r.cover)); };
        for (size_t k = 0; k + 1 < std::size(ACROSS); k++) {
            const SoftVertex in = at(ROWS[i], share, k), out = at(ROWS[i + 1], next, k), far_ = at(ROWS[i + 1], next, k + 1), edge = at(ROWS[i], share, k + 1);
            s_soft.insert(s_soft.end(), {in, out, far_, in, far_, edge});
        }
    }
    soft_out();
    for (int k = 0; k < HUB_SIDES; k++)
        s_soft.insert(s_soft.end(), {soft(f.view, f.at, layer(HUB, HUB_COVER)), soft(f.view, on_hub(f, HUB_WIDE, k), layer(HUB, HUB_COVER)), soft(f.view, on_hub(f, HUB_WIDE, k + 1), layer(HUB, HUB_COVER))});
    soft_out();
}

// what is drawn after a packet: the effect itself, or what of it lies on the ground
enum { WHOLE = 0, BEHIND = 1 };
struct Due { int fx, how; };
std::unordered_map<u32, std::vector<Due>> s_before, s_after;
std::unordered_map<u32, std::vector<Flat>> s_pieces; // by the packet of their square...
std::map<std::pair<int, int>, std::vector<Flat>> s_on_squares; // ...or, where the port draws the square, by its view and its number

// The shade under a unit, a crate or a shot, a little away from the light. It covers what the game's does, which lies flat on
// the picture, half as high as it is wide: each point of it is put on the ground where it is seen
void draw_shade(const Fx& f) {
    const float r = 0.60f * f.size; // the game's picture leaves a border
    const V3 middle = f.at + unit({-LIGHT.x, 0, -LIGHT.z}) * (0.14f * r), eye = f.view.eye;
    HdVertex seen;
    if (!f.view.place(middle, seen)) return;
    const float wide = r * f.view.h / (seen.w * 4096), high = wide / 2;
    shade_at(f.view, [&](float across, float down) {
        const V3 way = f.view.through(seen.x + wide * across, seen.y + high * down);
        const V3 there = way.y < 0 ? eye + way * ((middle.y - eye.y) / way.y) : middle;
        return on_ground(there.x, there.z);
    });
}
void lay(const Fx& f) { // the part of it on the ground
    switch (f.kind) {
    case HALO: draw_halo(f, OF_WEAPON, 310); break;
    case ITEM: draw_halo(f, of_item(f.what), 240); shade(f.view, f.at + V3{30, 0, -6}, 158, 140); break;
    case SHADE: draw_shade(f); break;
    case DOME: draw_dome_foot(f); break;
    case SIGHT: draw_sight_ring(f); break;
    default: break;
    }
}
void cut_squares(int views, const std::function<u32(int, int)>& square) {
    struct C { V3 p; Rgb c; float a; };
    std::vector<C> p, q;
    for (const Flat& t : s_flat) {
        auto cell = [](float a, float b, float c, bool top) { return std::clamp((int)std::floor((top ? std::max({a, b, c}) : std::min({a, b, c})) / 512) + hd_mid(), 0, hd_side() - 1); };
        const int x0 = cell(t.p[0].x, t.p[1].x, t.p[2].x, false), x1 = cell(t.p[0].x, t.p[1].x, t.p[2].x, true), z0 = cell(t.p[0].z, t.p[1].z, t.p[2].z, false), z1 = cell(t.p[0].z, t.p[1].z, t.p[2].z, true);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
            const u32 at = square(views, z * hd_side() + x);
            std::vector<Flat>& pieces = at ? s_pieces[at] : s_on_squares[{views, z * hd_side() + x}];
            if (x0 == x1 && z0 == z1) { pieces.push_back(t); continue; } // most are in one
            p.clear();
            for (int k = 0; k < 3; k++) p.push_back({t.p[k], t.c[k], t.al[k]});
            for (int side = 0; side < 4 && p.size() > 2; side++) {
                const float edge = (float)((side < 2 ? x : z) + side % 2 - hd_mid()) * 512, way = side % 2 ? -1.f : 1.f;
                auto in = [&](const C& c) { return ((side < 2 ? c.p.x : c.p.z) - edge) * way; };
                q.clear();
                for (size_t i = 0; i < p.size(); i++) {
                    const C &a = p[i], &b = p[(i + 1) % p.size()];
                    const float da = in(a), db = in(b);
                    if (da >= 0) q.push_back(a);
                    if ((da < 0) != (db < 0)) q.push_back({a.p + (b.p - a.p) * (da / (da - db)), mix(a.c, b.c, da / (da - db)), lin(a.a, b.a, da / (da - db))});
                }
                p.swap(q);
            }
            for (size_t i = 2; i < p.size(); i++) pieces.push_back({{p[0].p, p[i - 1].p, p[i].p}, {p[0].c, p[i - 1].c, p[i].c}, t.how, t.a, t.v, {p[0].a, p[i - 1].a, p[i].a}, t.was, t.came});
        }
    }
}

} // namespace

// ---------------------------------------------------------------- the game draws
void hd_fx_view(bool on) {
    s_view = on && hd_on();
    s_open = false;
    if (on) {
        s_views++;
        s_unit = 0;
        s_cameras[s_views] = view_now();
        while (s_cameras.size() > 16) s_cameras.erase(s_cameras.begin());
    }
}

void hd_fx_item(u32 object) { // a thing lying on the ground, with an icon (not a weapon)
    if (!s_view) return;
    close();
    const u32 what = mem_read32(object + 184);
    if (mem_read32(what + 4) != 0) { // a weapon: the game's ring comes first, then its model
        open(HALO, at_pos(object + 8));
        return;
    }
    static const s8 WHICH[23] = {HEART, AMMO, SPEED_UP, GUN_FRENZY, PUMPED_UP, AMMO_CACHE, SHIELD, JET_PACK, ROCKET_BOOTS, ROUND, BASE_REPAIR, TELEPORTER, GUN_FRENZY, SUPER_VISION, -1, -1, -1, BIG_SLAP, -1, -1, -1, RANDOM, BANANA_SKIN};
    const u32 item = mem_read32(what) - 62;
    if (item >= 23 || WHICH[item] < 0) return;
    open(ITEM, at_pos(object + 8) + V3{0, 128, 0});
    s_now.what = WHICH[item] + (item == 22 ? mem_read16(object + 188) >> 8 & 3 : 0); // rubbish: which of its four pictures (ENG 80099C14)
}
void hd_fx_item_part() { if (s_open && s_now.kind == HALO) close(); }
void hd_fx_item_end() { if (s_view) close(); }

static V3 of_part(const View& v, V3 p) { // a place in the part being drawn, whose matrix the GTE holds, as one in the world
    double c[3], o[3];
    auto turn = [](int k) { return (double)(s16)(gte_read_ctrl(k / 2) >> (k % 2 * 16)) / 4096; };
    for (int r = 0; r < 3; r++) c[r] = turn(r * 3) * p.x + turn(r * 3 + 1) * p.y + turn(r * 3 + 2) * p.z + gte_fine_tr(r) - v.t[r];
    const double (&m)[3][3] = v.m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return {0, 0, 0};
    for (int r = 0; r < 3; r++) {
        o[r] = 0;
        for (int k = 0; k < 3; k++) { const int a = (k + 1) % 3, b = (k + 2) % 3, d = (r + 1) % 3, g = (r + 2) % 3; o[r] += (m[a][d] * m[b][g] - m[a][g] * m[b][d]) / det * c[k]; }
    }
    return {(float)o[0], (float)-o[1], (float)o[2]};
}
static V3 way_in_part(const View& v, V3 p) { return of_part(v, p) - of_part(v, {0, 0, 0}); } // a way in the part being drawn
// ENG 8009C6F4, what a pad is to build next: a box where a crate is missing. s4, s5, t7: which one, along x, from the top down
// and along z; the stack holds how many there are each way and the team's colour, the GTE the pad's place
void hd_fx_next_crate(CPU* c) {
    if (!s_view || s_open) return;
    const float CRATE = 256;
    const u32 sp = c->r[29], COUNTS = 104, COLOUR = 212;
    const u32 which[3] = {c->r[20], c->r[21], c->r[15]};
    const View v = view_now();
    open(NEXT_CRATE, of_part(v, V3{(float)which[0], (float)which[1], (float)which[2]} * CRATE));
    s_now.to = way_in_part(v, {CRATE, 0, 0}); s_now.up = way_in_part(v, {0, CRATE, 0}); s_now.over = way_in_part(v, {0, 0, CRATE});
    s_now.what = (int)(mem_read32(sp + COLOUR) & 0xFFFFFF);
    s_now.size = CRATE;
    for (u32 axis = 0; axis < 3; axis++) { // its sides that no other box covers
        if (which[axis] == 0) s_now.seed |= side_bit((int)axis, false);
        if (which[axis] + 1 == mem_read16(sp + COUNTS + axis * 2)) s_now.seed |= side_bit((int)axis, true);
    }
}
void hd_fx_next_crate_end() { if (s_open && s_now.kind == NEXT_CRATE) close(); }

void hd_fx_tracer(CPU* c) { // ENG 8009C2B4, a line from a0 to a1: a shot without a model
    if (!s_view || s_open) return;
    open(TRACER, at_pos(c->r[4]));
    s_now.to = at_pos(c->r[5]);
}
void hd_fx_tracer_end(CPU*) { if (s_open && s_now.kind == TRACER) close(); }

void hd_fx_propeller(CPU* c) { // ENG 8009C3B8, once the GTE holds its place: the corners of its picture on the stack, s1 not 0 when it turns fast
    if (!s_view || s_open) return;
    const u32 CORNERS = 48, corners = c->r[29] + CORNERS; // four, of 8 bytes
    auto corner_at = [&](u32 k) { const V3 p = at_pos(corners + k * 8); return V3{p.x, -p.y, p.z}; };
    const View v = view_now();
    open(PROPELLER, of_part(v, {0, 0, 0}));
    s_now.to = way_in_part(v, (corner_at(1) - corner_at(0)) * .5f);
    s_now.up = way_in_part(v, (corner_at(2) - corner_at(0)) * .5f);
    s_now.over = s_unit_mid;
    s_now.size = len(s_now.to);
    s_now.what = c->r[17] != 0; // fast
    s_now.obj = s_unit;
}
void hd_fx_propeller_end(CPU*) { if (s_open && s_now.kind == PROPELLER) close(); }

void hd_fx_sprite(CPU* c) { // a sprite at a place: told by the picture, the way it is laid on and its size (below 0: put behind its place)
    if (s_view && !s_open && s_unit && (c->r[6] & 0xFFFF) == 4 && c->r[7] == 1 && (s32)c->r[5] == -650) { // a Mega buddy's light, or a Gun Frenzy's or Big Slap's
        const View v = view_now();
        const V3 p = at_pos(c->r[4]);
        open(AURA, of_part(v, {p.x, -p.y, p.z}));
        const float away = std::max(1.f, len(v.eye - s_now.at));
        s_now.size = 325 * away / (away + 325);
        s_now.what = (int)(mem_read32(c->r[29] + 16) & 0xFFFFFF);
        s_now.obj = s_unit;
        return;
    }
    if (s_view && !s_open && s_unit && (c->r[6] & 0xFFFF) == 3 && c->r[7] == 1 && c->r[5] == 250) { // a Gun Frenzy's light on a hand
        const V3 p = at_pos(c->r[4]);
        open(GLOW, of_part(view_now(), {p.x, -p.y, p.z}));
        s_now.size = 125;
        s_now.to = s_unit_mid;
        s_now.what = (int)(mem_read32(c->r[29] + 16) & 0xFFFFFF);
        s_now.obj = s_unit;
        return;
    }
    const u32 SHINE_SIZE = 75, PUFF_PICTURE = 3; // ENG 80097814: a spot of light on a buddy's body, which the port's buddies do not have
    if (s_view && !s_open && s_unit && c->r[6] == PUFF_PICTURE && c->r[7] == 1 && c->r[5] == SHINE_SIZE) {
        open(SHINE, {0, 0, 0});
        return;
    }
    if (s_view && !s_open && c->r[6] == 3 && c->r[7] == 1 && (s32)c->r[5] == -300) { // a thrown thing's light
        open(GLOW, at_pos(c->r[4]));
        s_now.size = 150;
        s_now.what = (int)(mem_read32(c->r[29] + 16) & 0xFFFFFF);
        return;
    }
    if (!s_view || s_open || c->r[6] != 3 || c->r[7] != 1 || (s32)c->r[5] < 600) return;
    const u32 col = mem_read32(c->r[29] + 16);
    open(DOME, at_pos(c->r[4]) + V3{0, -300, 0});
    s_now.size = 385 + (float)(c->r[5] - 600) * 0.06f;
    s_now.heat = (col & 0xFFFFFF) == 0x707070 ? 1.f : 0.f; // hit
}
void hd_fx_sprite_end(CPU*) { if (s_open && (s_now.kind == DOME || s_now.kind == AURA || s_now.kind == GLOW || s_now.kind == SHINE)) close(); } // not what is around it
// The shade under the thing at a0, a1 wide: on the ground, so it is drawn with the squares and before all that stands on them
void hd_fx_shade(CPU* c) {
    if (!s_view || s_open || hd_src_park_now()) return;
    const u32 thing = c->r[4];
    const V3 over = at_pos(thing), at = {over.x, ground(over.x, over.z), over.z};
    open(SHADE, at);
    s_now.size = (float)c->r[5];
    const bool has_a_record = thing < c->r[29]; // else its place is a copy on the stack, where another's was a moment ago
    if (!has_a_record) return;
    Shaded& known = s_shaded[thing];
    if (s_views - known.view >= hd_src_views_of_a_frame()) known = {s_views, at, s_views - known.view < 3 * hd_src_views_of_a_frame() ? at - known.at : V3{}};
    s_now.to = known.came;
}
void hd_fx_shade_end(CPU*) { if (s_open && s_now.kind == SHADE) close(); }

void hd_fx_ring(CPU* c) { // from radius a0 to a1, colours a2 and a3: the one that runs along a Gun Frenzy's or a Big Slap's body
    if (!s_view || s_open || !s_unit || c->r[4] != 180 || c->r[5] != 240 || mem_read32(c->r[29] + 16) != 1) return;
    const View v = view_now();
    const u32 at = mem_read32(c->r[29] + 24);
    const V3 p = {(float)(s16)mem_read16(at), (float)(s16)mem_read16(at + 2), (float)(s16)mem_read16(at + 4)};
    open(RING, of_part(v, p));
    s_now.to = of_part(v, p + V3{0, 240, 0}) - s_now.at;
    s_now.up = of_part(v, p + V3{0, 0, 240}) - s_now.at;
    s_now.size = 240;
    s_now.what = (int)(c->r[7] & 0xFFFFFF);
    s_now.obj = s_unit;
}
void hd_fx_ring_end(CPU*) { if (s_open && s_now.kind == RING) close(); }

// The rings of now: whose the target is, and whether it hides a ring on the ground, settled when it becomes the target.
struct Aimed { bool over; int side; u64 when; };
static std::map<std::pair<u32, u32>, Aimed> s_aimed; // by player and target
static Aimed* s_aim;
static bool hides_ring(const View& v, V3 foot, float round, float high, float ring) { // more than a quarter of it, from the eye
    int hidden = 0;
    for (int k = 0; k < 32; k++) {
        const V3 p = foot + V3{std::cos((float)k * TAU / 32), 0, std::sin((float)k * TAU / 32)} * ring, way = unit(v.eye - p);
        for (float d = 0; way.y * d < high && d < 3 * ring; d += std::max(8.f, round / 4)) {
            const V3 q = p + way * d - foot;
            if (q.x * q.x + q.z * q.z < round * round) { hidden++; break; }
        }
    }
    return hidden > 8;
}
void hd_fx_sight(CPU* c) { // round the target a1; a2: 0 it can be locked, 1 it is, 2 no target
    if (!s_view || s_open) return;
    if (!c->r[5] || (c->r[6] & 0xFFFF) > 1) return;
    const u32 box = c->r[5] + 104, kind = mem_read32(box + 16);
    auto half = [&](u32 o) { return (float)(s16)mem_read16(box + o); };
    const V3 o = at_pos(c->r[5] + 8), mid = {o.x, -half(6), o.z};
    const float up = kind == 0 ? half(52) : kind == 1 ? half(54) / 2 : kind == 3 ? half(50) / 2 : 128, wide = kind <= 1 ? half(52) : std::max(half(48), half(52)) * .6f;
    open(SIGHT, mid);
    s_now.size = std::clamp(wide * 1.55f + 90, 200.f, 450.f); // a larger target hides it
    s_now.high = mid.y + up;
    s_now.what = (int)(c->r[6] & 1);
    for (auto a = s_aimed.begin(); a != s_aimed.end();) a = g_dbg_frames - a->second.when > 30 || g_dbg_frames < a->second.when ? s_aimed.erase(a) : std::next(a);
    const auto [a, fresh] = s_aimed.try_emplace({c->r[4], c->r[5]}, Aimed{});
    s_aim = &a->second;
    s_aim->when = g_dbg_frames;
    if (fresh) s_aim->over = hides_ring(s_now.view, mid - V3{0, up, 0}, kind == 3 ? (half(48) + half(52)) * .275f : wide, 2 * up, s_now.size * .9f);
    if (!s_aim->over) return;
    // as large as the game's: 32 of its 256 lines, locked it comes and goes between 27 and 39
    const float lines = s_now.what & 1 ? 33.f + 5.7f * std::sin((float)(mem_read32(ra(0x800C048Cu)) & 63) * TAU / 64) : 32.f;
    s_now.what |= 8;
    s_now.size = s_now.view.line(mid, lines / 2 * 240 / (float)gpu_display().h);
}
void hd_fx_sight_end(CPU*) {
    if (!s_open || s_now.kind != SIGHT) return;
    if (prim_pos() > s_now.lo && s_aim) { // its colour says whose the target is; a locked one's flashes, white every fourth time
        const u32 k = mem_read32(0x80000000u | (s_now.lo + 4));
        const bool r = k & 0x80, g = k & 0x8000, b = k & 0x800000;
        if (!(r && g && b)) s_aim->side = b ? 2 : g ? 4 : 0;
        s_now.what |= s_aim->side;
    }
    close();
}

// The game draws one of its effects: the port draws those from the battle's memory (scene_effects.h), so the packets are left out.
// The story map, which is no battle's view, keeps the game's
static void leave_out() { if (s_view && !s_open && hd_src_in_battle_view()) open(LEFT_OUT, {0, 0, 0}); }
void hd_fx_effect(u32 effect) {
    scene_check_effect(effect);
    leave_out();
}
void hd_fx_small_effect(u32 effect) {
    scene_check_effect(effect);
    leave_out();
}
void hd_fx_effect_end(CPU*) {
    scene_check_effect_ends();
    if (s_open && s_now.kind == LEFT_OUT) close();
}

static V3 flies(u32 object) { // its way
    const V3 v = at_pos(object + 60);
    return len(v) > 1 ? unit(v) : V3{0, 1, 0};
}
void hd_fx_dart(CPU* c) { // place a0, speed a1, item a2
    if (!s_view) return;
    if (s_open && s_now.kind == SHOT) close();
    if (s_open) return;
    const V3 p = at_pos(c->r[4]), v = at_pos(c->r[5]) * (1.f / 16);
    open(DART, p - v);
    s_now.to = p + v;
    s_now.size = .45f * (c->r[6] == 18 ? 220.f : c->r[6] == 63 ? 350.f : c->r[6] == 22 ? 120.f : 150.f);
    s_now.what = c->r[6] == 18 || c->r[6] == 63 ? 0x40FF40 : c->r[6] == 22 ? 0x2060FF : 0x30E0FF;
}
void hd_fx_banner(CPU* c) { // a flag's cloth: colour a0, how high on the pole a1; the GTE holds its model's place
    if (!s_view || s_open) return;
    const View v = view_now();
    const V3 o = of_part(v, {0, 0, 0});
    open(BANNER, o);
    s_now.to = of_part(v, {1, 0, 0}) - o; s_now.up = of_part(v, {0, 1, 0}) - o; s_now.over = of_part(v, {0, 0, 1}) - o;
    s_now.size = (float)((s32)(c->r[5] * 650) >> 12);
    s_now.what = (int)(c->r[4] & 0xFFFFFF);
    s_now.seed = (int)(mem_read32(ra(0x800C0464u)) & 0xFFFF);
}
void hd_fx_piece_end(CPU*) { if (s_open && (s_now.kind == DART || s_now.kind == BANNER)) close(); }
void hd_fx_chosen(u32 corners) { // ROT 800C6964, the frame round the chosen crate: the eight corners of the crate, in the world
    if (!s_view || s_open) return;
    const View v = view_now();
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f, w = 0;
    for (u32 k = 0; k < 8; k++) {
        HdVertex o{};
        if (!v.place(at_pos(corners + k * 8), o)) return;
        x0 = std::min(x0, o.x); x1 = std::max(x1, o.x); y0 = std::min(y0, o.y); y1 = std::max(y1, o.y);
        w = o.w;
    }
    open(CHOSEN, {x0 - 14 * v.wide, y0 - 6, 0}); // the middle of the line; the game's own frame is 24 and 12 away
    s_now.to = {x1 + 14 * v.wide, y1 + 6, 0};
    s_now.high = w;
}
void hd_fx_chosen_end(CPU*) { if (s_open && s_now.kind == CHOSEN) close(); }

void hd_fx_shots_end(CPU*) { if (s_open && s_now.kind == SHOT) close(); }

void hd_fx_landed(u32 crate) { // a crate comes to rest on the ground
    if (!hd_on()) return;
    s_landings.erase(std::remove_if(s_landings.begin(), s_landings.end(), [&](const Landing& l) { return l.crate == crate || g_dbg_frames - l.since > DUST_TIME; }), s_landings.end());
    s_landings.push_back({crate, g_dbg_frames});
}
static int s_shot_weapon = -1; // of the object that is drawn, when it is a shot in flight
int hd_fx_shot_weapon() { return s_shot_weapon; }
void hd_fx_shot_own() { if (s_open && s_now.kind == SHOT) s_open = false; }
void hd_fx_object(u32 object, int number) { // that crate drawn, as model `number`
    s_shot_weapon = -1;
    if (!s_view) return;
    if (s_open && s_now.kind == SHOT) close();
    s_unit = number;
    s_unit_mid = at_pos(object + 8) + V3{0, 250, 0};
    if (mem_read32(object + 120) == 0) { // rockets, grenades and shells that fly, by their model's name
        static const struct { const char* name; int what; float k; } SHOTS[] = {{"P_BAZOOKA_SHEL", ROCKET, 150}, {"P_MED_ROCKET", ROCKET, 130}, {"P_SMALL_ROCKET", ROCKET, 100},
                                                                                {"P_GRENADE", GRENADE, 85}, {"P_MED_SHELL", BULLET, 150}, {"P_SMALL_SHELL", BULLET, 110}};
        const u32 entry = mem_read32(object + 100), model = hd_in_ram(entry) ? mem_read32(entry) : 0;
        if (hd_in_ram(model) && mem_read8(model) == 'P' && mem_read8(model + 1) == '_') s_shot_weapon = hd_shot_fired_by(object);
        if (hd_in_ram(model))
            for (const auto& s : SHOTS) {
                size_t k = 0;
                while (s.name[k] && (char)mem_read8(model + (u32)k) == s.name[k]) k++;
                if (s.name[k]) continue;
                open(SHOT, at_pos(object + 8));
                s_now.obj = number;
                s_now.what = s.what; s_now.size = s.k; s_now.to = flies(object);
            }
    }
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
    s_sent.clear(); s_before.clear(); s_after.clear(); s_pieces.clear(); s_on_squares.clear();
    s_sent.swap(s_built);
    std::sort(s_sent.begin(), s_sent.end(), [](const Fx& a, const Fx& b) { return a.lo < b.lo; });
}
int hd_fx_packet(u32 addr) { // one of an effect's: the port draws it
    auto f = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Fx& b) { return a < b.lo; });
    if (f == s_sent.begin() || addr >= (--f)->hi) return 0;
    f->age = 100;
    f->last = addr;
    return f->views;
}

bool is_line(Kind kind) { return kind == DART || kind == TRACER; }
// Drawn flat, facing the camera, for something round. The others are where they are drawn
bool is_flat(Kind kind) {
    switch (kind) {
    case BANNER: case NEXT_CRATE: case PROPELLER: return false;
    default: return !is_line(kind);
    }
}
float reach_of(const Fx& f) {
    const float ASLANT = 2; // the ground it stands on is seen aslant: more of it is before the drawing than half its height
    if (!is_flat(f.kind)) return 0;
    return ASLANT * (f.kind == ITEM ? 150 : f.size);
}

// all packets are known: `first_last` gives those of a model; `square` that of a square of the ground in a view; `after` the
// packet to draw an effect after that covers a box and has its last packet there: a model behind it may have to wait
void hd_fx_sent(const std::function<std::pair<u32, u32>(int)>& first_last, const std::function<u32(int, int)>& square, const std::function<u32(u32, const int (&)[4])>& after) {
    auto due = [&](int i) { s_after[s_sent[(size_t)i].last].push_back({i, WHOLE}); };
    for (int i = 0; i < (int)s_sent.size(); i++) {
        Fx& f = s_sent[(size_t)i];
        if (f.kind == SHINE || f.kind == LEFT_OUT) continue;
        const bool line = is_line(f.kind);
        f.reach = reach_of(f);
        if (f.obj && (f.kind == GLOW || f.kind == RING)) {
            if (const auto p = first_last(f.obj); p.first) {
                f.age = 100;
                if (f.kind == RING) { s_before[p.first].push_back({i, BEHIND}); s_after[p.second].push_back({i, WHOLE}); }
                else if (len(f.view.eye - f.at) > len(f.view.eye - f.to)) s_before[p.first].push_back({i, BEHIND}); // the far hand
                else s_after[p.second].push_back({i, WHOLE});
            } else if (f.age == 100) s_after[f.last].push_back({i, WHOLE});
            continue;
        }
        if (f.kind == PROPELLER) { // before the whole vehicle or after it
            const auto p = f.obj ? first_last(f.obj) : std::pair<u32, u32>{0, 0};
            if (!p.first) { if (f.age == 100) s_after[f.last].push_back({i, WHOLE}); continue; }
            f.age = 100;
            if (len(f.view.eye - f.at) > len(f.view.eye - f.over)) s_before[p.first].push_back({i, BEHIND});
            else s_after[p.second].push_back({i, WHOLE});
            continue;
        }
        if (f.kind == AURA) {
            if (const auto p = first_last(f.obj); p.first) { f.age = 100; s_before[p.first].push_back({i, BEHIND}); }
            else if (f.age == 100) s_after[f.last].push_back({i, WHOLE});
            continue;
        }
        if (f.kind == DUST) {
            const auto p = first_last(f.obj);
            if (p.first) { f.age = 100; s_before[p.first].push_back({i, BEHIND}); s_after[p.second].push_back({i, WHOLE}); }
            continue;
        }
        if (f.age != 100) continue;
        if (f.kind == NEXT_CRATE || f.kind == CHOSEN || (f.kind == SIGHT && f.what & 8)) { due(i); continue; } // units before it are drawn after it: it does not wait for those that wait
        const float r = line ? len(f.to - f.at) * .5f : f.kind == BANNER ? 330 : f.kind == ITEM ? 150 : f.size * 1.1f;
        const V3 mid = line ? (f.at + f.to) * .5f : f.kind == BANNER ? f.at + f.to * (f.size + 140) + f.up * 235 : f.kind == SIGHT ? V3{f.at.x, f.high + f.size * .5f, f.at.z} : f.at;
        HdVertex o;
        if (f.view.place(mid, o)) {
            const float w = r / f.view.line(mid, 1) * (float)gpu_display().h / 240;
            f.last = after(f.last, {(int)(o.x - w * f.view.wide), (int)(o.y - w), (int)(o.x + w * f.view.wide), (int)(o.y + w)});
        }
        if (f.kind != HALO && f.kind != SHADE && (f.kind != SIGHT || (f.what & 1))) due(i);
        s_flat.clear();
        s_lay = true;
        lay(f);
        s_lay = false;
        const auto before = s_cameras.find(f.views - hd_src_views_of_a_frame()); // every view of a frame has a list of its own: this one's, a frame before
        if (g_interp_on && before != s_cameras.end() && len(before->second.eye - f.view.eye) < 1500)
            for (Flat& t : s_flat) {
                t.was = &before->second;
                if (f.kind == SHADE) t.came = f.to;
            }
        cut_squares(f.views, square);
    }
    for (Fx& f : s_sent) if (f.age != 100 && ++f.age <= 2) s_built.push_back(f); // of the next list, built meanwhile, or never sent
}

bool hd_fx_due(u32 addr, bool before) {
    if (before) return !s_before.empty() && s_before.count(addr);
    return (!s_after.empty() && s_after.count(addr)) || (!s_pieces.empty() && s_pieces.count(addr));
}

const HdShown& hd_fx_solid(int which) { return s_solids[(size_t)which]; }

static void parts_begin() { s_out.clear(); s_parts.clear(); s_was.clear(); s_solids.clear(); }
static const std::vector<HdEffectPart>& parts_made(const HdVertex*& v, const HdVertex*& was) {
    part(0);
    s_parts.pop_back();
    s_was.resize(s_out.size());
    v = s_out.data(); was = s_was.data();
    return s_parts;
}
static void draw_pieces(const std::vector<Flat>& pieces) {
    const View* soft_of = nullptr;
    for (const Flat& t : pieces) {
        if (t.how == SOFT) { // one effect's at a time: its view is its own
            if (!s_soft.empty() && t.v != soft_of) soft_out();
            soft_of = t.v;
            for (int k = 0; k < 3; k++) {
                s_soft.push_back(soft(*t.v, t.p[k], {t.c[k], t.al[k]}));
                HdVertex& w = s_soft.back().was;
                if (!t.was || !t.was->place(t.p[k] - t.came, w)) w = s_soft.back().times;
            }
            continue;
        }
        soft_out();
        if (s_parts.empty() || s_how != t.how || s_cover != t.a || s_parts.back().ground != (t.was != nullptr)) part(t.how, t.a);
        s_parts.back().ground = t.was != nullptr;
        const size_t n = s_out.size();
        tri(*t.v, t.p[0], t.c[0], t.p[1], t.c[1], t.p[2], t.c[2]);
        if (!t.was || s_out.size() == n) continue;
        s_was.resize(n);
        for (int k = 0; k < 3; k++) {
            HdVertex w;
            s_was.push_back(t.was->place(t.p[k] - t.came, w) ? w : s_out[n + (size_t)k]);
        }
    }
    soft_out();
}

bool hd_fx_lies_on(int view, int square) { return !s_on_squares.empty() && s_on_squares.count({view, square}); }

const std::vector<HdEffectPart>& hd_fx_on_square(int view, int square, const HdVertex*& v, const HdVertex*& was) {
    parts_begin();
    if (const auto pieces = s_on_squares.find({view, square}); pieces != s_on_squares.end()) draw_pieces(pieces->second);
    return parts_made(v, was);
}

const std::vector<HdEffectPart>& hd_fx_draw(u32 addr, bool before, const HdVertex*& v, const HdVertex*& was) {
    parts_begin();
    if (auto p = s_pieces.find(addr); !before && p != s_pieces.end()) draw_pieces(p->second);
    auto& m = before ? s_before : s_after;
    if (auto d = m.find(addr); d != m.end())
        for (const Due& k : d->second) {
            const Fx& f = s_sent[(size_t)k.fx];
            const size_t drawn = s_out.size();
            switch (f.kind) {
            case ITEM: draw_item(f); break;
            case DOME: draw_dome(f); break;
            case SIGHT: if (f.what & 8) draw_sight_over(f); else draw_sight_pointer(f); break;
            case DUST: draw_dust(f, k.how != BEHIND); break;
            case SHOT: draw_shot(f); break;
            case NEXT_CRATE: draw_next_crate(f); break;
            case TRACER: draw_tracer(f); break;
            case PROPELLER: if (f.what) draw_propeller_fast(f); else draw_propeller_slow(f); break;
            case AURA: draw_aura(f); break;
            case GLOW: draw_glow(f); break;
            case CHOSEN: draw_chosen(f); break;
            case RING: draw_ring(f, k.how != BEHIND); break;
            case BANNER: draw_banner(f); break;
            case DART: draw_dart(f); break;
            case HALO: case SHADE: case SHINE: case LEFT_OUT: break; // the ring is on the ground
            }
            for (size_t i = drawn; i < s_out.size(); i++) s_out[i].w = std::max(s_out[i].w - f.reach / 4096, s_out[i].w / 4);
        }
    return parts_made(v, was);
}
