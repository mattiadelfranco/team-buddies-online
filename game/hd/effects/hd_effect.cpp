// hd_effect.cpp - trial of the HD look (TB_HD): the sight, the frame round a chosen crate and the shadows of
// figures drawn as shapes of the port's own, in the place, size and time the game gives them.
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

enum Kind { SIGHT, CHOSEN, SHADE, LEFT_OUT, LEFT_OUT_THING };
struct Fx {
    Kind kind;
    View view;
    int views;               // the view's number
    V3 at;
    float size = 0;
    int what = 0;            // which power-up; sight: 1 locked, 2 one's own, 4 nobody's, 8 over the target; smoke: 1 dark
    float high = 0;
    V3 to{};                 // where it flies; a beam: its end
    V3 over{};               // a flag: across it
    int step = 0;            // a shard: how long it has flown
    int seed = 0;            // smoke: its own shape, the same as long as it lives
    u32 lo = 0, hi = 0;
    float reach = 0;         // how far from its place it goes: it is drawn flat, but nothing within that is before it
    int age = 0;             // 100: in the list going out
    u32 last = 0;            // its last packet there
};
std::vector<Fx> s_built, s_sent; // noted; in the list going out
bool s_view, s_open;
int s_views;
Fx s_now;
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

struct Shaded { int view = 0; V3 at{}, came{}; }; // where the ground under it was in that view, and how far it had come
std::unordered_map<u32, Shaded> s_shaded; // by the address of its place, which is in its record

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
std::unordered_map<u32, std::vector<int>> s_after; // which effects are drawn after a packet
std::map<std::pair<int, int>, std::vector<Flat>> s_on_squares; // what lies on the ground, by the view and the number of the square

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
    case SHADE: draw_shade(f); break;
    case SIGHT: draw_sight_ring(f); break;
    default: break;
    }
}
void cut_squares(int views) {
    struct C { V3 p; Rgb c; float a; };
    std::vector<C> p, q;
    for (const Flat& t : s_flat) {
        auto cell = [](float a, float b, float c, bool top) { return std::clamp((int)std::floor((top ? std::max({a, b, c}) : std::min({a, b, c})) / 512) + hd_mid(), 0, hd_side() - 1); };
        const int x0 = cell(t.p[0].x, t.p[1].x, t.p[2].x, false), x1 = cell(t.p[0].x, t.p[1].x, t.p[2].x, true), z0 = cell(t.p[0].z, t.p[1].z, t.p[2].z, false), z1 = cell(t.p[0].z, t.p[1].z, t.p[2].z, true);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
            std::vector<Flat>& pieces = s_on_squares[{views, z * hd_side() + x}];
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
        s_cameras[s_views] = view_now();
        while (s_cameras.size() > 16) s_cameras.erase(s_cameras.begin());
    }
}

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

// A thing that the port draws from the battle's memory (hd_src_object), whatever the game draws of it: until the next one
void hd_fx_leave_out_thing() {
    if (s_open) close();
    if (s_view) open(LEFT_OUT_THING, {0, 0, 0});
}
void hd_fx_thing_ends() { if (s_open && s_now.kind == LEFT_OUT_THING) close(); }
void hd_fx_next_crates_end(CPU*) { hd_fx_thing_ends(); }
// ---------------------------------------------------------------- the list goes out
void hd_fx_forget(u32 lo, u32 hi) { // the packets there are written over
    s_built.erase(std::remove_if(s_built.begin(), s_built.end(), [&](const Fx& f) { return f.lo >= lo && f.lo < hi; }), s_built.end());
}
void hd_fx_list() {
    s_sent.clear(); s_after.clear(); s_on_squares.clear();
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

// How much nearer than its place it counts: one that is drawn flat, facing the camera, stands for something round
float reach_of(const Fx& f) {
    constexpr float ASLANT = 2;                // the ground it stands on is seen aslant: more of it is before the drawing than half its height
    return ASLANT * f.size;
}

void hd_fx_sent() { // all packets are known
    for (int i = 0; i < (int)s_sent.size(); i++) {
        Fx& f = s_sent[(size_t)i];
        if (f.kind == LEFT_OUT || f.kind == LEFT_OUT_THING) continue;
        f.reach = reach_of(f);
        if (f.age != 100) continue;
        if (f.kind == CHOSEN || (f.kind == SIGHT && f.what & 8)) { s_after[f.last].push_back(i); continue; }
        if (f.kind != SHADE && (f.kind != SIGHT || (f.what & 1))) s_after[f.last].push_back(i);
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
        cut_squares(f.views);
    }
    for (Fx& f : s_sent) if (f.age != 100 && ++f.age <= 2) s_built.push_back(f); // of the next list, built meanwhile, or never sent
}

bool hd_fx_due(u32 addr) { return !s_after.empty() && s_after.count(addr); }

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

const std::vector<HdEffectPart>& hd_fx_draw(u32 addr, const HdVertex*& v, const HdVertex*& was) {
    parts_begin();
    if (const auto due = s_after.find(addr); due != s_after.end())
        for (int which : due->second) {
            const Fx& f = s_sent[(size_t)which];
            const size_t drawn = s_out.size();
            switch (f.kind) {
            case SIGHT: if (f.what & 8) draw_sight_over(f); else draw_sight_pointer(f); break;
            case CHOSEN: draw_chosen(f); break;
            case SHADE: case LEFT_OUT: case LEFT_OUT_THING: break;
            }
            for (size_t i = drawn; i < s_out.size(); i++) s_out[i].w = std::max(s_out[i].w - f.reach / 4096, s_out[i].w / 4);
        }
    return parts_made(v, was);
}
