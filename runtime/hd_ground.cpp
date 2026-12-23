// hd_ground.cpp - trial of the HD look (TB_HD=<folder>): the ground as shapes painted by the port, for the one map
// whose plan is in <folder>/ground.txt.
//
// The look follows the 1999 screenshots of the unreleased PC version: two greens in big patches whose borders are
// only straight lines and quarter circles of half a square, with a dark line; raised land in plain colours, its faces
// shading into each other, with one dark line at its foot. A patch is given by the corners of the squares that are
// dark (65 x 65); which of the 16 pieces a square shows follows from its four.
// Every triangle the game draws becomes a list of convex polygons cut to it, worked out once per map.
#include "hd_world.h"
#include <algorithm>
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
std::vector<Seg> s_foot[N][N], s_seam[N][N];  // lines that touch the square or one beside it
std::vector<V2> s_cross[N][N];

const Rgb FOOT = {58, 78, 50}, RIM = {104, 86, 58}, LIGHT = {116, 184, 82}, DARK = {84, 158, 78};
const V3 SUN = {-0.420f, 0.700f, 0.579f};

float hgt(int x, int z) { // the rounded tops made flat
    const float h = s_plan.height[z][x] / 8.f;
    return h >= 2.4f ? 3.f : h;
}
V3 at(int x, int z) { return {(float)x, hgt(x, z), (float)z}; }

Rgb top_of(char c) { return c == 'b' ? Rgb{92, 164, 206} : c == 'o' ? Rgb{220, 180, 96} : c == 'p' ? DARK : Rgb{104, 184, 86}; }
Rgb side_of(char c) { return c == 's' ? Rgb{204, 136, 84} : c == 'c' ? Rgb{176, 124, 84} : Rgb{104, 184, 86}; }

Rgb mul(Rgb c, float k) { return {c.r * k, c.g * k, c.b * k}; }
Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

// slow changes of light over the land, about -1..1: no two squares have quite the same colour and no edge shows
float drift(int x, int z) {
    return 0.5f * std::sin(x * 0.37f + 1.3f * std::sin(z * 0.21f)) + 0.5f * std::sin(z * 0.31f + 1.1f * std::sin(x * 0.17f + 2.f));
}
float s_shade[C][C];      // 1 at the foot of raised land, 0 three squares away
void shade_feet() {
    for (int z = 0; z < C; z++)
        for (int x = 0; x < C; x++) {
            float d = 3;
            for (int b = std::max(0, z - 3); b <= std::min(C - 1, z + 3); b++)
                for (int a = std::max(0, x - 3); a <= std::min(C - 1, x + 3); a++)
                    if (s_plan.height[b][a] > 0) d = std::min(d, std::hypot((float)(a - x), (float)(b - z)));
            s_shade[z][x] = (1 - d / 3) * (1 - d / 3);
        }
}
Rgb grass_at(Rgb c, int x, int z) { return mul(c, (1 + 0.07f * drift(x, z)) * (1 - 0.3f * s_shade[z][x])); }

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

void paint_grass(Painter& p, int x, int z) {
    Rgb l[4], k[4];
    for (int c = 0; c < 4; c++) { l[c] = grass_at(LIGHT, x + (c & 1), z + (c >> 1)); k[c] = grass_at(DARK, x + (c & 1), z + (c >> 1)); }
    auto light = [&](V2 q) { return mix(mix(l[0], l[1], q.x), mix(l[2], l[3], q.x), q.z); };
    auto dark = [&](V2 q) { return mix(mix(k[0], k[1], q.x), mix(k[2], k[3], q.x), q.z); };
    const bool d[4] = {s_plan.dark[z][x], s_plan.dark[z][x + 1], s_plan.dark[z + 1][x], s_plan.dark[z + 1][x + 1]};
    const int n = d[0] + d[1] + d[2] + d[3];
    const float w = 0.09f; // half the width over which one green becomes the other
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
    auto ring = [&](int c, bool to_dark) {
        auto fade = [&](V2 q) {
            const float t = std::clamp((std::hypot(q.x - (c & 1), q.z - (c >> 1)) - 0.5f + w) / (2 * w), 0.f, 1.f);
            return to_dark ? mix(dark(q), light(q), t) : mix(light(q), dark(q), t);
        };
        for (int k = 0; k < STEPS; k++) p.add({arc(c, 0.5f - w, k), arc(c, 0.5f + w, k), arc(c, 0.5f + w, k + 1), arc(c, 0.5f - w, k + 1)}, fade);
    };
    auto across = [&](float t, bool first, V2 q) { // a straight border: t from one side to the other
        t = std::clamp((t - 0.5f + w) / (2 * w), 0.f, 1.f);
        return mix(dark(q), light(q), first ? t : 1 - t);
    };
    if (n >= 3) p.add(SQUARE, dark); else p.add(SQUARE, light);
    if (n == 1 || (n == 2 && d[0] == d[3])) {
        for (int c = 0; c < 4; c++) if (d[c]) { pie(c, true); ring(c, true); }
    } else if (n == 3) {
        for (int c = 0; c < 4; c++) if (!d[c]) { pie(c, false); ring(c, false); }
    } else if (n == 2 && d[0] == d[1]) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{0, a}, {1, a}, {1, a + 0.5f}, {0, a + 0.5f}}, dark);
        p.add({{0, 0.5f - w}, {1, 0.5f - w}, {1, 0.5f + w}, {0, 0.5f + w}}, [&](V2 q) { return across(q.z, d[0], q); });
    } else if (n == 2) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{a, 0}, {a + 0.5f, 0}, {a + 0.5f, 1}, {a, 1}}, dark);
        p.add({{0.5f - w, 0}, {0.5f + w, 0}, {0.5f + w, 1}, {0.5f - w, 1}}, [&](V2 q) { return across(q.x, d[0], q); });
    }
}

bool same(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// a line's squares: those it touches and those beside them
void note(std::vector<Seg> (&to)[N][N], V2 a, V2 b) {
    const int x0 = std::max(0, (int)std::min(a.x, b.x) - 1), x1 = std::min(N - 1, (int)std::max(a.x, b.x));
    const int z0 = std::max(0, (int)std::min(a.z, b.z) - 1), z1 = std::min(N - 1, (int)std::max(a.z, b.z));
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) to[z][x].push_back({a, b});
}

void build() {
    s_pieces.assign(N * N, {});
    shade_feet();
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) { s_foot[z][x].clear(); s_seam[z][x].clear(); s_cross[z][x].clear(); }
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
    struct Corner { Rgb col; V3 n; };
    std::vector<std::vector<Corner>> corner((size_t)C * C);
    auto corner_of = [&](int x, int z, Rgb col) -> Corner& {
        auto& v = corner[(size_t)z * C + x];
        for (Corner& c : v) if (same(c.col, col)) return c;
        v.push_back({col, {0, 0, 0}});
        return v.back();
    };
    for (const Tri& t : tris) {
        if (t.grass) continue;
        for (int k = 0; k < 3; k++) { Corner& c = corner_of(t.cx[k], t.cz[k], t.col); c.n.x += t.n.x; c.n.y += t.n.y; c.n.z += t.n.z; }
    }
    // lines where a slope meets the grass and where two colours meet
    auto edges = [&](const Tri& a, const Tri& b, V2 p, V2 q) {
        if (a.grass != b.grass) {
            if (!(a.grass ? b : a).level) note(s_foot, p, q);
        } else if (!a.grass && !same(a.col, b.col)) note(s_seam, p, q);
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
    size_t shapes = 0;
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int out = 0; out < 4; out++) { // the game may draw either cut
                const Tri t = tri_of(x, z, out);
                HdPiece& piece = s_pieces[(size_t)z * N + x][out];
                Painter p{piece, {}};
                for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
                if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
                auto local = [&](V2 q) { return V2{q.x - x, q.z - z}; };
                if (t.grass) paint_grass(p, x, z);
                else {
                    Rgb c[2][2];
                    for (int k = 0; k < 4; k++) {
                        const V3 m = corner_of(x + (k & 1), z + (k >> 1), t.col).n;
                        const float l = std::max(1e-6f, std::sqrt(m.x * m.x + m.y * m.y + m.z * m.z));
                        V3 n = {m.x / l * 0.55f + t.n.x * 0.45f, m.y / l * 0.55f + t.n.y * 0.45f, m.z / l * 0.55f + t.n.z * 0.45f};
                        const float ln = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                        const float dot = (n.x * SUN.x + n.y * SUN.y + (s_flip ? -1.f : 1.f) * n.z * SUN.z) / ln;
                        const float lit = 0.72f + 0.32f * std::max(0.f, dot) + (hgt(x + (k & 1), z + (k >> 1)) > 0 ? 0.02f : -0.035f);
                        const int cx = x + (k & 1), cz = z + (k >> 1);
                        // a side goes from dark at its foot to warm light at its top
                        const float up = t.level ? 1.f : hgt(cx, cz) > 0 ? std::clamp(0.7f + hgt(cx, cz) * 0.1f, 0.f, 1.f) : 0.f;
                        const Rgb base = t.level ? mul(t.col, 1 + 0.07f * drift(cx, cz)) : mix(mul(t.col, 0.8f), mix(t.col, {255, 232, 170}, 0.3f), up);
                        c[k >> 1][k & 1] = mul(base, lit);
                    }
                    // the triangle itself: its corners' colours
                    p.add({p.t[0], p.t[1], p.t[2]}, [&](V2 q) { return c[q.z > 0.5f][q.x > 0.5f]; });
                    if (t.level) for (const Seg& s : s_seam[z][x]) p.flat(capsule(local(s.a), local(s.b), 0.03f), RIM);
                }
                if (t.grass) for (const Seg& s : s_foot[z][x]) p.flat(capsule(local(s.a), local(s.b), 0.04f), FOOT);
                shapes += piece.shapes.size();
            }
    plog("hd: ground painted, %.1f shapes a triangle\n", (double)shapes / (N * N * 4));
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
    return s_pieces[(size_t)tile][(size_t)out];
}
