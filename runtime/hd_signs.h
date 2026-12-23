// hd_signs.h - trial of the HD look (TB_HD): what a picture of the game shows besides stone, wood or grass: faces, numbers,
// targets, arrows. Its flat colours are read from the picture the game has loaded and
// redrawn as shapes with smooth sides. hd_signs.inc tells which pictures and where in them. Included by hd_land.cpp alone.
#pragma once
#include "hd_paint.h"
#include <array>

namespace hdp {

// how: 'e' all of it, 'b' without what surrounds it, 'g' without the plain grounds, 'w' white paint
struct SignSpec { u64 hash; char how; u8 u0, v0, u1, v1; };
struct SignPart { std::vector<std::array<V2, 3>> faces; Rgb c; };
struct Sign { std::vector<SignPart> parts; };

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
inline Poly wider(const Poly& p, float by) { // each side moved outwards; the polygon runs so that its inside is on the left
    Poly o;
    for (size_t i = 0; i < p.size(); i++) {
        const V2 a = p[(i + p.size() - 1) % p.size()], b = p[i], c = p[(i + 1) % p.size()];
        const float l = std::max(1e-5f, std::hypot(b.x - a.x, b.z - a.z)), m = std::max(1e-5f, std::hypot(c.x - b.x, c.z - b.z));
        const V2 n = {(b.z - a.z) / l, -(b.x - a.x) / l}, k = {(c.z - b.z) / m, -(c.x - b.x) / m};
        const float d = by / std::max(0.4f, 1 + n.x * k.x + n.z * k.z);
        o.push_back({b.x + (n.x + k.x) * d, b.z + (n.z + k.z) * d});
    }
    return o;
}
// The outline of the marked pixels, holes left out: straight sides as they are, the rest without the pixels' steps.
inline Poly outline(const bool (&on)[66][66], float most) { // `on` has a free row on every side
    int u = 0, v = 0;
    for (int i = 0; i < 66 * 66; i++) if (on[i / 66][i % 66]) { v = i / 66; u = i % 66; break; }
    Poly line; // the middles of the pixels' sides, with the inside on the left
    static const int DU[] = {1, 0, -1, 0}, DV[] = {0, 1, 0, -1};
    int x = u, z = v, d = 0;
    auto at = [&](int k, int side) { // the pixel ahead of that corner, on its left (inside) or right
        static const int U[2][4] = {{0, -1, -1, 0}, {0, 0, -1, -1}}, V[2][4] = {{0, 0, -1, -1}, {-1, 0, 0, -1}};
        return on[z + V[side][k]][x + U[side][k]];
    };
    do {
        line.push_back({x + DU[d] * 0.5f, z + DV[d] * 0.5f});
        x += DU[d]; z += DV[d];
        if (at(d, 1)) d = (d + 3) % 4; else if (!at(d, 0)) d = (d + 1) % 4;
    } while ((x != u || z != v || d != 0) && line.size() < 9000);
    if (line.size() < 8) return {};
    std::vector<char> keep(line.size() + 1, 0);
    line.push_back(line[0]);
    size_t far = 0;
    for (size_t i = 0; i < line.size(); i++) if (std::hypot(line[i].x - line[0].x, line[i].z - line[0].z) > std::hypot(line[far].x - line[0].x, line[far].z - line[0].z)) far = i;
    keep[0] = keep[far] = keep[line.size() - 1] = 1;
    auto split = [&](auto& self, size_t a, size_t b) -> void {
        size_t m = a;
        float d = most;
        const float l = std::max(1e-5f, std::hypot(line[b].x - line[a].x, line[b].z - line[a].z));
        for (size_t i = a + 1; i < b; i++) { const float e = std::fabs(turn_of(line[a], line[b], line[i])) / l; if (e > d) { d = e; m = i; } }
        if (m != a) { keep[m] = 1; self(self, a, m); self(self, m, b); }
    };
    split(split, 0, far); split(split, far, line.size() - 1);
    Poly p;
    for (size_t i = 0; i + 1 < line.size(); i++) if (keep[i]) p.push_back(line[i]);
    for (int round = 0; round < 2; round++) { // corners that turn little belong to a round side
        Poly o;
        for (size_t i = 0; i < p.size(); i++) {
            const V2 a = p[(i + p.size() - 1) % p.size()], b = p[i], c = p[(i + 1) % p.size()];
            const float l = std::hypot(b.x - a.x, b.z - a.z), m = std::hypot(c.x - b.x, c.z - b.z), t = std::fabs(std::atan2(turn_of(a, b, c), (b.x - a.x) * (c.x - b.x) + (b.z - a.z) * (c.z - b.z)));
            if (t < 0.12f || t > 1.1f || std::max(l, m) > 22) { o.push_back(b); continue; }
            o.push_back({b.x + (a.x - b.x) * 0.25f, b.z + (a.z - b.z) * 0.25f}); o.push_back({b.x + (c.x - b.x) * 0.25f, b.z + (c.z - b.z) * 0.25f});
        }
        p.swap(o);
    }
    return p;
}
inline void read_sign(const u8 (&t)[64][64], const Rgb (&pal)[16], const SignSpec& spec, Sign& to) {
    auto apart = [](Rgb a, Rgb b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b); };
    static thread_local bool on[66][66];
    auto shape = [&](float most, float grow) {
        Poly p = outline(on, most);
        for (V2& q : p) q = {(q.x - 1) / 64, (q.z - 1) / 64};
        return grow > 0 && p.size() > 2 ? wider(p, grow) : p;
    };
    static thread_local int part[64][64];
    int size[4097], parts = 0;
    auto number = [&](auto same) { // the pieces in the picture's window that are of one colour
        for (auto& row : part) for (int& n : row) n = -1;
        parts = 0;
        for (int v0 = spec.v0; v0 < spec.v1; v0++) for (int u0 = spec.u0; u0 < spec.u1; u0++) {
            if (part[v0][u0] >= 0 || !same(u0, v0, u0, v0)) continue;
            std::vector<std::pair<int, int>> q = {{u0, v0}};
            part[v0][u0] = parts;
            for (size_t i = 0; i < q.size(); i++) for (int k = 0; k < 4; k++) {
                const int u = q[i].first + (k == 0) - (k == 1), v = q[i].second + (k == 2) - (k == 3);
                if (u < spec.u0 || v < spec.v0 || u >= spec.u1 || v >= spec.v1 || part[v][u] >= 0 || !same(u0, v0, u, v)) continue;
                part[v][u] = parts;
                q.push_back({u, v});
            }
            size[parts++] = (int)q.size();
        }
    };
    auto mark = [&](int n) { std::memset(on, 0, sizeof on); for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) on[v + 1][u + 1] = part[v][u] == n; };
    // colours that are nearly one, then without the picture's grain
    int uses[16] = {}, order[16], of[16];
    for (int v = spec.v0; v < spec.v1; v++) for (int u = spec.u0; u < spec.u1; u++) uses[t[v][u]]++;
    for (int i = 0; i < 16; i++) order[i] = i;
    std::sort(order, order + 16, [&](int a, int b) { return uses[a] > uses[b]; });
    std::vector<Rgb> flat;
    for (int i : order) {
        of[i] = -1;
        for (size_t k = 0; k < flat.size(); k++) if (apart(flat[k], pal[i]) < 84 && (of[i] < 0 || apart(flat[k], pal[i]) < apart(flat[(size_t)of[i]], pal[i]))) of[i] = (int)k;
        if (of[i] < 0) { of[i] = (int)flat.size(); flat.push_back(pal[i]); }
    }
    static thread_local int c[64][64], d[64][64];
    for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) c[v][u] = of[t[v][u]];
    for (int round = 0; round < 2; round++) {
        std::memcpy(d, c, sizeof d);
        for (int v = spec.v0; v < spec.v1; v++) for (int u = spec.u0; u < spec.u1; u++) {
            int n[16] = {}, best = d[v][u];
            for (int k = 0; k < 9; k++) { const int a = u + k % 3 - 1, b = v + k / 3 - 1; if (a >= spec.u0 && b >= spec.v0 && a < spec.u1 && b < spec.v1) n[d[b][a]] += k == 4 ? 2 : 1; }
            for (size_t k = 0; k < flat.size(); k++) if (n[k] > n[best]) best = (int)k;
            if (n[d[v][u]] <= 2) c[v][u] = best;
        }
    }
    auto same = [&](int a, int b, int u, int v) { return c[b][a] == c[v][u]; };
    for (int round = 0; round < 3; round++) { // crumbs go to what lies around them
        number(same);
        std::vector<std::array<int, 16>> near((size_t)parts);
        for (auto& n : near) n.fill(0);
        for (int v = spec.v0; v < spec.v1; v++) for (int u = spec.u0; u < spec.u1; u++) for (int k = 0; k < 4; k++) {
            const int a = u + (k == 0) - (k == 1), b = v + (k == 2) - (k == 3);
            if (a >= spec.u0 && b >= spec.v0 && a < spec.u1 && b < spec.v1 && part[b][a] != part[v][u]) near[(size_t)part[v][u]][(size_t)c[b][a]]++;
        }
        for (int v = spec.v0; v < spec.v1; v++) for (int u = spec.u0; u < spec.u1; u++) { const int n = part[v][u]; if (size[n] < 9) c[v][u] = (int)(std::max_element(near[(size_t)n].begin(), near[(size_t)n].end()) - near[(size_t)n].begin()); }
    }
    number(same);
    std::vector<int> first((size_t)parts, -1), all((size_t)parts), edge((size_t)parts, 0);
    for (int v = spec.v0; v < spec.v1; v++) for (int u = spec.u0; u < spec.u1; u++) {
        if (first[(size_t)part[v][u]] < 0) first[(size_t)part[v][u]] = c[v][u];
        edge[(size_t)part[v][u]] += u == spec.u0 || v == spec.v0 || u == spec.u1 - 1 || v == spec.v1 - 1;
    }
    for (int i = 0; i < parts; i++) all[(size_t)i] = i;
    const int around = parts ? (int)(std::max_element(edge.begin(), edge.end()) - edge.begin()) : -1;
    struct One { int n; float area; Poly p; };
    std::vector<One> found;
    for (int n : all) {
        const Rgb k = flat[(size_t)first[(size_t)n]];
        if (spec.how == 'w' && std::min({k.r, k.g, k.b}) < 200) continue;
        if (spec.how == 'b' && first[(size_t)n] == first[(size_t)around]) continue;
        if (spec.how == 'g') {
            bool plain = apart(k, {176, 176, 176}) < 60 || apart(k, {128, 120, 96}) < 60;
            for (int q = 0; q < 4; q++) plain |= apart(k, pal[t[q & 2 ? 63 : 0][q & 1 ? 63 : 0]]) < 50 && !(k.r > 200 && k.g > 180 && k.b < 80);
            if (plain) continue;
        }
        mark(n);
        One o{n, 0, shape(0.72f, 0.006f)};
        for (size_t i = 0; i < o.p.size(); i++) o.area += (o.p[i].x * o.p[(i + 1) % o.p.size()].z - o.p[(i + 1) % o.p.size()].x * o.p[i].z) / 2;
        if (o.p.size() > 2) found.push_back(std::move(o));
    }
    std::stable_sort(found.begin(), found.end(), [](const One& a, const One& b) { return std::fabs(a.area) > std::fabs(b.area); });
    if (spec.how == 'w') for (const One& o : found) to.parts.push_back({faces_of(wider(o.p, 0.022f)), {74, 68, 58}});
    for (const One& o : found) to.parts.push_back({faces_of(o.p), flat[(size_t)first[(size_t)o.n]]});
}

} // namespace hdp
