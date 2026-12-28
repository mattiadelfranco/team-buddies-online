// hd_effect.cpp - trial of the HD look (TB_HD): power-ups, shield, sight, explosions, smoke and dust drawn as shapes of the
// port's own, in the place, size and time the game gives them.
//
// As hd_source.cpp does for the models: the game's routines that draw them are hooked (recomp/region_pal.inc), what they
// draw and where they write it is noted, nothing is written into the game's memory. When the list goes out the game's
// packets are left out and the port's shapes are drawn at the last of them. What lies on the ground (shadows, the marks of
// explosions, the sight's ring) is cut into the ground's squares, each piece drawn right after its square, so that hills and models cover it as they do the
// ground.
// European build: where things are in memory is in NOTE-EFFETTI.md on the branch hd-tutto.
#include "hd_kept.h"
#include "hd_solid.h"
#include "hd_paint.h"
#include "hd_world.h"
#include "hud_hd.h"
#include "keys.h"
#include "platform_common.h"
#include "region.h"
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

enum Kind { ITEM, DOME, SIGHT, BLAST, SMOKE, DUST, STARS, ICE, WAVE, SHOT, FIREBALL, MUZZLE, BEAM, EDGE, AURA, GLOW, SPARKLE, SCRAP, DROP, SPRAY, RING, HEAL, FLAME, HALO, SHARD, BIT, BANNER, DART, THROWER, BURST, POP, RISEN, PICTURE, CHOSEN, RIM_LIGHT, NEXT_CRATE, TRACER, PROPELLER, SHADE, LEFT_OUT };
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
    std::vector<int> inside;  // the units who stand in it, by their models' numbers: drawn after it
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

std::unordered_map<u32, int> s_drawn;    // the view's objects, their numbers
enum State { BURNS = 1, STUNNED = 2, FROZEN = 4 };
std::map<u32, int> s_states;             // units seen so, by the sprites the game gives them
struct Round { float high, wide; };
std::map<u32, Round> s_rounds;           // of those stunned: how high over its feet the game's stars go round it, and how far out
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
struct Kept { HdSolid solid; std::vector<std::vector<u16>> lines; }; // for the graphics card: three corners for each of its triangles, then its hulls'
const Kept& kept(const Solid& s) {
    static std::map<const Solid*, Kept> all;
    Kept& k = all[&s];
    if (k.solid.made) return k;
    auto put = [&](V3 p, V3 n, V3 out, Rgb c, float low, int kind) {
        k.solid.points.push_back(solid_point({p.x, p.y, p.z}, {n.x, n.y, n.z}, {out.x, out.y, out.z}, {(u8)(c.r + .5f), (u8)(c.g + .5f), (u8)(c.b + .5f)}, low, kind));
    };
    const Rgb ink = {13, 13, 14};
    for (const Tri& t : s.t) for (int c = 0; c < 3; c++) put(t.p[c], unit(t.n[c]), {0, 0, 0}, t.ink ? ink : s.parts[(size_t)t.part].c, t.ink ? 1 : s.parts[(size_t)t.part].low, t.ink ? SOLID_OWN | SOLID_DARK : SOLID_OWN);
    for (const Hull& h : s.hulls) {
        const size_t from = k.solid.points.size();
        for (size_t i = 0; i < h.p.size(); i++) put(h.p[i], {0, 0, 0}, h.out[i], ink, 0, SOLID_INK);
        k.lines.emplace_back();
        for (const auto& t : h.t) for (int c : t) k.lines.back().push_back((u16)(from + (size_t)c));
    }
    k.solid.done();
    return k;
}
std::deque<HdShown> s_solids; // of the parts
void solid(const View& v, const Solid& s, const Pose& at) {
    const V3 eye = at.from(v.eye);
    const float w = v.line(at.p, hd_ink()) / at.k;
    const Kept& k = kept(s);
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
    if (!hd_solid_ahead(k.solid, seen)) return;
    part(0);
    s_solids.emplace_back();
    HdShown& o = s_solids.back();
    o.seen.push_back(seen);
    o.begin(&k.solid, 0);
    for (size_t j = 0; j < s.hulls.size(); j++) { // the line around all of it
        const Hull& h = s.hulls[j];
        for (size_t i = 0; i < h.t.size(); i++)
            if (dot(h.face[i], eye - h.p[(size_t)h.t[i][0]] - h.out[(size_t)h.t[i][0]] * w) < 0) o.order.insert(o.order.end(), &k.lines[j][i * 3], &k.lines[j][i * 3] + 3);
    }
    static std::vector<int> order;
    order.clear();
    s.order(eye, order);
    for (int i : order) {
        const Tri& t = s.t[(size_t)i];
        if ((dot(t.face, eye - t.p[0]) > 0) != t.ink) for (int c = 0; c < 3; c++) o.order.push_back((u16)(i * 3 + c));
    }
    o.end();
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

// balls that touch as one see-through body, seen as a shape round `c`: from there it reaches as far as the farthest ball that way.
// Always as many corners, so that the frames in between move them. at(s, l): its look at a share s of `R` from the middle, l the light there
float widest(V3 c, const std::vector<Ball>& b) { float r = 1; for (const Ball& k : b) r = std::max(r, len(k.c - c) + k.r); return r; }
template <class Look>
void veil(const View& v, V3 c, float R, const std::vector<Ball>& b, int n, const Look& at) {
    static const float SHARE[5] = {0, .34f, .62f, .84f, 1};
    const V3 e = unit(v.eye - c), u = unit(cross(e, {0, 1, 0.01f})), w = cross(u, e);
    const float all = widest(c, b) * 1.1f;
    if (off_screen(v, c + u * all + w * all) & off_screen(v, c + u * all - w * all) & off_screen(v, c - u * all + w * all) & off_screen(v, c - u * all - w * all)) return;
    const float away = len(v.eye - c), soft_edge = v.line(c, 1.5f * PX);
    struct Disc { float x, y, r; };
    std::vector<Disc> d;
    for (const Ball& k : b) { const V3 o = k.c - c; const float s = away / std::max(1.f, away - dot(o, e)); d.push_back({dot(o, u) * s, dot(o, w) * s, k.r * s}); }
    auto look = [&](float x, float y, float fade) {
        float z = 0, l = .5f; // the ball in front there
        for (const Disc& k : d) {
            const float h = k.r * k.r - (x - k.x) * (x - k.x) - (y - k.y) * (y - k.y);
            if (h > z * z) { z = std::sqrt(h); l = .5f + .5f * dot(u * ((x - k.x) / k.r) + w * ((y - k.y) / k.r) + e * (z / k.r), LIGHT); }
        }
        Soft s = at(std::hypot(x, y) / R, l);
        return soft(v, c + u * x + w * y, {{s.c.r * fade, s.c.g * fade, s.c.b * fade}, s.a * fade});
    };
    const int rings = 6;
    std::vector<SoftVertex> g((size_t)(n * rings));
    for (int k = 0; k < n; k++) {
        const float a = (float)k * TAU / (float)n, x = std::cos(a), y = std::sin(a);
        float reach = 0;
        for (const Disc& q : d) {
            const float m = q.x * x + q.y * y, h = q.r * q.r - (q.x * q.x + q.y * q.y - m * m);
            if (h > 0) reach = std::max(reach, m + std::sqrt(h));
        }
        const float in = std::max(0.f, reach - soft_edge);
        for (int r = 0; r < rings; r++) { const float f = r < 5 ? in * SHARE[r] : reach; g[(size_t)(r * n + k)] = look(x * f, y * f, r < 5 ? 1.f : 0.f); }
    }
    for (int r = 0; r + 1 < rings; r++) for (int k = 0; k < n; k++) {
        const int k1 = (k + 1) % n;
        const SoftVertex &p = g[(size_t)(r * n + k)], &q = g[(size_t)((r + 1) * n + k)], &o = g[(size_t)((r + 1) * n + k1)], &m = g[(size_t)(r * n + k1)];
        s_soft.insert(s_soft.end(), {p, q, o});
        if (r) s_soft.insert(s_soft.end(), {p, o, m});
    }
    soft_out();
}

Soft veiled(const Rgb (&c)[4], Rgb rim, float a, float s, float light) { // the middle covers most, the edge about half as much
    return layer(mix(ramp(c, std::clamp(1.05f - s * .95f + light * .12f - .06f, 0.f, 1.f)), rim, smooth(.62f, 1.02f, s) * .35f), std::min(1.f, a * lin(1.10f, .52f, smooth(.15f, 1, s))));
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

void draw_blast(const Fx& f) { // fire, then pale smoke in the same balls
    const float t = f.t, u = std::min(1.f, t / .62f), k = f.size * .72f, fade = t >= .62f ? 0 : u < .35f ? 1 : 1 - std::pow((u - .35f) / .65f, 1.3f), hot = std::clamp(1 - (t - .30f) / .16f, 0.f, 1.f);
    if (fade <= 0) return;
    Rnd q(11);
    const V3 c = f.at + V3{0, f.size * lin(.35f, .62f, ease(t)), 0};
    std::vector<Ball> l;
    for (int i = 0; i < 6; i++) {
        const float a = (float)i * TAU / 6 + .3f + (q() - .5f) * .7f, s = .66f + q() * .5f;
        const float r = k * lin(.24f, .46f, ease(u * 2)) * s * (1 - .35f * std::clamp((u - .5f) * 2, 0.f, 1.f)), d = k * lin(.10f, .62f, ease(u * 1.3f)) * (i % 2 ? 1 : .7f);
        l.push_back({c + V3{std::cos(a) * d, (i % 2 ? -.16f : .26f) * k * ease(u * 2) + u * .22f * k, std::sin(a) * d}, r});
    }
    l.push_back({c + V3{0, .1f * k, 0}, k * lin(.36f, .52f, ease(u * 2))});
    static const Rgb FLAME[4] = {hex(0xe8541a), hex(0xff8a24), hex(0xffc23c), hex(0xfff2b4)}, PALE[4] = {hex(0xb9aa98), hex(0xd2c6b4), hex(0xe6dccb), hex(0xfff6e4)};
    veil(f.view, c, widest(c, l), l, 56, [&](float s, float light) {
        return over(veiled(PALE, hex(0x8a7564), .66f * fade * (1 - hot), s, light), veiled(FLAME, hex(0xd8480c), .86f * fade * hot, s, light));
    });
}
void draw_scorch(const Fx& f) {
    const float t = f.t, k = f.size * .72f;
    draw_mark(f.view, f.at, {k * 1.05f, hex(0x2a1a0c), .34f * ease(t * 5) * (1 - std::clamp((t - .45f) / .55f, 0.f, 1.f)),
                             f.to.x, .029f * f.high, hex(0xfff0c4), t < f.heat ? .50f * std::pow(1 - t / f.heat, 1.2f) : 0});
}

float puff_size(const Fx& f) { return f.size; }
void draw_smoke(const Fx& f) {
    const float a = f.what ? .85f * (1 - f.t) : .50f * std::pow(1 - f.t, 1.2f), t = f.high > 0 ? .5f : f.t, k = f.size * .95f;
    if (a < .01f || k < 4) return;
    Rnd q(f.seed);
    std::vector<Ball> l;
    for (int i = 0; i < 5; i++) {
        const float g = (float)i * TAU / 5 + q() * 1.2f, r = k * lin(.24f, .40f, ease(t * 2)) * (.8f + q() * .4f), d = k * lin(.14f, .42f, ease(t));
        l.push_back({f.at + V3{std::cos(g) * d, (q() - .4f) * .4f * k, std::sin(g) * d}, r});
    }
    static const Rgb FLAME[4] = {hex(0xe8541a), hex(0xff8a24), hex(0xffc23c), hex(0xfff2b4)};
    Rgb gas[4];
    const bool tint = f.to.x + f.to.y + f.to.z > 0;
    for (int i = 0; i < 4; i++) { const float w = .10f + .12f * (float)i, k1 = 150 + 32 * (float)i; gas[i] = {k1 * lin(f.to.x, 1, w), k1 * lin(f.to.y, 1, w), k1 * lin(f.to.z, 1, w)}; }
    veil(f.view, f.at, widest(f.at, l), l, 32, [&](float s, float light) {
        if (tint) return veiled(gas, gas[0], a, s, light);
        return f.heat > 0 ? veiled(FLAME, hex(0xd8480c), a * 1.3f, s, light) : veiled(f.what ? SOOT : CLOUD, hex(f.what ? 0x0e0d0d : 0xb8b2aa), a, s, light);
    });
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


void draw_stars(const Fx& f, bool front) {
    const float k = f.size, t = turning() * 4;
    const V3 e = f.view.eye - f.at;
    const float yaw = std::atan2(e.x, -e.z);
    part(0);
    for (int i = 0; i < 5; i++) {
        const float a = (float)i * TAU / 5 + t, y = yaw + .35f * std::sin(a);
        const V3 o = {std::cos(a) * f.t, 0, std::sin(a) * f.t};
        if ((o.x * e.x + o.z * e.z >= 0) != front) continue;
        solid(f.view, power_up(STAR), {f.at + o + V3{0, f.high + .10f * k * std::sin(a * 2), 0}, k * f.heat, std::cos(y), std::sin(y)});
    }
}

void draw_ice(const Fx& f) { // a clear block with flat sides
    static const float R[4][2] = {{1.55f, -.02f}, {1.72f, .5f}, {1.5f, 2.5f}, {.95f, 3.75f}};
    const float k = f.size;
    auto at = [&](int r, int i) { const float a = -((float)(i & 7) + .5f) * PI / 4, q = R[r][0] * (i & 1 ? 1.06f : .96f) * k; return f.at + V3{q * std::cos(a), R[r][1] * k * f.heat, q * std::sin(a)}; };
    const V3 mid = f.at + V3{0, 1.9f * k * f.heat, 0};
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

// a wave: a faint disc with a thin ring that runs along the ground, a small ball in the middle
const Rgb WAVES[5][2] = {{hex(0x2f8df2), hex(0xa8e4ff)}, {hex(0xa24cf0), hex(0xeac4ff)}, {hex(0x5fd02c), hex(0xd4ff9a)}, {hex(0x6fd0f4), hex(0xeefcff)}, {hex(0xe8e2d2), hex(0xffffff)}};
enum { ELECTRIC, TELEPORT, POISON, COLD, WHITE };
void draw_wave_ring(const Fx& f) {
    const Rgb (&c)[2] = WAVES[f.what];
    draw_mark(f.view, f.at, {f.to.x, c[0], .24f * (1 - f.t), f.to.x, .034f * f.high, c[1], .75f * std::pow(1 - f.t, .8f)});
}
void draw_wave(const Fx& f) {
    const float r = f.size * f.heat * lin(.2f, .5f, ease(f.t * 2)), a = .42f * (1 - f.t / .6f);
    if (a <= 0 || r < 2) return;
    const Rgb (&c)[2] = WAVES[f.what];
    const Rgb all[4] = {c[0], c[0], c[1], {255, 255, 255}};
    const V3 at = f.at + V3{0, r * .7f, 0};
    veil(f.view, at, r * 1.05f, {{at, r}}, 40, [&](float s, float light) { return veiled(all, c[0], a, s, light); });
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
const int PARTY = 1 << 24;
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
// One of the game's flames on what burns, FLAME01 to 08: a slender see-through drop, its foot in place and its tip swaying with the
// picture. t: the picture's share of the eight, high: how much of its life is over, heat: how bright, what 1: before the body
void draw_flame(const Fx& f) {
    static const float UP[9] = {0, .06f, .15f, .27f, .41f, .56f, .71f, .86f, 1}, WIDE[9] = {0, .62f, .90f, 1, .86f, .60f, .36f, .16f, 0},
                       ACROSS[7] = {-1, -.72f, -.38f, 0, .38f, .72f, 1}, COVER[7] = {0, .46f, .92f, 1, .92f, .46f, 0};
    Fx upright = f;
    upright.t = 0;
    const Facing a = facing(upright);
    const float turn = TAU * (f.t + (float)f.seed / 16), big = std::max(f.size, 240.f) * (f.what ? 1 : 1.22f), // seen from afar when it burns low too
                tall = big * (.76f + .08f * std::sin(turn)), wide = big * .20f;
    if (unseen(f, a, big)) return;
    const float lives = smooth(0, .12f, f.high) * (1 - smooth(.80f, 1, f.high)), cover = lives * (f.what ? .80f : 1.f);
    const V3 foot = f.at - a.w * (.46f * f.size);
    SoftVertex g[9][7];
    for (int r = 0; r < 9; r++) {
        const float u = UP[r], sway = big * .085f * u * std::sqrt(u) * std::sin(turn - u * 4.2f);
        const float body = cover * smooth(0, .20f, u + .04f) * (1 - .25f * smooth(.45f, 1, u));
        for (int k = 0; k < 7; k++) {
            const float in = COVER[k] * COVER[k] * (1 - (f.what ? smooth(.20f, .75f, u) : smooth(.50f, .95f, u)));
            const Rgb c = mix(mix({255, 128, 14}, {240, 72, 8}, smooth(.30f, .9f, u)), {255, 220, 88}, in);
            const float al = r == 0 || r == 8 ? 0 : body * COVER[k];
            Soft s = layer(c, al);
            s.a *= f.what ? .80f : .92f; // the rest is added light
            g[r][k] = soft(f.view, foot + a.w * (tall * u) + a.u * (sway + wide * WIDE[r] * ACROSS[k]), s);
        }
    }
    for (int r = 0; r < 8; r++) for (int k = 0; k < 6; k++) s_soft.insert(s_soft.end(), {g[r][k], g[r + 1][k], g[r + 1][k + 1], g[r][k], g[r + 1][k + 1], g[r][k + 1]});
    soft_out();
}
void draw_sparkle(const Fx& f) { // SPARK: a small star of four straight points in a faint light
    static const float FAR_[4] = {0, .30f, .62f, 1}, LIT[4] = {.50f, .34f, .10f, 0};
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    auto at = [&](int q) { const float g = (float)q * PI / 4, r = f.size * (q % 2 ? .20f : q % 4 == 0 ? .52f : .80f); return f.at + a.u * (r * std::cos(g)) + a.w * (r * std::sin(g)); };
    if (f.heat == 1 && cold(f.what)) {
        cold_disc(f, a, f.size * .72f, FAR_, LIT, 4, 12);
        for (int i = 0; i < 8; i++) s_soft.insert(s_soft.end(), {soft(f.view, f.at, cold_lit(f, 1)), soft(f.view, at(i), cold_lit(f, i % 2 ? .8f : .4f)), soft(f.view, at(i + 1), cold_lit(f, i % 2 ? .4f : .8f))});
        soft_out();
        return;
    }
    part(f.heat == 2 ? 2 : 1);
    disc(f, a, f.size * .72f, FAR_, LIT, 4, 1, 12);
    for (int i = 0; i < 8; i++) {
        auto c = [&](int q) { return lit(f, q % 2 ? .55f : .12f); };
        tri(f.view, f.at, lit(f, 1), at(i), c(i), at(i + 1), c(i + 1));
    }
}
void draw_scrap(const Fx& f) { // STAR_2: a star of five straight points, one colour
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    if (f.what & PARTY) { // the story map's, when a crate is chosen: see-through, what is behind stays in sight
        const bool gold = f.what & 0xFF00;
        const Rgb light = hex(gold ? 0xfff07a : 0xffc860), dark = hex(gold ? 0xffdc30 : 0xffae38), rim = hex(0xfffbe8);
        const float size = f.size * .8f, line = std::min(f.view.line(f.at, .7f), size * .08f);
        auto at = [&](int q, float less) { const float g = PI / 2 + (float)q * PI / 5, r = q % 2 ? size * .5f - less * 1.25f : size * .98f - less * 2.2f; return f.at + a.u * (r * std::cos(g)) + a.w * (r * std::sin(g)); };
        part(3, .36f);
        for (int i = 0; i < 10; i++) { const Rgb c = i % 2 ? light : dark; tri(f.view, f.at, c, at(i, line), c, at(i + 1, line), c); }
        part(3, .5f); // beside it, not under it
        for (int i = 0; i < 10; i++) { tri(f.view, at(i, 0), rim, at(i + 1, 0), rim, at(i, line), rim); tri(f.view, at(i + 1, 0), rim, at(i + 1, line), rim, at(i, line), rim); }
        return;
    }
    part(f.heat == 2 ? 2 : f.heat == 0 ? 0 : 1);
    for (int i = 0; i < 10; i++) {
        auto at = [&](int q) { const float g = PI / 2 + (float)q * PI / 5, r = f.size * (q % 2 ? .47f : .98f); return f.at + a.u * (r * std::cos(g)) + a.w * (r * std::sin(g)); };
        auto c = [&](int q) { return lit(f, q % 2 ? .92f : .72f); };
        tri(f.view, f.at, lit(f, 1), at(i), c(i), at(i + 1), c(i + 1));
    }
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
void draw_drop(const Fx& f) { // TEAR_LEF: a drop, its point to the right of the picture
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    part(f.heat == 2 ? 2 : 1);
    const int n = 20;
    const V3 mid = f.at - a.u * (.30f * f.size);
    auto at = [&](int q, float k) {
        const float g = (float)q * TAU / n, x = .86f * std::cos(g) + .30f, y = .74f * std::sin(g) * std::pow(std::fabs(std::sin(g / 2)), 1.4f);
        return mid + a.u * (f.size * x * k) + a.w * (f.size * y * k);
    };
    for (int i = 0; i < n; i++) {
        tri(f.view, mid, lit(f, .85f), at(i, .55f), lit(f, .70f), at(i + 1, .55f), lit(f, .70f));
        for (int ring = 0; ring < 2; ring++) {
            const float k0 = ring ? .92f : .55f, k1 = ring ? 1.f : .92f;
            const Rgb c0 = lit(f, ring ? .42f : .70f), c1 = lit(f, ring ? 0.f : .42f);
            tri(f.view, at(i, k0), c0, at(i, k1), c1, at(i + 1, k1), c1);
            tri(f.view, at(i, k0), c0, at(i + 1, k1), c1, at(i + 1, k0), c0);
        }
    }
}
void draw_spray(const Fx& f) { // SPRAY: fine drops in a thin mist
    static const float FAR_[4] = {0, .45f, .75f, 1}, LIT[4] = {.26f, .24f, .13f, 0};
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    part(f.heat == 2 ? 2 : 1);
    disc(f, a, f.size * .95f, FAR_, LIT, 4, 1, 16);
    Rnd q(f.seed);
    for (int i = 0; i < 14; i++) {
        const float g = (float)i * TAU / 14 + q() * .4f, d = f.size * lin(.20f, .86f, (float)(i * 5 % 14) / 13), r = f.size * lin(.035f, .085f, q());
        const V3 c = f.at + a.u * (d * std::cos(g)) + a.w * (d * std::sin(g));
        for (int k = 0; k < 8; k++) {
            auto at = [&](int s) { const float h = (float)s * PI / 4; return c + a.u * (r * std::cos(h)) + a.w * (r * std::sin(h)); };
            tri(f.view, c, lit(f, .75f), at(k), lit(f, .40f), at(k + 1), lit(f, .40f));
        }
    }
}
void draw_heal(const Fx& f) { // PU_HEART that goes up as a heart is taken: one see-through heart
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    part(1);
    const int n = 36;
    auto at = [&](int q, float k) {
        const float g = (float)q * TAU / n, s = std::sin(g), c = std::cos(g);
        const float x = 16 * s * s * s, y = 13 * c - 5 * std::cos(2 * g) - 2 * std::cos(3 * g) - std::cos(4 * g);
        return f.at + a.u * (f.size * .057f * x * k) + a.w * (f.size * .057f * (y * k + 1));
    };
    auto c = [&](int q, float k) { // lighter up and to the left
        const float g = (float)q * TAU / n, l = .5f + .5f * std::cos(g + .8f) * k;
        const Rgb w = lit(f, .5f);
        return Rgb{w.r * lin(.80f, 1, l), w.g * lin(.12f, .38f, l * l), w.b * lin(.14f, .34f, l * l)};
    };
    static const float R[4] = {0, .55f, .93f, 1};
    for (int i = 0; i < n; i++) for (int r = 0; r < 3; r++) {
        const Rgb c0 = c(i, R[r]), c1 = c(i + 1, R[r]), none{0, 0, 0}, d0 = r == 2 ? none : c(i, R[r + 1]), d1 = r == 2 ? none : c(i + 1, R[r + 1]);
        tri(f.view, at(i, R[r]), c0, at(i, R[r + 1]), d0, at(i + 1, R[r + 1]), d1);
        if (r) tri(f.view, at(i, R[r]), c0, at(i + 1, R[r + 1]), d1, at(i + 1, R[r]), c1);
    }
}
// ---- pieces that fly: angular lumps with the models' line round them
struct Lump { V3 p[8]; int n; int burnt = 0; }; // the first so many corners are black
void draw_lump(const View& v, const Lump& l, Rgb c) { // the faces of its hull: each three corners with all the others on one side
    V3 mid{};
    for (int i = 0; i < l.n; i++) mid = mid + l.p[i] * (1 / (float)l.n);
    const float w = v.line(mid, hd_ink());
    const Rgb ink = {13, 13, 14};
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < l.n; i++) for (int j = i + 1; j < l.n; j++) for (int k = j + 1; k < l.n; k++) {
        V3 n = unit(cross(l.p[j] - l.p[i], l.p[k] - l.p[i]));
        if (dot(n, l.p[i] - mid) < 0) n = n * -1;
        bool out = false;
        for (int o = 0; o < l.n && !out; o++) out = o != i && o != j && o != k && dot(n, l.p[o] - l.p[i]) > 1e-3f;
        if (out || (dot(n, v.eye - l.p[i]) > 0) != (pass == 1)) continue; // the line is the far side, grown
        auto at = [&](int q) { return pass ? l.p[q] : l.p[q] + unit(l.p[q] - mid) * (w * 1.25f); };
        const float light = .5f + .5f * dot(n, LIGHT);
        const Rgb f = pass ? mix({c.r * .52f, c.g * .52f, c.b * .55f}, bright(c, 1.18f), smooth(.12f, .92f, light)) : ink;
        auto of = [&](int q) { return pass && q < l.burnt ? mix(f, {38, 34, 34}, .82f) : f; };
        tri(v, at(i), of(i), at(j), of(j), at(k), of(k));
    }
}
Rgb of_lump(Rgb c) { return {std::max(c.r, 44.f), std::max(c.g, 40.f), std::max(c.b, 40.f)}; } // a burnt one still shows its sides
// a disc of haze: `c` in the middle, `rim` at its edge, how much of it covers
void haze(const View& v, V3 p, float r, Rgb c, Rgb rim, float cover) {
    static const float FAR_[5] = {0, .38f, .66f, .87f, 1}, COVER[5] = {1, .92f, .56f, .17f, 0};
    const int SIDES = 18;
    const V3 e = unit(v.eye - p), u = unit(cross(e, {0, 1, 0.01f})) * r, w = unit(cross(u, e)) * r;
    if (off_screen(v, p + u + w) & off_screen(v, p + u - w) & off_screen(v, p - u + w) & off_screen(v, p - u - w)) return;
    auto at = [&](int i, int k) { const float g = (float)(k % SIDES) * TAU / SIDES; return soft(v, p + (u * std::cos(g) + w * std::sin(g)) * FAR_[i], layer(mix(c, rim, FAR_[i]), cover * COVER[i])); };
    for (int i = 0; i < 4; i++) for (int k = 0; k < SIDES; k++) {
        s_soft.insert(s_soft.end(), {at(i, k), at(i + 1, k), at(i + 1, k + 1)});
        if (i) s_soft.insert(s_soft.end(), {at(i, k), at(i + 1, k + 1), at(i, k + 1)});
    }
    soft_out();
}
void draw_shard(const Fx& f) { // of what blew up: the game's own corners, turned as it turns them, with a trail that cools
    static const Rgb HOT_[5] = {hex(0xffe08a), hex(0xffb648), hex(0xf08a3a), hex(0xb08468), hex(0x8c8480)}, EDGE_[5] = {hex(0xff9a2a), hex(0xe8641c), hex(0xb0583a), hex(0x8a7a70), hex(0x7c7672)};
    for (int i = std::min(f.step, 5) - 1; i >= 0; i--) haze(f.view, f.at - f.to * (float)(i + 1) - V3{0, 16.f * (float)(i + 1), 0}, (250 - 32 * (float)i) * .5f, HOT_[i], EDGE_[i], .62f - .10f * (float)i);
    const int s = f.seed;
    auto by = [&](int shift, int mask) { return (float)(s >> shift & mask); };
    Lump l{{{32 - by(7, 63), 128 + by(0, 127), 32 + by(4, 63)}, {-32 - by(6, 63), 128 + by(4, 127), -32 - by(3, 63)}, {32 + by(5, 63), 128 + by(8, 127), -32 - by(2, 63)},
            {-32 - by(4, 63), -128 - by(1, 127), 32 + by(7, 63)}, {32 - by(5, 63), -128 - by(2, 127), -32 - by(8, 63)}, {32 + by(6, 63), -128 - by(3, 127), 32 + by(9, 63)}}, 6, 3};
    const float n = (float)f.step, x = (n * 256 + (float)s) * TAU / 4096, y = (n * 64 + (float)s * 16) * TAU / 4096, z = (n * 128 + (float)s * 256) * TAU / 4096;
    for (int i = 0; i < 6; i++) {
        V3 p = l.p[i];
        p = {p.x * std::cos(z) - p.y * std::sin(z), p.x * std::sin(z) + p.y * std::cos(z), p.z};
        p = {p.x * std::cos(y) + p.z * std::sin(y), p.y, p.z * std::cos(y) - p.x * std::sin(y)};
        l.p[i] = f.at + V3{p.x, p.y * std::cos(x) - p.z * std::sin(x), p.y * std::sin(x) + p.z * std::cos(x)};
    }
    part(0);
    draw_lump(f.view, l, of_lump({(float)(f.what & 255), (float)(f.what >> 8 & 255), (float)(f.what >> 16 & 255)}));
}
void draw_bit(const Fx& f) { // BUD_BIT: a lump in the buddy's colour, or burnt
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    const V3 e = unit(f.view.eye - f.at);
    Rnd q(f.seed);
    Lump l{{}, 8};
    for (int i = 0; i < 8; i++) {
        const float g = ((float)(i % 4) + (i < 4 ? 0 : .5f) + (q() - .5f) * .5f) * TAU / 4, r = f.size * (.66f + .24f * q());
        l.p[i] = f.at + a.u * (r * std::cos(g)) + a.w * (r * .84f * std::sin(g)) + e * (f.size * (i < 4 ? .34f : -.30f));
    }
    part(0);
    draw_lump(f.view, l, of_lump(lit(f, 1)));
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
void draw_thrower(const Fx& f) { // the flamethrower's jet: blue where it leaves, then yellow with a red border, thin where it ends
    const int N = 26;
    static const float ACROSS[7] = {-1, -.70f, -.36f, 0, .36f, .70f, 1}, COVER[7] = {0, .50f, .92f, 1, .92f, .50f, 0};
    const V3 d = f.to - f.at, side = unit(cross(d, f.view.eye - f.at));
    if (len(d) < 1) return;
    static SoftVertex g[N + 1][7];
    for (int i = 0; i <= N; i++) {
        const float t = (float)i / N, s = t * 8, run = s - (float)(g_dbg_frames % 4000) * .5f;
        const float k = 2 + 1.6f * std::sin(run * TAU / 8), wide = 1.5f * f.size * lin(s < 1 ? lin(.10f, .5f, s) : lin(.5f, 2.3f, std::min(1.f, (s - 1) / 5)), (k + 1 + std::min(s, 5.f)) / 4, smooth(.5f, 4, s) * .5f);
        const float sway = f.size * .22f * smooth(.1f, .8f, t) * std::sin(run * TAU / 5.3f), cover = smooth(0, .03f, t) * (1 - smooth(.80f, 1, t)) * lin(.72f, .88f, smooth(.1f, .4f, t));
        const float hot = smooth(.10f, .26f, t), old = smooth(.55f, 1, t);
        for (int q = 0; q < 7; q++) {
            const float in = COVER[q] * COVER[q];
            const Rgb flame = mix(mix({255, 112, 14}, {226, 58, 10}, old), mix({255, 240, 150}, {255, 176, 48}, old), in);
            Soft p = layer(mix(mix({40, 96, 255}, {190, 220, 255}, in), flame, hot), cover * COVER[q]);
            p.a *= .80f; // the rest is added light
            g[i][q] = soft(f.view, f.at + d * t + side * (sway + wide * ACROSS[q]), p);
        }
    }
    for (int i = 0; i < N; i++) for (int q = 0; q < 6; q++) s_soft.insert(s_soft.end(), {g[i][q], g[i + 1][q], g[i + 1][q + 1], g[i][q], g[i + 1][q + 1], g[i][q + 1]});
    soft_out();
}
void draw_burst(const Fx& f) { // GR_BURST: light and dust thrown up from a hit on the ground
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    const float cover = .80f * std::min(1.f, lit(f, .5f).r / 128);
    const V3 foot = f.at - a.w * (.78f * f.size);
    static const float R[5] = {0, .30f, .58f, .82f, 1}, COVER[5] = {1, .85f, .50f, .18f, 0};
    const int N = 20;
    auto at = [&](int i, int k) {
        const float g = lin(-62, 62, (float)k / N) * PI / 180, r = R[i] * f.size * (1.62f - .22f * std::fabs(std::sin(g * 4.1f + (float)f.seed)) - .28f * std::fabs(std::sin(g)));
        const float edge = 1 - smooth(.72f, 1, std::fabs((float)k / N - .5f) * 2);
        return soft(f.view, foot + a.u * (r * std::sin(g)) + a.w * (r * std::cos(g)), layer(mix({255, 238, 170}, {226, 178, 84}, R[i]), cover * COVER[i] * edge));
    };
    for (int i = 0; i < 4; i++) for (int k = 0; k < N; k++) {
        s_soft.insert(s_soft.end(), {at(i, k), at(i + 1, k), at(i + 1, k + 1)});
        if (i) s_soft.insert(s_soft.end(), {at(i, k), at(i + 1, k + 1), at(i, k + 1)});
    }
    soft_out();
}
void draw_pop(const Fx& f) { // POP: five arcs between five points, bright inside and gone at both borders
    const Facing a = facing(f);
    if (unseen(f, a, f.size)) return;
    part(f.heat == 2 ? 2 : 1);
    const int N = 10;
    static const float OFF[4] = {-.13f, -.055f, .055f, .13f}, LIT[4] = {0, .8f, .8f, 0};
    auto at = [&](int side, int k, int b) {
        const float t = (float)k / N, g0 = PI / 2 + (float)side * TAU / 5, g1 = g0 + TAU / 5, thin = 1 - .75f * std::fabs(2 * t - 1);
        const float x = lin(std::cos(g0), std::cos(g1), t), y = lin(std::sin(g0), std::sin(g1), t), r = 1 - .30f * (1 - (2 * t - 1) * (2 * t - 1)), k_ = f.size * (r + OFF[b] * thin);
        return f.at + a.u * (x * k_) + a.w * (y * k_);
    };
    for (int s = 0; s < 5; s++) for (int k = 0; k < N; k++) for (int b = 0; b < 3; b++) {
        tri(f.view, at(s, k, b), lit(f, LIT[b]), at(s, k, b + 1), lit(f, LIT[b + 1]), at(s, k + 1, b + 1), lit(f, LIT[b + 1]));
        tri(f.view, at(s, k, b), lit(f, LIT[b]), at(s, k + 1, b + 1), lit(f, LIT[b + 1]), at(s, k + 1, b), lit(f, LIT[b]));
    }
}
void draw_risen(const Fx& f) { // what was taken goes up: the same solid as on the ground, smaller as the game's fades
    const float a = std::atan2(f.view.eye.x - f.at.x, f.at.z - f.view.eye.z), k = f.size * .92f * smooth(0, .55f, lit(f, .5f).g / 128 + lit(f, .5f).r / 128);
    if (k < 3) return;
    haze(f.view, f.at, k * 1.9f, hex(0xfff6d0), of_item(f.seed), .40f);
    part(0);
    solid(f.view, power_up(f.seed), {f.at, k, std::cos(a), std::sin(a)});
}

// ---- drawings that face the camera, with a line around them: capsules and discs, all their lines first
struct Stroke { float x0, y0, x1, y1, r0, r1; Rgb c; bool line; }; // in halves of the picture, y up
void draw_strokes(const Fx& f, const Stroke* s, int n) {
    const Facing a = facing(f);
    if (unseen(f, a, f.size * 1.1f)) return;
    const float w = f.view.line(f.at, hd_ink()) / f.size;
    part(0);
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
        const Stroke& q = s[i];
        if (!pass && !q.line) continue;
        const float g = std::atan2(q.y1 - q.y0, q.x1 - q.x0), grow = pass ? 0 : w;
        auto at = [&](int k) {
            const bool end = k < 9;
            const float t = g + (end ? -PI / 2 : PI / 2) + (float)(k % 9) * PI / 8, r = (end ? q.r1 : q.r0) + grow;
            return f.at + a.u * (((end ? q.x1 : q.x0) + r * std::cos(t)) * f.size) + a.w * (((end ? q.y1 : q.y0) + r * std::sin(t)) * f.size);
        };
        const V3 mid = f.at + a.u * ((q.x0 + q.x1) / 2 * f.size) + a.w * ((q.y0 + q.y1) / 2 * f.size);
        const Rgb c = pass ? q.c : Rgb{13, 13, 14};
        for (int k = 0; k < 18; k++) tri(f.view, mid, c, at(k), c, at((k + 1) % 18), c);
    }
}
const Rgb BONE = hex(0xece8de), BONE_LOW = hex(0xb9b3a8), HOLE = hex(0x1c1a1e);
const Stroke SKELETON[] = {
    {-.42f, .20f, -.80f, .66f, .07f, .07f, BONE_LOW, true}, {-.86f, .62f, -.86f, .62f, .10f, .10f, BONE, true}, {-.74f, .76f, -.74f, .76f, .10f, .10f, BONE, true},
    {.42f, .20f, .80f, .66f, .07f, .07f, BONE_LOW, true}, {.86f, .62f, .86f, .62f, .10f, .10f, BONE, true}, {.74f, .76f, .74f, .76f, .10f, .10f, BONE, true},
    {-.36f, -.46f, -.78f, -.78f, .07f, .07f, BONE_LOW, true}, {-.86f, -.74f, -.86f, -.74f, .10f, .10f, BONE, true}, {-.74f, -.86f, -.74f, -.86f, .10f, .10f, BONE, true},
    {.36f, -.46f, .78f, -.78f, .07f, .07f, BONE_LOW, true}, {.86f, -.74f, .86f, -.74f, .10f, .10f, BONE, true}, {.74f, -.86f, .74f, -.86f, .10f, .10f, BONE, true},
    {0, -.02f, 0, -.56f, .10f, .10f, BONE_LOW, true}, {-.34f, -.10f, .34f, -.10f, .085f, .085f, BONE, true}, {-.38f, -.32f, .38f, -.32f, .085f, .085f, BONE, true}, {-.28f, -.54f, .28f, -.54f, .085f, .085f, BONE, true},
    {-.10f, .50f, .10f, .50f, .40f, .40f, BONE, true}, {-.17f, .18f, .17f, .18f, .12f, .12f, BONE, true}, {-.12f, .60f, .02f, .66f, .20f, .16f, hex(0xffffff), false},
    {-.20f, .44f, -.20f, .48f, .12f, .12f, HOLE, false}, {.20f, .44f, .20f, .48f, .12f, .12f, HOLE, false}, {0, .27f, 0, .29f, .045f, .045f, HOLE, false},
    {-.10f, .10f, -.10f, .16f, .014f, .014f, HOLE, false}, {0, .10f, 0, .16f, .014f, .014f, HOLE, false}, {.10f, .10f, .10f, .16f, .014f, .014f, HOLE, false}};
const Stroke CHOP[] = {{-.80f, -.78f, -.20f, -.16f, .09f, .15f, hex(0xf0e6dc), true}, {-.86f, -.68f, -.86f, -.68f, .12f, .12f, hex(0xf0e6dc), true}, {-.12f, -.08f, .30f, .30f, .34f, .56f, hex(0xe98c9a), true},
                       {-.02f, .02f, .32f, .32f, .24f, .42f, hex(0xc84a5e), false}, {.30f, .34f, .40f, .42f, .17f, .17f, hex(0xf6e4c8), false}, {.34f, .37f, .36f, .39f, .08f, .08f, hex(0xc8a878), false}};
const Stroke WOOL[] = {{-.44f, -.30f, -.44f, -.30f, .36f, .36f, hex(0xd8d6d2), true}, {.42f, -.32f, .42f, -.32f, .38f, .38f, hex(0xd8d6d2), true}, {0, -.42f, 0, -.42f, .36f, .36f, hex(0xd8d6d2), true},
                       {-.36f, .24f, -.36f, .24f, .40f, .40f, hex(0xf4f2ee), true}, {.32f, .28f, .32f, .28f, .42f, .42f, hex(0xf4f2ee), true}, {0, .06f, 0, .06f, .44f, .44f, hex(0xfaf9f6), true},
                       {-.42f, .34f, -.36f, .40f, .14f, .14f, hex(0xffffff), false}, {.28f, .42f, .34f, .46f, .16f, .16f, hex(0xffffff), false},
                       {-.50f, -.42f, -.44f, -.40f, .10f, .10f, hex(0xc83a3a), false}, {.10f, -.56f, .18f, -.54f, .10f, .10f, hex(0xc83a3a), false}, {.52f, -.12f, .56f, -.08f, .08f, .08f, hex(0xc83a3a), false}};
const Stroke GLOBE[] = {{0, 0, 0, 0, .90f, .90f, hex(0x2a6cf0), true}, {-.20f, .26f, -.10f, .34f, .46f, .40f, hex(0x5a96ff), false}, {.10f, .50f, .34f, .30f, .20f, .26f, hex(0x54b83a), false}, {.22f, .06f, .30f, -.34f, .24f, .14f, hex(0x54b83a), false},
                        {-.56f, .10f, -.50f, -.18f, .14f, .20f, hex(0x54b83a), false}, {-.30f, -.62f, -.18f, -.66f, .10f, .08f, hex(0x54b83a), false}};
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

enum { LASER, FREEZE, LIGHTNING, GREEN, PULSE, STREAK };
const Rgb BEAMS[5][2] = {{hex(0xff1c0c), hex(0xffc8a8)}, {hex(0x4a96ff), hex(0xe2f2ff)}, {hex(0x3c9cff), hex(0xeefaff)}, {hex(0x4cdc20), hex(0xe4ffc0)}, {hex(0xe838f0), hex(0xfff0ff)}}; // the glow, the thread
void draw_muzzle(const Fx& f) { // a star of straight sides that faces the camera
    if (f.what) { // a beam leaves here: a round light of its colours, no star
        static const float FAR_[6] = {0, .20f, .38f, .58f, .80f, 1}, COVER[6] = {.95f, .85f, .55f, .26f, .08f, 0}, HEART[6] = {1, .8f, .25f, 0, 0, 0};
        const Facing a = facing(f);
        auto at = [&](int ring, int q) { const float g = (float)q * TAU / 24; return soft(f.view, f.at + (a.u * std::cos(g) + a.w * std::sin(g)) * (f.size * 1.1f * FAR_[ring]), layer(mix(BEAMS[f.what - 1][0], BEAMS[f.what - 1][1], HEART[ring]), COVER[ring])); };
        for (int i = 0; i < 5; i++) for (int q = 0; q < 24; q++) {
            s_soft.insert(s_soft.end(), {at(i, q), at(i + 1, q), at(i + 1, q + 1)});
            if (i) s_soft.insert(s_soft.end(), {at(i, q), at(i + 1, q + 1), at(i, q + 1)});
        }
        soft_out();
        return;
    }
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

void draw_beam(const Fx& f) { // a trail of light: a bright thread in a glow that lets the ground through, gone softly at its ends
    const float r = f.size * f.heat, far_ = len(f.to - f.at);
    if (r < 2 || far_ < 1) return;
    const V3 d = (f.to - f.at) * (1 / far_), side = unit(cross(d, f.view.eye - f.at));
    if (f.what == STREAK) { // where a ninja's hands went: a white line that fades
        static const float ACROSS[5] = {-1, -.45f, 0, .45f, 1}, WHITE[5] = {0, .92f, 1, .92f, 0};
        for (int k = 0; k < 4; k++) {
            auto at = [&](V3 q, int i) { return soft(f.view, q + side * (r * ACROSS[i]), layer({255, 255, 255}, WHITE[i] * f.heat)); };
            const SoftVertex a = at(f.at, k), b = at(f.to, k), c_ = at(f.to, k + 1), e = at(f.at, k + 1);
            s_soft.insert(s_soft.end(), {a, b, c_, a, c_, e});
        }
        soft_out();
        return;
    }
    const Rgb (&c)[2] = BEAMS[f.what];
    static const float ACROSS[9] = {-1, -.62f, -.34f, -.16f, 0, .16f, .34f, .62f, 1}, COVER[9] = {0, .20f, .52f, .90f, 1, .90f, .52f, .20f, 0}, HEART[9] = {0, 0, .10f, .80f, 1, .80f, .10f, 0, 0};
    const int N = 28;
    auto strand = [&](int seed, float wide, float bright, float white) {
        V3 mid[N + 1];
        float off[8] = {};
        if (seed) { Rnd q(seed); for (int i = 1; i < 7; i++) off[i] = (i % 2 ? 1.f : -1.f) * f.size * (1.6f + q() * 2.4f); }
        for (int i = 0; i <= N; i++) { const int k = std::min(i / 4, 6); mid[i] = f.at + (f.to - f.at) * ((float)i / N) + side * lin(off[k], off[k + 1], (float)(i - 4 * k) / 4); }
        static SoftVertex g[N + 1][9];
        for (int i = 0; i <= N; i++) {
            const float t = (float)i / N, end = std::min(.30f, 3 * r / far_), fade = smooth(0, end * .3f, t) * (1 - smooth(1 - end, 1, t));
            const float flow = .90f + .10f * std::sin((t * far_ / (9 * r) - (float)(g_dbg_frames % 4000) * .11f) * TAU);
            const V3 out = unit(cross(mid[std::min(i + 1, N)] - mid[std::max(i - 1, 0)], f.view.eye - mid[i])) * (r * wide * lin(.45f, 1, fade));
            for (int q = 0; q < 9; q++) {
                Soft p = layer(mix(c[0], c[1], white * HEART[q]), COVER[q] * fade * flow * bright * lin(.35f, 1, f.heat));
                p.a *= lin(.90f, .60f, white * HEART[q]); // the rest is added light
                g[i][q] = soft(f.view, mid[i] + out * ACROSS[q], p);
            }
        }
        for (int i = 0; i < N; i++) for (int q = 0; q < 8; q++) s_soft.insert(s_soft.end(), {g[i][q], g[i + 1][q], g[i + 1][q + 1], g[i][q], g[i + 1][q + 1], g[i][q + 1]});
    };
    if (f.seed) strand(f.seed + 31, 1.6f, .50f, .25f);
    strand(f.seed, 2.6f, .92f, f.seed ? 1 : f.what == LASER ? .3f : .8f);
    soft_out();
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

// The game's own wave, on a virtual map's rim, whose look stays the game's, and flat over any ground: one band that adds its
// colour to what is behind it or takes it away, nothing inside and most at its outer edge.
void draw_rim_light(const Fx& f) {
    const int n = 96;
    const float inner = f.size, outer = f.high;
    const V3 flat[3][2] = {{{1, 0, 0}, {0, 1, 0}}, {{0, 0, 1}, {0, 1, 0}}, {{1, 0, 0}, {0, 0, 1}}}; // the two ways of each plane
    const V3 (&way)[2] = flat[f.seed];
    auto at = [&](float r, int k) { // what would be under the ground's edge lies on it
        const float a = (float)k * TAU / n;
        V3 p = f.at + way[0] * (r * std::cos(a)) + way[1] * (r * std::sin(a));
        p.y = std::max(p.y, ground(p.x, p.z));
        return p;
    };
    const Rgb none = {0, 0, 0}, full = lit(f, .5f);
    const int TAKEN_AWAY = 2; // the game's number for it, and part()'s; 1 is added in both
    part(f.heat == TAKEN_AWAY ? TAKEN_AWAY : 1);
    for (int k = 0; k < n; k++) {
        tri(f.view, at(inner, k), none, at(outer, k), full, at(outer, k + 1), full);
        tri(f.view, at(inner, k), none, at(outer, k + 1), full, at(inner, k + 1), none);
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
    if (f.size <= 0) return;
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
    case BLAST: if (f.at.y - ground(f.at.x, f.at.z) < f.size) draw_scorch(f); break; // in the air: no mark
    case WAVE: if (f.at.y - ground(f.at.x, f.at.z) < f.size) draw_wave_ring(f); break;
    default: break;
    }
}
void cut_squares(int views, bool under, const std::function<u32(int, int)>& square) {
    struct C { V3 p; Rgb c; float a; };
    std::vector<C> p, q;
    for (const Flat& t : s_flat) {
        auto cell = [](float a, float b, float c, bool top) { return std::clamp((int)std::floor((top ? std::max({a, b, c}) : std::min({a, b, c})) / 512) + hd_mid(), 0, hd_side() - 1); };
        const int x0 = cell(t.p[0].x, t.p[1].x, t.p[2].x, false), x1 = cell(t.p[0].x, t.p[1].x, t.p[2].x, true), z0 = cell(t.p[0].z, t.p[1].z, t.p[2].z, false), z1 = cell(t.p[0].z, t.p[1].z, t.p[2].z, true);
        for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
            const u32 at = square(views, z * hd_side() + x);
            if (under && !hd_ground_has(z * hd_side() + x)) continue;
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
    if (s_view && !on)
        for (Fx& f : s_built) {
            if (f.views != s_views || (f.kind != BLAST && f.kind != WAVE && f.kind != SMOKE && f.kind != EDGE)) continue;
            const float r = f.kind == SMOKE ? f.size : f.kind == EDGE ? f.size * 1.3f : f.size * (f.kind == WAVE ? f.heat * .7f : .95f);
            for (const auto& o : s_drawn) {
                const u32 kind = mem_read32(o.first + 120);
                if (kind != 1 && !(kind == 3 && mem_read32(o.first + 184) == 100)) continue; // a buddy or a vehicle
                const V3 d = at_pos(o.first + 8) - f.at;
                if (f.kind == EDGE && (f.what ? d.x * (f.view.eye.x - f.at.x) : d.z * (f.view.eye.z - f.at.z)) < 0) continue; // seen from outside: behind it
                if (std::hypot(d.x, d.z) < r && std::fabs(d.y) < r + 300) f.inside.push_back(o.second);
            }
        }
    if (s_view && !on) { // its units are all drawn, and so are the sprites that tell how they are
        for (Fx& f : s_built) if (f.kind == MUZZLE) { // where a beam leaves, the game's orange flash is of the beam's light
            const auto b = std::find_if(s_built.begin(), s_built.end(), [&](const Fx& o) { return o.kind == BEAM && o.what != STREAK && o.views == f.views && len(o.at - f.at) < 300; });
            f.what = b == s_built.end() ? 0 : b->what + 1;
        }
        for (Fx& f : s_built) if (f.kind == FLAME && f.views == s_views) { const auto d = s_drawn.find((u32)f.obj); f.obj = d == s_drawn.end() ? 0 : d->second; }
        for (const auto& u : s_states) {
            const auto d = s_drawn.find(u.first);
            if (d == s_drawn.end()) continue;
            Fx f{};
            f.view = view_now(); f.views = s_views; f.obj = d->second;
            f.at = at_pos(u.first + 8);
            const u32 box = u.first + 104;
            const bool lies = mem_read32(box + 16) == 3; // an animal, a vehicle: a box, not as tall as it is long
            const float across = (float)std::max((s16)mem_read16(box + 48), (s16)mem_read16(box + 52));
            for (int k = 1; k < 3; k++) {
                if (!(u.second & 1 << k)) continue;
                f.kind = k == 1 ? STARS : ICE;
                f.size = lies && k == 1 ? 175 : 135;
                if (k == 1) {
                    f.heat = std::clamp((float)mem_read16(u.first + 852) / 12, .1f, 1.f);
                    const auto o = lies ? s_rounds.find(u.first) : s_rounds.end();
                    f.high = o == s_rounds.end() ? 3.65f * f.size : o->second.high;
                    f.t = o == s_rounds.end() ? 1.02f * f.size : o->second.wide * .85f;
                } else {
                    f.heat = 1;
                    if (lies) f.size = std::max(1.f, across * .36f), f.heat = (float)(s16)mem_read16(box + 50) * 1.1f / (3.75f * f.size);
                }
                if (s_built.size() < 1024) s_built.push_back(f);
            }
        }
    }
    s_view = on && hd_on();
    s_open = false;
    if (on) {
        s_views++; s_drawn.clear(); s_states.clear(); s_rounds.clear();
        s_unit = 0;
        s_cameras[s_views] = view_now();
        while (s_cameras.size() > 16) s_cameras.erase(s_cameras.begin());
    }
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
void hd_fx_rim_light(CPU* c) { // ENG 800891CC, the game's own wave of light: what hd_fx_edge() does not draw
    const u32 r = c->r[4], plane = mem_read16(r + 14); // 0 along x, 1 along z, 2 flat
    const u32 FLAT = 2;
    if (!s_view || s_open || plane > FLAT || (plane < FLAT && !hd_back_own())) return;
    open(RIM_LIGHT, at_pos(r)); // hd_fx_ring() has the rest
}
void hd_fx_edge_end() { if (s_open && (s_now.kind == EDGE || s_now.kind == RIM_LIGHT || s_now.kind == LEFT_OUT)) close(); }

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
    const u32 SHINE = 75, PUFF_PICTURE = 3; // ENG 80097814: a spot of light on a buddy's body, which the port's buddies do not have
    if (s_view && !s_open && s_unit && c->r[6] == PUFF_PICTURE && c->r[7] == 1 && c->r[5] == SHINE) {
        open(LEFT_OUT, {0, 0, 0});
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
void hd_fx_sprite_end(CPU*) { if (s_open && (s_now.kind == DOME || s_now.kind == AURA || s_now.kind == GLOW || s_now.kind == LEFT_OUT)) close(); }
// The shade under the thing at a0, a1 wide: on the ground, so it is drawn with the squares and before all that stands on them
void hd_fx_shade(CPU* c) {
    if (!s_view || s_open || hd_src_park_now()) return;
    const u32 thing = c->r[4];                 // -> its place
    const V3 over = at_pos(thing), at = {over.x, ground(over.x, over.z), over.z};
    open(SHADE, at);
    if (hd_src_place_from_scene(thing)) return; // it has its shadow with it (scene_shadow.h): the game's is only left out
    s_now.size = (float)c->r[5];
    const bool has_a_record = thing < c->r[29]; // else its place is a copy on the stack, where another's was a moment ago
    if (!has_a_record) return;
    Shaded& known = s_shaded[thing];
    if (s_views - known.view >= hd_src_views_of_a_frame()) known = {s_views, at, s_views - known.view < 3 * hd_src_views_of_a_frame() ? at - known.at : V3{}};
    s_now.to = known.came;
}
void hd_fx_shade_end(CPU*) { if (s_open && s_now.kind == SHADE) close(); }

void hd_fx_ring(CPU* c) { // from radius a0 to a1, colours a2 and a3: the one that runs along a Gun Frenzy's or a Big Slap's body
    if (s_open && s_now.kind == RIM_LIGHT) { // of a wave of light, as the game draws it: added or taken away, on one of the planes
        s_now.size = (float)c->r[4]; s_now.high = (float)c->r[5];
        s_now.what = (int)(c->r[7] & 0xFFFFFF);
        s_now.seed = (int)mem_read32(c->r[29] + 16);
        s_now.heat = (float)mem_read32(c->r[29] + 20);
        return;
    }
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

void hd_fx_wave(CPU* c) { // a wave of pressure: kinds 0 and 4 are explosions, the others see WAVES
    static const s8 WHICH[8] = {-1, ELECTRIC, TELEPORT, WHITE, -1, WHITE, POISON, COLD}, LIFE[8] = {25, 14, 25, 13, 25, 33, 16, 25};
    const u32 r = c->r[4], kind = mem_read16(r + 14);
    if (!s_view || s_open || kind > 7) return;
    open(WHICH[kind] < 0 ? BLAST : WAVE, at_pos(r));
    // how wide the ball of each is, of the game's size; a kick (3) has none
    static const float WIDE[8] = {.5f, .5f, 1.25f, 0, .5f, 1, .5f, .65f}, BALL[8] = {1, 1, .4f, 0, 1, .6f, 1, 1};
    const int frame = mem_read16(r + 12), at = kind == 7 ? std::max(0, LIFE[7] - frame) : frame; // the ice's frame runs down
    const float size = (float)mem_read16(r + 16), t = std::min(1.f, (float)(at + 1) / (float)(LIFE[kind] + 1));
    s_now.t = t;
    s_now.size = size * WIDE[kind];
    s_now.heat = BALL[kind];
    s_now.what = WHICH[kind];
    // the ring, high: how far it gets, to.x: where it is. The game's own radii (800889C4): an explosion of 772 or more has a second one
    // that runs out to twice its size; a grenade's (4) to 1.2 times it
    static const float FAR_[8] = {.68f, .68f, 1.88f, 0, .68f, 1, 0, 1.04f};
    const float run = (float)at;
    if (kind == 3) { s_now.high = 13 * 192 + 300; s_now.to.x = (run + 1) * 192 + 200; }
    else if (kind == 6) { s_now.high = 12 * 48 + 170; s_now.to.x = run * 48 + 170; }
    else if (WHICH[kind] < 0) {
        const bool far_ = size >= 772;
        s_now.high = size * (!far_ ? .68f : kind == 4 ? 1.19f : 1.95f);
        s_now.to.x = !far_ ? size * lin(.18f, .68f, ease(t * 1.25f)) : kind == 4 ? size * (100 + std::max(0.f, run - 2) * 12) / 256 + std::max(0.f, 20 - run) * 16 : size * (164 + std::max(0.f, run - 2) * 16) / 256;
        s_now.heat = !far_ ? .75f : kind == 4 ? .77f : .92f; // when it is gone
    } else { s_now.high = size * FAR_[kind]; s_now.to.x = s_now.high * lin(.185f, 1, ease(t)); }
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
        if (state == BURNS) { // each flame as the game has it
            open(FLAME, at_pos(r));
            const u32 col_ = mem_read32(r + 12);
            const V3 mid = at_pos(unit_ + 8), to_eye = s_now.view.eye - mid;
            s_now.size = (float)(s16)mem_read16(r + 8);
            s_now.t = (float)(pic - 33) / 8;
            s_now.seed = (int)(r >> 3 & 15);
            s_now.high = (float)mem_read16(r + 54) / (float)std::max<int>(1, mem_read16(r + 52));
            s_now.obj = (int)unit_; // its model's number once all are drawn
            // the game's wide ones over a buddy's head stay behind it, so that the face is seen
            const bool buddy = mem_read32(unit_ + 184) == 100 && mem_read32(unit_ + 120) == 1;
            s_now.what = ((col_ & 255) >= 0x70 || !buddy) && (s_now.at.x - mid.x) * to_eye.x + (s_now.at.z - mid.z) * to_eye.z > 0;
            return;
        }
        s_states[unit_] |= state;
        if (state == STUNNED) s_rounds[unit_] = {at_pos(r).y - at_pos(unit_ + 8).y, (float)(s16)mem_read16(r + 36)};
        open(LEFT_OUT, {0, 0, 0});
        return;
    }
    // the marks over things are hd_over.cpp's: the button over a vehicle, what a pad makes, an order
    if (kind == ra(0x80053D14u) || (kind == ra(0x80053B34u) && mem_read32(r + 52) == 11) || (kind == ra(0x80053C74u) && (pic == 7 || pic == 22 || pic == 23))) return;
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
    const u32 thing = shot ? mem_read16(mem_read32(mem_read32(r + 32) + 184)) : 0;
    if (shot && pic == 3 && thing != 19 && thing != 42) { open(LEFT_OUT, {0, 0, 0}); return; } // a ball of fire's glow
    if (pic == 4 && kind == ra(0x80053A84u)) {
        open(MUZZLE, at_pos(r));
        s_now.seed = (int)(r >> 2 & 255) + 3;
        s_now.size = wide * .42f * std::min(1.f, (float)std::max({col & 255, col >> 8 & 255, col >> 16 & 255}) / 0x60);
        return;
    }
    Kind small = LEFT_OUT;
    if (shot && pic == 3) small = GLOW; // a thrown thing's light
    if (pic == 3) small = GLOW; // sparks
    if (pic == 4) small = SPARKLE;
    if (pic == 5) small = SCRAP;
    if (pic == 85) small = HEAL;
    if (pic == 9) small = DROP; // water
    if (pic == 10) small = SPRAY;
    if (pic == 6) small = POP;
    if (pic == 87) small = BIT; // of a buddy
    if (pic == 88) small = BURST;
    if (pic == 42 || pic == 89 || pic == 90 || pic == 41) small = PICTURE; // the bones of one struck by lightning, a sheep's wool and chops, all things to build
    static const s8 RISES[13] = {AMMO_CACHE, BASE_REPAIR, -1, JET_PACK, ROUND, PUMPED_UP, RANDOM, ROCKET_BOOTS, SHIELD, -1, TELEPORTER, SUPER_VISION, GUN_FRENZY}; // from 71 on
    const int risen = pic == 84 ? AMMO : pic >= 71 && pic <= 83 ? RISES[pic - 71] : -1;
    if (risen >= 0) small = RISEN;
    const bool light = pic == 3 || pic == 4; // a glow, a spark: added light also where the game draws them solid
    if (small != LEFT_OUT && (mem_read8(r + 18) & 2 || light || pic == 5 || pic > 40)) {
        const u32 how = mem_read8(r + 19);
        open(small, at_pos(r));
        s_now.size = wide * .5f;
        s_now.what = (int)(how == 3 ? col >> 2 & 0x3F3F3F : col & 0xFFFFFF);
        if (small == SCRAP && hd_src_park_now()) s_now.what |= PARTY;
        s_now.heat = !(mem_read8(r + 18) & 2) ? 0.f : how == 2 ? 2.f : 1.f;
        s_now.t = (float)mem_read16(r + 16) * TAU / 4096;
        s_now.seed = small == RISEN ? risen : small == PICTURE ? (int)pic : (int)(r >> 2 & 255) + 3;
        if (const float x = (float)(s16)mem_read16(r + 20), y = (float)(s16)mem_read16(r + 22) / 1.5f; x != 0 || y != 0) { // beside its place, as seen
            const float turned = s_now.t;
            s_now.t = 0;
            const Facing a = facing(s_now);
            s_now.t = turned;
            s_now.at = s_now.at + a.u * x - a.w * y;
        }
        return;
    }
    if (pic > 1) return;
    open(SMOKE, at_pos(r));
    s_now.high = kind == ra(0x80053B34u); // it has its size from the start
    s_now.seed = (int)(r >> 2 & 255) + 3;
    s_now.what = mem_read8(r + 19) == 2; // it darkens what is behind it: a damaged vehicle's, as a warning
    s_now.size = wide * (s_now.high > 0 ? .7f : s_now.what ? .60f : .36f);
    s_now.t = 1 - std::min(1.f, (float)std::max({col & 255, col >> 8 & 255, col >> 16 & 255}) / (s_now.what ? 80 : 128));
    s_now.heat = !s_now.what && (col & 255) > 2 * (col >> 16 & 255) ? 1.f : 0.f;
    const int most = (int)std::max({col & 255, col >> 8 & 255, col >> 16 & 255}), least = (int)std::min({col & 255, col >> 8 & 255, col >> 16 & 255});
    if (s_now.heat == 0 && !s_now.what && most > 2 * least) s_now.to = V3{(float)(col & 255), (float)(col >> 8 & 255), (float)(col >> 16 & 255)} * (1 / (float)most); // poison
}
void hd_fx_puff_end(CPU*) { if (s_open && (s_now.obj == 0 || s_now.kind == FLAME)) close(); }

void hd_fx_shard(CPU* c) { // of a building, a tree, a vehicle that blew up
    const u32 r = c->r[4];
    if (!s_view || s_open) return;
    open(SHARD, at_pos(r));
    s_now.to = at_pos(r + 20);
    s_now.what = (int)(mem_read32(r + 8) & 0xFFFFFF);
    s_now.step = mem_read16(r + 12); s_now.seed = mem_read16(r + 14);
    s_now.size = 280;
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
void hd_fx_piece_end(CPU*) { if (s_open && (s_now.kind == SHARD || s_now.kind == DART || s_now.kind == BANNER)) close(); }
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

void hd_fx_beam(CPU* c) { // from one place, or a thing that moves, to another
    static const s8 WHICH[9] = {LASER, FREEZE, LIGHTNING, GREEN, -1, FREEZE, STREAK, PULSE, FREEZE}, LIFE[9] = {6, 20, 8, 8, 1, 4, 5, 8, 14}; // 4: the flamethrower's, a drawing of its own
    const u32 r = c->r[4], kind = mem_read16(r + 14), n = mem_read16(r + 12);
    if (!s_view || s_open || !n || kind > 8) return;
    const u32 follow = mem_read32(r + 8);
    open(kind == 4 ? THROWER : BEAM, at_pos(follow ? follow : r));
    s_now.to = at_pos(r + 20);
    if (kind == 1 || kind == 8) s_now.to = s_now.at + (s_now.to - s_now.at) * std::min(1.f, (float)n / (kind == 1 ? 16 : 6)); // it reaches out
    s_now.what = WHICH[kind];
    s_now.size = (float)mem_read16(r + 16) * .4f;
    const float t = (float)n / (float)LIFE[kind];
    s_now.heat = t < .5f ? 1 : std::clamp(1 - (t - .5f) * (t - .5f) * 4, .15f, 1.f);
    if (kind == 6) s_now.heat = std::max(0.f, 1 - (float)(n - 1) / 6);
    if (kind == 2 || kind == 3 || kind == 7) s_now.seed = (int)(r >> 5 & 63) + (int)n * 7 + 1;
}
void hd_fx_beam_end(CPU*) { if (s_open && (s_now.kind == BEAM || s_now.kind == THROWER)) close(); }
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
    s_drawn[object] = number;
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
    s_sent.clear(); s_before.clear(); s_after.clear(); s_pieces.clear(); s_on_squares.clear();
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

bool is_line(Kind kind) { return kind == BEAM || kind == THROWER || kind == DART || kind == TRACER; }
// Drawn flat, facing the camera, for something round. The others are where they are drawn
bool is_flat(Kind kind) {
    switch (kind) {
    case BANNER: case SHARD: case BIT: case RIM_LIGHT: case NEXT_CRATE: case PROPELLER: return false;
    default: return !is_line(kind);
    }
}
float reach_of(const Fx& f) {
    const float ASLANT = 2; // the ground it stands on is seen aslant: more of it is before the drawing than half its height
    if (!is_flat(f.kind)) return 0;
    return ASLANT * (f.kind == ITEM ? 150 : f.kind == WAVE ? f.size * f.heat * .5f : f.size);
}

// all packets are known: `first_last` gives those of a model; `square` that of a square of the ground in a view; `after` the
// packet to draw an effect after that covers a box and has its last packet there: a model behind it may have to wait
void hd_fx_sent(const std::function<std::pair<u32, u32>(int)>& first_last, const std::function<u32(int, int)>& square, const std::function<u32(u32, const int (&)[4])>& after, const std::function<u32(const std::vector<int>&)>& first_of) {
    auto due = [&](int i) { // before the first of those who stand in it, or in its place
        const Fx& f = s_sent[(size_t)i];
        std::vector<int> in = f.inside;
        const u32 at = in.empty() ? 0 : first_of(in);
        if (at) s_before[at].push_back({i, WHOLE});
        else s_after[f.last].push_back({i, WHOLE});
    };
    for (int i = 0; i < (int)s_sent.size(); i++) {
        Fx& f = s_sent[(size_t)i];
        if (f.kind == LEFT_OUT) continue;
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
        if (f.kind == FLAME) {
            const auto p = f.obj ? first_last(f.obj) : std::pair<u32, u32>{0, 0};
            if (p.first) { f.age = 100; if (f.what) s_after[p.second].push_back({i, WHOLE}); else s_before[p.first].push_back({i, BEHIND}); }
            else if (f.age == 100) s_after[f.last].push_back({i, WHOLE});
            continue;
        }
        if (f.kind == AURA) {
            if (const auto p = first_last(f.obj); p.first) { f.age = 100; s_before[p.first].push_back({i, BEHIND}); }
            else if (f.age == 100) s_after[f.last].push_back({i, WHOLE});
            continue;
        }
        if (f.kind == DUST || f.kind == STARS || f.kind == ICE) {
            const auto p = first_last(f.obj);
            if (p.first) { f.age = 100; s_before[p.first].push_back({i, BEHIND}); s_after[p.second].push_back({i, WHOLE}); }
            continue;
        }
        if (f.age != 100) continue;
        if (f.kind == EDGE || f.kind == RIM_LIGHT || f.kind == NEXT_CRATE || f.kind == CHOSEN || (f.kind == SIGHT && f.what & 8)) { due(i); continue; } // units before it are drawn after it: it does not wait for those that wait
        const float r = line ? len(f.to - f.at) * .5f : f.kind == BANNER ? 330 : f.kind == ITEM ? 150 : f.kind == WAVE ? f.size * f.heat * .5f : f.kind == BLAST || f.kind == SMOKE ? f.size * .85f : f.size * 1.1f;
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
        cut_squares(f.views, f.kind == BLAST, square); // a blast's mark is on the ground, a pad lies over it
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
            case BLAST: draw_blast(f); break;
            case SMOKE: draw_smoke(f); break;
            case DUST: draw_dust(f, k.how != BEHIND); break;
            case STARS: draw_stars(f, k.how != BEHIND); break;
            case ICE: if (k.how != BEHIND) draw_ice(f); break;
            case WAVE: draw_wave(f); break;
            case SHOT: draw_shot(f); break;
            case FIREBALL: draw_fireball(f); break;
            case MUZZLE: draw_muzzle(f); break;
            case BEAM: draw_beam(f); break;
            case EDGE: draw_edge(f); break;
            case RIM_LIGHT: draw_rim_light(f); break;
            case NEXT_CRATE: draw_next_crate(f); break;
            case TRACER: draw_tracer(f); break;
            case PROPELLER: if (f.what) draw_propeller_fast(f); else draw_propeller_slow(f); break;
            case AURA: draw_aura(f); break;
            case GLOW: draw_glow(f); break;
            case SPARKLE: draw_sparkle(f); break;
            case SCRAP: draw_scrap(f); break;
            case CHOSEN: draw_chosen(f); break;
            case DROP: draw_drop(f); break;
            case SPRAY: draw_spray(f); break;
            case HEAL: draw_heal(f); break;
            case RING: draw_ring(f, k.how != BEHIND); break;
            case FLAME: draw_flame(f); break;
            case SHARD: draw_shard(f); break;
            case BIT: draw_bit(f); break;
            case BANNER: draw_banner(f); break;
            case DART: draw_dart(f); break;
            case THROWER: draw_thrower(f); break;
            case BURST: draw_burst(f); break;
            case POP: draw_pop(f); break;
            case RISEN: draw_risen(f); break;
            case PICTURE:
                switch (f.seed) {
                case 42: draw_strokes(f, SKELETON, (int)std::size(SKELETON)); break;
                case 89: draw_strokes(f, WOOL, (int)std::size(WOOL)); break;
                case 90: draw_strokes(f, CHOP, (int)std::size(CHOP)); break;
                default: draw_strokes(f, GLOBE, (int)std::size(GLOBE)); break;
                }
                break;
            case HALO: case SHADE: case LEFT_OUT: break; // the ring is on the ground
            }
            for (size_t i = drawn; i < s_out.size(); i++) s_out[i].w = std::max(s_out[i].w - f.reach / 4096, s_out[i].w / 4);
        }
    return parts_made(v, was);
}
