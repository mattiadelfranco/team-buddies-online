// hd_ground.cpp - trial of the HD look (TB_HD=<folder>): the ground as shapes painted by the port, for the one map
// whose plan is in <folder>/ground.txt.
//
// The look follows the 1999 screenshots of the unreleased PC version: two greens in big patches whose borders are
// only straight lines and quarter circles of half a square, with a dark line; raised land in plain colours, every face
// in one, with faint lines between them and one dark line at its foot. A patch is given by the corners of the squares that are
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
struct Tree { float x, z; bool stands; };
std::vector<Tree> s_trees; // those seen so far on this map
bool s_other_cut[N][N];   // a square's diagonal runs from x + 1, z to x, z + 1
bool s_flip;              // the plan's rows run the other way than the game's
std::vector<std::array<HdPiece, 4>> s_pieces; // per square, by the corner a triangle leaves out
std::vector<Seg> s_foot[N][N], s_seam[N][N], s_fold[N][N];  // lines that touch the square or one beside it
std::vector<V2> s_cross[N][N];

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

// the light green, with its wide soft bands (one every eight squares)
Rgb light_row(int z) {
    auto bump = [&](float from) {
        const float t = std::fmod(z - from + 16, 8.f);
        return t < 5 ? 0.7f * (1 - std::fabs(t - 2.5f) / 2.5f) : 0.f;
    };
    const float a = bump(0), b = bump(4);
    auto mix = [&](float c, float p, float q) { c += (p - c) * a; return c + (q - c) * b; };
    return {mix(86, 70, 92), mix(156, 128, 168), mix(48, 50, 46)};
}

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
    const Rgb l0 = light_row(z), l1 = light_row(z + 1);
    auto light = [&](V2 q) { return Rgb{l0.r + (l1.r - l0.r) * q.z, l0.g + (l1.g - l0.g) * q.z, l0.b + (l1.b - l0.b) * q.z}; };
    auto dark = [](V2) { return DARK; };
    const bool d[4] = {s_plan.dark[z][x], s_plan.dark[z][x + 1], s_plan.dark[z + 1][x], s_plan.dark[z + 1][x + 1]};
    const int n = d[0] + d[1] + d[2] + d[3];
    const float w = 0.025f; // half the border's line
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
    auto ring = [&](int c) {
        for (int k = 0; k < STEPS; k++) p.flat({arc(c, 0.5f - w, k), arc(c, 0.5f + w, k), arc(c, 0.5f + w, k + 1), arc(c, 0.5f - w, k + 1)}, INK);
    };
    if (n >= 3) p.add(SQUARE, dark); else p.add(SQUARE, light);
    if (n == 1 || (n == 2 && d[0] == d[3])) {
        for (int c = 0; c < 4; c++) if (d[c]) { pie(c, true); ring(c); }
    } else if (n == 3) {
        for (int c = 0; c < 4; c++) if (!d[c]) { pie(c, false); ring(c); }
    } else if (n == 2 && d[0] == d[1]) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{0, a}, {1, a}, {1, a + 0.5f}, {0, a + 0.5f}}, dark);
        p.flat({{0, 0.5f - w}, {1, 0.5f - w}, {1, 0.5f + w}, {0, 0.5f + w}}, INK);
    } else if (n == 2) {
        const float a = d[0] ? 0.f : 0.5f;
        p.add({{a, 0}, {a + 0.5f, 0}, {a + 0.5f, 1}, {a, 1}}, dark);
        p.flat({{0.5f - w, 0}, {0.5f + w, 0}, {0.5f + w, 1}, {0.5f - w, 1}}, INK);
    }
}

bool same(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// a line's squares: those it touches and those beside them
void note(std::vector<Seg> (&to)[N][N], V2 a, V2 b) {
    const int x0 = std::max(0, (int)std::min(a.x, b.x) - 1), x1 = std::min(N - 1, (int)std::max(a.x, b.x));
    const int z0 = std::max(0, (int)std::min(a.z, b.z) - 1), z1 = std::min(N - 1, (int)std::max(a.z, b.z));
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) to[z][x].push_back({a, b});
}

void lines() {
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) { s_foot[z][x].clear(); s_seam[z][x].clear(); s_fold[z][x].clear(); s_cross[z][x].clear(); }
    for (const V2& c : s_plan.crosses) {
        for (int z = std::max(0, (int)c.z - 1); z <= std::min(N - 1, (int)c.z + 1); z++)
            for (int x = std::max(0, (int)c.x - 1); x <= std::min(N - 1, (int)c.x + 1); x++) s_cross[z][x].push_back(c);
    }
    // the two triangles of every square, as the game cuts it
    std::vector<Tri> tris;
    for (int z = 0; z < N; z++)
        for (int x = 0; x < N; x++)
            for (int k = 0; k < 2; k++) tris.push_back(tri_of(x, z, s_other_cut[z][x] ? (k ? 0 : 3) : (k ? 1 : 2)));
    // lines where a slope meets the grass and where two colours meet
    auto edges = [&](const Tri& a, const Tri& b, V2 p, V2 q) {
        if (a.grass != b.grass) {
            if (!(a.grass ? b : a).level) note(s_foot, p, q);
        } else if (!a.grass && !same(a.col, b.col)) note(s_seam, p, q);
        else if (!a.grass && !a.level && !b.level) { // two faces of a slope: a faint line, also between two squares of a straight one
            const bool flat = a.n.x * b.n.x + a.n.y * b.n.y + a.n.z * b.n.z > 0.999f, slanted = p.x != q.x && p.z != q.z;
            if (!flat || (!slanted && hgt((int)p.x, (int)p.z) != hgt((int)q.x, (int)q.z))) note(s_fold, p, q);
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
}

void paint_square(int x, int z) {
    for (int out = 0; out < 4; out++) { // the game may draw either cut
        const Tri t = tri_of(x, z, out);
        HdPiece& piece = s_pieces[(size_t)z * N + x][out];
        piece = {};
        Painter p{piece, {}};
        for (int k = 0; k < 3; k++) p.t[k] = {(float)(t.cx[k] - x), (float)(t.cz[k] - z)};
        if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
        auto local = [&](V2 q) { return V2{q.x - x, q.z - z}; };
        if (t.grass) paint_grass(p, x, z);
        else {
            // every face in one colour, by where it looks
            const float dot = t.n.x * SUN.x + t.n.y * SUN.y + (s_flip ? 1.f : -1.f) * t.n.z * SUN.z;
            const float low = s_plan.side[z][x] == 'c' ? 0.03f : 0.f; // the low brown rises are lighter
            const float lit = t.level ? 1.f : std::min(1.f, 0.76f + low + 0.2f * dot);
            const Rgb c = {t.col.r * lit, t.col.g * lit, t.col.b * lit}, fold = {c.r * 0.86f, c.g * 0.86f, c.b * 0.86f};
            p.flat({p.t[0], p.t[1], p.t[2]}, c);
            if (!t.level) for (const Seg& s : s_fold[z][x]) p.flat(capsule(local(s.a), local(s.b), 0.018f), fold);
            if (t.level && s_plan.top[z][x] == 'g')
                for (const V2& m : s_cross[z][x]) {
                    if (!flat_around(m)) continue; // bumpy ground: it would come out bent
                    const V2 q = local(m);
                    p.flat(capsule({q.x - 0.3f, q.z}, {q.x + 0.3f, q.z}, 0.13f), CROSS);
                    p.flat(capsule({q.x, q.z - 0.3f}, {q.x, q.z + 0.3f}, 0.13f), CROSS);
                }
            if (t.level) for (const Seg& s : s_seam[z][x]) p.flat(capsule(local(s.a), local(s.b), 0.05f), INK);
        }
        if (t.grass) for (const Seg& s : s_foot[z][x]) p.flat(capsule(local(s.a), local(s.b), 0.085f), INK);
    }
}

// Under a tree: a soft round shadow, a little away from the light, dark in the middle. The square's shapes once more,
// cut along rings, in their own colours made darker: nothing see-through, which would cost a batch a square.
void shade_square(int x, int z) {
    const float R[6] = {0, 0.4f, 0.65f, 0.9f, 1.15f, 1.4f}, K[6] = {1, 0.9f, 0.6f, 0.28f, 0.07f, 0};
    const int SIDES = 20;
    std::vector<V2> near;
    for (const Tree& t : s_trees) {
        const V2 m = {t.x + 0.45f - x, t.z - z};
        if (t.stands && m.x > -R[5] && m.x < 1 + R[5] && m.z > -R[5] && m.z < 1 + R[5]) near.push_back(m);
    }
    auto shade = [&](V2 q) { // 1 = none
        float left = 1;
        for (const V2& m : near) {
            const float d = std::hypot(q.x - m.x, q.z - m.z);
            int i = 0;
            while (i < 4 && d > R[i + 1]) i++;
            left *= 1 - 0.38f * std::clamp(K[i] + (K[i + 1] - K[i]) * (d - R[i]) / (R[i + 1] - R[i]), 0.f, 1.f);
        }
        return left;
    };
    for (int out = 0; out < 4; out++) {
        HdPiece& piece = s_pieces[(size_t)z * N + x][out];
        if (!piece.shade.empty()) { piece.pts.resize(piece.shade[0].first); piece.shade.clear(); }
        for (const HdShape& sh : piece.shapes) { // in their order: lines last
            if (near.empty()) break;
            const std::vector<HdPoint> at(piece.pts.begin() + sh.first, piece.pts.begin() + sh.first + sh.n);
            float x0 = 1, x1 = 0, z0 = 1, z1 = 0;
            Poly whole;
            for (const HdPoint& p : at) { whole.push_back({p.x, p.z}); x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
            // its colour changes along z only (the grass's bands)
            const auto ends = std::minmax_element(at.begin(), at.end(), [](const HdPoint& a, const HdPoint& b) { return a.z < b.z; });
            const HdPoint lo = *ends.first, hi = *ends.second;
            for (const V2& m : near) {
                auto on = [&](int s, float r) { const float a = 6.2831853f * s / SIDES; return V2{m.x + r * std::cos(a), m.z + r * std::sin(a)}; };
                for (int i = 0; i < 5; i++)
                    for (int s = 0; s < SIDES; s++) {
                        const V2 q[4] = {on(s, R[i]), on(s, R[i + 1]), on(s + 1, R[i + 1]), on(s + 1, R[i])};
                        const auto qx = std::minmax({q[0].x, q[1].x, q[2].x, q[3].x}), qz = std::minmax({q[0].z, q[1].z, q[2].z, q[3].z});
                        if (qx.first >= x1 || qx.second <= x0 || qz.first >= z1 || qz.second <= z0) continue;
                        Poly p = whole;
                        for (int k = 0; k < 4 && p.size() >= 3; k++) cut_half(p, q[k], q[(k + 1) & 3]);
                        if (p.size() < 3) continue;
                        piece.shade.push_back({(u16)piece.pts.size(), (u16)p.size()});
                        for (const V2& v : p) {
                            const float u = hi.z > lo.z ? (v.z - lo.z) / (hi.z - lo.z) : 0.f, k = shade(v);
                            auto c = [&](u8 a, u8 b) { return (u8)std::clamp((a + (b - a) * u) * k + 0.5f, 0.f, 255.f); };
                            piece.pts.push_back({v.x, v.z, c(lo.r, hi.r), c(lo.g, hi.g), c(lo.b, hi.b)});
                        }
                    }
            }
        }
    }
}

// The map's explosions change how squares are cut: only those and the ones beside them, whose lines may differ, are
// painted again (all of the map takes longer than a frame).
void repaint(const std::vector<u8>& cut) {
    const bool all = s_pieces.empty();
    if (all) s_pieces.resize(N * N);
    std::vector<u8> due((size_t)N * N, all);
    bool any = all;
    for (int i = 0; i < N * N; i++) {
        const bool other = (cut[(size_t)i] & 2) != 0;
        bool& now = s_other_cut[i / N][i % N];
        if (now == other) continue;
        now = other;
        any = true;
        for (int z = std::max(0, i / N - 2); z <= std::min(N - 1, i / N + 2); z++) for (int x = std::max(0, i % N - 2); x <= std::min(N - 1, i % N + 2); x++) due[(size_t)z * N + x] = 1;
    }
    if (!any) return;
    lines();
    int n = 0;
    for (int i = 0; i < N * N; i++) if (due[(size_t)i]) { paint_square(i % N, i / N); shade_square(i % N, i / N); n++; }
    plog("hd: ground painted, %d squares\n", n);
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
    if (t && t->stands == stands) return;
    if (!t && !stands) return;
    if (t) t->stands = stands; else s_trees.push_back({x, z, stands});
    for (int j = std::max(0, (int)z - 2); j <= std::min(N - 1, (int)z + 2); j++)
        for (int i = std::max(0, (int)x - 2); i <= std::min(N - 1, (int)x + 2); i++) shade_square(i, j);
}

bool hd_ground_has(int tile) { return std::find(s_plan.pads.begin(), s_plan.pads.end(), tile) == s_plan.pads.end(); }

const HdPiece& hd_ground_piece(int tile, int a, int b, int c) {
    static const HdPiece none;
    const int out = 6 - a - b - c;
    if (tile < 0 || (size_t)tile >= s_pieces.size() || out < 0 || out > 3) return none;
    return s_pieces[(size_t)tile][(size_t)out];
}
