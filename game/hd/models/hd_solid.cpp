// hd_solid.cpp - trial of the HD look (TB_HD): the power-ups as solids, made from the numbers of the approved drawing.
//
// There is no depth buffer, and the parts of one go through each other: its triangles are kept in a tree of planes
// (cut where they cross one), which gives them far to near from wherever the camera is.
#include "hd_solid.h"
#include <algorithm>

namespace hd {
namespace {

const float PI = 3.14159265f;
const unsigned Y = 0xffcc1c, O = 0xf5801e, RD = 0xd9332a, BL = 0x2f78d8, ST = 0xb4c0cd, DK = 0x30333a, WH = 0xf6f7f8, MG = 0xea36d2, PU = 0x8644dc, GR = 0x2fc13a;
const float INNER = 0.05f; // the line where one part passes before another, in the solid's units

struct Mesh { std::vector<V3> p; std::vector<std::array<int, 3>> t; std::vector<V3> n; }; // n: for round parts, a direction per corner
struct Mat { float m[3][3]; };
Mat turn(float x, float y, float z) { // three.js' XYZ order
    const float a = std::cos(x), b = std::sin(x), c = std::cos(y), d = std::sin(y), e = std::cos(z), f = std::sin(z);
    return {{{c * e, -c * f, d}, {a * f + b * e * d, a * e - b * f * d, -b * c}, {b * f - a * e * d, b * e + a * f * d, a * c}}};
}
V3 by(const Mat& m, V3 v) { return {m.m[0][0] * v.x + m.m[0][1] * v.y + m.m[0][2] * v.z, m.m[1][0] * v.x + m.m[1][1] * v.y + m.m[1][2] * v.z, m.m[2][0] * v.x + m.m[2][1] * v.y + m.m[2][2] * v.z}; }

float area(const std::vector<P2>& q) { float a = 0; for (size_t i = 0, j = q.size() - 1; i < q.size(); j = i++) a += q[j][0] * q[i][1] - q[i][0] * q[j][1]; return a / 2; }
std::vector<std::array<int, 3>> cut_up(const std::vector<P2>& q) { // ears; q runs against the clock
    std::vector<int> v;
    for (int i = 0; i < (int)q.size(); i++) v.push_back(i);
    auto side = [&](int a, int b, int c) { return (q[b][0] - q[a][0]) * (q[c][1] - q[a][1]) - (q[b][1] - q[a][1]) * (q[c][0] - q[a][0]); };
    std::vector<std::array<int, 3>> t;
    while (v.size() > 3) {
        const size_t n = v.size();
        size_t at = n;
        for (size_t i = 0; i < n && at == n; i++) {
            const int a = v[(i + n - 1) % n], b = v[i], c = v[(i + 1) % n];
            if (side(a, b, c) <= 1e-7f) continue;
            bool clear = true;
            for (int k : v) if (k != a && k != b && k != c && side(a, b, k) >= 0 && side(b, c, k) >= 0 && side(c, a, k) >= 0) clear = false;
            if (clear) at = i;
        }
        if (at == n) at = 0; // only points on a line are left
        t.push_back({v[(at + n - 1) % n], v[at], v[(at + 1) % n]});
        v.erase(v.begin() + (long)at);
    }
    t.push_back({v[0], v[1], v[2]});
    return t;
}
Mesh slab_mesh(std::vector<P2> q, float d, float b) { // a flat outline with depth, its edges cut
    if (area(q) < 0) std::reverse(q.begin(), q.end());
    const int n = (int)q.size();
    std::vector<P2> in;
    for (int i = 0; i < n; i++) {
        const P2 a = q[(size_t)((i + n - 1) % n)], c = q[(size_t)i], e = q[(size_t)((i + 1) % n)];
        const V3 u = unit({c[0] - a[0], c[1] - a[1], 0}), w = unit({e[0] - c[0], e[1] - c[1], 0});
        const float k = b / std::max(0.3f, 1 + u.x * w.x + u.y * w.y); // both sides moved in by b meet here
        in.push_back({c[0] - (u.y + w.y) * k, c[1] + (u.x + w.x) * k});
    }
    Mesh m;
    const float z[4] = {-d / 2, -d / 2 + b, d / 2 - b, d / 2};
    for (int r = 0; r < 4; r++) for (int i = 0; i < n; i++) { const P2 p = r == 0 || r == 3 ? in[(size_t)i] : q[(size_t)i]; m.p.push_back({p[0], p[1], z[r]}); }
    for (int r = 0; r < 3; r++) for (int i = 0; i < n; i++) { const int a = r * n + i, c = r * n + (i + 1) % n; m.t.push_back({a, c, c + n}); m.t.push_back({a, c + n, a + n}); }
    for (const auto& t : cut_up(in)) { m.t.push_back({t[2], t[1], t[0]}); m.t.push_back({3 * n + t[0], 3 * n + t[1], 3 * n + t[2]}); }
    return m;
}
Mesh lathe(const std::vector<P2>& p, int n, bool round = false) { // a profile (distance, height) turned about the height
    Mesh m;
    const int k = (int)p.size();
    std::vector<int> row;
    for (int i = 0; i < k; i++) {
        row.push_back((int)m.p.size());
        const P2 a = p[(size_t)std::max(0, i - 1)], b = p[(size_t)std::min(k - 1, i + 1)];
        for (int j = 0; j < (p[(size_t)i][0] < 1e-3f ? 1 : n); j++) {
            const float f = 2 * PI * (float)j / (float)n;
            m.p.push_back({p[(size_t)i][0] * std::sin(f), p[(size_t)i][1], p[(size_t)i][0] * std::cos(f)});
            if (round) m.n.push_back(p[(size_t)i][0] < 1e-3f ? V3{0, i ? 1.f : -1.f, 0} : unit({(b[1] - a[1]) * std::sin(f), a[0] - b[0], (b[1] - a[1]) * std::cos(f)}));
        }
    }
    auto at = [&](int i, int j) { return row[(size_t)i] + (p[(size_t)i][0] < 1e-3f ? 0 : j % n); };
    for (int i = 0; i + 1 < k; i++) for (int j = 0; j < n; j++) {
        const int a = at(i, j), b = at(i, j + 1), c = at(i + 1, j + 1), d = at(i + 1, j);
        if (a != b) m.t.push_back({a, b, c});
        if (c != d) m.t.push_back({a, c, d});
    }
    return m;
}
Mesh box(float w, float h, float d) { return slab_mesh({{-w / 2, -h / 2}, {w / 2, -h / 2}, {w / 2, h / 2}, {-w / 2, h / 2}}, d, 0.0005f); }
Mesh star(int n, float R, float r, float h) {
    Mesh m;
    for (int i = 0; i < 2 * n; i++) { const float q = i % 2 ? r : R, a = PI / 2 + (float)i * PI / (float)n; m.p.push_back({q * std::cos(a), q * std::sin(a), 0}); }
    m.p.push_back({0, 0, h}); m.p.push_back({0, 0, -h});
    for (int i = 0; i < 2 * n; i++) { const int b = (i + 1) % (2 * n); m.t.push_back({i, b, 2 * n}); m.t.push_back({b, i, 2 * n + 1}); }
    return m;
}
std::vector<P2> star_points(int n, float R, float r, float a0) {
    std::vector<P2> q;
    for (int i = 0; i < 2 * n; i++) { const float k = i % 2 ? r : R, a = a0 + (float)i * PI / (float)n; q.push_back({k * std::cos(a), k * std::sin(a)}); }
    return q;
}
void arc(std::vector<P2>& q, float x, float y, float r, float a, float b, int n) { for (int i = 0; i <= n; i++) { const float t = a + (b - a) * (float)i / (float)n; q.push_back({x + r * std::cos(t), y + r * std::sin(t)}); } }
std::vector<P2> half_ring(float r, int n) { std::vector<P2> q; for (int i = 0; i <= n; i++) q.push_back({i % n ? r * std::sin((float)i * PI / (float)n) : 0, -r * std::cos((float)i * PI / (float)n)}); return q; } // a ball's profile
std::vector<P2> arrow(float k, float x, float y) {
    std::vector<P2> q = {{0, .62f}, {.55f, .04f}, {.24f, .04f}, {.24f, -.52f}, {-.24f, -.52f}, {-.24f, .04f}, {-.55f, .04f}};
    for (P2& p : q) p = {x + p[0] * k, y + p[1] * k};
    return q;
}
std::vector<P2> times(std::vector<P2> q, float k, float dy = 0) { for (P2& p : q) p = {p[0] * k, p[1] * k + dy}; return q; }

void add(Solid& s, Mesh m, unsigned colour, float low, V3 at = {0, 0, 0}, V3 rot = {0, 0, 0}, float scale = 1, bool ink = true) {
    const Mat r = turn(rot.x, rot.y, rot.z);
    for (V3& p : m.p) p = by(r, p * scale) + at;
    for (V3& n : m.n) n = by(r, n);
    const int part = (int)s.parts.size();
    s.parts.push_back({hex(colour), low});
    // a corner moves out by the sum of the planes that meet there, so that a cube's corner moves on all three sides
    std::vector<std::vector<V3>> planes(m.p.size());
    Hull h;
    std::vector<int> same(m.p.size());
    for (size_t i = 0; i < m.p.size(); i++) { same[i] = (int)i; for (size_t j = 0; j < i; j++) if (len(m.p[i] - m.p[j]) < 1e-3f) { same[i] = (int)j; break; } }
    for (const auto& t : m.t) {
        const V3 c = cross(m.p[(size_t)t[1]] - m.p[(size_t)t[0]], m.p[(size_t)t[2]] - m.p[(size_t)t[0]]);
        if (len(c) < 1e-9f) continue;
        const V3 n = unit(c);
        Tri q{};
        for (int k = 0; k < 3; k++) { q.p[k] = m.p[(size_t)t[(size_t)k]]; q.n[k] = m.n.empty() ? n : m.n[(size_t)t[(size_t)k]]; }
        q.face = n; q.part = part; q.ink = false;
        s.t.push_back(q);
        h.t.push_back(t); h.face.push_back(n);
        for (int k : t) { auto& l = planes[(size_t)same[(size_t)k]]; if (std::none_of(l.begin(), l.end(), [&](V3 v) { return dot(v, n) > 0.999f; })) l.push_back(n); }
    }
    if (!ink) return;
    h.p = m.p;
    for (size_t i = 0; i < m.p.size(); i++) { V3 o = {0, 0, 0}; for (V3 v : planes[(size_t)same[i]]) o = o + v; h.out.push_back(unit(o)); }
    for (size_t i = 0; i < h.t.size(); i++) {
        Tri q{};
        for (int k = 0; k < 3; k++) q.p[k] = h.p[(size_t)h.t[i][(size_t)k]] + h.out[(size_t)h.t[i][(size_t)k]] * INNER;
        const V3 c = cross(q.p[1] - q.p[0], q.p[2] - q.p[0]);
        if (len(c) < 1e-9f) continue;
        q.face = unit(c); q.part = part; q.ink = true;
        s.t.push_back(q);
    }
    s.hulls.push_back(h);
}
void turn_all(Solid& s, float x, float y, float z) {
    const Mat r = turn(x, y, z);
    for (Tri& t : s.t) { for (V3& p : t.p) p = by(r, p); for (V3& n : t.n) n = by(r, n); t.face = by(r, t.face); }
    for (Hull& h : s.hulls) { for (V3& p : h.p) p = by(r, p); for (V3& n : h.out) n = by(r, n); for (V3& n : h.face) n = by(r, n); }
}

const float NEAR = 1e-4f;
int plant(Solid& s, std::vector<int>& list) {
    if (list.empty()) return -1;
    size_t best = 0;
    long long best_cost = 1LL << 60; // long has 32 bits on Windows
    for (size_t k = 0; k < list.size(); k += std::max<size_t>(1, list.size() / 12)) { // few cuts, even sides
        const Tri c = s.t[(size_t)list[k]];
        const float d = dot(c.face, c.p[0]);
        long cuts = 0, front = 0, back = 0;
        for (int i : list) {
            bool f = false, b = false;
            for (V3 p : s.t[(size_t)i].p) { const float e = dot(c.face, p) - d; f |= e > NEAR; b |= e < -NEAR; }
            cuts += f && b; front += f; back += b;
        }
        const long cost = cuts * 6 + std::labs(front - back);
        if (cost < best_cost) { best_cost = cost; best = k; }
    }
    Node node;
    node.n = s.t[(size_t)list[best]].face; node.d = dot(node.n, s.t[(size_t)list[best]].p[0]);
    std::vector<int> front, back;
    for (size_t k = 0; k < list.size(); k++) {
        const Tri t = s.t[(size_t)list[k]];
        float e[3];
        bool f = false, b = false;
        for (int i = 0; i < 3; i++) { e[i] = dot(node.n, t.p[i]) - node.d; if (std::fabs(e[i]) <= NEAR) e[i] = 0; f |= e[i] > 0; b |= e[i] < 0; }
        if (k == best || (!f && !b)) { node.t.push_back(list[k]); continue; }
        if (!b) { front.push_back(list[k]); continue; }
        if (!f) { back.push_back(list[k]); continue; }
        for (int side = 0; side < 2; side++) {
            const float g = side ? -1.f : 1.f;
            V3 p[4], n[4];
            int m = 0;
            for (int i = 0; i < 3; i++) {
                const int j = (i + 1) % 3;
                if (e[i] * g >= 0) { p[m] = t.p[i]; n[m++] = t.n[i]; }
                if (e[i] * e[j] < 0) { const float q = e[i] / (e[i] - e[j]); p[m] = t.p[i] + (t.p[j] - t.p[i]) * q; n[m++] = t.n[i] + (t.n[j] - t.n[i]) * q; }
            }
            for (int i = 2; i < m; i++) {
                Tri q = t;
                q.p[0] = p[0]; q.p[1] = p[i - 1]; q.p[2] = p[i]; q.n[0] = n[0]; q.n[1] = n[i - 1]; q.n[2] = n[i];
                (side ? back : front).push_back((int)s.t.size());
                s.t.push_back(q);
            }
        }
    }
    const int me = (int)s.tree.size();
    s.tree.push_back(node);
    const int f = plant(s, front), b = plant(s, back);
    s.tree[(size_t)me].front = f; s.tree[(size_t)me].back = b;
    return me;
}

Solid make(int which) {
    Solid s;
    switch (which) {
    case SPEED_UP: add(s, star(4, 1.12f, .42f, .42f), Y, .45f); break;
    case GUN_FRENZY:
        add(s, slab_mesh(arrow(1.3f, 0, .16f), .5f, .09f), Y, .5f);
        for (float x : {-1.f, 1.f}) add(s, slab_mesh(arrow(.72f, x * .82f, -.42f), .42f, .07f), O, .5f);
        break;
    case PUMPED_UP: {
        std::vector<P2> p = {{0, -.80f}, {.16f, -.80f}};
        for (int i = 0; i <= 14; i++) { const float a = -.72f + (PI / 2 + .72f) * (float)i / 14; p.push_back({i == 14 ? 0 : .74f * std::cos(a), .28f + .74f * std::sin(a) * 1.03f}); }
        add(s, lathe(p, 28, true), MG, .42f);
        add(s, lathe({{0, -1.06f}, {.26f, -1.04f}, {.13f, -.84f}, {.13f, -.78f}, {0, -.78f}}, 12), 0xb01fa0, .5f);
        turn_all(s, 0, 0, .3f);
        break;
    }
    case AMMO_CACHE:
        for (const V3 at : {V3{-.44f, -.1f, .12f}, V3{.44f, .16f, -.12f}}) {
            add(s, lathe({{0, -.8f}, {.40f, -.8f}, {.40f, .12f}, {0, .12f}}, 12), RD, .45f, at);
            add(s, lathe({{0, -.94f}, {.44f, -.94f}, {.44f, -.74f}, {0, -.74f}}, 12), Y, .45f, at);
            std::vector<P2> p = {{0, .12f}, {.35f, .12f}};
            for (int i = 0; i <= 5; i++) p.push_back({i == 5 ? 0 : .35f * std::cos((float)i * PI / 10), .42f + .42f * std::sin((float)i * PI / 10)});
            add(s, lathe(p, 12), Y, .45f, at);
        }
        break;
    case SHIELD: {
        const std::vector<P2> o = {{0, 1.02f}, {.84f, .74f}, {.84f, -.12f}, {.52f, -.66f}, {0, -1.06f}, {-.52f, -.66f}, {-.84f, -.12f}, {-.84f, .74f}};
        const float c = .17f, l = .5f;
        add(s, slab_mesh(o, .36f, .11f), ST, .5f);
        add(s, slab_mesh(times(o, .76f), .46f, .05f), 0xdfe6ee, .6f);
        add(s, slab_mesh(times({{c, l}, {c, c}, {l, c}, {l, -c}, {c, -c}, {c, -l}, {-c, -l}, {-c, -c}, {-l, -c}, {-l, c}, {-c, c}, {-c, l}}, 1, .06f), .66f, .05f), BL, .5f);
        break;
    }
    case JET_PACK:
        for (float x : {-.46f, .46f}) {
            std::vector<P2> p = {{0, -.52f}, {.38f, -.52f}};
            for (int i = 0; i <= 5; i++) p.push_back({i == 5 ? 0 : .38f * std::cos((float)i * PI / 10), .5f + .38f * std::sin((float)i * PI / 10)});
            add(s, lathe(p, 12), Y, .45f, {x, .1f, 0});
            add(s, lathe({{0, -.16f}, {.42f, -.16f}, {.42f, .04f}, {0, .04f}}, 12), O, .45f, {x, .1f, 0});
            add(s, lathe({{0, -.9f}, {.36f, -.9f}, {.2f, -.52f}, {0, -.52f}}, 12), DK, .45f, {x, .1f, 0});
        }
        add(s, box(.4f, .5f, .3f), ST, .5f, {0, .12f, 0});
        break;
    case ROCKET_BOOTS:
        add(s, slab_mesh({{-.42f, .62f}, {.26f, .62f}, {.26f, .12f}, {.92f, -.18f}, {.92f, -.42f}, {-.52f, -.42f}, {-.52f, -.1f}, {-.42f, .1f}}, .74f, .12f), BL, .48f);
        add(s, box(.86f, .3f, .86f), WH, .6f, {-.08f, .7f, 0});
        add(s, box(1.58f, .2f, .86f), DK, .5f, {.2f, -.5f, 0});
        add(s, lathe({{0, -1.02f}, {.36f, -1.02f}, {.22f, -.62f}, {0, -.62f}}, 12), O, .45f, {.1f, 0, 0});
        break;
    case BIG_SLAP: {
        add(s, slab_mesh(star_points(8, 1.12f, .80f, PI / 8), .2f, .05f), Y, .55f, {0, 0, -.26f});
        std::vector<P2> p = {{0, -.175f}};
        for (int i = 1; i < 5; i++) p.push_back({.155f * std::cos((float)(i - 4) * PI / 8), -.02f + .155f * std::sin((float)(i - 4) * PI / 8)});
        for (int i = 0; i < 4; i++) p.push_back({.155f * std::cos((float)i * PI / 8), .36f + .155f * std::sin((float)i * PI / 8)});
        p.push_back({0, .515f});
        const Mesh finger = lathe(p, 10);
        static const float F[4][4] = {{-.40f, .12f, .88f, .10f}, {-.13f, .24f, 1, .03f}, {.15f, .22f, .97f, -.04f}, {.41f, .08f, .82f, -.12f}};
        for (const auto& f : F) add(s, finger, WH, .62f, {f[0], f[1], .12f}, {0, 0, f[3]}, f[2] * 1.1f);
        add(s, finger, WH, .62f, {-.50f, -.32f, .18f}, {0, 0, 1}, 1.1f);
        add(s, slab_mesh({{-.48f, .2f}, {.52f, .2f}, {.54f, -.3f}, {.34f, -.6f}, {-.32f, -.6f}, {-.52f, -.3f}}, .46f, .12f), WH, .62f, {0, 0, .12f});
        add(s, box(.72f, .24f, .5f), BL, .5f, {0, -.74f, .12f});
        break;
    }
    case BASE_REPAIR: {
        std::vector<P2> j;
        arc(j, 0, 0, .46f, PI / 2 + .62f, PI / 2 - .62f + 2 * PI, 14);
        j.push_back({.2f, .02f}); j.push_back({0, -.1f}); j.push_back({-.2f, .02f});
        add(s, slab_mesh(j, .36f, .07f), ST, .5f, {0, .72f, 0});
        add(s, slab_mesh(j, .36f, .07f), ST, .5f, {0, -.72f, 0}, {0, 0, PI});
        add(s, slab_mesh({{-.2f, .5f}, {.2f, .5f}, {.2f, -.5f}, {-.2f, -.5f}}, .28f, .06f), BL, .5f);
        add(s, lathe({{0, -.17f}, {.29f, -.17f}, {.29f, .17f}, {0, .17f}}, 10), RD, .45f);
        turn_all(s, 0, 0, -.7f);
        break;
    }
    case TELEPORTER:
        add(s, lathe({{0, -.62f}, {.34f, -.62f}, {.44f, 0}, {.34f, .62f}, {0, .62f}}, 10), 0x5fe45a, .55f);
        for (float k : {-1.f, 1.f}) {
            add(s, lathe({{0, -.13f}, {.86f, -.13f}, {.92f, 0}, {.86f, .13f}, {0, .13f}}, 16), PU, .45f, {0, k * .7f, 0});
            add(s, lathe({{0, -.12f}, {.5f, -.12f}, {.44f, .12f}, {0, .12f}}, 16), MG, .5f, {0, k * .93f, 0}, {k < 0 ? PI : 0, 0, 0});
        }
        break;
    case SUPER_VISION:
        for (float x : {-.44f, .44f}) {
            add(s, lathe({{0, -.72f}, {.24f, -.72f}, {.24f, -.1f}, {.38f, .1f}, {.38f, .7f}, {0, .7f}}, 12), BL, .45f, {x, 0, 0});
            add(s, lathe({{0, .66f}, {.45f, .66f}, {.45f, .88f}, {.34f, .88f}, {.34f, .80f}, {0, .80f}}, 12), Y, .45f, {x, 0, 0});
            add(s, lathe({{0, -.84f}, {.31f, -.84f}, {.31f, -.66f}, {0, -.66f}}, 12), Y, .45f, {x, 0, 0});
            add(s, lathe({{0, 0}, {.33f, 0}, {.33f, .02f}, {0, .02f}}, 12), 0x9fe2ff, .8f, {x, .81f, 0}, {0, 0, 0}, 1, false);
        }
        add(s, box(.5f, .34f, .3f), ST, .5f);
        turn_all(s, 1.05f, 0, 0);
        turn_all(s, 0, -.5f, 0);
        break;
    case RANDOM: {
        std::vector<P2> q;
        arc(q, 0, .38f, .62f, PI, -PI / 2 + .38f, 18);
        for (P2 p : {P2{.19f, -.42f}, P2{-.19f, -.42f}, P2{-.19f, .38f - .25f - .06f}, P2{0, .38f - .25f}}) q.push_back(p);
        std::vector<P2> r;
        arc(r, 0, .38f, .25f, -PI / 2, PI, 14);
        q.insert(q.end(), r.begin() + 1, r.end());
        add(s, slab_mesh(q, .42f, .07f), GR, .46f);
        add(s, slab_mesh({{-.21f, -.62f}, {.21f, -.62f}, {.21f, -1.02f}, {-.21f, -1.02f}}, .42f, .07f), GR, .46f);
        break;
    }
    case HEART: {
        std::vector<P2> q;
        const float a = std::acos(.40f / .46f);
        arc(q, -.40f, .36f, .46f, PI * 1.22f, a, 12);
        arc(q, .40f, .36f, .46f, PI - a, -PI * .22f, 12);
        q.erase(q.begin() + 12); // where they meet
        q.push_back({0, -.98f});
        add(s, slab_mesh(q, .56f, .09f), 0xe23a30, .48f);
        break;
    }
    case AMMO:
        add(s, box(1.5f, .95f, 1.05f), 0x4f8a3a, .5f, {0, -.3f, 0});
        add(s, box(1.6f, .26f, 1.15f), 0x3a6a2c, .5f, {0, .14f, 0});
        for (float x : {-.48f, 0.f, .48f}) {
            std::vector<P2> p = {{0, .2f}, {.2f, .2f}};
            for (int i = 0; i <= 5; i++) p.push_back({i == 5 ? 0 : .2f * std::cos((float)i * PI / 10), .62f + .34f * std::sin((float)i * PI / 10)});
            add(s, lathe(p, 10), Y, .48f, {x, 0, 0});
        }
        add(s, slab_mesh(arrow(.52f, 0, 0), .08f, .02f), WH, .6f, {0, -.36f, .54f});
        break;
    case ROUND:
        add(s, lathe(half_ring(.8f, 8), 16), ST, .45f);
        add(s, lathe({{0, -.16f}, {.83f, -.16f}, {.83f, .16f}, {0, .16f}}, 20), RD, .48f);
        break;
    case BANANA_SKIN:
        for (int i = 0; i < 4; i++) {
            const V3 r = {0, (float)i * PI / 2 + .4f, 0};
            add(s, slab_mesh({{0, .5f}, {.2f, .36f}, {.42f, -.06f}, {.72f, -.4f}, {1.08f, -.5f}, {1.02f, -.68f}, {.62f, -.7f}, {.24f, -.42f}, {0, .04f}}, .44f, .1f), Y, .45f, {0, 0, 0}, r);
            add(s, slab_mesh({{.3f, -.3f}, {.64f, -.6f}, {1, -.62f}, {.98f, -.72f}, {.6f, -.77f}, {.22f, -.46f}}, .26f, .02f), 0xfff0b4, .6f, {0, 0, 0}, r, 1, false);
        }
        add(s, lathe({{0, .3f}, {.24f, .3f}, {.13f, .78f}, {.13f, .98f}, {0, .98f}}, 8), Y, .45f);
        add(s, lathe({{0, .94f}, {.15f, .94f}, {.15f, 1.06f}, {0, 1.06f}}, 8), 0x5a3a14, .5f);
        break;
    case DROPPINGS: {
        const unsigned c = 0x9c7a24;
        const Mesh roll = lathe(half_ring(1, 8), 20, true);
        auto coil = [&](float wide, float high, V3 at, float lean) {
            Mesh m = roll;
            for (V3& p : m.p) p = {p.x * wide, p.y * high, p.z * wide};
            for (V3& n : m.n) n = unit({n.x / wide, n.y / high, n.z / wide});
            add(s, m, c, .45f, at, {0, 0, lean});
        };
        coil(.98f, .36f, {0, -.6f, 0}, 0);
        coil(.72f, .32f, {.04f, -.16f, 0}, .1f);
        coil(.46f, .28f, {.02f, .22f, 0}, -.12f);
        add(s, lathe({{0, -.1f}, {.27f, -.06f}, {.24f, .16f}, {.12f, .44f}, {0, .62f}}, 14, true), c, .45f, {.08f, .4f, 0}, {0, 0, -.35f});
        break;
    }
    case NEWSPAPERS: { // open sheets, one on the other
        static const float TURNS[5] = {.1f, -.22f, .3f, -.08f, .2f};
        for (int i = 0; i < 5; i++) {
            const V3 at = {i % 2 ? .06f : -.05f, -.72f + .3f * (float)i, 0}, r = {0, TURNS[i], 0};
            add(s, slab_mesh({{-.84f, 0}, {-.42f, .17f}, {0, .04f}, {.42f, .17f}, {.84f, 0}, {.84f, .19f}, {.42f, .36f}, {0, .23f}, {-.42f, .36f}, {-.84f, .19f}}, 1.24f, .02f), i % 2 ? 0xdfe6e2 : WH, .6f, at, r);
        }
        const Mat top = turn(0, TURNS[4], 0);
        for (int half = 0; half < 4; half++) for (int i = 0; i < 4; i++) { // the print: four columns, each on its slope
            const float x = -.63f + .42f * (float)half, y = .275f + (half == 1 || half == 2 ? .025f : 0);
            const float slope = std::atan2(half == 1 || half == 2 ? .13f : .17f, .42f) * (half % 2 ? -1.f : 1.f);
            add(s, box(.3f, .03f, i ? .07f : .16f), i ? 0x9aa4a4 : DK, .8f, V3{-.05f, .48f, 0} + by(top, {x, y, -.4f + .27f * (float)i}), {0, TURNS[4], slope}, 1, false);
        }
        break;
    }
    case CAN: // trodden on in the middle, its open end to the front
        add(s, lathe({{0, -.98f}, {.44f, -.98f}, {.54f, -.86f}, {.54f, -.3f}, {.42f, -.06f}, {0, -.06f}}, 16), Y, .45f);
        add(s, lathe({{0, -.08f}, {.42f, -.08f}, {.50f, .16f}, {0, .16f}}, 16), WH, .6f);
        add(s, lathe({{0, .14f}, {.50f, .14f}, {.56f, .3f}, {.56f, .78f}, {0, .78f}}, 16), Y, .45f);
        add(s, lathe({{0, .76f}, {.6f, .76f}, {.6f, .9f}, {.48f, .96f}, {0, .96f}}, 16), ST, .5f);
        add(s, slab_mesh({{-.18f, .3f}, {.18f, .3f}, {.09f, .06f}, {.09f, -.06f}, {.18f, -.3f}, {-.18f, -.3f}, {-.09f, -.06f}, {-.09f, .06f}}, .04f, .01f), DK, .8f, {0, .97f, 0}, {PI / 2, 0, 0}, 1, false);
        turn_all(s, 1.05f, 0, 0);
        turn_all(s, 0, -.7f, 0);
        break;
    case STAR: add(s, star(5, .42f, .19f, .15f), 0xffcc1c, .5f); break;
    case SPIKE: add(s, star(2, 1, .34f, .26f), 0xeefcff, .62f); break;
    case BOLT: add(s, slab_mesh(times({{.12f, .5f}, {-.24f, -.02f}, {-.03f, -.02f}, {-.12f, -.5f}, {.24f, .06f}, {.03f, .06f}}, 1.6f), .22f, .05f), 0xa8e4ff, .62f); break;
    case ROCKET: // its nose up
        add(s, lathe({{0, -.6f}, {.32f, -.6f}, {.32f, .3f}, {0, .3f}}, 14), RD, .45f);
        add(s, lathe({{0, .3f}, {.32f, .3f}, {.24f, .62f}, {0, .92f}}, 14), WH, .55f);
        add(s, lathe({{0, -.12f}, {.345f, -.12f}, {.345f, .04f}, {0, .04f}}, 14), WH, .55f);
        for (int i = 0; i < 4; i++) add(s, slab_mesh({{.26f, -.2f}, {.66f, -.62f}, {.66f, -.86f}, {.26f, -.66f}}, .12f, .03f), Y, .5f, {0, 0, 0}, {0, (float)i * PI / 2, 0});
        break;
    case GRENADE:
        add(s, lathe({{0, -.72f}, {.42f, -.72f}, {.74f, -.02f}, {0, -.02f}}, 8), GR, .45f);
        add(s, lathe({{0, -.02f}, {.74f, -.02f}, {.36f, .6f}, {0, .6f}}, 8), O, .45f);
        add(s, lathe({{0, .6f}, {.2f, .6f}, {.2f, .86f}, {0, .86f}}, 8), ST, .5f);
        break;
    case BULLET: add(s, lathe({{0, -.6f}, {.24f, -.6f}, {.24f, .1f}, {.16f, .42f}, {0, .6f}}, 10), Y, .5f); break;
    case SPIKED_BULLET: {
        std::vector<P2> ball;
        for (int i = 0; i <= 8; i++) { const float a = -PI / 2 + PI * (float)i / 8; ball.push_back({i % 8 ? .56f * std::cos(a) : 0, .56f * std::sin(a)}); }
        add(s, lathe(ball, 14, true), ST, .5f);
        for (const V3 turned : {V3{0, 0, 0}, V3{PI, 0, 0}, V3{PI / 2, 0, 0}, V3{-PI / 2, 0, 0}, V3{0, 0, PI / 2}, V3{0, 0, -PI / 2}})
            add(s, lathe({{0, .42f}, {.22f, .42f}, {0, 1}}, 8), ST, .5f, {0, 0, 0}, turned);
        break;
    }
    default: break;
    }
    std::vector<int> all;
    for (int i = 0; i < (int)s.t.size(); i++) all.push_back(i);
    plant(s, all);
    return s;
}

} // namespace

Solid slab(const std::vector<P2>& outline, float depth, float bevel) { Solid s; add(s, slab_mesh(outline, depth, bevel), WH, 1); return s; }

void Solid::order(V3 eye, std::vector<int>& out) const {
    static std::vector<std::pair<int, bool>> todo;
    todo.clear();
    todo.push_back({tree.empty() ? -1 : 0, false});
    while (!todo.empty()) {
        const auto [n, open] = todo.back();
        todo.pop_back();
        if (n < 0) continue;
        const Node& k = tree[(size_t)n];
        if (open) { out.insert(out.end(), k.t.begin(), k.t.end()); continue; }
        const bool front = dot(k.n, eye) > k.d;
        todo.push_back({front ? k.front : k.back, false}); // last in, first out: the far side comes first
        todo.push_back({n, true});
        todo.push_back({front ? k.back : k.front, false});
    }
}

const Solid& power_up(int which) {
    static Solid made[POWERS];
    static bool done[POWERS];
    if (!done[which]) { made[which] = make(which); done[which] = true; }
    return made[which];
}

} // namespace hd
