// hd_face.h - trial of the HD look (TB_HD): rock and earth, painted on their own faces and not from above. The game has three
// shapes of them (a side, a corner that stands out, one that goes in: k_rocks in hd_land.cpp), each with its rim and its foot
// at the same places of the picture, so that they meet from square to square and lie on the edges of the game's own ground.
// Included by hd_land.cpp alone.
//
// A place on a face is (a, b): a goes from one side to the other, b from the top, 0, down to the foot, 1.
#pragma once

struct Face { // one square's
    int x, z;
    char shape;
    V2 at[4];      // where the picture's corners lie in the square; a corner to the right is turned to be one to the left
    float drop[2]; // how far it falls along its two sides
    V2 of(float a, float b) const {
        V2 q = shape == '=' ? V2{a, b} : shape == 'a' ? V2{b * (1 - a), b * a} : V2{1 - a + b * a, a + b * (1 - a)};
        return {at[0].x + (at[1].x - at[0].x) * q.x + (at[2].x - at[0].x) * q.z, at[0].z + (at[1].z - at[0].z) * q.x + (at[2].z - at[0].z) * q.z};
    }
};
bool face_of(int x, int z, Face& f) {
    if (x < 0 || z < 0 || x >= N || z >= N || !s.wall[z][x] || s.look[z][x].shape == ' ') return false;
    f.x = x; f.z = z;
    f.shape = s.look[z][x].shape;
    const bool turned = is(f.shape, "bd");
    if (turned) f.shape--;
    for (int c = 0; c < 4; c++) f.at[s.turn[z][x][c] ^ (turned ? 1 : 0)] = {(float)(c & 1), (float)(c >> 1)};
    for (int k = 0; k < 2; k++) {
        const V2 t = f.of((float)k, 0), b = f.of((float)k, 1);
        f.drop[k] = s.h[z + (int)t.z][x + (int)t.x] - s.h[z + (int)b.z][x + (int)b.x];
    }
    return true;
}
V2 fall_of(const Face& f) { // the way up, as long as it is steep
    const V2 t = f.of(0.5f, 0), b = f.of(0.5f, 1), up = {t.x - b.x, t.z - b.z};
    const float rise = std::max(0.f, (f.drop[0] + f.drop[1]) / 2) * (f.shape == '=' ? 1.f : 2.f); // the middle of a corner is half as wide as its diagonal
    return {up.x * rise, up.z * rise};
}
int beside_face(const Face& f, int k, Face& o) { // the face that goes on past its side k, with the same top and foot there: which of its sides that is, or -1
    const V2 t = f.of((float)k, 0), b = f.of((float)k, 1);
    const bool upright = t.x == b.x; // the side runs along z
    const int i = f.x + (upright ? (t.x > 0.5f ? 1 : -1) : 0), j = f.z + (upright ? 0 : (t.z > 0.5f ? 1 : -1));
    if (!face_of(i, j, o)) return -1;
    for (int e = 0; e < 2; e++) {
        const V2 ot = o.of((float)e, 0), ob = o.of((float)e, 1);
        if (ot.x + i == t.x + f.x && ot.z + j == t.z + f.z && ob.x + i == b.x + f.x && ob.z + j == b.z + f.z) return e;
    }
    return -1;
}

const bool ROUND_RIM = true; // the rim turns its corners in arcs; without, it follows the game's own edges
float length_of(float drop) { return std::sqrt(1 + std::max(0.f, drop) * std::max(0.f, drop)); }
float brim_of(float len) { return std::min(0.24f, 0.50f / len); } // how far down the rim hangs
struct Top { V2 a, b; bool round; }; // a flat one of a square or two, high up: its rim is one round shape. The corners it lies between
Top top_of(int x, int z) {
    std::vector<std::array<int, 2>> at = {{x, z}};
    int x0 = x, x1 = x, z0 = z, z1 = z;
    float fall = 0;
    for (size_t i = 0; i < at.size(); i++) for (int k = 0; k < 4; k++) {
        const int a = at[i][0] + (k == 0) - (k == 1), b = at[i][1] + (k == 2) - (k == 3);
        if (a < 0 || b < 0 || a > N || b > N) return {{}, {}, false}; // at the map's edge
        if (const float h = s.h[at[i][1]][at[i][0]] - s.h[b][a]; std::fabs(h) > 0.12f) { if (h < 0) return {{}, {}, false}; fall = std::max(fall, h); continue; }
        if (std::count(at.begin(), at.end(), std::array<int, 2>{a, b})) continue;
        at.push_back({a, b});
        if (at.size() > 6) return {{}, {}, false};
        x0 = std::min(x0, a); x1 = std::max(x1, a); z0 = std::min(z0, b); z1 = std::max(z1, b);
    }
    for (int j = z0 - 1; j <= z1; j++) for (int i = x0 - 1; i <= x1; i++) if (is(s.look[j][i].shape, "cd")) return {{}, {}, false}; // a wall goes on from it
    return {{(float)x0, (float)z0}, {(float)x1, (float)z1}, x1 > x0 && z1 > z0 && (int)at.size() == (x1 - x0 + 1) * (z1 - z0 + 1) && fall > 1.6f};
}
float round_rim(const Top& t, V2 from, V2 to) { // where the way down leaves it: it hangs 0.3 over its sides, with corners of 0.8
    const float w = (t.b.x - t.a.x) / 2 - 0.5f, h = (t.b.z - t.a.z) / 2 - 0.5f; // what is left of its sides
    auto out = [&](float b) {
        const float x = std::fabs(from.x + (to.x - from.x) * b - (t.a.x + t.b.x) / 2) - w, z = std::fabs(from.z + (to.z - from.z) * b - (t.a.z + t.b.z) / 2) - h;
        return std::hypot(std::max(x, 0.f), std::max(z, 0.f)) + std::min(std::max(x, z), 0.f) > 0.8f;
    };
    float in = 0, past = 1;
    for (int i = 0; i < 12; i++) (out((in + past) / 2) ? past : in) = (in + past) / 2;
    return in;
}
bool on_corner(const Face& f) { // one that stands out between two straight sides has its rim round its corner, else straight across it, as on a high one, down which the corner would hang
    if (std::max(f.drop[0], f.drop[1]) > 1.6f) return false;
    Face o;
    for (int k = 0; k < 2; k++) if (f.shape != 'a' || (beside_face(f, k, o) >= 0 && o.shape != '=')) return false;
    return true;
}

const float FALL = 0.3f; // on a steep face the arcs that pull the rim up are drawn out, but not as much as the face is; those that push it down are not
struct Bend { V2 at, da, db, c; float t, r; }; // a corner of the rim, the ways from it, and the arc it is turned in, which begins t from it
void bends_of(const Face& f, std::vector<Bend>& to) { // those near that face, in its square's own measure
    struct Corner { V2 at, up; float len; bool square = false; }; // up: from the foot of that side
    auto square_corner = [&](const Face& q) { // where the rims of the straight sides beside a corner would meet
        const V2 t = q.of(0, 0), a = q.of(0, 1), b = q.of(1, 1);
        const float la = length_of(q.drop[0]), lb = length_of(q.drop[1]), ka = brim_of(la), kb = brim_of(lb);
        return Corner{{q.x - f.x + t.x + (a.x - t.x) * ka + (b.x - t.x) * kb, q.z - f.z + t.z + (a.z - t.z) * ka + (b.z - t.z) * kb}, {2 * t.x - a.x - b.x, 2 * t.z - a.z - b.z}, (la + lb) / 2, true};
    };
    std::vector<Corner> v; // the rim's corners from a few faces before it to a few after it
    for (int k = 0; k < 2; k++) {
        std::vector<Corner> way;
        Face at = f;
        int side = k;
        for (int n = 0; n < 4; n++) {
            const float len = length_of(at.drop[side]);
            const V2 q = at.of((float)side, brim_of(len)), t = at.of((float)side, 0), b = at.of((float)side, 1);
            way.push_back({{q.x + at.x - f.x, q.z + at.z - f.z}, {t.x - b.x, t.z - b.z}, len});
            Face o;
            const int e = beside_face(at, side, o);
            if (e < 0) break;
            at = o; side = 1 - e;
            if (on_corner(o)) way.push_back(square_corner(o));
        }
        if (k && on_corner(f)) v.push_back(square_corner(f));
        if (!k) v.assign(way.rbegin(), way.rend()); else v.insert(v.end(), way.begin(), way.end());
    }
    auto way = [](V2 a, V2 b, float& l) { l = std::hypot(b.x - a.x, b.z - a.z); return V2{(b.x - a.x) / l, (b.z - a.z) / l}; };
    for (size_t i = 1; i + 1 < v.size(); ) { // what goes straight on is one
        float l;
        const V2 a = way(v[i - 1].at, v[i].at, l), b = way(v[i].at, v[i + 1].at, l);
        if (a.x * b.x + a.z * b.z > 0.9995f) v.erase(v.begin() + (long)i); else i++;
    }
    for (size_t i = 1; i + 1 < v.size(); i++) {
        float la, lb;
        const V2 a = way(v[i].at, v[i - 1].at, la), b = way(v[i].at, v[i + 1].at, lb);
        const float half = std::acos(std::clamp(a.x * b.x + a.z * b.z, -1.f, 1.f)) / 2; // of the angle between the two
        if (half > 1.55f || half < 0.3f) continue;
        float t = std::min({0.8f, la / 2, lb / 2});
        if (v[i].square) t = std::min(t, 2.6f * brim_of(v[i].len));
        else if ((a.x + b.x) * v[i].up.x + (a.z + b.z) * v[i].up.z > 0) t = std::min(t, 0.75f * brim_of(v[i].len) * std::pow(v[i].len, FALL) / std::tan((3.1416f - 2 * half) / 4)); // it stays below the face's top
        else t = std::min(t, 0.2f / std::tan((3.1416f - 2 * half) / 4)); // nor hangs down far
        const float far = t / std::cos(half) / std::hypot(a.x + b.x, a.z + b.z);
        to.push_back({v[i].at, a, b, {v[i].at.x + (a.x + b.x) * far, v[i].at.z + (a.z + b.z) * far}, t, t * std::tan(half)});
    }
}

bool on_ground(const Face& f) { // whether ground lies at its foot, not another wall
    if (f.shape != '=') return true;
    const V2 b = f.of(0.5f, 1), t = f.of(0.5f, 0);
    const int i = f.x + (int)std::lround(b.x - t.x), j = f.z + (int)std::lround(b.z - t.z);
    return i < 0 || j < 0 || i >= N || j >= N || !s.wall[j][i] || !s_half[j][i][second_half(i, j, {0.5f - (b.x - t.x) * 0.45f, 0.5f - (b.z - t.z) * 0.45f})];
}
float foot_past(const Face& f, float a) { // how far out on the ground the border along its foot lies there; -0.032 when it is all on the face, 0.34 when none of it is
    if (const V2 b = f.of(0.5f, 1), t = f.of(0.5f, 0); f.shape == '=') { // against something built nothing of it shows
        const int i = f.x + (int)std::lround(b.x - t.x), j = f.z + (int)std::lround(b.z - t.z);
        if (i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i] && is(s.what[j][i].kind, BUILT)) return 0.34f;
        if (Face o; face_of(i, j, o) && o.shape == '=' && std::hypot(i + o.of(0.5f, 1).x - f.x - b.x, j + o.of(0.5f, 1).z - f.z - b.z) < 0.1f) return 0.34f; // nor where two banks meet foot to foot
    }
    const V2 q = f.of(std::clamp(a, 0.02f, 0.98f), 0.999f);
    const Off o = off(FOOT, (float)f.x + q.x, (float)f.z + q.z);
    if (!on_ground(f) || !o.by || std::fabs(o.f) >= 0.3f) return f.shape == 'c' ? 0.34f : -0.032f;
    return o.past ? 0.34f : std::clamp(o.f + apron(s.what[f.z][f.x]), -0.032f, 0.34f);
}

template <class U> void paint_face(Painter& p, int x, int z, U under) {
    Face f;
    if (!face_of(x, z, f)) return;
    const Wall& w = s.what[z][x];
    struct Side { V2 up; Rgb low, high, line, glow; }; // what the square is like, and each of its sides, as half of it is the next one's
    auto side_of = [](const Face& q) { const Wall& w = s.what[q.z][q.x]; return Side{fall_of(q), w.low, w.high, w.line, w.glow}; };
    const Side own = side_of(f);
    Side side[2] = {own, own};
    const bool round = on_corner(f);
    for (int k = 0; k < 2; k++) {
        Face o;
        const int e = beside_face(f, k, o);
        if (e < 0) continue;
        const Side q = side_of(o);
        if (apart(own.high, q.high) < 60) { // two rocks that are not alike meet in a line
            side[k].low = mix(own.low, q.low, 0.5f); side[k].high = mix(own.high, q.high, 0.5f); side[k].line = mix(own.line, q.line, 0.5f); side[k].glow = mix(own.glow, q.glow, 0.5f);
        }
        if (q.up.x * own.up.x + q.up.z * own.up.z >= -0.1f * std::hypot(q.up.x, q.up.z) * std::hypot(own.up.x, own.up.z)) side[k].up = {(own.up.x + q.up.x) / 2, (own.up.z + q.up.z) / 2};
    }
    std::vector<Bend> bends;
    if (ROUND_RIM) bends_of(f, bends);
    auto bent = [&](float a, float down) { // how much less far down the rim ends there
        const V2 p = f.of(a, down), top = f.of(a, 0), foot = f.of(a, 1), d = {foot.x - top.x, foot.z - top.z};
        float best = 0;
        for (const Bend& q : bends) {
            const V2 w = {p.x - q.at.x, p.z - q.at.z};
            if (std::min(std::fabs(w.x * q.da.x + w.z * q.da.z - q.t / 2) + 20 * std::fabs(w.x * q.da.z - w.z * q.da.x), std::fabs(w.x * q.db.x + w.z * q.db.z - q.t / 2) + 20 * std::fabs(w.x * q.db.z - w.z * q.db.x)) > q.t / 2 + 0.03f) continue; // not between where the arc begins and ends
            const V2 e = {p.x - q.c.x, p.z - q.c.z};
            const float A = d.x * d.x + d.z * d.z, B = e.x * d.x + e.z * d.z, D = B * B - A * (e.x * e.x + e.z * e.z - q.r * q.r);
            if (D < 0) continue;
            for (const float s : {-1.f, 1.f}) if (const float u = (-B + s * std::sqrt(D)) / A; std::fabs(u) < 0.4f && (best == 0 || std::fabs(u) < std::fabs(best))) best = u;
        }
        return best;
    };
    // the ground that hangs over it, at both ends of its top: half that of the next face
    struct Brim { Rgb rim, line, bright; };
    auto brim_at = [](const Face& q, int k) { const V2 t = q.of((float)k, 0); const Material& g = s.mats[(size_t)s.part[q.z][q.x][(int)t.x | (int)t.z << 1]]; return Brim{g.plain, g.line, g.glow}; };
    Rgb rim[2], line[2], bright[2];
    for (int k = 0; k < 2; k++) {
        Brim b = brim_at(f, k);
        Face o;
        if (const int e = beside_face(f, k, o); e >= 0) { const Brim q = brim_at(o, e); b = {mix(b.rim, q.rim, 0.5f), mix(b.line, q.line, 0.5f), mix(b.bright, q.bright, 0.5f)}; }
        rim[k] = b.rim; line[k] = b.line; bright[k] = b.bright;
    }
    auto along = [&](float a, auto get) { // from one side's to the other's, its own in the middle
        const float k0 = smooth(0.5f, 0.f, a), k1 = smooth(0.5f, 1.f, a);
        return get(own, 1 - k0 - k1, side[0], k0, side[1], k1);
    };
    auto tint = [&](float a, Rgb Side::*c) { return along(a, [&](const Side& o, float k, const Side& s0, float k0, const Side& s1, float k1) { const Rgb &u = o.*c, &v = s0.*c, &q = s1.*c; return Rgb{u.r * k + v.r * k0 + q.r * k1, u.g * k + v.g * k0 + q.g * k1, u.b * k + v.b * k0 + q.b * k1}; }); };
    auto light = [&](float a) {
        const V2 n = along(a, [](const Side& o, float k, const Side& s0, float k0, const Side& s1, float k1) { return V2{o.up.x * k + s0.up.x * k0 + s1.up.x * k1, o.up.z * k + s0.up.z * k0 + s1.up.z * k1}; });
        const float l = std::max(1e-3f, std::hypot(n.x, n.z)), high = std::min(3.f, 0.5f + l * 0.9f), gx = n.x / l * high, gz = n.z / l * high;
        return 0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz);
    };
    const bool folds = is(w.kind, "RTI");

    const float X = (float)x, Z = (float)z;
    float shared[2]; // how far out on the ground its border lies at either side, half the next one's
    for (int k = 0; k < 2; k++) { shared[k] = foot_past(f, (float)k); Face o; if (const int e = beside_face(f, k, o); e >= 0) shared[k] = (shared[k] + foot_past(o, (float)e)) / 2; }

    const V2 corner = f.of(0, 0);
    const Top small = top_of(x + (int)corner.x, z + (int)corner.z);
    const int wide = 8;
    struct Column { float a, stop[20]; Rgb c[20]; };
    Column col[wide + 1];
    int rows = 0;
    for (int i = 0; i <= wide; i++) {
        Column& q = col[i];
        const float a = q.a = (float)i / wide;
        const float len = length_of(f.drop[0]) * (1 - a) + length_of(f.drop[1]) * a; // how long it is from top to foot
        const float thin = f.shape == '=' ? 1.f : f.shape == 'a' ? std::hypot(1 - a, a) : 1 - 0.29f * std::min(1.f, 4 * std::min(a, 1 - a)); // across the borders, on a corner
        const float straight = brim_of(length_of(f.drop[0])) * (1 - a) + brim_of(length_of(f.drop[1])) * a, sharp = round ? straight / std::max(1 - a, a) : straight, bend = bent(a, sharp);
        const float down = small.round ? round_rim(small, {X + f.of(a, 0).x, Z + f.of(a, 0).z}, {X + f.of(a, 1).x, Z + f.of(a, 1).z}) : std::max(0.02f, sharp + bend / (bend > 0 ? len : std::pow(len, FALL))); // where the rim ends
        const float unit = 1 / (len * thin);
        const V2 n = f.of(a, 0), m = f.of(a, 1);
        const float l = std::hypot(n.x - m.x, n.z - m.z), to_light = facing({(n.x - m.x) / l, (n.z - m.z) / l});
        const Rgb low = tint(a, &Side::low), high = tint(a, &Side::high), dark = tint(a, &Side::line), glow = tint(a, &Side::glow);
        const float fold = folds ? 1 + 0.07f * std::cos(12.5664f * a) : 1.f, lit = light(a);
        auto body = [&](float b) { return mul(mix(low, high, 0.2f + 0.8f * (1 - b)), 1 + (fold - 1) * smooth(1.f, 0.5f, b)); };
        const float s1 = smooth(0.25f, 0.75f, a);
        const Rgb plain = mix(rim[0], rim[1], s1), edge = mix(line[0], line[1], s1), shine = mix(bright[0], bright[1], s1);
        const Rgb top = mix(plain, shine, 0.5f), full = mul(plain, 0.96f), thread = mix(mul(plain, 0.9f), shine, 0.25f + 0.75f * to_light);
        rows = 0;
        auto put = [&](float b, Rgb c, float shade) { q.stop[rows] = std::clamp(b, 0.f, 1.f); q.c[rows++] = mul(c, shade); };
        const float level = 1 + (lit - 1) * 0.35f; // the rim still turns down from the flat ground
        put(0, top, 1);
        put(std::max(0.f, down - 0.13f * unit) * 0.5f, mix(top, full, 0.6f), mix({1, 0, 0}, {level, 0, 0}, 0.5f).r);
        put(std::max(0.f, down - 0.13f * unit), full, level);
        put(std::max(0.f, down - 0.085f * unit), thread, level);
        put(std::max(0.f, down - 0.045f * unit), thread, level);
        put(down - 0.024f * unit, edge, level);
        put(down + 0.024f * unit, edge, lit);
        put(down + 0.032f * unit, mul(body(down), 0.6f), lit);
        put(down + 0.20f * unit, body(down + 0.2f * unit), lit);
        // the border along its foot goes on from the ground, where that is flat; else it is all on the face
        const V2 near = f.of(std::clamp(a, 0.02f, 0.98f), 0.999f);
        const Off o = off(FOOT, X + near.x, Z + near.z);
        const float past = foot_past(f, a) + (shared[0] - foot_past(f, 0)) * smooth(0.5f, 0.f, a) + (shared[1] - foot_past(f, 1)) * smooth(0.5f, 1.f, a), from = std::min(0.75f, down + 0.2f * unit);
        const Ramp band = icing(dark, glow, body(1), facing(o.by ? o.n : V2{(n.x - m.x) / l, (n.z - m.z) / l}));
        static const float BS[] = {0.34f, 0.115f, 0.082f, 0.044f, 0.026f};
        put(from + (std::max(from, 1 - (0.34f - past) * unit) - from) / 2, body(from + (std::max(from, 1 - (0.34f - past) * unit) - from) / 2), lit);
        for (const float v : BS) {
            const float b = v > past ? std::max(from, 1 - (v - past) * unit) : 1.f;
            put(b, v > past ? mix(band.of(v), body(b), smooth(0.115f, 0.34f, v)) : mix(band.of(past), body(1), smooth(0.115f, 0.34f, past)), lit);
        }
        put(1, mix(band.of(past), body(1), smooth(0.115f, 0.34f, past)), lit);
        for (int k = 1; k < rows; k++) q.stop[k] = std::max(q.stop[k], q.stop[k - 1]);
    }
    for (int i = 0; i < wide; i++) for (int k = 0; k + 1 < rows; k++) {
        const Column &l = col[i], &r = col[i + 1];
        const V2 v[4] = {f.of(l.a, l.stop[k]), f.of(r.a, r.stop[k]), f.of(r.a, r.stop[k + 1]), f.of(l.a, l.stop[k + 1])};
        const Rgb c[4] = {l.c[k], r.c[k], r.c[k + 1], l.c[k + 1]};
        for (int e = 0; e < 2; e++) {
            const int t[3] = {0, e + 1, e + 2};
            const float det = (v[t[1]].x - v[0].x) * (v[t[2]].z - v[0].z) - (v[t[1]].z - v[0].z) * (v[t[2]].x - v[0].x);
            if (std::fabs(det) < 1e-7f) continue;
            p.add({v[0], v[t[1]], v[t[2]]}, [&](V2 q) {
                const float b1 = ((q.x - v[0].x) * (v[t[2]].z - v[0].z) - (q.z - v[0].z) * (v[t[2]].x - v[0].x)) / det, b2 = ((v[t[1]].x - v[0].x) * (q.z - v[0].z) - (v[t[1]].z - v[0].z) * (q.x - v[0].x)) / det;
                return mul(Rgb{c[0].r * (1 - b1 - b2) + c[t[1]].r * b1 + c[t[2]].r * b2, c[0].g * (1 - b1 - b2) + c[t[1]].g * b1 + c[t[2]].g * b2, c[0].b * (1 - b1 - b2) + c[t[1]].b * b1 + c[t[2]].b * b2}, under(q));
            });
        }
    }
}
