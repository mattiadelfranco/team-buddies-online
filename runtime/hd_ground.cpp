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
#include <map>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace {

const int N = 64, C = N + 1;
struct V2 { float x, z; };
struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
using Poly = std::vector<V2>;
struct Seg { V2 a, b; };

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
std::vector<Seg> s_foot[N][N], s_seam[N][N], s_rim[N][N];  // lines that touch the square or one beside it
std::vector<V2> s_cross[N][N];

const Rgb INK = {13, 13, 14}, DARK = {10, 108, 50}, CROSS = {0, 128, 74};
// the game's own sun, in the order of its rows: fitted to the light its ground vertices carry on this map
const V3 SUN = {-0.500f, 0.613f, -0.613f};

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
Rgb side_of(char c) { return c == 's' ? Rgb{200, 106, 36} : c == 'c' ? Rgb{152, 94, 54} : Rgb{4, 166, 100}; }

// the light green: one colour. Light and dark only tell a change of level
Rgb light_row(int) { return {84, 152, 48}; }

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

// how much of the sun raised land takes from the point at height h, 0..1, with a soft edge
float cast(float x, float z, float h) {
    const float dx = SUN.x / 0.791f, dz = SUN.z / 0.791f;
    float most = 0;
    for (float s = 0.125f; s < 4; s += 0.125f) most = std::max(most, bilinear(x + dx * s, z + dz * s, hgt) - h - s * 0.775f);
    const float t = std::clamp(most / 3.0f, 0.f, 1.f); // a wide soft edge: no steps along a hill that runs across the squares
    return t * t * (3 - 2 * t);
}

float real_h(int x, int z) { return s_plan.height[std::clamp(z, 0, N)][std::clamp(x, 0, N)] / 8.f; }

// how the land lies against what is around it: below 0 in a hollow or at the foot of a slope, above on a rim or a
// top. Shade from it follows the shape: a slope is dark at its bottom and light at its top
float relief(float x, float z) {
    const float y = bilinear(x, z, real_h);
    float sum = 0;
    for (int k = 0; k < 8; k++) {
        const float a = 0.7853982f * k;
        sum += bilinear(x + 1.3f * std::cos(a), z + 1.3f * std::sin(a), real_h) + 0.5f * bilinear(x + 0.6f * std::cos(a), z + 0.6f * std::sin(a), real_h);
    }
    return std::clamp(y - sum / 12, -1.f, 0.4f);
}

float distance(const std::vector<Seg>& lines, float x, float z) {
    float best = 9;
    for (const Seg& s : lines) {
        const float ux = s.b.x - s.a.x, uz = s.b.z - s.a.z;
        const float t = std::clamp(((x - s.a.x) * ux + (z - s.a.z) * uz) / (ux * ux + uz * uz), 0.f, 1.f);
        best = std::min(best, std::hypot(x - s.a.x - ux * t, z - s.a.z - uz * t));
    }
    return best;
}

// light on a colour: the sun warms it, the shade cools it
Rgb lit(Rgb c, float l) { return {c.r * std::pow(l, 1.25f), c.g * l, c.b * std::pow(l, 0.75f)}; }

// the land as it is drawn: the game's heights through a cubic B-spline, so that an edge between two faces becomes a
// curve and a hollow opens gradually
float soft_h(float x, float z) {
    x = std::clamp(x, 0.f, (float)N); z = std::clamp(z, 0.f, (float)N);
    const int i = (int)x, j = (int)z;
    auto weights = [](float t, float* o) {
        o[0] = (1 - t) * (1 - t) * (1 - t) / 6; o[1] = (3 * t * t * t - 6 * t * t + 4) / 6;
        o[2] = (-3 * t * t * t + 3 * t * t + 3 * t + 1) / 6; o[3] = t * t * t / 6;
    };
    float a[4], b[4], sum = 0;
    weights(x - i, a); weights(z - j, b);
    for (int n = 0; n < 4; n++) for (int m = 0; m < 4; m++) sum += a[m] * b[n] * real_h(i - 1 + m, j - 1 + n);
    return sum;
}
// the sun on that surface: it turns with the land, without a step from a face to the next
float sun_at(float x, float z) {
    const float d = 0.4f;
    const V3 n = {(soft_h(x - d, z) - soft_h(x + d, z)) / (2 * d), 1.f, (soft_h(x, z - d) - soft_h(x, z + d)) / (2 * d)};
    const float dot = (n.x * SUN.x + n.y * SUN.y + n.z * SUN.z) / std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    return std::clamp(0.59f + 0.62f * dot, 0.62f, 1.2f); // level ground 0.97; a side turned away is in shade, not black
}
float s_free[C][C]; // 0 where the drawn land must stay the game's: the map's rim, pads, water
float free_at(int x, int z) { return s_free[z][x]; }
void find_free() {
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) {
        bool held = x == 0 || z == 0 || x == N || z == N;
        for (int k = 0; k < 4 && !held; k++) {
            const int tx = x - (k & 1), tz = z - (k >> 1);
            held = s_plan.top[tz][tx] == 'b' || std::find(s_plan.pads.begin(), s_plan.pads.end(), tz * N + tx) != s_plan.pads.end();
        }
        s_free[z][x] = held ? 0.f : 1.f;
    }
}

struct Painter {
    HdPiece& out;
    V2 t[3];
    int x = 0, z = 0;
    float real[2][2] = {}; // the game's heights at the square's corners
    // how far above the game's flat triangle the drawn land is here: never more than LIFT, so that what stands on
    // the land neither floats nor sinks to the eye
    float lift(V2 q) const {
        auto at = [&](V2 r) { return real[r.z > 0.5f][r.x > 0.5f]; };
        const float det = (t[1].x - t[0].x) * (t[2].z - t[0].z) - (t[1].z - t[0].z) * (t[2].x - t[0].x);
        const float u = ((q.x - t[0].x) * (t[2].z - t[0].z) - (q.z - t[0].z) * (t[2].x - t[0].x)) / det;
        const float w = ((t[1].x - t[0].x) * (q.z - t[0].z) - (t[1].z - t[0].z) * (q.x - t[0].x)) / det;
        const float plane = at(t[0]) * (1 - u - w) + at(t[1]) * u + at(t[2]) * w;
        const float LIFT = 0.35f;
        return bilinear(x + q.x, z + q.z, free_at) * LIFT * std::tanh((soft_h(x + q.x, z + q.z) - plane) / LIFT);
    }
    // cut to the triangle, then along a grid of a quarter of a square, so that a colour may change inside it
    template <class F> void add(Poly p, F colour) {
        for (int k = 0; k < 3 && p.size() >= 3; k++) cut_half(p, t[k], t[(k + 1) % 3]);
        if (p.size() < 3) return;
        const float G = 0.25f;
        float x0 = 1, x1 = 0, z0 = 1, z1 = 0;
        for (const V2& q : p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); z0 = std::min(z0, q.z); z1 = std::max(z1, q.z); }
        for (int j = std::max(0, (int)(z0 / G)); j < 4 && j * G < z1; j++)
            for (int i = std::max(0, (int)(x0 / G)); i < 4 && i * G < x1; i++) {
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
            out.pts.push_back({q.x, q.z, u(c.r), u(c.g), u(c.b), lift(q)});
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

// the light on the grass: the sun's on the drawn land, less at the foot of a hill and in its shadow; level ground far
// from any change of level keeps one colour
float ground_light(int x, int z, V2 q) {
    const float wx = x + q.x, wz = z + q.z;
    const float foot = std::max(0.f, 1 - distance(s_foot[z][x], wx, wz) / 1.9f);
    return sun_at(wx, wz) / 0.97f * (1 - 0.10f * foot * foot) * (1 + 0.45f * relief(wx, wz)) * (1 - 0.18f * cast(wx, wz, 0));
}
// the light on raised land: the sun's, the shadow of higher land, darker in a hollow and at the foot of a slope
float land_light(float wx, float wz) {
    return sun_at(wx, wz) * (1 - 0.10f * cast(wx, wz, soft_h(wx, wz) + 0.15f)) * (1 + 0.45f * relief(wx, wz));
}

float dark_mean(int x, int z) { // the share of dark corners around one: 1 well inside a dark patch
    int n = 0;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) n += s_plan.dark[std::clamp(z + j, 0, N)][std::clamp(x + i, 0, N)];
    return n / 9.f;
}
Rgb mul(Rgb c, float k) { return {c.r * k, c.g * k, c.b * k}; }

void paint_grass(Painter& p, int x, int z) {
    const Rgb l0 = light_row(z), l1 = light_row(z + 1);
    auto ground = [&](V2 q) { return ground_light(x, z, q); };
    auto pillow = [&](V2 q) { return bilinear(x + q.x, z + q.z, dark_mean); };
    auto light = [&](V2 q) {
        const Rgb c = {l0.r + (l1.r - l0.r) * q.z, l0.g + (l1.g - l0.g) * q.z, l0.b + (l1.b - l0.b) * q.z};
        return lit(c, ground(q) * (1.05f - 0.10f * pillow(q)));
    };
    auto dark = [&](V2 q) { return lit(DARK, ground(q) * (0.84f + 0.22f * pillow(q))); };
    // a border has more than one colour, as in the 1999 PC pictures: a thin line in a deep shade of the green, and a
    // lighter band on each side of it; inside, a patch swells a little towards its middle
    auto line = [&](V2 q) { return lit({4, 62, 30}, ground(q)); };
    auto light_rim = [&](V2 q) { return lit(mul(l0, 1.17f), ground(q)); };
    auto dark_rim = [&](V2 q) { return lit(mul(DARK, 1.32f), ground(q)); };
    const float RIM = 0.075f;
    const bool d[4] = {s_plan.dark[z][x], s_plan.dark[z][x + 1], s_plan.dark[z + 1][x], s_plan.dark[z + 1][x + 1]};
    const int n = d[0] + d[1] + d[2] + d[3];
    const float w = 0.022f; // half the border's line
    const int STEPS = 10;
    auto arc = [&](int c, float r, int k) { // around corner c
        const float a = 1.5707963f * k / STEPS, sx = (c & 1) ? -1.f : 1.f, sz = (c >> 1) ? -1.f : 1.f;
        return V2{(float)(c & 1) + sx * r * std::cos(a), (float)(c >> 1) + sz * r * std::sin(a)};
    };
    auto pie = [&](int c, bool to_dark) {
        Poly q = {{(float)(c & 1), (float)(c >> 1)}};
        for (int k = 0; k <= STEPS; k++) q.push_back(arc(c, 0.5f, k));
        if ((c == 1) || (c == 2)) std::reverse(q.begin(), q.end());
        if (to_dark) p.add(q, dark); else p.add(q, light);
    };
    auto ring = [&](int c, bool dark_inside) {
        for (int k = 0; k < STEPS; k++) {
            Poly in = {arc(c, 0.5f - w - RIM, k), arc(c, 0.5f - w, k), arc(c, 0.5f - w, k + 1), arc(c, 0.5f - w - RIM, k + 1)};
            Poly out = {arc(c, 0.5f + w, k), arc(c, 0.5f + w + RIM, k), arc(c, 0.5f + w + RIM, k + 1), arc(c, 0.5f + w, k + 1)};
            if (c == 1 || c == 2) { std::reverse(in.begin(), in.end()); std::reverse(out.begin(), out.end()); }
            if (dark_inside) { p.add(in, dark_rim); p.add(out, light_rim); } else { p.add(in, light_rim); p.add(out, dark_rim); }
            Poly q = {arc(c, 0.5f - w, k), arc(c, 0.5f + w, k), arc(c, 0.5f + w, k + 1), arc(c, 0.5f - w, k + 1)};
            if (c == 1 || c == 2) std::reverse(q.begin(), q.end());
            p.add(q, line);
        }
    };
    if (n >= 3) p.add(SQUARE, dark); else p.add(SQUARE, light);
    if (n == 1 || (n == 2 && d[0] == d[3])) {
        for (int c = 0; c < 4; c++) if (d[c]) { pie(c, true); ring(c, true); }
    } else if (n == 3) {
        for (int c = 0; c < 4; c++) if (!d[c]) { pie(c, false); ring(c, false); }
    } else if (n == 2 && d[0] == d[1]) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{0, a}, {1, a}, {1, a + 0.5f}, {0, a + 0.5f}}, dark);
        const Poly lo = {{0, 0.5f - w - RIM}, {1, 0.5f - w - RIM}, {1, 0.5f - w}, {0, 0.5f - w}}, hi = {{0, 0.5f + w}, {1, 0.5f + w}, {1, 0.5f + w + RIM}, {0, 0.5f + w + RIM}};
        if (d[0]) { p.add(lo, dark_rim); p.add(hi, light_rim); } else { p.add(lo, light_rim); p.add(hi, dark_rim); }
        p.add({{0, 0.5f - w}, {1, 0.5f - w}, {1, 0.5f + w}, {0, 0.5f + w}}, line);
    } else if (n == 2) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{a, 0}, {a + 0.5f, 0}, {a + 0.5f, 1}, {a, 1}}, dark);
        const Poly lo = {{0.5f - w - RIM, 0}, {0.5f - w, 0}, {0.5f - w, 1}, {0.5f - w - RIM, 1}}, hi = {{0.5f + w, 0}, {0.5f + w + RIM, 0}, {0.5f + w + RIM, 1}, {0.5f + w, 1}};
        if (d[0]) { p.add(lo, dark_rim); p.add(hi, light_rim); } else { p.add(lo, light_rim); p.add(hi, dark_rim); }
        p.add({{0.5f - w, 0}, {0.5f + w, 0}, {0.5f + w, 1}, {0.5f - w, 1}}, line);
    }
}

bool same(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// a line's squares: those it touches and two more around, as far as its shade goes
void note(std::vector<Seg> (&to)[N][N], V2 a, V2 b) {
    const int x0 = std::max(0, (int)std::min(a.x, b.x) - 2), x1 = std::min(N - 1, (int)std::max(a.x, b.x) + 1);
    const int z0 = std::max(0, (int)std::min(a.z, b.z) - 2), z1 = std::min(N - 1, (int)std::max(a.z, b.z) + 1);
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) to[z][x].push_back({a, b});
}

// a corner of an outline made round: a piece between the corner and its arc takes the colour of the other side
struct Patch { V2 a, b, c; bool grass, dark; Rgb col; };
std::vector<Patch> s_patch[N][N];
const Tri& tri_at(const std::vector<Tri>& tris, V2 p) {
    const int x = std::clamp((int)p.x, 0, N - 1), z = std::clamp((int)p.z, 0, N - 1);
    const Tri* t = &tris[((size_t)z * N + x) * 2];
    const float u = p.x - x, v = p.z - z;
    const int o = t[0].out;
    return (o == 0 ? u + v >= 1 : o == 3 ? u + v <= 1 : o == 1 ? v >= u : v <= u) ? t[0] : t[1];
}

struct Corner { Rgb col; V3 n; };
std::vector<std::vector<Corner>> s_corner;
Corner& corner_of(int x, int z, Rgb col) {
    auto& v = s_corner[(size_t)z * C + x];
    for (Corner& c : v) if (same(c.col, col)) return c;
    v.push_back({col, {0, 0, 0}});
    return v.back();
}

void build() {
    find_free();
    s_pieces.assign(N * N, {});
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) { s_foot[z][x].clear(); s_seam[z][x].clear(); s_rim[z][x].clear(); s_cross[z][x].clear(); s_patch[z][x].clear(); }
    for (const V2& c : s_plan.crosses) {
        for (int z = std::max(0, (int)c.z - 1); z <= std::min(N - 1, (int)c.z + 1); z++)
            for (int x = std::max(0, (int)c.x - 1); x <= std::min(N - 1, (int)c.x + 1); x++) s_cross[z][x].push_back(c);
    }
    // the two triangles of every square, as the game cuts it
    std::vector<Tri> tris;
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int k = 0; k < 2; k++) tris.push_back(tri_of(x, z, s_other_cut[z][x] ? (k ? 0 : 3) : (k ? 1 : 2)));
    // soft faces: a corner's direction is the mean of the faces of one colour around it
    s_corner.assign((size_t)C * C, {});
    for (const Tri& t : tris) {
        if (t.grass) continue;
        for (int k = 0; k < 3; k++) { Corner& c = corner_of(t.cx[k], t.cz[k], t.col); c.n.x += t.n.x; c.n.y += t.n.y; c.n.z += t.n.z; }
    }
    // lines where a slope meets the grass and where two colours meet
    std::vector<Seg> foot, seam;
    auto edges = [&](const Tri& a, const Tri& b, V2 p, V2 q) {
        if (a.grass != b.grass) {
            if (!(a.grass ? b : a).level) foot.push_back({p, q});
        } else if (!a.grass) {
            if (!same(a.col, b.col)) seam.push_back({p, q});
            if (a.level != b.level) note(s_rim, p, q);
        }
    };
    auto pick = [&](int x, int z, int c0, int c1) -> const Tri& { // the triangle of the square that has both corners
        const Tri& t = tris[((size_t)z * N + x) * 2];
        return t.out != c0 && t.out != c1 ? t : tris[((size_t)z * N + x) * 2 + 1];
    };
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++) {
            const float fx = (float)x, fz = (float)z;
            const Tri *a = &tris[((size_t)z * N + x) * 2];
            if (s_other_cut[z][x]) edges(a[0], a[1], {fx + 1, fz}, {fx, fz + 1}); else edges(a[0], a[1], {fx, fz}, {fx + 1, fz + 1});
            if (x + 1 < N) edges(pick(x, z, 1, 3), pick(x + 1, z, 0, 2), {fx + 1, fz}, {fx + 1, fz + 1});
            if (z + 1 < N) edges(pick(x, z, 2, 3), pick(x, z + 1, 0, 1), {fx, fz + 1}, {fx + 1, fz + 1});
        }
    // an outline's corners are quarters of a circle, as the grass's patches: half a square from the corner on each side
    auto round_off = [&](const std::vector<Seg>& lines, std::vector<Seg> (&to)[N][N]) {
        std::map<std::pair<int, int>, std::vector<V2>> ends;
        for (const Seg& l : lines) { ends[{(int)l.a.x, (int)l.a.z}].push_back(l.b); ends[{(int)l.b.x, (int)l.b.z}].push_back(l.a); }
        auto unit = [](V2 from, V2 to) { const float d = std::hypot(to.x - from.x, to.z - from.z); return V2{(to.x - from.x) / d, (to.z - from.z) / d}; };
        auto bent = [&](V2 v) {
            const auto it = ends.find({(int)v.x, (int)v.z});
            if (it == ends.end() || it->second.size() != 2) return false;
            const V2 e = unit(v, it->second[0]), f = unit(v, it->second[1]);
            return e.x * f.x + e.z * f.z > -0.999f;
        };
        const float D = 0.5f;
        for (const auto& [key, far] : ends) {
            const V2 v = {(float)key.first, (float)key.second};
            if (!bent(v)) continue;
            const V2 e = unit(v, far[0]), f = unit(v, far[1]), bis = unit({0, 0}, {e.x + f.x, e.z + f.z});
            const float half = std::acos(std::clamp(e.x * f.x + e.z * f.z, -1.f, 1.f)) / 2, rad = D * std::tan(half);
            const V2 o = {v.x + bis.x * D / std::cos(half), v.z + bis.z * D / std::cos(half)};
            const V2 from = {v.x + e.x * D, v.z + e.z * D}, upto = {v.x + f.x * D, v.z + f.z * D};
            const float a0 = std::atan2(from.z - o.z, from.x - o.x);
            float turn = std::atan2(upto.z - o.z, upto.x - o.x) - a0;
            if (turn > 3.1415927f) turn -= 6.2831853f;
            if (turn < -3.1415927f) turn += 6.2831853f;
            const Tri& other = tri_at(tris, {v.x - bis.x * 0.05f, v.z - bis.z * 0.05f});
            const bool dark = s_plan.dark[key.second][key.first];
            V2 last = from;
            for (int k = 1; k <= 8; k++) {
                const float a = a0 + turn * k / 8;
                const V2 q = k == 8 ? upto : V2{o.x + rad * std::cos(a), o.z + rad * std::sin(a)};
                note(to, last, q);
                for (int z = std::max(0, key.second - 1); z <= std::min(N - 1, key.second); z++)
                    for (int x = std::max(0, key.first - 1); x <= std::min(N - 1, key.first); x++)
                        s_patch[z][x].push_back({v, last, q, other.grass, dark, other.col});
                last = q;
            }
        }
        for (const Seg& l : lines) {
            const V2 d = unit(l.a, l.b);
            const float ca = bent(l.a) ? D : 0, cb = bent(l.b) ? D : 0;
            if (std::hypot(l.b.x - l.a.x, l.b.z - l.a.z) - ca - cb < 0.001f) continue;
            note(to, {l.a.x + d.x * ca, l.a.z + d.z * ca}, {l.b.x - d.x * cb, l.b.z - d.z * cb});
        }
    };
    round_off(foot, s_foot);
    round_off(seam, s_seam);
    plog("hd: ground laid out\n");
}

// one triangle's shapes, made when it is first drawn (all of a map's at once took a sixth of a second)
void paint(int x, int z, int out) {
    {
        {
            {
                const Tri t = tri_of(x, z, out);
                HdPiece& piece = s_pieces[(size_t)z * N + x][out];
                Painter p{piece, {}, x, z};
                for (int k = 0; k < 4; k++) p.real[k >> 1][k & 1] = real_h(x + (k & 1), z + (k >> 1));
                for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
                if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
                auto local = [&](V2 q) { return V2{q.x - x, q.z - z}; };
                if (t.grass) paint_grass(p, x, z);
                else {
                    auto shade = [&](V2 q) { return land_light(x + q.x, z + q.z); };
                    p.add({p.t[0], p.t[1], p.t[2]}, [&](V2 q) { return lit(t.col, shade(q)); });
                    if (t.level && s_plan.top[z][x] == 'g')
                        for (const V2& m : s_cross[z][x]) {
                            if (!flat_around(m)) continue; // bumpy ground: it would come out bent
                            const V2 q = local(m);
                            auto cross = [&](V2 r) { return lit(CROSS, shade(r)); };
                            p.add(capsule({q.x - 0.3f, q.z}, {q.x + 0.3f, q.z}, 0.13f), cross);
                            p.add(capsule({q.x, q.z - 0.3f}, {q.x, q.z + 0.3f}, 0.13f), cross);
                        }
                }
                for (const Patch& f : s_patch[z][x]) {
                    Poly q = {local(f.a), local(f.b), local(f.c)};
                    if ((q[1].x - q[0].x) * (q[2].z - q[0].z) - (q[1].z - q[0].z) * (q[2].x - q[0].x) < 0) std::swap(q[1], q[2]);
                    if (f.grass) p.add(q, [&](V2 r) { return lit(f.dark ? DARK : light_row(z), ground_light(x, z, r)); });
                    else p.add(q, [&](V2 r) { return lit(f.col, land_light(x + r.x, z + r.z)); });
                }
                // outlines in a deep shade of the colour they are on, with a light band beside them on the grass
                const Rgb deep = t.grass ? Rgb{4, 62, 30} : mul(t.col, 0.42f);
                if (!t.grass) for (const Seg& s : s_seam[z][x]) p.add(capsule(local(s.a), local(s.b), 0.03f), [&](V2) { return deep; });
                if (t.grass) for (const Seg& s : s_foot[z][x]) p.add(capsule(local(s.a), local(s.b), 0.13f), [&](V2 q) { return lit(mul(light_row(z), 1.17f), ground_light(x, z, q)); });
                for (const Seg& s : s_foot[z][x]) p.add(capsule(local(s.a), local(s.b), 0.04f), [&](V2) { return deep; });
                piece.made = true;
            }
        }
    }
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
    for (int i = 0; i < N * N; i++) s_other_cut[i / N][i % N] = (cut[(size_t)i] & 2) != 0;
    build();
    return true;
}

bool hd_ground_has(int tile) { return std::find(s_plan.pads.begin(), s_plan.pads.end(), tile) == s_plan.pads.end(); }

const HdPiece& hd_ground_piece(int tile, int a, int b, int c) {
    static const HdPiece none;
    const int out = 6 - a - b - c;
    if (tile < 0 || (size_t)tile >= s_pieces.size() || out < 0 || out > 3) return none;
    if (!s_pieces[(size_t)tile][(size_t)out].made) paint(tile % N, tile / N, out);
    return s_pieces[(size_t)tile][(size_t)out];
}
