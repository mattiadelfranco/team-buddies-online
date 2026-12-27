// hd_drawn.h - trial of the HD look (TB_HD): the game's ground pictures that are drawn anew from simple shapes, listed in
// hd_drawn.inc. Included by hd_land.cpp alone.
#pragma once
#include "hd_paint.h"

namespace hdp {

// what: l a log, c its end with the rings, i ice, n snow, k the dark behind them, / from here only the half above the diagonal;
// q flat, o a cut stone, g glass, m a kerb's metal, a an arch, h a dark mouth, b a ball, f a flower, z crops in a zigzag, u a ripple
struct Drawn { u64 hash; char what; float u, v, a, b, turn; u32 colour; };
struct DrawnTones { Rgb dark, light, stone; }; // of the wood in the picture, of the wall it is in

template <class L> void draw(Painter& p, const Drawn* t, const Drawn* end, const Rgb* colours, const DrawnTones& tones, const V2 (&v)[4], L light) { // v: the picture's corners
    const V2 ux = {v[1].x - v[0].x, v[1].z - v[0].z}, uz = {v[2].x - v[0].x, v[2].z - v[0].z};
    const Rgb white = {255, 255, 255};
    float foot = 1; // how far down it goes
    bool half = false;
    auto put = [&](Poly q, auto colour) {
        cut_half(q, {0, 0}, {1, 0}); cut_half(q, {0, 1}, {0, 0}); cut_half(q, {1, foot}, {0, foot}); cut_half(q, {1, 0}, {1, 1}); // what is left of a -> b stays
        if (half) cut_half(q, {1, 1}, {0, 0});
        if (q.size() < 3) return;
        for (V2& e : q) e = {v[0].x + ux.x * e.x + uz.x * e.z, v[0].z + ux.z * e.x + uz.z * e.z};
        p.add(q, [&](V2 e) { return mul(colour(e), light(e)); });
    };
    auto flat = [](Rgb c) { return [c](V2) { return c; }; };
    const bool logs = strchr("lck/", t->what);
    if (t->what == '/') half = true;
    if (logs) put({{0, 0}, {1, 0}, {1, 1}, {0, 1}}, flat(mul(richer(tones.dark, 1.2f, 0), 0.37f)));
    for (const u64 h = t->hash; t != end && t->hash == h; t++, colours++) {
        const float g = t->turn * 0.0174533f, a = t->a / 64, b = t->b / 64, px = 1 / 64.f;
        const V2 m = {t->u / 64, t->v / 64}, d = {std::cos(g), std::sin(g)}, n = {-d.z, d.x};
        const Rgb c = t->colour ? *colours : tones.stone;
        const Rgb wood = t->colour ? c : mix(richer(tones.dark, 1.25f, 0), richer(tones.light, 1.2f, 0), 0.4f), pale = t->colour ? mix(c, white, 0.45f) : mix(richer(tones.light, 1.25f, 214), {255, 226, 170}, 0.15f), dark = t->colour ? mul(c, 0.5f) : mul(richer(tones.dark, 1.2f, 0), 0.62f), line = mul(dark, 0.6f);
        auto at = [&](float i, float k) { return V2{m.x + d.x * i + n.x * k, m.z + d.z * i + n.z * k}; };
        auto box = [&](float i0, float i1, float k0, float k1, auto colour) { put({at(i0, k0), at(i1, k0), at(i1, k1), at(i0, k1)}, colour); };
        auto cut = [&](float x, float y, float r, auto colour) { put({at(r - x, -y), at(x - r, -y), at(x, r - y), at(x, y - r), at(x - r, y), at(r - x, y), at(-x, y - r), at(-x, r - y)}, colour); }; // corners cut
        auto round = [&](float r0, float r1, float from, float to, V2 by, auto colour) { // a disc or a part of it
            Poly q;
            for (int k = 0; k < 20; k++) { const float e = from + (to - from) * k / 20; q.push_back(at(by.x + r0 * std::cos(e), by.z + r1 * std::sin(e))); }
            put(q, colour);
        };
        auto across = [&](V2 e) { // how far down a log's side, -1 .. 1
            const V2 mid = {v[0].x + ux.x * m.x + uz.x * m.z, v[0].z + ux.z * m.x + uz.z * m.z}, side = {ux.x * n.x + uz.x * n.z, ux.z * n.x + uz.z * n.z};
            return ((e.x - mid.x) * side.x + (e.z - mid.z) * side.z) / b;
        };
        const float turn = 6.2831853f;
        switch (t->what) {
        case 'c': {
            const Rgb cut_wood = mix(pale, {255, 224, 168}, 0.6f), ring = mix(wood, dark, 0.2f);
            const std::pair<float, Rgb> rings[] = {{0.93f, cut_wood}, {0.70f, ring}, {0.56f, cut_wood}, {0.36f, ring}, {0.20f, cut_wood}};
            round(a + 0.01f, b + 0.01f, 0, turn, {0, 0}, flat(line));
            for (const auto& r : rings) round(a * r.first, b * r.first, 0, turn, {0, 0}, flat(r.second));
            break;
        }
        case 'k': box(-a, a, -b, b, flat({34, 20, 18})); break;
        case 'l': case 'i': case 'n': {
            const bool ice = t->what == 'i', snow = t->what == 'n';
            const Rgb c0 = ice ? Rgb{66, 96, 140} : snow ? Rgb{186, 212, 240} : dark, c1 = ice ? Rgb{140, 178, 214} : snow ? Rgb{236, 246, 255} : wood, c2 = ice ? Rgb{226, 244, 252} : snow ? white : pale;
            box(-a, a, -b, b, flat(ice ? Rgb{44, 66, 104} : snow ? c0 : line));
            static const float S[] = {-0.88f, -0.5f, -0.22f, 0.f, 0.4f, 0.88f};
            const float r = std::min(0.012f, a / 4);
            for (int k = 0; k < 5; k++) box(r - a, a - r, S[k] * b, S[k + 1] * b, [&](V2 e) { // its light lies a little above its middle
                const float f = std::fabs(across(e) + 0.12f);
                return f < 0.35f ? mix(c2, c1, smooth(0.f, 0.35f, f)) : mix(c1, c0, smooth(0.35f, 1.f, f));
            });
            break;
        }
        case 'q': box(-a, a, -b, b, flat(c)); break;
        case 'o': {
            const float r = std::min(std::min(a, b) * 0.35f, 0.05f);
            cut(a, b, r, flat(mul(c, 0.42f)));
            cut(a - 1.1f * px, b - 1.1f * px, r, flat(mix(c, white, 0.5f)));
            put({at(-a + 2.4f * px, -b + 2.6f * px), at(a - 1.2f * px, -b + 2.6f * px), at(a - 1.2f * px, b - 1.2f * px - r), at(a - 1.2f * px - r, b - 1.2f * px), at(-a + 2.4f * px, b - 1.2f * px)}, [&](V2 e) { return mix(c, mul(c, 0.78f), smooth(-0.4f, 1.f, across(e))); });
            break;
        }
        case 'g': {
            box(-a, a, -b, b, [&](V2 e) { return mix({38, 52, 66}, {62, 92, 108}, smooth(-1.f, 1.f, across(e))); });
            const float lean = b * 1.1f;
            for (const V2 s : {V2{-0.34f, 0.13f}, V2{0.06f, 0.05f}, V2{0.62f, 0.10f}}) put({at((s.x - s.z) * a + lean, -b), at((s.x + s.z) * a + lean, -b), at((s.x + s.z) * a - lean, b), at((s.x - s.z) * a - lean, b)}, flat({198, 220, 228}));
            break;
        }
        case 'm': {
            box(-a, a, -b, b, flat({150, 152, 160}));
            for (float e = std::floor((m.x * d.x + m.z * d.z - a) * 4) / 4 - (m.x * d.x + m.z * d.z); e < a; e += 0.25f) { // evenly along the whole kerb
                put({at(e + 0.05f, -b), at(e + 0.12f, -b), at(e + 0.05f, b), at(e - 0.02f, b)}, flat({96, 98, 110}));
                put({at(e + 0.16f, -b), at(e + 0.22f, -b), at(e + 0.15f, b), at(e + 0.09f, b)}, flat({236, 238, 240}));
            }
            box(-a, a, -b, -b + 1.3f * px, flat({240, 242, 246}));
            break;
        }
        case 'a': case 'h': { // cut at 45 degrees above; a house's door, whose picture has a whole storey in a third of its height, round, and so is a mouth
            // wider than one square: its curve reaches from its side to the square's far edge, level with the squares between
            const bool mouth = t->what == 'h', door = b < 0.15f;
            foot = mouth && !door ? 1.07f : 1;
            const float r = std::min(a, 0.17f);
            Poly q = {at(r - a, -b), at(a - r, -b), at(a, r - b), at(a, b), at(-a, b), at(-a, r - b)};
            if (door) {
                q = {at(a, b), at(-a, b)};
                for (int k = 0; k <= 8; k++) { const float e = turn * (4 + k * 0.5f) / 8; q.push_back(at(a * std::cos(e), b * (0.55f * (1 + std::sin(e)) - 1))); }
            }
            if (mouth && a > 0.75f && m.x > a) {
                q = {at(a, -b), at(a, b), at(-a, b)};
                const float in = 1 - (m.x - a), up = std::min(in * 1.05f, 2 * b);
                for (int k = 0; k <= 10; k++) q.push_back(at(in - a - in * std::cos(turn * (float)k / 40), up - b - up * std::sin(turn * (float)k / 40)));
            }
            put(q, [&](V2 e) { return mouth ? mix({14, 9, 12}, {50, 34, 30}, smooth(-0.4f, 1.f, across(e))) : c; });
            foot = 1;
            break;
        }
        case 'b':
            round(a, a, 0, turn, {0, 0}, flat(mul(c, 0.45f)));
            for (int k = 0; k < 4; k++) round(a * (0.9f - 0.2f * k), a * (0.9f - 0.2f * k), 0, turn, {-a * 0.07f * k, -a * 0.07f * k}, flat(mix(mul(c, 0.82f), mix(c, white, 0.35f), k / 3.f)));
            round(a * 0.17f, a * 0.17f, 0, turn, {-a * 0.36f, -a * 0.36f}, flat(white));
            break;
        case 'f':
            for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 3; k++) { const float e = k * 2.0944f, r = a * (pass ? 0.40f : 0.50f); round(r, r, 0, turn, {std::cos(e) * a * 0.52f, std::sin(e) * a * 0.52f}, flat(pass ? white : Rgb{20, 84, 34})); }
            round(a * 0.36f, a * 0.36f, 0, turn, {0, 0}, flat(mul(c, 0.6f)));
            round(a * 0.28f, a * 0.28f, 0, turn, {0, 0}, flat(c));
            break;
        case 'z': // four furrow sides, those away from the light darker
            for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 4; k++) {
                const float o = pass ? 0 : 0.9f * px, x0 = (k * 0.5f - 1) * a - (k ? 0 : o), x1 = x0 + 0.5f * a + (k % 3 ? 0 : o), y0 = k & 1 ? -b * 1.4f : b * 1.4f;
                const Rgb e = pass ? k & 1 ? mix(c, {255, 226, 170}, k > 1 ? 0.62f : 0.34f) : mix(c, {255, 226, 170}, k > 1 ? 0.12f : 0) : mul(c, 0.42f);
                put({at(x0, y0 - b - o), at(x1, -y0 - b - o), at(x1, -y0 + b * 0.5f + o), at(x0, y0 + b * 0.5f + o)}, flat(e));
            }
            break;
        case 'u': // an arc of a circle that thins out to both ends
            for (int k = 0; k < 14; k++) {
                const float e0 = (k / 7.f - 1) * 0.95f, e1 = ((k + 1) / 7.f - 1) * 0.95f, w0 = b * std::sqrt(std::max(0.f, 1 - e0 * e0 / 0.9025f)), w1 = b * std::sqrt(std::max(0.f, 1 - e1 * e1 / 0.9025f));
                put({at((a - w0) * std::cos(e0), (a - w0) * std::sin(e0)), at((a + w0) * std::cos(e0), (a + w0) * std::sin(e0)), at((a + w1) * std::cos(e1), (a + w1) * std::sin(e1)), at((a - w1) * std::cos(e1), (a - w1) * std::sin(e1))}, flat(c));
            }
            break;
        }
    }
}

} // namespace hdp
