// hd_neon.cpp - trial of the HD look (TB_HD): the virtual maps (the tutorial, Virtual Brutality), drawn again as they
// are: a grid of light on plain colours, white borders that glow, thin white lines. The icing of the other maps is in how
// they are made: squares like little cushions, borders in several colours with round corners. The colours are the game's
// own, read from its pictures; the borders are lines across the whole map, so that a glow goes round its corners.
#include "hd_paint.h"
#include <cstring>
#include <map>

using namespace hdp;

namespace {

const int N = 64, C = N + 1;

// What a picture shows, by its hash as in hd_cells.inc. g grid; B a border along its lower side, R and along its right
// one, E and a thin line along its upper one; D a border from its upper left corner to the lower right, two colours;
// d a thin line there; c a quarter of a circle; 1 2 the end and the middle of a cross's arm; ^ arrow; G button;
// N water; H half of it, below the other diagonal; F nothing
struct Kind { u64 hash; char shape; };
const Kind k_kinds[] = {
    {0x0AFF75FC81EF3338ull, 'H'}, {0x141322BD0338D11Dull, 'g'}, {0x18D1BFDC1F225E00ull, 'g'}, {0x2AFA5B93BCD2D999ull, 'g'},
    {0x2DEC3E642CFE541Dull, 'E'}, {0x430C2CBCBFCFAD07ull, '^'}, {0x55AD671F18330A39ull, 'R'}, {0x5BCCDCCEBEC42B27ull, 'c'},
    {0x6A89D9EC0273430Dull, 'B'}, {0x7C754759586402E7ull, 'd'}, {0x849144C44E9893EDull, 'E'}, {0x968937451F4890E1ull, 'D'},
    {0xACBAC182F5A54105ull, 'g'}, {0xC55CCC5B5DD608B8ull, 'd'}, {0xCD9E813003AF1EDCull, 'N'}, {0xD5A743739ACB168Full, '1'},
    {0xDA6EC0F68DA77D0Eull, 'c'}, {0xDFCAC21726985C8Bull, '2'}, {0xE10F74EE501D4BF4ull, 'G'}, {0xE8A2106FE87C7325ull, 'F'},
    {0xE9AE7611397436ECull, 'd'}, {0xE9C1F65754AD5F69ull, 'g'}, {0xF2F2186879DBE815ull, 'B'}, {0xFB668173F52E7860ull, 'D'},
};

struct Glow { Rgb plain; Rgb fill[9], grid[9]; }; // a colour, and it and its grid by how near a border is: 0 .. FAR
const float FAR = 0.5f, BAND = 0.18f; // BAND: of that the border's own lines
struct Shape {
    char kind = 0;
    Rgb side[2] = {};    // D: lower left, upper right
    int glow[2] = {-1, -1};
    std::vector<Rgb> water; // from dark to light
};
struct Seg { // straight, or an arc around c where r > 0: it cuts the corner that was at `tip`, what lies between is of that colour
    V2 a, b; float w;
    V2 c = {}; float r = 0; V2 tip = {}; int glow = -1;
};
struct Near { float d; V2 n; int glow; }; // how far, the way there, and the colour if another one than the picture's
const V2 SUNWARD = {-0.8f, -0.6f};
struct Ring { V2 m; float r; };

std::vector<Glow> s_glows;
Shape s_shape[N][N];
u8 s_turn[N][N][4];      // which corner of the picture each corner of the square shows
float s_light[C][C];
std::vector<Seg> s_near[N][N], s_thin[N][N]; // the borders and the lines that reach that square
std::vector<Ring> s_rings;
std::vector<V2> s_crosses;

float apart(Rgb a, Rgb b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b); }
int glow_of(Rgb c) {
    int best = -1;
    float d = 60;
    for (size_t i = 0; i < s_glows.size(); i++) if (apart(s_glows[i].plain, c) < d) { d = apart(s_glows[i].plain, c); best = (int)i; }
    return best;
}

float to_segment(V2 q, V2 a, V2 b, V2* on = nullptr) {
    const float dx = b.x - a.x, dz = b.z - a.z, t = std::clamp(((q.x - a.x) * dx + (q.z - a.z) * dz) / (dx * dx + dz * dz), 0.f, 1.f);
    if (on) *on = {a.x + dx * t, a.z + dz * t};
    return std::hypot(q.x - a.x - dx * t, q.z - a.z - dz * t);
}
bool between(V2 q, const Seg& s) { // in the arc's sector
    const V2 a = {s.a.x - s.c.x, s.a.z - s.c.z}, b = {s.b.x - s.c.x, s.b.z - s.c.z}, p = {q.x - s.c.x, q.z - s.c.z};
    const float w = a.x * b.z - a.z * b.x > 0 ? 1.f : -1.f;
    return (a.x * p.z - a.z * p.x) * w >= 0 && (p.x * b.z - p.z * b.x) * w >= 0;
}
void to_line(V2 q, const Seg& s, Near& o) {
    V2 on;
    float d;
    if (s.r > 0) {
        if (!between(q, s)) return; // its ends are the ends of straight ones
        const float l = std::max(1e-5f, std::hypot(q.x - s.c.x, q.z - s.c.z));
        on = {s.c.x + (q.x - s.c.x) / l * s.r, s.c.z + (q.z - s.c.z) / l * s.r};
        d = std::fabs(l - s.r);
        if (l > s.r) { // in the corner that was cut off
            auto side = [](V2 a, V2 b, V2 v) { return (b.x - a.x) * (v.z - a.z) - (b.z - a.z) * (v.x - a.x); };
            if (side(s.a, s.tip, q) * side(s.a, s.tip, s.c) >= 0 && side(s.b, s.tip, q) * side(s.b, s.tip, s.c) >= 0) o.glow = s.glow;
        }
    } else d = to_segment(q, s.a, s.b, &on);
    if (d < o.d) { o.d = d; o.n = {(on.x - q.x) / std::max(d, 1e-5f), (on.z - q.z) / std::max(d, 1e-5f)}; }
}

// the pictures, their colours, and the glows found in those with a border along one side
bool read(u32 tiles) {
    static const u32 AT[4] = {8, 12, 0, 4};
    struct Raw { u8 t[64][64]; Rgb pal[16]; char kind; };
    std::map<std::pair<u32, u32>, Raw> raws;
    const u16* vr = gpu_vram();
    static std::pair<u32, u32> key[N][N];
    int known = 0, pads = 0;
    for (int i = 0; i < N * N; i++) {
        const u32 at = tiles + (u32)i * 16;
        const u16 clut = mem_read16(at + 2), page = mem_read16(at + 6);
        int u0 = 255, v0 = 255;
        for (int c = 0; c < 4; c++) {
            const u16 uv = mem_read16(at + AT[c]);
            u0 = std::min(u0, uv & 255); v0 = std::min(v0, uv >> 8);
            s_turn[i / N][i % N][c] = (u8)(((uv & 63) > 31) + 2 * ((uv >> 8 & 63) > 31));
        }
        const int px = (page & 15) * 64 + (u0 >> 6) * 16, py = (page >> 4 & 1) * 256 + (v0 & 192);
        key[i / N][i % N] = {(u32)py << 16 | (u32)px, clut};
        auto [it, fresh] = raws.try_emplace(key[i / N][i % N]);
        Raw& r = it->second;
        if (fresh) {
            u64 h = 0xCBF29CE484222325ull;
            for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) {
                r.t[v][u] = vr[((py + v) & 511) * 1024 + ((px + u / 4) & 1023)] >> ((u & 3) * 4) & 15;
                h = (h ^ r.t[v][u]) * 0x100000001B3ull;
            }
            for (int k = 0; k < 16; k++) { const u16 c = vr[(clut >> 6 & 511) * 1024 + (((clut & 63) * 16 + k) & 1023)]; r.pal[k] = {(c & 31) * 8.f, (c >> 5 & 31) * 8.f, (c >> 10 & 31) * 8.f}; }
            r.kind = 0;
            for (const Kind& k : k_kinds) if (k.hash == h) r.kind = k.shape;
        }
        known += r.kind && r.kind != 'F'; pads += !r.kind;
    }
    if (known < N * N / 2 || pads > N * N / 8) return false;

    auto mean = [](const Raw& r, int u0, int u1, int v0, int v1) {
        Rgb c = {};
        for (int v = v0; v < v1; v++) for (int u = u0; u < u1; u++) { const Rgb& k = r.pal[r.t[v][u]]; c.r += k.r; c.g += k.g; c.b += k.b; }
        return mul(c, 1.f / ((u1 - u0) * (v1 - v0)));
    };
    s_glows.clear();
    for (const auto& [k, r] : raws) if (r.kind == 'B' || r.kind == 'E') {
        Glow g;
        g.plain = mean(r, 8, 26, 14, 26);
        if (glow_of(g.plain) >= 0 && apart(s_glows[(size_t)glow_of(g.plain)].plain, g.plain) < 12) continue;
        for (int i = 0; i < 9; i++) { // the game's dots mixed: four rows around each step
            const int v = 64 - i * 4, a = std::clamp(v - 2, 0, 60);
            g.fill[i] = i == 8 ? g.plain : mean(r, 6, 26, a, a + 4);
            g.grid[i] = i == 8 ? mean(r, 31, 33, 14, 26) : mean(r, 31, 33, a, a + 4);
        }
        g.fill[0] = g.grid[0] = {252, 252, 252};
        s_glows.push_back(g);
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        const Raw& r = raws[key[z][x]];
        Shape& s = s_shape[z][x];
        s = {};
        s.kind = r.kind;
        auto most = [&](auto in) { // the colour there is most of: that between the lines
            int n[16] = {};
            for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) if (in(u, v)) n[r.t[v][u]]++;
            return r.pal[std::max_element(n, n + 16) - n];
        };
        s.side[0] = s.side[1] = r.kind == '1' ? most([](int u, int v) { return u - v > 30; }) : r.kind == '2' ? most([](int, int v) { return v < 14; })
                              : r.kind == 'D' ? most([](int u, int v) { return u - v > 24; }) : r.kind == 'H' ? most([](int u, int v) { return u + v < 44; }) : most([](int, int) { return true; });
        if (r.kind == 'D') s.side[0] = most([](int u, int v) { return v - u > 24; });
        if (r.kind && !std::strchr("NFG", r.kind)) for (int k = 0; k < 2; k++) s.glow[k] = glow_of(s.side[k]);
        if (r.kind == 'N' || r.kind == 'H') {
            bool in[16] = {};
            for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) if (r.kind == 'N' || u + v > 70) in[r.t[v][u]] = true;
            for (int k = 0; k < 16; k++) if (in[k]) s.water.push_back(r.pal[k]);
            std::sort(s.water.begin(), s.water.end(), [](Rgb a, Rgb b) { return a.r + a.g + a.b < b.r + b.g + b.b; });
        }
    }
    return true;
}

V2 corner_of(int x, int z, int picture) { // where on the map that corner of a square's picture is
    for (int c = 0; c < 4; c++) if (s_turn[z][x][c] == picture) return {(float)(x + (c & 1)), (float)(z + (c >> 1))};
    return {(float)x, (float)z};
}

void lay_lines(u32 vertices) {
    std::vector<Seg> thick, thin, arrows;
    s_rings.clear();
    s_crosses.clear();
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        s_near[z][x].clear();
        s_thin[z][x].clear();
        const char k = s_shape[z][x].kind;
        const V2 p[4] = {corner_of(x, z, 0), corner_of(x, z, 1), corner_of(x, z, 2), corner_of(x, z, 3)};
        if (k == 'B' || k == 'E' || k == 'R') thick.push_back({p[2], p[3], 0});
        if (k == 'R') thick.push_back({p[1], p[3], 0});
        if (k == 'D') thick.push_back({p[0], p[3], 0});
        if (k == 'H') thick.push_back({p[1], p[2], 0});
        if (k == 'E') thin.push_back({p[0], p[1], 0.018f});
        if (k == 'd') thin.push_back({p[0], p[3], 0.018f});
        if (k == 'c' && std::none_of(s_rings.begin(), s_rings.end(), [&](const Ring& r) { return r.m.x == p[3].x && r.m.z == p[3].z; })) s_rings.push_back({p[3], 0.70f});
        if (k == '1' && x + 2 < N && z + 2 < N && s_shape[z + 2][x + 2].kind == '1' && s_shape[z][x + 2].kind == '1') s_crosses.push_back({x + 1.5f, z + 1.5f});
        if (k == '^') {
            static const V2 A[7] = {{0.5f, 0.035f}, {0.95f, 0.47f}, {0.71f, 0.47f}, {0.71f, 0.95f}, {0.29f, 0.95f}, {0.29f, 0.47f}, {0.05f, 0.47f}};
            auto at = [&](V2 q) { return V2{p[0].x + (p[1].x - p[0].x) * q.x + (p[2].x - p[0].x) * q.z, p[0].z + (p[1].z - p[0].z) * q.x + (p[2].z - p[0].z) * q.z}; };
            for (int i = 0; i < 7; i++) arrows.push_back({at(A[i]), at(A[(i + 1) % 7]), 0.03f});
        }
    }
    // where two lines meet and no third one, an arc of a circle
    auto colour_at = [&](V2 q) {
        const int x = (int)q.x, z = (int)q.z;
        if (q.x < 0 || q.z < 0 || x >= N || z >= N) return -1;
        const Shape& s = s_shape[z][x];
        const V2 a = corner_of(x, z, 0), b = corner_of(x, z, 3), c = corner_of(x, z, 2);
        const bool lower = ((b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x)) * ((b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x)) > 0;
        return s.kind == 'H' ? -1 : s.glow[s.kind == 'D' && lower ? 0 : 1];
    };
    auto round_off = [&](std::vector<Seg>& v, float back, bool coloured) {
        std::vector<Seg> once;
        for (const Seg& l : v) if (std::none_of(once.begin(), once.end(), [&](const Seg& o) { return (o.a.x == l.a.x && o.a.z == l.a.z && o.b.x == l.b.x && o.b.z == l.b.z) || (o.a.x == l.b.x && o.a.z == l.b.z && o.b.x == l.a.x && o.b.z == l.a.z); })) once.push_back(l);
        v = once;
        std::map<std::pair<float, float>, std::vector<std::pair<size_t, bool>>> ends;
        for (size_t i = 0; i < v.size(); i++) { ends[{v[i].a.x, v[i].a.z}].push_back({i, false}); ends[{v[i].b.x, v[i].b.z}].push_back({i, true}); }
        for (const auto& [at, e] : ends) {
            if (e.size() != 2) continue;
            const V2 tip = {at.first, at.second};
            auto away = [&](int k) { const Seg& l = once[e[(size_t)k].first]; const V2 o = e[(size_t)k].second ? l.a : l.b; const float d = std::hypot(o.x - tip.x, o.z - tip.z); return V2{(o.x - tip.x) / d, (o.z - tip.z) / d}; };
            const V2 p = away(0), q = away(1);
            const float half = std::acos(std::clamp(p.x * q.x + p.z * q.z, -1.f, 1.f)) / 2; // between them
            if (half > 1.56f || half < 0.3f) continue;
            const float r = back * std::tan(half), l = std::hypot(p.x + q.x, p.z + q.z), m = back / std::cos(half);
            Seg arc{{tip.x + p.x * back, tip.z + p.z * back}, {tip.x + q.x * back, tip.z + q.z * back}, v[e[0].first].w, {tip.x + (p.x + q.x) / l * m, tip.z + (p.z + q.z) / l * m}, r, tip, -1};
            if (coloured) {
                arc.glow = colour_at({tip.x - (p.x + q.x) / l * 0.2f, tip.z - (p.z + q.z) / l * 0.2f});
                if (arc.glow < 0 || colour_at({tip.x + (p.x + q.x) / l * 0.2f, tip.z + (p.z + q.z) / l * 0.2f}) < 0) continue; // a pad, water
            }
            for (int k = 0; k < 2; k++) (e[(size_t)k].second ? v[e[(size_t)k].first].b : v[e[(size_t)k].first].a) = k ? arc.b : arc.a;
            v.push_back(arc);
        }
    };
    round_off(thick, 0.34f, true);
    round_off(thin, 0.22f, false);
    thin.insert(thin.end(), arrows.begin(), arrows.end());
    auto spread = [&](const std::vector<Seg>& from, std::vector<Seg> (&to)[N][N], float reach) {
        for (const Seg& l : from) {
            const int x0 = std::max(0, (int)(std::min(l.a.x, l.b.x) - reach)), x1 = std::min(N - 1, (int)(std::max(l.a.x, l.b.x) + reach));
            const int z0 = std::max(0, (int)(std::min(l.a.z, l.b.z) - reach)), z1 = std::min(N - 1, (int)(std::max(l.a.z, l.b.z) + reach));
            for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
                bool twice = false;
                for (const Seg& o : to[z][x]) twice |= (o.a.x == l.a.x && o.a.z == l.a.z && o.b.x == l.b.x && o.b.z == l.b.z) || (o.a.x == l.b.x && o.a.z == l.b.z && o.b.x == l.a.x && o.b.z == l.a.z);
                if (!twice) to[z][x].push_back(l);
            }
        }
    };
    spread(thick, s_near, FAR);
    spread(thin, s_thin, 0.08f);
    static float h[C][C];
    for (int i = 0; i < C * C; i++) h[i / C][i % C] = -(s16)mem_read16(vertices + (u32)i * 8) / 512.f;
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) { // a slope is a little darker or lighter: the light is the lines'
        const float gx = (h[z][std::min(N, x + 1)] - h[z][std::max(0, x - 1)]) / 2, gz = (h[std::min(N, z + 1)][x] - h[std::max(0, z - 1)][x]) / 2;
        s_light[z][x] = std::clamp(1 + 0.30f * (0.420f * gx + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz), 0.8f, 1.1f);
    }
}

struct Pool { float x, z, rx, rz, deep; };
const Pool k_pools[] = {{0.5f, 0, 0.17f, 0.2f, 1}, {0, 0.5f, 0.2f, 0.16f, 1}, {0.625f, 0.625f, 0.15f, 0.1f, 1}, {0.265f, 0.74f, 0.085f, 0.13f, 1},
                        {0.765f, 0.25f, 0.085f, 0.125f, 0.8f}, {0.37f, 0.375f, 0.115f, 0.08f, 0.6f}, {0, 0, 0.13f, 0.13f, 0.75f}};
float water_at(V2 q) { // 0 in the middle of a dark pool, 1 on the light net between them
    float f = 1;
    for (const Pool& p : k_pools) {
        float dx = q.x - p.x, dz = q.z - p.z;
        dx -= std::round(dx); dz -= std::round(dz);
        const float a = std::hypot(dx / p.rx, dz / p.rz);
        f = std::min(f, (1 - p.deep) * 0.5f + std::max(0.f, a - 0.64f) * 0.78f);
    }
    return f;
}

float to_cross(V2 g, V2 m) { // how far outside a cross: two arms with round ends, and round corners between them
    const float r = 0.30f, turn = 0.38f;
    const float a = to_segment(g, {m.x - 1, m.z - 1}, {m.x + 1, m.z + 1}) - r, b = to_segment(g, {m.x + 1, m.z - 1}, {m.x - 1, m.z + 1}) - r;
    return a < turn && b < turn ? std::min({a, b, turn - std::hypot(turn - a, turn - b)}) : std::min(a, b);
}

} // namespace

bool hd_neon_read(u32 tiles, u32 vertices) {
    if (!read(tiles)) return false;
    lay_lines(vertices);
    return true;
}

void hd_neon_paint(int x, int z, int out, HdPiece& piece) {
    piece = {};
    piece.made = true;
    Painter p{piece, {}};
    for (int c = 0, k = 0; c < 4; c++) if (c != out) p.t[k++] = {(float)(c & 1), (float)(c >> 1)};
    if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
    const Shape& s = s_shape[z][x];
    const float X = (float)x, Z = (float)z;
    const std::vector<Seg>& lines = s_near[z][x];
    const Poly whole = {p.t[0], p.t[1], p.t[2]};

    float lights[3];
    for (int k = 0; k < 3; k++) lights[k] = s_light[z + (int)p.t[k].z][x + (int)p.t[k].x];
    const float det = (p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x);
    auto light = [&](V2 q) {
        const float a = ((q.x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (q.z - p.t[0].z) * (p.t[2].x - p.t[0].x)) / det;
        const float b = ((p.t[1].x - p.t[0].x) * (q.z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (q.x - p.t[0].x)) / det;
        return lights[0] + (lights[1] - lights[0]) * a + (lights[2] - lights[0]) * b;
    };
    // the picture's diagonals on the square
    auto local = [&](int c) { const V2 q = corner_of(x, z, c); return V2{q.x - X, q.z - Z}; };
    const V2 c0 = local(0), c1 = local(1), c2 = local(2), c3 = local(3);
    auto beyond = [](V2 a, V2 b, V2 in, V2 q) { // how far q is on the side of `in`, across the line a b
        const float f = (b.x - a.x) * (q.z - a.z) - (b.z - a.z) * (q.x - a.x), g = (b.x - a.x) * (in.z - a.z) - (b.z - a.z) * (in.x - a.x);
        return g < 0 ? -f : f;
    };

    auto cut_to = [&](Poly q, bool half, V2 a, V2 b, V2 in) {
        if (!half) return q;
        const bool left = (b.x - a.x) * (in.z - a.z) - (b.z - a.z) * (in.x - a.x) > 0;
        cut_half(q, left ? a : b, left ? b : a);
        return q;
    };

    auto water = [&](bool half) {
        const int n = 24;
        const int last = (int)s.water.size() - 1;
        if (last < 1) return;
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
            const float a = (float)i / n, b = (float)j / n, e = 1.f / n;
            Poly q = k ? Poly{{a + e, b}, {a + e, b + e}, {a, b + e}} : Poly{{a, b}, {a + e, b}, {a, b + e}};
            q = cut_to(q, half, c1, c2, c3);
            p.add(q, [&](V2 w) {
                const float f = std::clamp(water_at(w), 0.f, 1.f) * last;
                const int m = std::min((int)f, last - 1);
                return mul(mix(s.water[(size_t)m], s.water[(size_t)m + 1], f - m), light(w));
            });
        }
    };
    Glow wet; // water's side of a border
    if (!s.water.empty()) {
        wet.plain = s.water[s.water.size() / 4];
        for (int i = 0; i < 9; i++) wet.fill[i] = wet.grid[i] = mix(s.water.back(), s.water[s.water.size() / 2], i / 8.f);
    }
    if (s.kind == 'N') water(false);
    if (s.kind == 'G') { // a green button in a grey frame
        const Rgb in = {60, 160, 0};
        auto box = [&](float r, Rgb a, Rgb b) { p.add({{0.5f - r, 0.5f - r}, {0.5f + r, 0.5f - r}, {0.5f + r, 0.5f + r}, {0.5f - r, 0.5f + r}}, [&](V2 q) { return mix(a, b, (q.x + q.z - 1) / (4 * r) + 0.5f); }); };
        box(0.5f, {70, 70, 72}, {70, 70, 72});
        box(0.47f, {232, 236, 238}, {140, 144, 150});
        box(0.43f, {180, 186, 188}, {180, 186, 188});
        box(0.345f, {44, 48, 44}, {150, 220, 20});
        box(0.32f, {0, 76, 0}, {0, 76, 0});
        box(0.285f, {216, 248, 120}, {110, 200, 0});
        box(0.255f, mul(in, 0.7f), {176, 236, 24});
        return;
    }
    if (s.kind != 'N' && (s.glow[0] < 0 || s.glow[1] < 0)) { p.put(whole, [&](V2 q) { return mul(s.side[1], light(q)); }); return; }

    const bool pool = s.kind == 'N';
    const Glow *const glow[2] = {pool || s.kind == 'H' ? &wet : &s_glows[(size_t)s.glow[0]], pool ? &wet : &s_glows[(size_t)s.glow[1]]};
    const bool two = s.kind == 'D';
    auto side = [&](V2 q) { return (two && beyond(c0, c3, c2, q) > 0) || (s.kind == 'H' && beyond(c1, c2, c3, q) > 0) ? 0 : 1; };
    auto near = [&](V2 q) {
        Near o{FAR, {0, 0}, -1};
        for (const Seg& l : lines) to_line({X + q.x, Z + q.z}, l, o);
        for (const V2& m : s_crosses) if (std::fabs(m.x - X - 0.5f) < 1.6f && std::fabs(m.z - Z - 0.5f) < 1.6f && to_cross({X + q.x, Z + q.z}, m) < 0) o.glow = s_shape[(int)m.z][(int)m.x].glow[1];
        return o;
    };
    auto far = [&](V2 q) { return near(q).d; };
    auto tone = [&](const Rgb (&of)[9], float d) {
        const float f = std::clamp(d / FAR, 0.f, 1.f) * 8;
        const int i = std::min((int)f, 7);
        return mix(of[i], of[i + 1], f - i);
    };
    // across a border: white, a dark line in the colour's own hue, a thread of light where it faces the light, the glow
    static const float AT[] = {0.045f, 0.062f, 0.078f, 0.108f, 0.128f, 0.165f, 0.21f, 0.27f, 0.36f, FAR};
    auto iced = [&](const Glow& g, const Near& o, bool line) {
        const Rgb (&of)[9] = line ? g.grid : g.fill;
        const float sun = std::clamp(0.5f - 0.5f * (o.n.x * SUNWARD.x + o.n.z * SUNWARD.z), 0.f, 1.f); // this side of it
        const Rgb white = mix({226, 230, 240}, {255, 255, 255}, 1 - sun), dark = mul(mix(g.plain, g.fill[4], 0.55f), 0.5f), thread = mix(tone(of, 0.24f), tone(of, 0.09f), 1 - sun);
        const Ramp r = {{{0.045f, white}, {0.062f, mix(white, tone(g.fill, 0.15f), 0.45f)}, {0.078f, dark}, {0.108f, dark}, {0.128f, thread}, {0.165f, thread}, {0.21f, tone(of, 0.22f)}, {FAR, tone(of, FAR)}}, 8};
        return o.d < 0.21f ? r.of(o.d) : tone(of, 0.22f + (o.d - 0.21f) * (FAR - 0.22f) / (FAR - 0.21f));
    };
    auto lit = [&](V2 q, Rgb c, float d) { return mul(c, 1 + (light(q) - 1) * std::clamp(d * 5, 0.f, 1.f)); }; // a border keeps its white
    auto pick = [&](const Near& o, int k) -> const Glow& { return o.glow >= 0 ? s_glows[(size_t)o.glow] : *glow[k]; };
    auto ground = [&](V2 q, int k) { const Near o = near(q); return lit(q, iced(pick(o, k), o, false), o.d); };
    auto grid = [&](V2 q, int k) { const Near o = near(q); return lit(q, iced(pick(o, k), o, true), o.d); };

    // the plain colour, then the glow: small triangles that lie along the picture's border, cut where the colour turns
    if (!pool) for (int k = 0; k < (two ? 2 : 1); k++) p.add(cut_to(whole, two, c0, c3, k ? c1 : c2), [&](V2 q) { return mul(glow[two ? k : 1]->plain, light(q)); });
    const bool falls = (c0.x == c0.z) == (s.kind != 'H'); // the way the small triangles are split: as the border that crosses the square
    bool straight = lines.size() < 2; // then the way to it is the same slope everywhere
    for (const Seg& l : lines) straight &= l.r == 0;
    auto glows = [&](int step) { // 0 coarse: what shows between the edges of the fine ones; 1 fine; 2 the border alone
        const int n = !step ? 4 : straight ? 8 : 16;
        const float e = 1.f / n;
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
            const float a = i * e, b = j * e;
            Poly q = falls ? k ? Poly{{a, b}, {a + e, b}, {a + e, b + e}} : Poly{{a, b}, {a + e, b + e}, {a, b + e}}
                           : k ? Poly{{a + e, b}, {a + e, b + e}, {a, b + e}} : Poly{{a, b}, {a + e, b}, {a, b + e}};
            const int in = side({(q[0].x + q[1].x + q[2].x) / 3, (q[0].z + q[1].z + q[2].z) / 3});
            for (int t = 0; t < 3 && q.size() >= 3; t++) cut_half(q, p.t[t], p.t[(t + 1) % 3]);
            if (q.size() < 3) continue;
            if (!step) { p.add(q, [&](V2 w) { return ground(w, in); }); continue; }
            const float pa = std::floor(a * 4) / 4, pb = std::floor(b * 4) / 4;
            if (std::min({far({pa, pb}), far({pa + 0.25f, pb}), far({pa, pb + 0.25f}), far({pa + 0.25f, pb + 0.25f})}) >= FAR) continue; // the coarse one there is plain
            if (step == 1 && std::max({far(q[0]), far(q[1]), far(q[2])}) < BAND - 0.02f) continue; // the border comes over it
            if (step == 2 && std::min({far(q[0]), far(q[1]), far(q[2])}) > BAND + 0.08f) continue;
            const Near at = near({(q[0].x + q[1].x + q[2].x) / 3, (q[0].z + q[1].z + q[2].z) / 3});
            const Glow& own = pick(at, in);
            std::vector<P> f;
            for (const V2& w : q) f.push_back({w, far(w), 0});
            if (step == 2) clip(f, [](const P& w) { return BAND - w.f; });
            if (f.size() < 3) continue;
            across(p, f, -1.f, step == 1 ? AT + 5 : AT, step == 1 ? 5 : 10, [&](const P& w) { Near o = near(w.q); o.d = w.f; return lit(w.q, iced(own, o, false), o.d); }, [](V2) { return 1.f; });
        }
    };
    if (pool) { if (!lines.empty()) glows(2); return; }
    if (!lines.empty()) { glows(0); glows(1); }

    if (s.kind == 'H') water(true);

    // thin lines and circles: white, with a little of the grid's light around them
    const Rgb white = {252, 252, 252};
    auto line = [&](V2 a, V2 b, float w, int core) {
        a = {a.x - X, a.z - Z}; b = {b.x - X, b.z - Z};
        if (core) { p.flat(capsule(a, b, core == 1 ? w + 0.02f : w), core == 1 ? mul(glow[1]->plain, 0.5f) : white); return; }
        const float len = std::hypot(b.x - a.x, b.z - a.z), halo = 0.05f;
        const V2 d = {(b.x - a.x) / len, (b.z - a.z) / len};
        const int parts = lines.empty() ? 1 : 12;
        for (int i = 0; i < parts; i++) for (int k = -1; k < 2; k += 2) {
            auto at = [&](float u, float v) { return V2{a.x + d.x * len * u - d.z * v * k, a.z + d.z * len * u + d.x * v * k}; };
            const float u0 = (float)i / parts, u1 = (float)(i + 1) / parts;
            Poly q = {at(u0, 0), at(u1, 0), at(u1, w + halo), at(u0, w + halo)};
            if (k < 0) std::reverse(q.begin(), q.end());
            p.add(q, [&](V2 r) {
                const float off = std::fabs((r.x - a.x) * d.z - (r.z - a.z) * d.x);
                return mix(grid(r, 1), ground(r, 1), std::clamp(off / (w + halo), 0.f, 1.f));
            });
        }
    };
    auto draw_lines = [&](int core) {
        for (const Seg& l : s_thin[z][x]) {
            if (l.r == 0) { line(l.a, l.b, l.w, core); continue; }
            const V2 a = {l.a.x - l.c.x, l.a.z - l.c.z}, b = {l.b.x - l.c.x, l.b.z - l.c.z};
            const float turn = std::atan2(a.x * b.z - a.z * b.x, a.x * b.x + a.z * b.z);
            auto at = [&](int i) { const float c = std::cos(turn * i / 6), d = std::sin(turn * i / 6); return V2{l.c.x + a.x * c - a.z * d, l.c.z + a.x * d + a.z * c}; };
            for (int i = 0; i < 6; i++) line(at(i), at(i + 1), l.w, core);
        }
        for (const Ring& r : s_rings) {
            if (std::fabs(r.m.x - X - 0.5f) > 1.5f || std::fabs(r.m.z - Z - 0.5f) > 1.5f) continue;
            for (int i = 0; i < 64; i++) {
                auto at = [&](int k) { const float t = 6.2831853f * k / 64; return V2{r.m.x + r.r * std::cos(t), r.m.z + r.r * std::sin(t)}; };
                line(at(i), at(i + 1), 0.02f, core);
            }
        }
    };

    auto draw_crosses = [&](bool core) { for (const V2& m : s_crosses) {
        if (std::fabs(m.x - X - 0.5f) > 1.6f || std::fabs(m.z - Z - 0.5f) > 1.6f) continue;
        const float w = 0.06f;
        auto f = [&](V2 q) { return to_cross({X + q.x, Z + q.z}, m); };
        const int k = 32;
        for (int j = 0; j < k; j++) for (int i = 0; i < k; i++) for (int t = 0; t < 2; t++) {
            const float a = (float)i / k, b = (float)j / k, e = 1.f / k;
            Poly q = t ? Poly{{a + e, b}, {a + e, b + e}, {a, b + e}} : Poly{{a, b}, {a + e, b}, {a, b + e}};
            for (int c = 0; c < 3 && q.size() >= 3; c++) cut_half(q, p.t[c], p.t[(c + 1) % 3]);
            if (q.size() < 3) continue;
            std::vector<P> o;
            for (const V2& v : q) o.push_back({v, w - f(v), 0});
            clip(o, [](const P& v) { return v.f; });
            if (core) clip(o, [&](const P& v) { return 2 * w - v.f; });
            Poly shape;
            for (const P& v : o) shape.push_back(v.q);
            if (shape.size() >= 3) p.flat(shape, core ? white : s_shape[(int)m.z][(int)m.x].side[1]);
        }
    } };

    draw_lines(0);
    draw_crosses(false);

    // the grid: a line along every side and a thinner one through the middle, bright; in it the squares like cushions,
    // round at their corners, bright on the side in the light and dark on the other. Both give way to a border
    const int n = lines.empty() ? 1 : 8;
    auto kept = [&](Poly q, auto colour) { // only where the picture has its grid, each side of a border in its own colours
        for (int k = 0; k < (two ? 2 : 1); k++) {
            Poly o = two ? cut_to(q, true, c0, c3, k ? c1 : c2) : s.kind == 'H' ? cut_to(q, true, c1, c2, c0) : q;
            if (o.size() >= 3) p.add(o, [&](V2 v) { return colour(v, two ? k : 1); });
        }
    };
    for (int way = 0; way < 2; way++) for (int l = 0; l < 3; l++) {
        const float m = l * 0.5f, w = l == 1 ? 0.0145f : 0.026f;
        for (int i = 0; i < n; i++) {
            const float s0 = (float)i / n, s1 = (float)(i + 1) / n;
            kept(way ? Poly{{m - w, s0}, {m + w, s0}, {m + w, s1}, {m - w, s1}} : Poly{{s0, m - w}, {s1, m - w}, {s1, m + w}, {s0, m + w}}, grid);
        }
    }
    for (int c = 0; c < 4; c++) {
        const float x0 = c & 1 ? 0.5145f : 0.026f, x1 = c & 1 ? 0.974f : 0.4855f, z0 = c >> 1 ? 0.5145f : 0.026f, z1 = c >> 1 ? 0.974f : 0.4855f, r = 0.075f;
        std::vector<std::pair<V2, V2>> o; // the outline and the way out
        const int parts = lines.empty() ? 1 : 4;
        const V2 mid[4] = {{x1 - r, z1 - r}, {x0 + r, z1 - r}, {x0 + r, z0 + r}, {x1 - r, z0 + r}}, tip[4] = {{x1, z1}, {x0, z1}, {x0, z0}, {x1, z0}};
        for (int k = 0; k < 4; k++) {
            for (int i = 0; i <= 3; i++) { const float t = 1.5707963f * (k + i / 3.f); const V2 d = {std::cos(t), std::sin(t)}; o.push_back({{mid[k].x + d.x * r, mid[k].z + d.z * r}, d}); }
            const V2 d = o.back().second, e = o.back().first, f = {mid[(k + 1) % 4].x + d.x * r, mid[(k + 1) % 4].z + d.z * r};
            for (int i = 1; i < parts; i++) o.push_back({{e.x + (f.x - e.x) * i / parts, e.z + (f.z - e.z) * i / parts}, d});
        }
        static const float IN[] = {0, 0.015f, 0.05f, 0.075f};
        auto tint = [&](V2 q, V2 d, int step, int k) {
            const Near at = near(q);
            const Glow& g = pick(at, k);
            const Rgb own = lit(q, iced(g, at, false), at.d);
            const float sun = d.x * SUNWARD.x + d.z * SUNWARD.z, here = smooth(0.16f, 0.36f, at.d);
            const Rgb line = mul(g.plain, 0.62f), light = mix(g.plain, g.fill[3], 0.8f), dark = mul(g.plain, 0.76f);
            const Rgb edge = sun > 0 ? mix(g.plain, light, smooth(0.f, 0.7f, sun)) : mix(g.plain, dark, smooth(0.f, 0.7f, -sun));
            return mix(own, step == 0 ? line : step == 3 ? own : edge, here);
        };
        size_t corner = 0;
        for (size_t i = 0; i < o.size(); i++) {
            const auto& [a, da] = o[i];
            const auto& [b, db] = o[(i + 1) % o.size()];
            if (da.x != db.x || da.z != db.z) { corner = i / (size_t)(3 + parts); kept({tip[std::min<size_t>(corner, 3)], b, a}, grid); }
            for (int step = 0; step < 3; step++) {
                auto at = [&](V2 q, V2 d, float in) { return V2{q.x - d.x * in, q.z - d.z * in}; };
                const V2 q[4] = {at(a, da, IN[step]), at(b, db, IN[step]), at(b, db, IN[step + 1]), at(a, da, IN[step + 1])};
                if (!lines.empty() && std::max({far(q[0]), far(q[1]), far(q[2]), far(q[3])}) < 0.17f) continue;
                const Rgb both[2][4] = {{tint(q[0], da, step, 0), tint(q[1], db, step, 0), tint(q[2], db, step + 1, 0), tint(q[3], da, step + 1, 0)}, {tint(q[0], da, step, 1), tint(q[1], db, step, 1), tint(q[2], db, step + 1, 1), tint(q[3], da, step + 1, 1)}};
                kept({q[0], q[1], q[2], q[3]}, [&](V2 v, int k) { // each corner of it in its own colour, a mix where it was cut
                    float w[4], all = 0;
                    Rgb c = {0, 0, 0};
                    for (int j = 0; j < 4; j++) { w[j] = 1 / (std::hypot(v.x - q[j].x, v.z - q[j].z) + 1e-5f); w[j] *= w[j]; all += w[j]; }
                    for (int j = 0; j < 4; j++) { const Rgb& t = both[k][j]; c.r += t.r * w[j] / all; c.g += t.g * w[j] / all; c.b += t.b * w[j] / all; }
                    return c;
                });
            }
        }
    }

    if (!lines.empty()) glows(2); // over the grid
    draw_lines(1); // first a dark edge under all of them
    draw_lines(2);
    draw_crosses(true);
}
