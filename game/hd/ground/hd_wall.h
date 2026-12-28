// hd_wall.h - trial of the HD look (TB_HD): the game's pictures of masonry, each stone and brick drawn by hand where its picture
// has it: walls of cut stone, clay, coloured bricks, gold and field stone, with their slants, copings and floors;
// and the riveted bridge over the snow.
// Included by hd_emblem.h alone, whose Pen it draws with.
#pragma once

namespace hdp {

inline float down_of(V2 up, V2 q) { return -(q.x * up.x + q.z * up.z); }
inline Poly inset(Poly q, float by) { // a convex polygon with its sides moved inwards
    float area = 0;
    for (size_t i = 0; i < q.size(); i++) area += q[i].x * q[(i + 1) % q.size()].z - q[(i + 1) % q.size()].x * q[i].z;
    if (area < 0) std::reverse(q.begin(), q.end());
    const Poly whole = q;
    for (size_t i = 0; i < whole.size() && q.size() > 2; i++) {
        const V2 a = whole[i], b = whole[(i + 1) % whole.size()];
        const float l = std::hypot(b.x - a.x, b.z - a.z), x = -(b.z - a.z) / l * by, z = (b.x - a.x) / l * by;
        cut_half(q, {a.x + x, a.z + z}, {b.x + x, b.z + z});
    }
    Poly o;
    for (const V2& e : q) if (o.empty() || std::hypot(e.x - o.back().x, e.z - o.back().z) > 0.3f) o.push_back(e);
    while (o.size() > 2 && std::hypot(o[0].x - o.back().x, o[0].z - o.back().z) <= 0.3f) o.pop_back();
    return o;
}
inline Poly band(float a0, float a1, float c0, float c1) { return {{(a0 + c0) / 2, (a0 - c0) / 2}, {(a0 + c1) / 2, (a0 - c1) / 2}, {(a1 + c1) / 2, (a1 - c1) / 2}, {(a1 + c0) / 2, (a1 - c0) / 2}}; } // on a slant: x + z from a0 to a1, x - z from c0 to c1

template <class L> void cobbles(Pen<L>& d, Rgb c) { // a square full of them, for where larger ones find no room
    static const float AT[][3] = {{3, 4, 7}, {15, 5, 4.6f}, {30, 1, 9}, {49, 7, 7.6f}, {61, 2, 4.6f}, {8.4f, 15, 6.4f}, {21.6f, 14, 6}, {37, 15, 6.6f}, {60.4f, 15.4f, 5}, {49.6f, 21, 5.4f}, {2.6f, 31, 9}, {16.4f, 26, 4.8f}, {29, 27, 7.4f}, {42.4f, 30, 5.6f}, {60.4f, 30, 8.4f}, {23.4f, 42, 9.4f}, {8, 46, 5.4f}, {38.4f, 43.4f, 6.2f}, {51, 43, 6.6f}, {62.6f, 45, 5}, {12.6f, 57, 6.6f}, {31, 60, 7.4f}, {45, 57, 5.4f}, {57, 56.6f, 6}, {1.4f, 60, 5}};
    for (const auto& q : AT) {
        d.disc(q[0], q[1] + 0.8f, q[2], mul(c, 0.4f));
        d.disc(q[0], q[1], q[2] - 0.6f, Tone(mix(c, {255, 253, 242}, 0.36f), mul(c, 0.78f), {q[0] - q[2] * 0.6f, q[1] - q[2] * 0.7f}, {q[0] + q[2] * 0.6f, q[1] + q[2] * 0.7f}));
        d.oval(q[0] - q[2] * 0.3f, q[1] - q[2] * 0.4f, q[2] * 0.3f, q[2] * 0.18f, mix(c, {255, 253, 242}, 0.7f), -0.7f);
    }
}
template <class L> void masonry(Pen<L>& d, EmblemKind what, int frame, const Picture& pic, Rgb ground) { // ground: what lies beside it, where its picture shows some
    const float K = 0.70710678f;
    const V2 above = {0, -1};
    auto lighter = [](Rgb c, float k) { return mix(c, {255, 253, 242}, k); };
    auto fade = [&](const Poly& q, V2 up, Rgb a, Rgb b) { // from its upper side to its lower one
        float lo = 1e9f, hi = -1e9f;
        for (const V2& e : q) { lo = std::min(lo, down_of(up, e)); hi = std::max(hi, down_of(up, e)); }
        return Tone(a, b, {-up.x * lo, -up.z * lo}, {-up.x * hi, -up.z * hi});
    };
    auto edges = [&](const Poly& q, V2 up, float w, float trim, const Tone& c) { // a line along its upper side
        for (size_t i = 0; i < q.size(); i++) {
            const V2 a = q[i], b = q[(i + 1) % q.size()];
            const float l = std::hypot(b.x - a.x, b.z - a.z), x = (b.x - a.x) / l, z = (b.z - a.z) / l;
            if (z * up.x - x * up.z > 0.9f && l > 2 * trim + 1) d.line({a.x + x * trim, a.z + z * trim}, {b.x - x * trim, b.z - z * trim}, w, c);
        }
    };
    auto sheet = [&](Rgb c) { d.convex({{0, 0}, {64, 0}, {64, 64}, {0, 64}}, c); };

    switch (what) {
    case E_STONES: case E_COPING: case E_OCTAGON: { // cut stone
        static const V2 FACE[] = {{10, 54}, {42, 36}, {42, 36}, {36, 14}, {42, 36}, {10, 10}, {20, 50}, {10, 54}}, TOP[] = {{32, 50}, {8, 32}, {4, 58}, {4, 58}};
        const V2 at = what == E_STONES ? FACE[frame] : what == E_COPING ? TOP[frame] : V2{40, 30};
        const Rgb face = what == E_STONES && frame == 0 ? pic.most(44) : pic.at((int)at.x, (int)at.z), shine = lighter(face, 0.82f);
        int n[16] = {};
        for (auto& row : pic.t) for (u8 i : row) n[i & 15]++;
        const bool gold = what == E_STONES && frame == 7; // a gold skull will be on it
        const int beside = half_ground({0, what, frame, 0}), g = ground_corner({0, what, frame, 0});
        const Rgb lies = pic.pal[pic.t[g & 2 ? 62 : 1][g & 1 ? 62 : 1]];
        auto of_ground = [&](Rgb c) { const float k = (lies.r + lies.g + lies.b) / std::max(1.f, c.r + c.g + c.b); return std::fabs(c.r * k - lies.r) + std::fabs(c.g * k - lies.g) + std::fabs(c.b * k - lies.b) < 90; }; // that, or it in the shade
        int same = 0;
        for (int k = 0; k < 36; k++) same += pic.t[g & 2 ? 63 - k / 6 : k / 6][g & 1 ? 63 - k % 6 : k % 6] == pic.t[g & 2 ? 62 : 1][g & 1 ? 62 : 1];
        const bool plain = beside && same > 30; // else it is cobbles, whose colours are those of the joints
        auto tone = [&](float want, int least) { // the picture's own shade nearest to that between black and its stone
            const float grey = (face.r + face.g + face.b) * want;
            Rgb best = mul(face, want);
            float off = 1e9f;
            for (int i = 0; i < 16; i++) {
                const Rgb& c = pic.pal[i];
                const float o = std::fabs(c.r + c.g + c.b - grey);
                if (n[i] >= least && o < off && !(plain && of_ground(c)) && !(gold && c.r > c.b + 50)) { off = o; best = c; }
            }
            return best;
        };
        const Rgb joint = tone(0.22f, 80), side = tone(0.56f, 60);
        auto stone = [&](const Poly& q, V2 up = {0, -1}) {
            const Poly a = inset(q, 0.8f), b = inset(q, 2), c = inset(q, 2.7f);
            if (a.size() < 3) return;
            d.convex(soft(a, 2.2f), fade(a, up, mix(side, face, 0.25f), side));
            if (b.size() < 3) return;
            d.convex(soft(b, 1.8f), fade(b, up, face, mix(side, face, 0.55f)));
            if (c.size() < 3) return;
            Poly m = soft(c, 1.5f);
            for (V2& e : m) e = {e.x + up.x * 0.6f, e.z + up.z * 0.6f};
            d.convex(m, fade(c, up, lighter(face, 0.14f), mul(face, 0.97f)));
            edges(inset(q, 2.6f), up, 1.6f, 1.8f, shine);
        };
        auto dent = [&](float x, float z, V2 up = {0, -1}) {
            const float lean = std::atan2(up.x, -up.z);
            d.oval(x - up.x * 1.2f, z - up.z * 1.2f, 3.3f, 2.4f, shine, lean);
            d.oval(x, z, 3.3f, 2.3f, mul(tone(0.6f, 20), 0.86f), lean);
            d.oval(x - up.x * 0.8f, z - up.z * 0.8f, 2.4f, 1.5f, mul(face, 0.86f), lean);
        };
        auto lit = [&](V2 a, V2 b) { d.line(a, b, 1.7f, shine); };
        if (what == E_OCTAGON) {
            sheet(joint);
            for (int k = 0; k < 4; k++) { const float x = k & 1 ? 64 : 0, z = k & 2 ? 64 : 0, i = k & 1 ? -1 : 1, j = k & 2 ? -1 : 1; const Poly q = {{x - 8 * i, z - 8 * j}, {x + 24 * i, z - 8 * j}, {x - 8 * i, z + 24 * j}}; d.convex(inset(q, 1.2f), side); d.convex(inset(q, 2.6f), lighter(face, 0.1f)); }
            const Poly q = {{24, -8}, {40, -8}, {72, 24}, {72, 40}, {40, 72}, {24, 72}, {-8, 40}, {-8, 24}};
            d.convex(inset(q, 1.2f), side);
            d.convex(inset(q, 2.6f), Tone(lighter(face, 0.14f), mul(face, 0.97f), {8, 0}, {56, 64}));
            for (int k = 0; k < 4; k++) { // its lit sides: those between two joints, and those it shares with the next square
                const float x = k & 1 ? 1 : 0, z = k & 2 ? 1 : 0;
                auto at = [&](float a, float b) { return V2{x > 0 ? 64 - a : a, z > 0 ? 64 - b : b}; };
                d.line(at(3.4f, 17.6f), at(17.6f, 3.4f), 1.5f, lighter(face, 0.6f));
                d.convex({at(0, 0), at(12.4f, 0), at(11.2f, 1.6f), at(0, 1.6f)}, shine); d.convex({at(0, 0), at(0, 12.4f), at(1.6f, 11.2f), at(1.6f, 0)}, shine);
                d.convex({at(19.6f, 0), at(32, 0), at(32, 1.6f), at(18.4f, 1.6f)}, shine); d.convex({at(0, 19.6f), at(0, 32), at(1.6f, 32), at(1.6f, 18.4f)}, shine);
            }
            for (const V2& q : {V2{41, 6}, V2{48.4f, 10.6f}, V2{21.4f, 14}, V2{12.4f, 20}, V2{21.4f, 23.4f}, V2{58.4f, 23}, V2{8.4f, 38}, V2{50.4f, 44}, V2{44.4f, 48.8f}, V2{19.4f, 54}}) dent(q.x, q.z);
            return;
        }
        if (what == E_COPING) {
            auto rest = [&](std::initializer_list<Poly> all) { for (const Poly& q : all) d.convex(inset(q, -1.3f), joint); };
            if (frame == 0) {
                const Poly a = {{-20, 32.5f}, {16, 32.5f}, {16, 84}, {-20, 84}}, b = {{16, 24.5f}, {48, 24.5f}, {48, 84}, {16, 84}}, c = {{48, 32.5f}, {84, 32.5f}, {84, 84}, {48, 84}};
                rest({a, b, c}); stone(a); stone(b); stone(c);
                for (float x : {-13.f, 19.f, 51.f}) d.box(x, 62.4f, x + 26, 64, 0, shine);
            } else if (frame == 1) { // round a corner
                const Poly a = {{-20, -20}, {31.5f, -20}, {31.5f, 16}, {-20, 16}}, b = {{-20, 16}, {39.6f, 16}, {42, 22}, {16.4f, 47.6f}, {-20, 47.6f}}, c = {{16.4f, 47.6f}, {42, 22}, {48, 26}, {48, 84}, {16, 84}}, e = {{48, 32.5f}, {84, 32.5f}, {84, 84}, {48, 84}}, f = {{-20, 47.6f}, {16, 47.6f}, {16, 84}, {-20, 84}};
                rest({a, b, c, e, f});
                stone(a, {1, 0}); stone(b, {K, K}); stone(c, {-K, -K}); stone(e); stone(f);
                d.box(0, 0, 1.6f, 13, 0, shine); d.box(0, 19, 1.6f, 44.6f, 0, shine); d.box(0, 50.6f, 1.6f, 64, 0, shine);
                d.box(0, 62.4f, 13, 64, 0, shine); d.box(19, 62.4f, 45, 64, 0, shine); d.box(51, 62.4f, 64, 64, 0, shine);
            } else { // a floor's edge on a slant
                const Poly a = band(-140, 200, -200, -30);
                rest({a}); stone(a, {K, -K});
                if (frame == 2) { dent(5, 46); return; }
                const Poly b = band(-140, 200, 31, 200); // 3: and the other side of a narrow strip
                rest({b}); stone(b, {-K, K});
            }
            return;
        }
        const V2 up = {K, -K};
        const Poly half = band(-140, 200, 0.3f, 140); // above a slant's foot
        auto foot = [&] {
            stone(band(-140, 33, 0, 22.7f), up);
            stone({{16.5f, 16.5f}, {23.6f, 10.4f}, {33.1f, 10.4f}, {47.6f, 24.9f}, {47.6f, 29.6f}, {29.6f, 29.6f}}, up);
            stone({{29.6f, 29.6f}, {52.3f, 29.6f}, {56.9f, 34.1f}, {45.5f, 45.5f}}, above);
            stone(band(91, 220, 0, 22.7f), up);
            stone(band(-140, 60, 22.7f, 38.7f), up);
            stone({{49.4f, 10.6f}, {90, 51.2f}, {90, 67.3f}, {47.6f, 24.9f}, {47.6f, 12.4f}}, up);
            stone(band(-140, 220, 38.7f, 54.7f), up); stone(band(-140, 220, 54.7f, 120), up);
            dent(30.4f, 18.6f, up); dent(36.8f, 23, up); dent(59, 12.6f, up); dent(59.6f, 45.6f, up);
        };
        auto lower = [&] { // the rows below a slant's edge
            stone(band(-140, 41, -24.5f, -8.5f), up); stone(band(-140, 62, -40.5f, -24.5f), up);
            stone({{10.8f, 51.2f}, {14.8f, 47.4f}, {23, 47.4f}, {110, 134.5f}, {110, 150.5f}}, up);
            stone(band(-140, 220, -120, -40.5f), up); stone(band(87, 220, -24.5f, -8.5f), up);
            dent(5.2f, 20, up); dent(10.6f, 58.6f, up);
        };
        switch (frame) {
        case 0: case 7: { // a wall
            sheet(joint);
            for (const Poly& q : std::initializer_list<Poly>{{{-20, -0.6f}, {16, -0.6f}, {16, 8.4f}, {-20, 8.4f}}, {{-20, 8.4f}, {16, 8.4f}, {16, 17.6f}, {9, 24.4f}, {-20, 24.4f}}, {{-20, 24.4f}, {9, 24.4f}, {16, 31}, {16, 40.5f}, {-20, 40.5f}},
                {{21, -0.6f}, {48, -0.6f}, {48, 16.5f}, {34.6f, 16.5f}, {21, 2.4f}}, {{16, 5.4f}, {19.6f, 2.4f}, {33.6f, 16.5f}, {16, 16.5f}}, {{16, 16.5f}, {48, 16.5f}, {48, 21}, {30.6f, 40.5f}, {16, 40.5f}}, {{31, 40.5f}, {43.4f, 26.8f}, {48, 31}, {48, 40.5f}},
                {{48, -0.6f}, {84, -0.6f}, {84, 8.4f}, {48, 8.4f}}, {{48, 8.4f}, {84, 8.4f}, {84, 24.4f}, {55, 24.4f}, {48, 18}}, {{55, 24.4f}, {84, 24.4f}, {84, 40.5f}, {48, 40.5f}, {48, 31}},
                {{-32, 40.5f}, {25.6f, 40.5f}, {32, 46.6f}, {32, 63.4f}, {-32, 63.4f}}, {{32, 40.5f}, {96, 40.5f}, {96, 63.4f}, {32, 63.4f}}}) stone(q);
            for (const V2& q : {V2{38, 4}, V2{57.4f, 16.6f}, V2{25.4f, 24}, V2{34.4f, 23}, V2{3.2f, 33.4f}, V2{21.4f, 47.4f}, V2{57.4f, 53.6f}}) dent(q.x, q.z);
            return;
        }
        case 1: case 2: // its foot on a slant, 2: with two stones fallen from it
            d.convex(half, joint); foot();
            if (frame == 2) {
                const Poly a = {{3.6f, 38.4f}, {15.6f, 26}, {20.6f, 26}, {22.4f, 29}, {22.4f, 38.4f}}, b = {{12.6f, 53}, {26.4f, 37.4f}, {32, 37.4f}, {50, 55.6f}, {50, 58.6f}, {46.6f, 62.4f}, {21, 62.4f}};
                for (const Poly* q : {&a, &b}) { Poly under = soft(*q, 3); for (V2& e : under) e = {e.x + 0.4f, e.z + 1}; d.convex(under, mul(ground, 0.7f)); d.convex(soft(*q, 3), joint); }
                stone(a, {-K, -K}); stone(b, up);
            }
            return;
        case 3: { // its upper edge on a slant, with a coping stone
            const Poly block = {{40.6f, 0.6f}, {63, 23}, {39.2f, 47.6f}, {23, 47.6f}, {8.2f, 32.8f}}, left = {{-60, -51.5f}, {16.2f, 24.7f}, {36, 5}, {-40, -71}}, right = {{39.3f, 47.7f}, {59, 28}, {120, 89}, {120, 128.5f}};
            d.convex(inset(block, -1.3f), joint); d.convex(band(-140, 220, -120, 31), joint);
            lower(); stone(left, up); stone(right, up); stone(block, up);
            lit({-6, -5}, {15, 16}); lit({23.4f, 23.4f}, {41, 41}); lit({48, 48}, {70, 70});
            dent(23, 33, up); dent(26.4f, 41, up);
            return;
        }
        case 4: // the whole of one
            sheet(joint); lower();
            stone(band(-140, 41, -8.5f, 0), up); stone(band(87, 220, -8.5f, 0), up); stone({{20.5f, 20.5f}, {43.5f, 43.5f}, {39.2f, 47.6f}, {23, 47.6f}, {8.2f, 32.8f}}, up);
            foot(); dent(23, 33, up); dent(26.4f, 41, up);
            return;
        case 5: // where two walls meet inside
            sheet(joint);
            for (const Poly& q : std::initializer_list<Poly>{{{0.6f, -20}, {23.4f, -20}, {23.4f, 26}, {16.6f, 32.4f}, {0.6f, 32.4f}}, {{23.4f, -20}, {39.5f, -20}, {39.5f, 9}, {31.6f, 16.5f}, {23.4f, 16.5f}}, {{39.5f, -20}, {55.5f, -20}, {55.5f, 9}, {48.6f, 16.5f}, {45, 16.5f}, {39.5f, 10}}}) stone(q, {1, 0});
            for (const Poly& q : std::initializer_list<Poly>{{{55.5f, -20}, {84, -20}, {84, 8.4f}, {55.5f, 8.4f}}, {{55.5f, 8.4f}, {84, 8.4f}, {84, 24.4f}, {54, 24.4f}, {48, 18.6f}, {48, 16.4f}}, {{23.4f, 16.5f}, {46.6f, 16.5f}, {46.6f, 21}, {29.4f, 40.5f}, {23.4f, 40.5f}}, {{30, 40.5f}, {42, 27}, {47, 31}, {47, 40.5f}},
                {{54, 24.4f}, {84, 24.4f}, {84, 40.5f}, {48, 40.5f}, {48, 31}}, {{0.6f, 32.4f}, {23.4f, 32.4f}, {31.6f, 46}, {31.6f, 63.4f}, {0.6f, 63.4f}}, {{31.6f, 40.5f}, {96, 40.5f}, {96, 63.4f}, {31.6f, 63.4f}}}) stone(q);
            dent(15.6f, 21, {1, 0}); dent(30.6f, 3.4f, {1, 0}); dent(57.4f, 16.6f); dent(21.4f, 47.4f); dent(57.4f, 53.6f);
            return;
        default: { // the corner of a step, the floor below it
            sheet(Rgb(lighter(face, 0.06f)));
            const Poly a = {{14.6f, -4}, {68, -4}, {68, 16.6f}, {14.6f, 16.6f}}, b = {{47, -4}, {68, -4}, {68, 41}, {47, 41}};
            for (const Poly* q : {&a, &b}) d.convex(inset(*q, -2.4f), mix(side, face, 0.35f));
            for (const Poly* q : {&a, &b}) d.convex(inset(*q, -1), side);
            for (const Poly* q : {&a, &b}) d.convex(*q, joint);
            for (const Poly& q : std::initializer_list<Poly>{{{21, -20}, {48, -20}, {48, 16.5f}, {34.6f, 16.5f}, {21, 2.4f}}, {{16, 5.4f}, {19.6f, 2.4f}, {33.6f, 16.5f}, {16, 16.5f}}, {{48, -20}, {84, -20}, {84, 8.4f}, {48, 8.4f}}, {{48, 8.4f}, {84, 8.4f}, {84, 24.4f}, {48, 24.4f}}, {{54, 24.4f}, {84, 24.4f}, {84, 40.5f}, {48, 40.5f}, {48, 30}}}) stone(q);
            lit({14, 20.4f}, {43, 20.4f}); lit({47, 44.4f}, {70, 44.4f});
            dent(38, 4); dent(57.4f, 16.6f); dent(38, 23); dent(58, 45.6f + 2);
            return;
        }
        }
    }
    case E_CLAY: case E_CLAY_FLOOR: case E_PAD_RING: case E_PAD_H: { // rounded clay, some of it under ice
        const Rgb earth = {206, 142, 74}, ice = {176, 192, 226}, white = {250, 250, 252};
        const bool icy = what == E_CLAY_FLOOR && frame > 1; // its floor
        auto brick = [&](const Poly& q, V2 up, int snow) { // snow: 1 some of it lies on the brick, 2 it is all under it
            const Rgb c = snow == 2 ? ice : earth, high = snow ? Rgb{250, 252, 255} : Rgb{255, 238, 188}, low = snow == 2 ? Rgb{112, 128, 176} : Rgb{136, 76, 32};
            const Poly a = inset(q, 0.4f), b = inset(q, 1.3f), m = inset(q, 2.2f);
            if (m.size() < 3) return;
            d.convex(soft(a, 5), mul(low, 0.72f));
            d.convex(soft(b, 4.8f), fade(b, up, c, low));
            Poly t = soft(m, 4.2f);
            for (V2& e : t) e = {e.x + up.x * 0.8f, e.z + up.z * 0.8f};
            d.convex(t, fade(m, up, mix(c, high, snow ? 0.8f : 0.5f), mix(c, low, snow == 1 ? 0.35f : 0.75f)));
            edges(inset(q, 4), up, 2.2f, 2.4f, mix(c, high, 0.7f));
            edges(inset(q, 3.8f), up, 1.1f, 3, lighter(high, 0.5f));
        };
        auto tile = [&](const Poly& q, int way) { // of the floor; way: its hollows run across it, down it, or it has none
            const Rgb c = icy ? Rgb{214, 222, 240} : Rgb{222, 170, 104}, low = icy ? Rgb{158, 172, 206} : Rgb{168, 104, 52}, high = icy ? Rgb{255, 255, 255} : Rgb{255, 232, 176};
            d.convex(soft(inset(q, 0.4f), 5), mul(low, 0.7f));
            const Poly body = soft(inset(q, 1.4f), 4.6f), was = d.within;
            d.convex(body, high);
            Poly keep = soft(inset(q, 2.6f), 3.8f);
            d.convex(keep, c);
            if (way < 2) {
                for (V2& e : keep) e = d.at(e);
                d.within = keep;
                float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
                for (const V2& e : q) { x0 = std::min(x0, e.x); x1 = std::max(x1, e.x); z0 = std::min(z0, e.z); z1 = std::max(z1, e.z); }
                const float s = way ? x0 : z0, t = way ? x1 : z1, m = (s + t) / 2;
                auto shade = [&](float a, float b, Rgb from, Rgb to) { if (way) d.box(a, z0, b, z1, 0, Tone(from, to, {a, 0}, {b, 0})); else d.box(x0, a, x1, b, 0, Tone(from, to, {0, a}, {0, b})); };
                shade(s, s + 6.5f, c, mix(c, low, 0.85f)); shade(s + 6.5f, m, mix(c, low, 0.85f), lighter(c, 0.12f));
                shade(m, t - 6.5f, lighter(c, 0.12f), mix(c, low, 0.85f)); shade(t - 6.5f, t, mix(c, low, 0.85f), c);
                d.within = was;
            }
        };
        auto floor = [&] {
            sheet(icy ? Rgb{88, 98, 142} : Rgb{92, 46, 18});
            for (int k = 0; k < 9; k++) { const float x = -16 + 32 * (float)(k % 3), z = -16 + 32 * (float)(k / 3); tile({{x, z}, {x + 32, z}, {x + 32, z + 32}, {x, z + 32}}, k == 4 || k == 1 || k == 7 ? 0 : k == 3 || k == 5 ? 1 : 2); }
        };
        const V2 up = {-K, -K};
        auto corner = [&](int first, int second) { // the floor with a wall's upper edge across it
            d.convex(band(63, 220, -160, 160), Rgb{92, 46, 18});
            for (float c : {-93.f, -47.f, -1.f, 45.f, 91.f}) brick(band(63.5f, 79.5f, c, c + 46), up, first);
            for (float c : {-70.f, -24.f, 22.f, 68.f}) brick(band(79.5f, 95.5f, c, c + 46), up, second);
            for (float c : {-47.f, -1.f, 45.f}) brick(band(95.5f, 111.5f, c, c + 46), up, 0);
            for (float c : {-24.f, 22.f}) brick(band(111.5f, 127.5f, c, c + 46), up, 0);
        };
        if (what == E_CLAY) {
            const bool snowy = frame > 1;
            if (!(frame & 1)) { // a wall
                sheet(Rgb{84, 40, 16});
                for (int k = 0; k < 4; k++) for (int i = -1; i < 3; i++) { const float x = 32 * (float)i + (k & 1 ? 0 : 16), z = 16 * (float)k; brick({{x, z}, {x + 32, z}, {x + 32, z + 16}, {x, z + 16}}, above, snowy ? std::max(0, 2 - k) : 0); }
                return;
            }
            d.convex(band(-60, 64, -160, 160), Rgb{84, 40, 16}); // its foot on a slant
            for (int k = 0; k < 4; k++) for (int i = -2; i < 3; i++) { const float c = 46 * (float)i + (k & 1 ? 0 : 23); brick(band(16 * (float)k, 16 * (float)k + 16, c, c + 46), up, snowy ? std::max(0, 2 - k) : 0); }
            return;
        }
        if (what == E_PAD_RING && frame == 2) d.turn = 3.1415927f;
        floor();
        if (what == E_CLAY_FLOOR) { if (frame & 1) corner(icy ? 2 : 0, icy ? 1 : 0); return; }
        const Rgb line = {92, 46, 18};
        if (what == E_PAD_RING) { // a white circle, five squares wide
            if (frame == 2) corner(0, 0);
            d.turn = 0;
            const float x = 32 + 64 * (float)frame, from = frame == 0 ? 246 : frame == 1 ? 215 : 210, to = frame == 0 ? 294 : frame == 1 ? 262 : 240;
            const int n = 12;
            for (int pass = 0; pass < 2; pass++) for (int k = 0; k < n; k++) {
                const float a = (from + (to - from) * (float)k / n) * 0.0174533f, b = (from + (to - from) * (float)(k + 1) / n) * 0.0174533f, r = pass ? 137.4f : 136.2f, s = pass ? 153.8f : 155;
                d.convex({{x + r * std::cos(a), 160 + r * std::sin(a)}, {x + s * std::cos(a), 160 + s * std::sin(a)}, {x + s * std::cos(b), 160 + s * std::sin(b)}, {x + r * std::cos(b), 160 + r * std::sin(b)}}, pass ? white : line);
            }
            return;
        }
        const Rgb dark = {60, 36, 18}; // and the H in it
        if (frame) { d.box(0, -1, 25.2f, frame == 2 ? 64 : 65, 0, dark); }
        if (frame < 2) d.box(frame ? 20 : -1, 20, 65, 44, 0, dark);
        if (frame) d.box(5, -1, 21, frame == 2 ? 59 : 65, 0, white);
        if (frame < 2) d.box(frame ? 20 : -1, 24, 65, 40, 0, white);
        return;
    }
    case E_HOUSE: { // small bricks of many colours
        const Rgb dark = {58, 36, 18};
        auto brick = [&](const Poly& q, V2 up, float r = 1.8f) { // its colour the mean of what its picture has there
            const Poly body = inset(q, 1.6f);
            if (body.size() < 3) return;
            float x0 = 64, x1 = 0, z0 = 64, z1 = 0;
            for (const V2& e : body) { x0 = std::min(x0, e.x); x1 = std::max(x1, e.x); z0 = std::min(z0, e.z); z1 = std::max(z1, e.z); }
            Rgb c = {0, 0, 0};
            float n = 0;
            for (int v = std::max(0, (int)z0); v < std::min(64.f, z1); v++) for (int u = std::max(0, (int)x0); u < std::min(64.f, x1); u++) {
                bool in = true;
                for (size_t i = 0; i < body.size() && in; i++) in = turn_of(body[i], body[(i + 1) % body.size()], {(float)u + 0.5f, (float)v + 0.5f}) >= 0;
                const Rgb& k = pic.pal[pic.t[v][u]];
                if (in && k.r + k.g + k.b > 200) { c = {c.r + k.r, c.g + k.g, c.b + k.b}; n++; }
            }
            if (!n) return;
            c = richer(mul(c, 1 / n), 1.15f, 0);
            const bool warm = c.r > c.b + 100; // the yellow ones have orange sides
            if (warm) c = mix(c, {248, 186, 24}, 0.6f);
            const Poly a = inset(q, 0.8f), b = inset(q, 1.9f);
            if (b.size() < 3) return;
            d.convex(soft(a, r), warm ? Rgb{198, 112, 14} : mix(mul(c, 0.62f), dark, 0.16f));
            d.convex(soft(b, r), fade(b, up, lighter(c, 0.22f), mul(c, warm ? 0.96f : 0.9f)));
            const bool thin = inset(q, 4.2f).size() < 3;
            edges(inset(q, thin ? 2.3f : 2.6f), up, thin ? 0.9f : 1.3f, 1.5f, lighter(c, thin ? 0.55f : 0.8f));
        };
        auto box = [](float x0, float z0, float x1, float z1) { return Poly{{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}; };
        auto ends = [&](float z0, float z1, float crest) { // a row on end, half in the next square; the light where it bends down
            for (int k = 0; k < 5; k++) { const float x = 16 * (float)k; brick(box(x - 8, z0, x + 8, z1), above, 2.4f); if (crest > 0) d.line({x - 4.4f, crest}, {x + 4.4f, crest}, 1.5f, Rgb{255, 246, 214}); }
        };
        const V2 up = {-K, -K};
        switch (frame) {
        case 0: // a wall
            sheet(dark);
            ends(-16, 15.5f, 2.8f);
            for (const Poly& q : {box(-20, 15.5f, 16, 23.5f), box(16, 15.5f, 39.6f, 23.5f), box(39.6f, 15.5f, 84, 23.5f), box(0.4f, 23.5f, 31.6f, 39.6f), box(31.6f, 23.5f, 63.4f, 31.5f), box(31.6f, 31.5f, 41.6f, 39.6f), box(41.6f, 31.5f, 63.4f, 47.5f), box(0.4f, 39.6f, 24, 47.5f), box(24, 39.6f, 41.6f, 47.5f),
                box(-20, 47.5f, 16, 55.5f), box(16, 47.5f, 37.6f, 63.4f), box(37.6f, 47.5f, 84, 55.5f), box(0.4f, 55.5f, 16, 63.4f), box(37.6f, 55.5f, 49.6f, 63.4f), box(49.6f, 55.5f, 63.4f, 63.4f)}) brick(q, above);
            return;
        case 1: // its foot on a slant
            d.convex(band(-60, 64, -160, 160), dark);
            for (const Poly& q : {band(-60, 16.5f, -80, 80), band(16.5f, 24.5f, -80, 23.5f), band(16.5f, 24.5f, 23.5f, 80), band(24.5f, 32.5f, -80, 1), band(24.5f, 32.5f, 1, 25), band(24.5f, 32.5f, 25, 80), band(32.5f, 40.5f, -80, -13), band(32.5f, 48.5f, -13, 14), band(32.5f, 40.5f, 14, 80), band(40.5f, 48.5f, -80, -13), band(40.5f, 48.5f, 14, 80),
                band(48.5f, 56, -80, -29), band(48.5f, 63.6f, -29, 2.6f), band(48.5f, 56, 2.6f, 25), band(48.5f, 56, 25, 80), band(56, 63.6f, -80, -29), band(56, 63.6f, 2.6f, 41), band(56, 63.6f, 41, 80)}) brick(q, up);
            return;
        case 2: { // its upper edge across a paving
            const Rgb brown = pic.at(24, 16), tan = pic.at(62, 11);
            sheet(brown);
            for (const Poly& q : {band(-60, 16.5f, -80, 80), Poly{{48.5f, -20}, {90, -20}, {90, 20}, {48.5f, 20}}, Poly{{-20, 48.5f}, {20, 48.5f}, {20, 90}, {-20, 90}}}) { d.convex(q, dark); d.convex(inset(q, 0.9f), tan); }
            d.convex(band(48, 220, -40.5f, 40.5f), dark); d.convex(band(78, 220, -160, 160), dark);
            for (int k = 0; k < 4; k++) brick(band(50, 79.4f, 20 * (float)k - 40, 20 * (float)k - 20), up, 3.4f);
            for (const Poly& q : {band(79.4f, 87, -80, -21), band(79.4f, 87, -21, 21), band(79.4f, 87, 21, 80), band(87, 95, -80, -9), band(87, 103, -9, 16), band(87, 95, 16, 34), band(87, 95, 34, 80), band(95, 103, -80, -28), band(95, 103, -28, -9), band(95, 103, 16, 80),
                band(103, 111, -80, -21), band(103, 111, -21, 80), band(111, 119, -80, 80), band(119, 140, -80, 80)}) brick(q, up);
            return;
        }
        case 3: { // the left half of its door
            sheet(dark);
            for (const Poly& q : {box(-8, -0.6f, 8, 15.5f), Poly{{8, -0.6f}, {24, -0.6f}, {24, 7}, {17, 10}, {14, 15.5f}, {8, 15.5f}}, box(24, -0.6f, 40, 5.4f), Poly{{31.6f, 5.6f}, {40, -0.6f}, {56, -0.6f}, {56, 15.5f}, {44.6f, 15.5f}}, box(56, -0.6f, 84, 15.5f), box(-20, 15.5f, 7, 23.5f)}) brick(q, above);
            const Poly all = d.within; // its arch and its post, of grey stone
            d.poly({{44, 16}, {65, 16}, {65, 65}, {31.4f, 65}, {31.4f, 24}}, Rgb{34, 22, 14});
            for (const Poly& q : {Poly{{15.6f, 13.6f}, {21.6f, 7}, {34, 7}, {45, 15}, {42, 19.6f}, {30, 18}}, Poly{{6, 21.6f}, {12, 14.6f}, {16, 14}, {34, 19}, {32.4f, 23.5f}, {8, 23.5f}}, box(1, 23.5f, 10, 38), box(9.4f, 23.5f, 31.6f, 31.6f), box(14, 31.6f, 32.4f, 39.6f), box(9.4f, 39.6f, 31.6f, 47.5f), box(14, 47.5f, 32.4f, 55.5f), box(9.4f, 55.5f, 31.6f, 63.4f), box(1, 39.6f, 9.4f, 47.5f), box(-20, 47.5f, 14, 55.5f), box(1, 55.5f, 9.4f, 63.4f)}) brick(q, above, 2.4f);
            d.within = all;
            return;
        }
        case 5: // a path between two rows on end
            sheet(dark);
            d.box(0, 16.4f, 64, 47.6f, 0, pic.at(32, 32));
            ends(-16, 15.6f, -9); ends(48.4f, 80, -9);
            return;
        default: // along a road
            d.box(-1, 9, 65, 15, 0, Rgb{245, 217, 48});
            d.box(-1, 32, 65, 65, 0, dark);
            ends(33, 80, -9);
            return;
        }
    }
    case E_GOLD: { // frame: 0 a wall with a sign cut through it, 1 its foot on a slant, 2 its floor, 3 a wall with an eye to come
        const Rgb gold = {252, 224, 34}, pale = {255, 247, 204}, seam = {196, 146, 34}, ochre = {236, 190, 38};
        auto block = [&](const Poly& q, Rgb c, V2 up = {0, -1}) {
            const Poly b = inset(q, 2.4f);
            d.convex(soft(inset(q, 0.9f), 2.6f), mix(seam, c, 0.4f));
            if (b.size() < 3) return;
            d.convex(soft(b, 2.2f), fade(b, up, lighter(c, 0.18f), mix(c, ochre, 0.55f)));
            edges(inset(q, 3), up, 1.6f, 1.8f, lighter(c, 0.72f));
        };
        auto box = [](float x0, float z0, float x1, float z1) { return Poly{{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}; };
        if (frame == 1) {
            const V2 up = {K, -K};
            d.convex(band(-60, 200, 0, 140), seam);
            for (const Poly& q : {band(-80, 64, 0.2f, 20.6f), band(64, 220, 0.2f, 20.6f), band(-80, 220, 20.6f, 52.6f)}) block(q, ochre, up);
            block(band(-80, 220, 52.6f, 140), gold, up);
            return;
        }
        sheet(seam);
        if (frame == 2) {
            for (const Poly& q : std::initializer_list<Poly>{{{-20, -20}, {12, -20}, {12, 13}, {-20, 13}}, {{12, -20}, {48, -20}, {46, 14}, {40, 28}, {28, 26}, {12, 17}}, {{48, -20}, {84, -20}, {84, 13}, {50, 13}}, {{-20, 16}, {8, 16}, {26, 27}, {2, 47}, {-20, 47}}, {{50, 14}, {84, 14}, {84, 47}, {44, 47}, {42, 28}}, {{28, 28}, {40, 30}, {43, 62}, {42, 84}, {15, 84}, {14, 58}, {4, 48}}, {{-20, 50}, {4, 50}, {13, 60}, {13, 84}, {-20, 84}}, {{44, 49}, {84, 49}, {84, 84}, {44, 84}}}) block(q, q[0].x < 0 || q[0].x > 47 ? pale : gold);
            return;
        }
        for (float x : {-16.f, 16.f, 48.f}) block(box(x, -20, x + 32, 6.6f), pale);
        if (frame == 0) {
            block(box(-20, 7.6f, 16, 24.6f), gold); block(box(-20, 24.6f, 16, 41), gold); block(box(16, 7.6f, 48, 41), gold);
            const Rgb deep = {126, 90, 22}; // what is cut out goes back into the shade
            d.poly({{34, 8}, {66, 8}, {66, 40}, {42.6f, 40}, {42.6f, 21}, {34, 13}}, mul(deep, 0.8f));
            d.poly({{36, 11.4f}, {66, 11.4f}, {66, 40}, {43.6f, 40}, {43.6f, 20}, {36, 13}}, Tone(mul(deep, 0.86f), deep, {0, 11}, {0, 40}));
            d.box(53, 16.6f, 66, 40, 1.4f, mul(seam, 0.9f)); d.box(54.2f, 17.6f, 66, 40, 1.2f, Tone(ochre, gold, {54, 0}, {66, 0}));
            d.box(33.6f, 33, 41.6f, 35.6f, 1, pale);
        } else block(box(-20, 38, 16, 84), ochre);
        if (frame == 0) { block(box(-32, 41, 32, 63.4f), gold); block(box(32, 41, 96, 63.4f), gold); }
        else block(box(16, 54, 96, 84), ochre);
        return;
    }
    case E_SNOW_BRIDGE: { // riveted planks of steel with a red rail under snow; frame: 0 its planks, 1 its rail, 2 both on a slant, 3 planks on one, 4 their edge, 5 the rail's
        const Rgb seam = {66, 88, 114}, steel = {118, 150, 186}, bright = {200, 222, 234}, snow = {248, 251, 253}, red = {172, 80, 74}, wine = {112, 42, 18}, gap = {66, 28, 8};
        auto on = [](float a, float c) { return V2{(a + c) / 2, (a - c) / 2}; };
        auto plank = [&](V2 a, V2 b, float w) { // from a to b, w to either side
            const float l = std::hypot(b.x - a.x, b.z - a.z), x = (b.x - a.x) / l, z = (b.z - a.z) / l;
            auto at = [&](float along, float off) { return V2{a.x + x * along - z * off, a.z + z * along + x * off}; };
            for (float s : {-1.f, 1.f}) d.convex({at(0.7f, 0), at(l - 0.7f, 0), at(l - 0.7f, s * (w - 1)), at(0.7f, s * (w - 1))}, Tone(mix(steel, bright, 0.35f), mix(steel, seam, 0.6f), at(0, 0), at(0, s * (w - 1))));
            if (w > 8) { d.line(at(13, 0), at(l - 23, 0), w * 0.72f, mix(steel, bright, 0.75f)); d.line(at(14, 0), at(l - 24, 0), w * 0.34f, snow); }
        };
        auto rivet = [&](V2 q) { d.disc(q.x, q.z, 4.3f, gap); d.disc(q.x, q.z, 3.4f, red); d.disc(q.x, q.z, 2.5f, Tone(snow, bright, {q.x - 2, q.z - 2}, {q.x + 2, q.z + 2})); };
        auto bulge = [&](float x, float z, float a, float b) { // a rounded piece of the rail
            const Rgb pink = {206, 128, 130};
            d.oval(x, z, a, b, wine);
            d.oval(x, z, a - 1.4f, b - 1.4f, Tone(mix(red, pink, 0.3f), mix(red, wine, 0.35f), {x, z - b}, {x, z + b}));
            d.oval(x, z, a * 0.68f, b * 0.68f, mix(red, pink, 0.55f));
            d.oval(x, z, a * 0.42f, b * 0.42f, mix(pink, snow, 0.35f));
        };
        auto cap = [&](V2 a, V2 b, float w) { // the snow on it
            for (int k = 0; k < 2; k++) {
                const float o = k ? 0 : 1.4f;
                const Rgb c = k ? snow : Rgb{150, 164, 188};
                d.line({a.x, a.z + o}, {b.x, b.z + o}, w, c); d.disc(a.x, a.z + o, w * 0.78f, c); d.disc(b.x, b.z + o, w * 0.78f, c);
            }
        };
        const Poly all = d.within;
        if (frame == 0) {
            sheet(seam);
            for (float x : {16.f, 48.f}) { plank({x, 0}, {x, 64}, 16); rivet({x, 54.4f}); }
            return;
        }
        if (frame == 1) {
            sheet(gap);
            for (float x : {0.f, 64.f}) bulge(x, 43, 14.6f, 24);
            for (float z : {17.6f, 46.4f}) {
                d.box(1, z - 6, 63, z + 6, 6, wine);
                d.box(2.4f, z - 4.8f, 61.6f, z + 4.8f, 4.8f, Tone({208, 132, 134}, mix(red, wine, 0.3f), {0, z - 5}, {0, z + 5}));
                d.box(19, z - 2.6f, 45, z, 1.3f, Rgb{226, 184, 186});
            }
            cap({7, 38.6f}, {57, 38.6f}, 6);
            d.box(0, 0, 64, 11.4f, 0, seam);
            for (float x : {16.f, 48.f}) { plank({x, -40}, {x, 11}, 16); d.box(x - 4, 0, x + 4, 7, 2, mix(steel, bright, 0.85f)); }
            d.box(16, 60.6f, 48, 64, 0, bright);
            return;
        }
        if (frame == 2 || frame == 5) { // the rail: half of it lies in the square below
            d.within = frame == 2 ? Poly{{0, 11}, {53, 64}, {0, 64}} : Poly{{0, 0}, {64, 0}, {64, 64}};
            sheet(gap);
            if (frame == 2) { bulge(0, 38, 16, 24); bulge(31, 64, 25, 14); cap({11, 41}, {24, 54}, 5); }
            else { bulge(31, 0, 25, 14); bulge(64, 38, 16, 24); d.line({-4, -4}, {68, 68}, 3, wine); d.convex(band(-60, 220, 53, 140), seam); }
            d.within = all;
            if (frame == 5) return;
        }
        d.within = frame == 2 ? Poly{{0, 0}, {64, 0}, {64, 64}, {53, 64}, {0, 11}} : frame == 4 ? Poly{{0, 0}, {64, 64}, {0, 64}} : all;
        sheet(seam);
        auto row = [&](float c, float joint) { for (float a : {joint - 128, joint}) plank(on(a, c), on(a + 128, c), 11.3f); };
        if (frame == 2) {
            row(16, 65); row(48, 106); plank(on(-40, -5.5f), on(200, -5.5f), 4);
            rivet(on(40, 16)); rivet(on(87, 16));
        } else {
            row(-16, 42); row(-48, 21);
            rivet(on(29, -16)); rivet(on(64, -16));
            if (frame == 3) { row(16, 85); row(48, 106); rivet(on(68, 16)); rivet(on(99, 16)); }
        }
        d.within = all;
        return;
    }
    default: { // E_COUNTRY: field stone under the grass's edge; frame: 0 a wall, 1 with its stones level, 2 with an end, 3 on a slant
        const Rgb cream = pic.at(frame == 2 ? 40 : frame == 1 ? 32 : frame == 3 ? 6 : 32, frame == 2 ? 28 : frame == 1 ? 40 : frame == 3 ? 44 : 28), seam = mul(cream, 0.52f), rim = mul(ground, 0.62f);
        auto block = [&](const Poly& q, V2 up = {0, -1}) {
            const Poly b = inset(q, 2.6f);
            d.convex(soft(inset(q, 1), 2.8f), mix(seam, cream, 0.45f));
            if (b.size() < 3) return;
            d.convex(soft(b, 2.4f), fade(b, up, lighter(cream, 0.3f), mul(cream, 0.93f)));
            edges(inset(q, 3.2f), up, 1.5f, 1.8f, lighter(cream, 0.7f));
        };
        auto box = [](float x0, float z0, float x1, float z1) { return Poly{{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}; };
        auto tuft = [&](float x, float z, float r, int pass) { d.disc(x, z, pass ? r - 1.1f : r, pass ? ground : rim); };
        if (frame == 3) {
            const V2 up = {K, -K};
            d.convex(band(-60, 200, -140, 1), seam);
            for (const Poly& q : {band(-80, 34, -23, 1), band(34, 92, -23, 1), band(92, 220, -23, 1), band(-80, 62, -39, -23), band(62, 220, -39, -23), band(-80, 220, -55, -39), band(-80, 220, -140, -55)}) block(q, up);
            for (int pass = 0; pass < 2; pass++) {
                d.convex(band(-60, 220, pass ? -4.f : -5.f, 140), pass ? ground : rim);
                for (int k = -1; k < 6; k++) tuft(5.6f + 11.3f * (float)k + 1, 5.6f + 11.3f * (float)k + 5.4f, k & 1 ? 8 : 6.4f, pass);
            }
            return;
        }
        d.box(-1, 6, 65, 65, 0, seam);
        const float x0 = frame == 2 ? 11 : -20;
        if (frame == 1) for (const Poly& q : {box(-20, -12, 16, 24.4f), box(-20, 24.4f, 16, 40.5f), box(-20, 40.5f, 16, 63), box(16, 0, 48, 32), box(16, 32, 48, 63), box(48, -12, 84, 24.4f), box(48, 24.4f, 84, 40.5f), box(48, 40.5f, 84, 63)}) block(q);
        else for (const Poly& q : {box(x0, 8, 16, 24.4f), box(x0, 24.4f, 16, 40.5f), box(16, 0, 48, 16.4f), box(16, 16.4f, 48, 40.5f), box(48, 0, 84, 24.4f), box(48, 24.4f, 84, 40.5f), box(x0 < 0 ? -32 : 9, 40.5f, 32, 63), box(32, 40.5f, 96, 63)}) block(q);
        for (int pass = 0; pass < 2; pass++) {
            d.box(-1, -1, 65, pass ? 6.6f : 7.7f, 0, pass ? ground : rim);
            if (frame == 2) d.box(-1, -1, pass ? 6.6f : 7.7f, 65, 0, pass ? ground : rim);
            for (int k = 0; k < 5; k++) { // half circles hang over it, alike at both sides of the square
                const float a = 16 * (float)k;
                tuft(a, 3.4f, 7.6f, pass); tuft(a + 8, 5, 8.2f, pass);
                if (frame == 2) { tuft(3.4f, a, 7.6f, pass); tuft(5, a + 8, 8.2f, pass); }
            }
        }
        return;
    }
    }
}

} // namespace hdp
