// hd_props.h - trial of the HD look (TB_HD): the things that lie on the ground or make it up, each drawn as what it is:
// leaves, fitted stones, flowers, papers, bones. No two alike: size, turn and tone come from where they lie.
// Only straight sides and arcs of circles. Included by hd_land.cpp alone.
#pragma once
#include "hd_paint.h"

namespace hdp {

const V2 SUNWARD = {-0.8f, -0.6f}; // where the light on borders comes from

inline V2 way(float a) { return {std::cos(a), std::sin(a)}; }
inline Rgb deep(Rgb c, float k) { const float g = (c.r + c.g + c.b) / 3; c = {std::clamp(g + (c.r - g) * 1.3f, 0.f, 255.f), std::clamp(g + (c.g - g) * 1.3f, 0.f, 255.f), std::clamp(g + (c.b - g) * 1.3f, 0.f, 255.f)}; return mul(c, k); }
inline Rgb pale(Rgb c, float t) { return mix(c, {255, 255, 255}, t); }

// The plane parted between points, some of which weigh more: what is nearest to m, its corners rounded, a gap left around.
// more(poly) may cut it further. Empty when too little is left.
template <class F> Poly fitted(V2 m, float weight, const std::vector<std::pair<V2, float>>& others, float reach, float gap, float round, F more) {
    Poly q = {{m.x - reach, m.z - reach}, {m.x + reach, m.z - reach}, {m.x + reach, m.z + reach}, {m.x - reach, m.z + reach}};
    const float in = gap + round;
    for (const auto& [o, w] : others) {
        const float dx = o.x - m.x, dz = o.z - m.z, d = std::hypot(dx, dz);
        if (d < 1e-4f || d > 2.5f * reach) continue;
        const float at = std::max(0.2f * d, (d * d + weight - w) / (2 * d)) - in;
        const V2 a = {m.x + dx / d * at, m.z + dz / d * at};
        cut_half(q, a, {a.x - dz / d, a.z + dx / d});
        if (q.size() < 3) return {};
    }
    more(q, in);
    // corners that all but meet are one
    Poly k;
    for (const V2& v : q) if (k.empty() || std::hypot(v.x - k.back().x, v.z - k.back().z) > 0.012f) k.push_back(v);
    while (k.size() > 1 && std::hypot(k[0].x - k.back().x, k[0].z - k.back().z) <= 0.012f) k.pop_back();
    if (k.size() < 3) return {};
    Poly o; // every corner an arc of a circle
    for (size_t i = 0; i < k.size(); i++) {
        const V2 a = k[(i + k.size() - 1) % k.size()], b = k[i], c = k[(i + 1) % k.size()];
        const float a0 = std::atan2(-(b.x - a.x), b.z - a.z);
        float turn = std::atan2(-(c.x - b.x), c.z - b.z) - a0;
        if (turn < 0) turn += 6.2831853f;
        const int n = std::max(1, (int)(turn / 0.5f));
        for (int s = 0; s <= n; s++) { const V2 w = way(a0 + turn * s / n); o.push_back({b.x + w.x * round, b.z + w.z * round}); }
    }
    return o;
}
inline Poly boulder(V2 m, float r, float turn, u32 luck) { // a stone on its own: five to seven sides, round corners
    const int n = 5 + luck % 3;
    std::vector<std::pair<V2, float>> sides;
    for (int i = 0; i < n; i++) {
        const V2 w = way(turn + 6.2831853f * (i + 0.12f * ((luck >> (i * 3) & 7) / 3.5f - 1)) / n);
        const float d = 2 * r * (0.84f + 0.16f * (luck >> (i * 2 + 3) & 3) / 3.f);
        sides.push_back({{m.x + w.x * d, m.z + w.z * d}, 0});
    }
    return fitted(m, 0, sides, r * 1.6f, 0, r * 0.55f, [](Poly&, float) {});
}

// a stone from above: a dark line, the side in the light bright and the other dark, and a soft dome
inline void stone(Painter& p, const Poly& o, V2 by, Rgb body, float shade, float line = 0.03f) {
    V2 m = {0, 0};
    for (const V2& q : o) { m.x += q.x / o.size(); m.z += q.z / o.size(); }
    float r = 0;
    for (const V2& q : o) r += std::hypot(q.x - m.x, q.z - m.z) / o.size();
    if (r < 0.02f) return;
    auto at = [&](size_t i, float k) { const V2& q = o[i % o.size()]; return V2{m.x + (q.x - m.x) * k - by.x, m.z + (q.z - m.z) * k - by.z}; };
    const Rgb dark = deep(body, 0.42f * shade), light = mul(pale(body, 0.62f), shade), low = deep(body, 0.74f * shade), mid = mul(body, shade), top = mul(pale(body, 0.26f), shade);
    Poly whole;
    for (size_t i = 0; i < o.size(); i++) whole.push_back(at(i, 1 + line / r));
    p.flat(whole, dark);
    const float k1 = 1.f, k2 = std::max(0.45f, 1 - 0.055f / r), k3 = std::max(0.3f, 1 - 0.12f / r);
    auto lit = [&](size_t i) { const V2& q = o[i % o.size()]; const float d = std::hypot(q.x - m.x, q.z - m.z); return ((q.x - m.x) * SUNWARD.x + (q.z - m.z) * SUNWARD.z) / std::max(d, 1e-4f); };
    auto edge = [&](size_t i) { const float l = lit(i); return l > 0 ? mix(mid, light, smooth(0.f, 0.75f, l)) : mix(mid, low, smooth(0.f, 0.8f, -l)); };
    const V2 h = {m.x + SUNWARD.x * r * 0.22f - by.x, m.z + SUNWARD.z * r * 0.22f - by.z};
    for (size_t i = 0; i < o.size(); i++) {
        const V2 a = at(i, k1), b = at(i + 1, k1), c = at(i + 1, k2), d = at(i, k2), e = at(i + 1, k3), f = at(i, k3);
        const Rgb ca = edge(i), cb = edge(i + 1);
        p.add({a, b, c, d}, [&](V2 q) { return std::hypot(q.x - a.x, q.z - a.z) + std::hypot(q.x - d.x, q.z - d.z) < std::hypot(q.x - b.x, q.z - b.z) + std::hypot(q.x - c.x, q.z - c.z) ? ca : cb; });
        auto fade = [&](V2 q, V2 a0, V2 b0, V2 in, Rgb c0, Rgb c1, Rgb c2) { // across a triangle, by its corners
            const float det = (b0.x - a0.x) * (in.z - a0.z) - (b0.z - a0.z) * (in.x - a0.x);
            if (std::fabs(det) < 1e-9f) return c0;
            const float u = ((q.x - a0.x) * (in.z - a0.z) - (q.z - a0.z) * (in.x - a0.x)) / det, v = ((b0.x - a0.x) * (q.z - a0.z) - (b0.z - a0.z) * (q.x - a0.x)) / det;
            return mix(mix(c0, c1, std::clamp(u, 0.f, 1.f)), c2, std::clamp(v, 0.f, 1.f));
        };
        const Rgb sa = mix(ca, mid, 0.55f), sb = mix(cb, mid, 0.55f);
        p.add({d, c, e}, [&](V2 q) { return fade(q, d, c, e, ca, cb, sb); });
        p.add({d, e, f}, [&](V2 q) { return fade(q, d, e, f, ca, sb, sa); });
        p.add({f, e, h}, [&](V2 q) { return fade(q, f, e, h, sa, sb, top); });
    }
}

// a leaf: two arcs of a circle from its stalk to its tip, one half in the light, a pale rib between them
inline void leaf_at(Painter& p, V2 a, float turn, float len, float wide, Rgb body, float shade) {
    const V2 d = way(turn), n = {-d.z, d.x};
    const int M = 8;
    auto arc = [&](float l, float w, float t) { // the height over the chord of an arc that rises w over l
        const float r = (l * l / 4 + w * w) / (2 * w), x = (t - 0.5f) * l;
        return std::sqrt(std::max(0.f, r * r - x * x)) - (r - w);
    };
    auto at = [&](float x, float y) { return V2{a.x + d.x * x + n.x * y, a.z + d.z * x + n.z * y}; };
    auto outline = [&](float more) {
        Poly q;
        const float l = len + 2.6f * more, w = wide + more;
        for (int i = 0; i <= M; i++) q.push_back(at(l * i / M - 1.3f * more, -arc(l, w, (float)i / M)));
        for (int i = M - 1; i > 0; i--) q.push_back(at(l * i / M - 1.3f * more, arc(l, w, (float)i / M)));
        return q;
    };
    p.flat(outline(0.024f), deep(body, 0.36f * shade));
    const float sun = n.x * SUNWARD.x + n.z * SUNWARD.z; // which half looks at the light
    for (int half = -1; half < 2; half += 2) {
        const float l = half * sun;
        const Rgb edge = mul(l > 0 ? pale(body, 0.16f + 0.36f * l) : deep(body, 0.86f + 0.16f * l), shade), rib = mul(l > 0 ? body : deep(body, 0.70f + 0.1f * l), shade);
        for (int i = 0; i < M; i++) {
            const float t0 = (float)i / M, t1 = (float)(i + 1) / M;
            Poly q = {at(len * t0, 0), at(len * t1, 0), at(len * t1, half * arc(len, wide, t1)), at(len * t0, half * arc(len, wide, t0))};
            if (half < 0) std::reverse(q.begin(), q.end());
            p.add(q, [&](V2 v) { return mix(rib, edge, std::clamp(std::fabs((v.x - a.x) * n.x + (v.z - a.z) * n.z) / wide, 0.f, 1.f)); });
        }
    }
    p.flat({at(len * 0.06f, -0.016f), at(len * 0.86f, 0), at(len * 0.06f, 0.016f)}, mul(pale(body, 0.6f), shade));
}

inline void round_spot(Painter& p, V2 c, float r, Rgb in, Rgb out, V2 lit = {0, 0}) {
    const int M = r > 0.3f ? 40 : r > 0.12f ? 24 : 14;
    const V2 h = {c.x + lit.x, c.z + lit.z};
    for (int i = 0; i < M; i++) {
        const V2 a = way(6.2831853f * i / M), b = way(6.2831853f * (i + 1) / M);
        p.add({h, {c.x + r * a.x, c.z + r * a.z}, {c.x + r * b.x, c.z + r * b.z}}, [&](V2 q) { return mix(in, out, std::min(1.f, std::hypot(q.x - h.x, q.z - h.z) / (r * 0.98f))); });
    }
}
inline void ring(Painter& p, V2 c, float r, float w, Rgb k, float from = 0, float to = 6.2831853f) {
    const int M = std::max(4, (int)((to - from) * (r > 0.3f ? 7 : 5)));
    for (int i = 0; i < M; i++) {
        const V2 a = way(from + (to - from) * i / M), b = way(from + (to - from) * (i + 1) / M);
        p.flat({{c.x + (r - w) * a.x, c.z + (r - w) * a.z}, {c.x + (r + w) * a.x, c.z + (r + w) * a.z}, {c.x + (r + w) * b.x, c.z + (r + w) * b.z}, {c.x + (r - w) * b.x, c.z + (r - w) * b.z}}, k);
    }
}
inline void blossom(Painter& p, V2 m, float r, float turn, int petals, Rgb petal, Rgb heart) { // petals as short leaves around a heart
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < petals; i++) {
        const float a = turn + 6.2831853f * i / petals, w = r * (petals < 7 ? 0.36f : 0.24f);
        const V2 d = way(a), e = {m.x + d.x * (r - w), m.z + d.z * (r - w)}, s = {m.x + d.x * r * 0.25f, m.z + d.z * r * 0.25f};
        const float l = std::clamp(0.5f + 0.5f * (d.x * SUNWARD.x + d.z * SUNWARD.z), 0.f, 1.f);
        if (!pass) p.flat(capsule(s, e, w + 0.024f), deep(petal, 0.36f));
        else { p.flat(capsule(s, e, w), mix(deep(petal, 0.86f), pale(petal, 0.25f), l)); p.flat(capsule({s.x + d.x * r * 0.2f, s.z + d.z * r * 0.2f}, {e.x - d.x * w * 0.2f, e.z - d.z * w * 0.2f}, w * 0.42f), pale(petal, 0.2f + 0.4f * l)); }
    }
    round_spot(p, m, r * 0.36f + 0.02f, deep(heart, 0.42f), deep(heart, 0.42f));
    round_spot(p, m, r * 0.36f, pale(heart, 0.6f), heart, {SUNWARD.x * r * 0.1f, SUNWARD.z * r * 0.1f});
}
inline void bone(Painter& p, V2 a, V2 b, float w) {
    const float l = std::hypot(b.x - a.x, b.z - a.z);
    const V2 d = {(b.x - a.x) / l, (b.z - a.z) / l}, n = {-d.z, d.x};
    const Rgb body = {250, 240, 206};
    for (int pass = 0; pass < 3; pass++) {
        const float g = pass == 0 ? 0.026f : pass == 1 ? 0 : -0.022f, o = pass == 2 ? 0.012f : 0;
        const Rgb c = pass == 0 ? Rgb{112, 84, 52} : pass == 1 ? Rgb{214, 192, 142} : body;
        auto at = [&](float x, float y) { return V2{a.x + d.x * x + n.x * y + SUNWARD.x * o, a.z + d.z * x + n.z * y + SUNWARD.z * o}; };
        p.flat(capsule(at(0, 0), at(l, 0), w * 0.62f + g), c);
        for (int e = 0; e < 4; e++) round_spot(p, at(e & 1 ? l + w * 0.2f : -w * 0.2f, e & 2 ? w * 0.72f : -w * 0.72f), w * 0.85f + g, c, c);
    }
}

inline void tube(Painter& p, V2 c, float r, float from, float to, Rgb body, float shade) { // a round stem along an arc
    ring(p, c, r, 0.074f, deep(body, 0.36f * shade), from, to);
    ring(p, c, r, 0.054f, deep(body, 0.78f * shade), from, to);
    ring(p, {c.x + SUNWARD.x * 0.012f, c.z + SUNWARD.z * 0.012f}, r, 0.032f, mul(body, shade), from, to);
    ring(p, {c.x + SUNWARD.x * 0.018f, c.z + SUNWARD.z * 0.018f}, r, 0.009f, mul(pale(body, 0.6f), shade), from, to);
}
inline Poly drop(V2 m, float r, V2 tip) { // an arc of a circle and the two straight lines from it to a tip
    const float d = std::hypot(tip.x - m.x, tip.z - m.z), a = std::atan2(tip.z - m.z, tip.x - m.x), h = std::acos(std::min(1.f, r / d));
    Poly q = {tip};
    for (int i = 0; i <= 12; i++) { const V2 w = way(a + h + (6.2831853f - 2 * h) * i / 12); q.push_back({m.x + r * w.x, m.z + r * w.z}); }
    return q;
}
// the rows a rake leaves in gravel: a furrow and the light on its far side
inline void furrow(Painter& p, V2 c, float r, Rgb body, float shade) {
    ring(p, {c.x - SUNWARD.x * 0.026f, c.z - SUNWARD.z * 0.026f}, r, 0.020f, mul(pale(body, 0.55f), shade));
    ring(p, c, r, 0.024f, deep(body, 0.50f * shade));
}
// a hollow: its far side in the light, its near one dark; rim: ground pushed up around it
inline void hollow(Painter& p, V2 c, float r, Rgb ground, Rgb floor, bool rim) {
    if (rim) {
        const float w = 0.055f + 0.09f * r;
        round_spot(p, c, r + 2 * w + 0.02f, deep(ground, 0.5f), deep(ground, 0.5f));
        ring(p, c, r + w, w, mul(ground, 0.94f));
        ring(p, {c.x + SUNWARD.x * 0.014f, c.z + SUNWARD.z * 0.014f}, r + w, w * 0.5f, pale(ground, 0.32f));
    }
    if (!rim) round_spot(p, {c.x - SUNWARD.x * 0.03f, c.z - SUNWARD.z * 0.03f}, r + 0.02f, pale(ground, 0.6f), pale(ground, 0.6f)); // the far edge
    round_spot(p, c, r + 0.012f, deep(floor, 0.40f), deep(floor, 0.40f));
    round_spot(p, {c.x - SUNWARD.x * r * 0.10f, c.z - SUNWARD.z * r * 0.10f}, r * 0.90f, deep(floor, 0.66f), deep(floor, 0.66f));
    round_spot(p, {c.x - SUNWARD.x * r * 0.20f, c.z - SUNWARD.z * r * 0.20f}, r * 0.76f, floor, mix(floor, deep(floor, 0.66f), 0.35f));
}
// A thing that lies on one square, as its picture shows it. in: from the picture, 0..1, to the square; body: the picture's
// colour; ground: that below it; luck: 0..1 for a number, never twice the same.
template <class I, class L> void thing(Painter& p, char what, I in, L luck, Rgb body, Rgb ground, float shade) {
    struct Spot { float x, z, r; };
    auto each = [&](std::initializer_list<Spot> at, auto draw) {
        int k = 0;
        for (const Spot& s : at) { draw(in({s.x + 0.05f * (luck(k) - 0.5f), s.z + 0.05f * (luck(k + 9) - 0.5f)}), s.r * (0.88f + 0.22f * luck(k + 18)), k); k++; }
    };
    auto stones = [&](V2 c, float r, int k) { stone(p, boulder(c, r, 6.28f * luck(k + 27), (u32)(luck(k + 36) * 60000)), {0, 0}, mix(body, pale(body, 0.3f), luck(k + 45)), shade); };
    auto sheet = [&](Poly q, Rgb c, float more) { // flat, with a dark line
        Poly o;
        V2 m = {0, 0};
        for (V2& v : q) { v = in(v); m.x += v.x / q.size(); m.z += v.z / q.size(); }
        float turn = 0;
        for (size_t i = 0; i < q.size(); i++) { const V2 a = q[i], b = q[(i + 1) % q.size()]; turn += a.x * b.z - b.x * a.z; }
        if (turn < 0) std::reverse(q.begin(), q.end());
        if (more > 0) { for (size_t i = 0; i < q.size(); i++) p.flat(capsule(q[i], q[(i + 1) % q.size()], more), deep(c, 0.34f)); }
        p.flat(q, c);
    };
    if (what == 'S') each({{.20f, .20f, .17f}, {.52f, .34f, .15f}, {.85f, .18f, .11f}, {.14f, .55f, .12f}, {.42f, .71f, .16f}, {.72f, .72f, .08f}, {.86f, .88f, .08f}}, stones);
    else if (what == 's') each({{.14f, .14f, .08f}, {.38f, .33f, .19f}, {.74f, .51f, .12f}, {.45f, .70f, .15f}, {.65f, .88f, .08f}}, stones);
    else if (what == 'F') each({{.34f, .20f, .15f}, {.56f, .38f, .085f}, {.70f, .66f, .16f}, {.89f, .85f, .08f}}, [&](V2 c, float r, int) { hollow(p, c, r, ground, mix(ground, body, 0.75f), false); });
    else if (what == 'O') each({{.52f, .56f, .20f}, {.25f, .22f, .09f}}, [&](V2 c, float r, int) { hollow(p, c, r, ground, {150, 158, 166}, true); });
    else if (what == 'o') each({{.26f, .26f, .10f}, {.74f, .30f, .11f}, {.50f, .72f, .12f}}, [&](V2 c, float r, int) { hollow(p, c, r, ground, {150, 158, 166}, true); });
    else if (const Rgb leaf = {164, 92, 34}; what == 'U') each({{.31f, .26f, .20f}, {.70f, .70f, .23f}}, [&](V2 c, float r, int k) { // round leaves on a pool, each with its notch
        round_spot(p, c, r + 0.08f, deep(ground, 0.62f), deep(ground, 0.62f)); round_spot(p, c, r + 0.055f, pale(ground, 0.35f), pale(ground, 0.35f)); round_spot(p, c, r + 0.03f, deep(leaf, 0.36f), deep(leaf, 0.36f));
        const V2 up = in({0.5f, 0}), o = in({0.5f, 0.5f});
        const float open = std::atan2(up.z - o.z, up.x - o.x) + (k ? -0.35f : 0.7f) + 0.3f * (luck(60 + k) - 0.5f);
        for (int i = 0; i < 24; i++) {
            const float a0 = open + 0.38f + 5.52f * i / 24, a1 = open + 0.38f + 5.52f * (i + 1) / 24, l = std::cos((a0 + a1) / 2) * SUNWARD.x + std::sin((a0 + a1) / 2) * SUNWARD.z;
            const V2 a = way(a0), b = way(a1);
            p.add({c, {c.x + a.x * r, c.z + a.z * r}, {c.x + b.x * r, c.z + b.z * r}}, [&](V2 q) { return mix(deep(leaf, 0.8f), l > 0 ? pale(leaf, 0.4f * l) : deep(leaf, 1 + 0.25f * l), std::hypot(q.x - c.x, q.z - c.z) / r); });
        }
        for (int i = 1; i < 6; i++) { const V2 a = way(open + 0.38f + 5.52f * i / 6); p.flat(capsule({c.x + a.x * r * 0.2f, c.z + a.z * r * 0.2f}, {c.x + a.x * r * 0.85f, c.z + a.z * r * 0.85f}, 0.008f), pale(leaf, 0.35f)); }
        const V2 a = way(open - 0.30f), b = way(open + 0.30f);
        p.flat({c, {c.x + a.x * (r + 0.05f), c.z + a.z * (r + 0.05f)}, {c.x + b.x * (r + 0.05f), c.z + b.z * (r + 0.05f)}}, pale(ground, 0.35f));
    });
    else if (what == 'W') { // splinters of wood
        const Rgb wood = {214, 96, 42};
        for (const Poly& q : {Poly{{.04f, .34f}, {.15f, .38f}, {.24f, .74f}}, Poly{{.02f, .05f}, {.24f, .10f}, {.43f, .47f}, {.12f, .17f}}, Poly{{.30f, .08f}, {.92f, .05f}, {.96f, .13f}, {.84f, .25f}, {.36f, .26f}}, Poly{{.53f, .35f}, {.66f, .32f}, {.95f, .60f}, {.94f, .74f}, {.83f, .69f}}}) {
            const size_t n = q.size();
            sheet(q, wood, 0.022f);
            sheet({q[0], q[1], {(q[1].x + q[2].x) / 2, (q[1].z + q[2].z) / 2}, {(q[0].x + q[n - 1].x) / 2, (q[0].z + q[n - 1].z) / 2}}, pale(wood, 0.34f), 0);
            const V2 a = in({(q[0].x * 2 + q[1].x) / 3 * 0.8f + q[n - 1].x * 0.2f, (q[0].z * 2 + q[1].z) / 3 * 0.8f + q[n - 1].z * 0.2f}), b = in({(q[n - 2].x + q[n - 1].x) / 2 * 0.8f + q[0].x * 0.2f, (q[n - 2].z + q[n - 1].z) / 2 * 0.8f + q[0].z * 0.2f});
            p.flat(capsule(a, b, 0.010f), deep(wood, 0.55f));
        }
    } else if (what == 'P') { // a heap of newspapers
        const Rgb paper = {246, 246, 240}, ink = {112, 114, 134};
        static const V2 AT[3] = {{.47f, .27f}, {.49f, .45f}, {.54f, .69f}};
        for (int k = 0; k < 3; k++) {
            const float a = 0.10f * (k - 1), c = std::cos(a), d = std::sin(a);
            auto on = [&](float x, float z) { return V2{AT[k].x + c * x - d * z, AT[k].z + d * x + c * z}; };
            sheet({on(-.40f, .06f), on(0, -.20f), on(.40f, .06f), on(0, .28f)}, mix(paper, ink, 0.55f), 0.024f);
            sheet({on(-.40f, .02f), on(0, -.24f), on(.40f, .02f), on(0, .23f)}, k == 2 ? paper : mul(paper, 0.94f), 0.018f);
            auto bar = [&](float u0, float u1, float v0, float v1) { auto at = [&](float u, float v) { return on(0.40f * (u - v), 0.02f - 0.26f + 0.24f * (u + v)); }; sheet({at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1)}, ink, 0); };
            if (k == 1) bar(.12f, .5f, .12f, .5f);
            if (k == 2) { bar(.12f, .88f, .12f, .22f); for (int l = 0; l < 4; l++) for (int e = 0; e < 2; e++) bar(e ? .56f : .12f, e ? .88f : .46f, .34f + .14f * l, .40f + .14f * l); }
        }
    } else if (what == 'M' || what == 'm') { // a curl of mud, and what has splashed
        const V2 c = in({.50f, .52f});
        const Rgb mud = {168, 112, 30};
        if (what == 'm') each({{.18f, .16f, .05f}, {.44f, .12f, .04f}, {.80f, .20f, .055f}, {.12f, .42f, .045f}, {.14f, .74f, .06f}, {.80f, .84f, .10f}, {.90f, .52f, .04f}}, [&](V2 q, float r, int k) { stone(p, boulder(q, r, luck(k + 27), (u32)(luck(k + 36) * 60000)), {0, 0}, mud, shade); });
        const V2 to = in({.24f, .30f}), t = {c.x + (to.x - c.x) * 0.62f, c.z + (to.z - c.z) * 0.62f};
        stone(p, drop(c, 0.30f, to), {0, 0}, mud, shade);
        const float a = std::atan2(t.z - c.z, t.x - c.x);
        ring(p, c, 0.155f, 0.030f, deep(mud, 0.42f), a, a + 4.4f);
        ring(p, {c.x - SUNWARD.x * 0.022f, c.z - SUNWARD.z * 0.022f}, 0.155f, 0.014f, pale(mud, 0.5f), a + 0.2f, a + 4.2f);
    } else if (what == 'b') bone(p, in({.24f, .66f}), in({.66f, .24f}), 0.10f);
    else if (what == 'B') { bone(p, in({.42f, .16f}), in({.80f, .46f}), 0.062f); bone(p, in({.14f, .56f}), in({.34f, .26f}), 0.066f); bone(p, in({.50f, .86f}), in({.74f, .30f}), 0.066f); bone(p, in({.26f, .70f}), in({.88f, .60f}), 0.058f); }
    else if (what == 'J') each({{.38f, .28f, .12f}, {.18f, .70f, .12f}, {.74f, .60f, .12f}}, [&](V2 c, float r, int) { round_spot(p, c, r + 0.026f, {110, 14, 14}, {110, 14, 14}); round_spot(p, c, r, {255, 190, 160}, {232, 52, 34}, {SUNWARD.x * r * 0.4f, SUNWARD.z * r * 0.4f}); });
}
// the sun of the temple: a face in two rings of petals
template <class I> void sun(Painter& p, V2 c, I way_of, Rgb ground, float shade) { // way_of: a direction of its picture on the map
    const Rgb gold = {242, 204, 16}, dark = {140, 88, 0};
    round_spot(p, c, 2.05f, deep(ground, 0.6f), deep(ground, 0.6f));
    round_spot(p, c, 1.99f, dark, dark);
    round_spot(p, c, 1.93f, deep(gold, 0.86f), deep(gold, 0.86f));
    auto petal = [&](float a, float from, float r, float to) { const V2 d = way(a); stone(p, drop({c.x + d.x * from, c.z + d.z * from}, r, {c.x + d.x * to, c.z + d.z * to}), {0, 0}, gold, shade, 0.026f); };
    for (int i = 0; i < 12; i++) petal(0.2617994f + 0.5235988f * i, 1.36f, 0.30f, 1.88f);
    for (int i = 0; i < 12; i++) petal(0.5235988f * i, 1.42f, 0.21f, 1.90f);
    for (int i = 0; i < 8; i++) petal(0.3926991f + 0.7853982f * i, 0.72f, 0.27f, 1.26f);
    for (int i = 0; i < 8; i++) petal(0.7853982f * i, 0.66f, 0.23f, 1.10f);
    round_spot(p, c, 0.60f, dark, dark);
    round_spot(p, c, 0.57f, pale(gold, 0.55f), pale(gold, 0.55f), {});
    round_spot(p, {c.x - SUNWARD.x * 0.025f, c.z - SUNWARD.z * 0.025f}, 0.54f, pale(gold, 0.2f), gold, {SUNWARD.x * 0.15f, SUNWARD.z * 0.15f});
    const V2 right = way_of(V2{1, 0}), down = way_of(V2{0, 1});
    auto at = [&](float x, float z) { return V2{c.x + right.x * x + down.x * z, c.z + right.z * x + down.z * z}; };
    for (int e = -1; e < 2; e += 2) { p.flat(capsule(at(0.20f * e, -0.24f), at(0.27f * e, -0.10f), 0.085f), dark); p.flat(capsule(at(0.215f * e, -0.20f), at(0.265f * e, -0.10f), 0.055f), {206, 160, 0}); }
    const float m = std::atan2(down.z, down.x);
    ring(p, at(0, -0.06f), 0.40f, 0.045f, dark, m - 1.15f, m + 1.15f);
    ring(p, at(0, -0.045f), 0.40f, 0.022f, {255, 246, 170}, m - 1.05f, m + 1.05f);
}

} // namespace hdp
