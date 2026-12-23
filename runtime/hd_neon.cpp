// hd_neon.cpp - trial of the HD look (TB_HD): the virtual maps (the tutorial, Virtual Brutality), drawn again as they
// are: a grid of light on plain colours, white borders that glow, thin white lines. No icing here. The colours are the
// game's own, read from its pictures; the borders are lines across the whole map, so that a glow goes round its corners.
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
const float FAR = 0.5f;
struct Shape {
    char kind = 0;
    Rgb side[2] = {};    // D: lower left, upper right
    int glow[2] = {-1, -1};
    std::vector<Rgb> water; // from dark to light
};
struct Seg { V2 a, b; float w; };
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

float to_segment(V2 q, const Seg& s) {
    const float dx = s.b.x - s.a.x, dz = s.b.z - s.a.z, t = std::clamp(((q.x - s.a.x) * dx + (q.z - s.a.z) * dz) / (dx * dx + dz * dz), 0.f, 1.f);
    return std::hypot(q.x - s.a.x - dx * t, q.z - s.a.z - dz * t);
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
    std::vector<Seg> thick, thin;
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
            for (int i = 0; i < 7; i++) thin.push_back({at(A[i]), at(A[(i + 1) % 7]), 0.026f});
        }
    }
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
    if (s.kind == 'N') { water(false); return; }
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
    if (s.glow[0] < 0 || s.glow[1] < 0) { p.put(whole, [&](V2 q) { return mul(s.side[1], light(q)); }); return; }

    const Glow *const glow[2] = {&s_glows[(size_t)s.glow[0]], &s_glows[(size_t)s.glow[1]]};
    const bool two = s.kind == 'D';
    auto side = [&](V2 q) { return two && beyond(c0, c3, c2, q) > 0 ? 0 : 1; };
    auto far = [&](V2 q) {
        float d = FAR;
        for (const Seg& l : lines) d = std::min(d, to_segment({X + q.x, Z + q.z}, l));
        return d;
    };
    auto tone = [&](const Rgb (&of)[9], float d) {
        const float f = std::clamp(d / FAR, 0.f, 1.f) * 8;
        const int i = std::min((int)f, 7);
        return mix(of[i], of[i + 1], f - i);
    };
    auto lit = [&](V2 q, Rgb c, float d) { return mul(c, 1 + (light(q) - 1) * std::clamp(d * 5, 0.f, 1.f)); }; // a border keeps its white
    auto ground = [&](V2 q, int k) { const float d = far(q); return lit(q, tone(glow[k]->fill, d), d); };
    auto grid = [&](V2 q, int k) { const float d = far(q); return lit(q, tone(glow[k]->grid, d), d); };

    // the plain colour, then the glow: small triangles that lie along the picture's border, cut where the colour turns
    for (int k = 0; k < (two ? 2 : 1); k++) p.add(cut_to(whole, two, c0, c3, k ? c1 : c2), [&](V2 q) { return mul(glow[two ? k : 1]->plain, light(q)); });
    const bool falls = (c0.x == c0.z) == (s.kind != 'H'); // the way the small triangles are split: as the border that crosses the square
    for (int step = 0; step < 2 && !lines.empty(); step++) { // coarse first: what shows between the edges of the fine ones
        const int n = step ? lines.size() > 1 ? 16 : 8 : 4;
        const float e = 1.f / n;
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) for (int k = 0; k < 2; k++) {
            const float a = i * e, b = j * e;
            Poly q = falls ? k ? Poly{{a, b}, {a + e, b}, {a + e, b + e}} : Poly{{a, b}, {a + e, b + e}, {a, b + e}}
                           : k ? Poly{{a + e, b}, {a + e, b + e}, {a, b + e}} : Poly{{a, b}, {a + e, b}, {a, b + e}};
            const int in = side({(q[0].x + q[1].x + q[2].x) / 3, (q[0].z + q[1].z + q[2].z) / 3});
            for (int t = 0; t < 3 && q.size() >= 3; t++) cut_half(q, p.t[t], p.t[(t + 1) % 3]);
            if (q.size() < 3) continue;
            if (!step) { p.add(q, [&](V2 w) { return ground(w, in); }); continue; }
            std::vector<P> f;
            const float pa = std::floor(a * 4) / 4, pb = std::floor(b * 4) / 4;
            if (std::min({far({pa, pb}), far({pa + 0.25f, pb}), far({pa, pb + 0.25f}), far({pa + 0.25f, pb + 0.25f})}) >= FAR) continue; // the coarse one there is plain
            for (const V2& w : q) f.push_back({w, FAR - far(w), 0});
            static const float AT[] = {FAR / 8, FAR / 4, FAR * 3 / 8, FAR / 2, FAR * 5 / 8, FAR * 3 / 4, FAR * 7 / 8};
            across(p, f, -1.f, AT, 7, [&](const P& w) { return lit(w.q, tone(glow[in]->fill, FAR - w.f), FAR - w.f); }, [](V2) { return 1.f; });
        }
    }

    if (s.kind == 'H') water(true);

    // thin lines and circles: white, with a little of the grid's light around them
    const Rgb white = {252, 252, 252};
    auto line = [&](V2 a, V2 b, float w, bool core) {
        a = {a.x - X, a.z - Z}; b = {b.x - X, b.z - Z};
        if (core) { p.flat(capsule(a, b, w), white); return; }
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
    auto draw_lines = [&](bool core) {
        for (const Seg& l : s_thin[z][x]) line(l.a, l.b, l.w, core);
        for (const Ring& r : s_rings) {
            if (std::fabs(r.m.x - X - 0.5f) > 1.5f || std::fabs(r.m.z - Z - 0.5f) > 1.5f) continue;
            for (int i = 0; i < 64; i++) {
                auto at = [&](int k) { const float t = 6.2831853f * k / 64; return V2{r.m.x + r.r * std::cos(t), r.m.z + r.r * std::sin(t)}; };
                line(at(i), at(i + 1), 0.02f, core);
            }
        }
    };

    auto draw_crosses = [&](bool core) { for (const V2& m : s_crosses) { // two arms with round ends, and round corners between them
        if (std::fabs(m.x - X - 0.5f) > 1.6f || std::fabs(m.z - Z - 0.5f) > 1.6f) continue;
        const float r = 0.30f, turn = 0.38f, w = 0.06f;
        auto f = [&](V2 q) { // how far outside the cross
            const V2 g = {X + q.x, Z + q.z};
            const float a = to_segment(g, {{m.x - 1, m.z - 1}, {m.x + 1, m.z + 1}, 0}) - r, b = to_segment(g, {{m.x + 1, m.z - 1}, {m.x - 1, m.z + 1}, 0}) - r;
            return a < turn && b < turn ? std::min({a, b, turn - std::hypot(turn - a, turn - b)}) : std::min(a, b);
        };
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

    draw_lines(false);
    draw_crosses(false);

    // the grid: a line along every side and a thinner one through the middle, bright, with a soft edge
    const int n = lines.empty() ? 1 : 16;
    for (int core = 0; core < 2; core++) for (int way = 0; way < 2; way++) for (int l = 0; l < 3; l++) {
        const float m = l * 0.5f, w = l == 1 ? 0.0145f : 0.026f, soft = 0.02f;
        auto edge = [&](float a, float b, float s0, float s1, bool out_a, bool out_b) {
            auto at = [&](float u, float v) { return way ? V2{v, u} : V2{u, v}; };
            for (int k = 0; k < (two ? 2 : 1); k++) {
                Poly q = way ? Poly{at(s0, a), at(s0, b), at(s1, b), at(s1, a)} : Poly{at(s0, a), at(s1, a), at(s1, b), at(s0, b)};
                if (two) q = cut_to(q, true, c0, c3, k ? c1 : c2);
                if (s.kind == 'H') q = cut_to(q, true, c1, c2, c0);
                if (q.size() < 3) continue;
                p.add(q, [&](V2 r) {
                    const float v = way ? r.x : r.z;
                    return (out_a && v < a + 1e-4f) || (out_b && v > b - 1e-4f) ? ground(r, two ? k : 1) : grid(r, two ? k : 1);
                });
            }
        };
        auto bar = [&](float a, float b, bool out_a, bool out_b) {
            for (int i = 0; i < n; i++) {
                float s0 = (float)i / n, s1 = (float)(i + 1) / n;
                if (way && !core) { // the soft edges of the lines across stay whole
                    auto free = [&](float v) { const float c = std::round(v * 2) / 2, e = (c == 0.5f ? 0.0145f : 0.026f) + soft; return std::fabs(v - c) >= e ? v : (v >= c && v < 1) || c == 0 ? c + e : c - e; };
                    if (n == 1) { // whole sides: two pieces
                        s0 = free(0); s1 = free(0.4999f);
                        const float t0 = free(0.5f), t1 = free(1);
                        edge(a, b, s0, s1, out_a, out_b); edge(a, b, t0, t1, out_a, out_b);
                        return;
                    }
                    s0 = free(s0); s1 = free(s1 - 1e-5f);
                    if (s1 <= s0) continue;
                }
                edge(a, b, s0, s1, out_a, out_b);
            }
        };
        if (core) bar(m - w, m + w, false, false);
        else { bar(m - w - soft, m - w, true, false); bar(m + w, m + w + soft, false, true); }
    }

    draw_lines(true);
    draw_crosses(true);
}
