// hd_back.cpp - trial of the HD look (TB_HD): what lies beyond the map's rim. The game draws a grid of shaded cells there,
// fixed on the screen (or stars), and a brown strip under the rim when the camera is outside. In their place: a wall with a
// picture (sfondo-<world>.png in the TB_HD folder, a strip that repeats sideways; sfondo.png where that is missing) around
// the map, close to its rim. Where the camera is outside there is no wall: rows of bushes in the colours of the map's world.
// Placed by the game's own camera, read when a view's drawing begins (hd_source.cpp).
#include "hd_paint.h"
#include "hd_world.h"
#include "region.h"
#include "tbmap.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

extern u64 g_dbg_frames;

namespace {

const u32 VERTICES = ra(0x800BB3E4u), GROUND = ra(0x800BB3F4u); // -> the ground's vertices, the tile table
const u32 X0 = ra(0x800BE008u), Z0 = ra(0x800BE010u), X1 = ra(0x800BE01Cu), Z1 = ra(0x800BE024u); // the map's rim, 512 a square

// in squares, heights up from the ground's level
const double OUT = 0.25, FOOT = 0.6, WIDE = 48, HIGH = 12; // the wall beyond the rim, its foot, the picture's size above that: what it has more goes below
const double DEEP_DOWN = 12;                              // how far what has no picture goes on down
const double PAST = 24;                                   // how far a wall goes on past its corner where the camera is outside there
const int ROWS = 12;                                      // of bushes, where the wall is left out
const double HALF = 0.7;                                  // of the way from one bush to the next, and a little
const int BEND = 12;                                      // steps of a corner's quarter circle

struct Rim { double in[2], out[2], along, away[2]; }; // a point of the rim, of the wall, its place along it (0..1), outwards
struct Clip { double x, y, w; };

void side(std::vector<Rim>& r, double x, double z, double dx, double dz, int n, double turn) {
    for (int i = 0; i <= n; i++) r.push_back({{x + dx * i, z + dz * i}, {x + dx * i + dz * OUT, z + dz * i - dx * OUT}, 0, {dz, -dx}});
    for (int i = 1; i < BEND; i++) {
        const double q = turn + std::acos(-1.0) / 2 * i / BEND, c = std::cos(q), s = std::sin(q);
        r.push_back({{x + dx * n, z + dz * n}, {x + dx * n + OUT * c, z + dz * n + OUT * s}, 0, {c, s}});
    }
}

const std::vector<Rim>& rim(int& repeats) {
    static std::vector<Rim> r;
    static int was[4], times, of;
    const int b[4] = {(s16)mem_read16(X0), (s16)mem_read16(Z0), (s16)mem_read16(X1), (s16)mem_read16(Z1)};
    if (r.empty() || of != hd_side() || !std::equal(b, b + 4, was)) {
        of = hd_side();
        std::copy(b, b + 4, was);
        r.clear();
        int q[4];
        for (int k = 0; k < 4; k++) q[k] = std::clamp(b[k] / 512 + hd_mid(), 0, hd_side());
        const int w = std::max(1, q[2] - q[0]), h = std::max(1, q[3] - q[1]);
        const double right = std::acos(-1.0) / 2;
        side(r, q[0], q[1], 1, 0, w, -right);
        side(r, q[0] + w, q[1], 0, 1, h, 0);
        side(r, q[0] + w, q[1] + h, -1, 0, w, right);
        side(r, q[0], q[1] + h, 0, -1, h, 2 * right);
        r.push_back(r[0]);
        double l = 0;
        for (size_t i = 1; i < r.size(); i++) r[i].along = l += std::hypot(r[i].out[0] - r[i - 1].out[0], r[i].out[1] - r[i - 1].out[1]);
        for (size_t i = 1; i < r.size(); i++) r[i].along /= l;
        times = std::max(1, (int)std::lround(l / WIDE));
    }
    repeats = times;
    return r;
}

double high(const double (&at)[2]) { return -(s16)mem_read16(mem_read32(VERTICES) + (u32)((int)at[1] * (hd_side() + 1) + (int)at[0]) * 8) / 512.0; }

// the bushes where there is no wall
enum { DEEP, BAND, EVEN, FADE, SKY };
const struct World { const char* name; u8 c[5][3]; } WORLDS[HD_WORLDS] = { // their line, light band, body and middle; the picture's top
    {"green", {{2, 86, 52}, {40, 196, 132}, {4, 158, 96}, {4, 134, 80}, {75, 187, 208}}},
    {"woods", {{5, 60, 38}, {47, 158, 104}, {12, 122, 72}, {10, 99, 60}, {63, 169, 184}}},
    {"snow", {{127, 176, 210}, {255, 255, 255}, {233, 244, 251}, {214, 233, 246}, {124, 198, 230}}},
    {"desert", {{168, 108, 10}, {255, 226, 122}, {242, 192, 42}, {230, 172, 24}, {73, 185, 204}}},
    {"jungle", {{23, 72, 24}, {124, 186, 64}, {60, 140, 40}, {46, 118, 34}, {63, 167, 160}}},
    {"temple", {{2, 86, 58}, {92, 207, 106}, {31, 166, 72}, {20, 140, 60}, {75, 187, 208}}},
    {"space", {{76, 56, 28}, {220, 191, 132}, {184, 150, 94}, {156, 124, 72}, {26, 20, 64}}},
};
int s_world = -1; // the picture the renderer has
double s_tall = HIGH; // ... its height in squares, by its proportions
bool s_own;       // a virtual map: the game's sky
bool s_strip;     // ... and the renderer has the picture of the strip under its rim
bool load(const std::string& name, bool toned = true) {
    std::ifstream f(hd_file(name.c_str()), std::ios::binary);
    const std::vector<u8> png((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    tbmap::Image img;
    if (png.empty() || !tbmap::png_read(png.data(), png.size(), img, 8192)) return false;
    if (toned && hd_env_toned()) for (u32& c : img.rgba) {
        u8 q[3] = {(u8)c, (u8)(c >> 8), (u8)(c >> 16)};
        hd_env_tone(q[0], q[1], q[2]);
        c = (c & 0xFF000000u) | q[0] | (u32)q[1] << 8 | (u32)q[2] << 16;
    }
    if (!g_renderer->hd_back_picture(img.rgba.data(), img.w, img.h)) return false;
    s_tall = std::max(HIGH, WIDE * img.h / img.w);
    return true;
}

bool show(int world) {
    const auto t0 = std::chrono::steady_clock::now();
    for (const std::string& name : {std::string("sfondo-") + WORLDS[world].name + ".png", std::string("sfondo.png")}) {
        if (!load(name)) continue;
        s_world = world;
        plog("hd backdrop: %s, %s, %.0f ms\n", WORLDS[world].name, name.c_str(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        return true;
    }
    return false;
}

} // namespace

bool hd_back_on() {
    static int on = -1;
    if (on < 0) {
        on = hd_on() && g_renderer->hd() && show(HD_GREEN);
        if (hd_on() && !on) plog("hd backdrop: no picture, or not with this renderer\n");
    }
    return on != 0;
}

int hd_back_world() { return s_world; }
bool hd_back_own() { return s_own; }
bool hd_back_strip() { return s_own && s_strip; }

void hd_back_map() {
    const u32 tiles = mem_read32(GROUND), vertices = mem_read32(VERTICES);
    if (!tiles || !vertices) return;
    // another map: a while without a battle's picture (loading, a menu), or most of the heights or of the pictures are others
    static std::vector<u32> old;
    static u64 last;
    std::vector<u32> now;
    const u32 corners = (u32)((hd_side() + 1) * (hd_side() + 1)), squares = (u32)(hd_side() * hd_side());
    now.reserve(corners + squares);
    for (u32 i = 0; i < corners; i++) now.push_back(mem_read16(vertices + i * 8));
    for (u32 i = 0; i < squares; i++) now.push_back(mem_read16(tiles + i * 16 + 2) | (u32)mem_read16(tiles + i * 16 + 6) << 16);
    int moved = 0, changed = 0;
    if (old.size() == now.size()) for (size_t i = 0; i < now.size(); i++) (i < corners ? moved : changed) += now[i] != old[i];
    const bool other = old.size() != now.size() || g_dbg_frames - last > 25 || moved > (int)corners / 5 || changed > (int)squares / 2;
    last = g_dbg_frames;
    if (!other) return;
    old.swap(now);
    const int world = std::max(hd_land_world(tiles), 0);
    s_own = world == HD_VIRTUAL;
    if (s_own) {
        s_strip = load("fascia-vr.png", false);
        if (s_strip) s_world = -1; // the backdrop's picture made room for it
        plog("hd backdrop: virtual map, %s\n", s_strip ? "fascia-vr.png" : "no fascia-vr.png: the game's strip");
    } else if (world != s_world) show(world);
}

// The game's sky as it draws it: 8 x 8 shaded cells fixed on the screen, cut in two as it cuts them. The whole of it: the game
// leaves out the cells its own 4:3 picture would not show, and in 16:9 these showed what an older picture had left there.
static void own_sky(const HdView& cam, std::vector<HdBackVertex>& o) {
    o.clear();
    for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) {
        auto at = [&](int i, int j) {
            const u32 c = cam.sky[(y + j) * 9 + x + i];
            return HdBackVertex{(float)((x + i) * cam.cell[0]), (float)((y + j) * cam.cell[1]), 1, 0, 0, {(u8)c, (u8)(c >> 8), (u8)(c >> 16)}, -1};
        };
        const int l = x < 4 ? 0 : 1; // the cut leans the other way on the right
        for (const auto& v : {at(l, 0), at(1 - l, 0), at(l, 1), at(1 - l, 0), at(l, 1), at(1 - l, 1)}) o.push_back(v);
    }
}

// `box`: the part of the screen drawn on, in the camera's coordinates
void hd_back_shapes(const HdView& cam, const double (&box)[4], std::vector<HdBackVertex>& wall, std::vector<HdBackVertex>& back,
                    std::vector<HdBackVertex>& front) {
    int repeats;
    const std::vector<Rim>& r = rim(repeats);
    wall.clear(); back.clear(); front.clear();
    auto see = [&](double x, double z, double up) {
        const double p[4] = {(x - hd_mid()) * 512, -up * 512, (z - hd_mid()) * 512, 1};
        double v[3];
        for (int i = 0; i < 3; i++) v[i] = cam.m[i][0] * p[0] + cam.m[i][1] * p[1] + cam.m[i][2] * p[2] + cam.m[i][3];
        return Clip{v[0], v[1], v[2]};
    };
    auto vertex = [](const Clip& c, double u, double v, const u8* rgb, int cell) {
        const double w = std::fabs(c.w) < 1e-3 ? (c.w < 0 ? -1e-3 : 1e-3) : c.w; // behind the camera too: the GPU cuts it
        return HdBackVertex{(float)(c.x / w), (float)(c.y / w), (float)w, (float)u, (float)v, {rgb[0], rgb[1], rgb[2]}, (s8)cell};
    };
    auto hidden = [&](const Clip* c, int n) { // all beyond one side of the box
        int all = 31;
        for (int k = 0; k < n; k++)
            all &= (c[k].x < box[0] * c[k].w ? 1 : 0) | (c[k].x > box[2] * c[k].w ? 2 : 0) | (c[k].y < box[1] * c[k].w ? 4 : 0) |
                   (c[k].y > box[3] * c[k].w ? 8 : 0) | (c[k].w <= 0 ? 16 : 0);
        return all != 0;
    };
    auto quad = [](std::vector<HdBackVertex>& o, const HdBackVertex& a, const HdBackVertex& b, const HdBackVertex& c, const HdBackVertex& d) {
        for (const HdBackVertex* v : {&a, &b, &c, &c, &b, &d}) o.push_back(*v);
    };
    u8 tint[5][3];
    std::memcpy(tint, WORLDS[std::max(s_world, 0)].c, sizeof tint);
    for (auto& c : tint) hd_env_tone(c[0], c[1], c[2]);
    static const u8 WHITE[3] = {255, 255, 255};
    const int cells = repeats * HD_BACK_COLUMNS;
    const double foot = FOOT + HIGH - s_tall;
    // which side of it is seen: the sign of the triangle in the camera's space, whatever is behind the camera
    auto faces = [&](const Rim& a, const Rim& b) {
        const Clip p = see(a.out[0], a.out[1], foot), q = see(b.out[0], b.out[1], foot), t = see(a.out[0], a.out[1], FOOT + HIGH);
        return p.x * (q.y * t.w - q.w * t.y) - p.y * (q.x * t.w - q.w * t.x) + p.w * (q.x * t.y - q.y * t.x) > 0;
    };
    auto upright = [&](const Rim& a, const Rim& b) { // a piece of the wall
        const Clip w[4] = {see(a.out[0], a.out[1], foot), see(b.out[0], b.out[1], foot), see(a.out[0], a.out[1], FOOT + HIGH), see(b.out[0], b.out[1], FOOT + HIGH)};
        if (!hidden(w, 4)) {
            const double from = a.along * cells, to = b.along * cells;
            for (double u = from; u < to - 1e-9;) { // the picture is read in cells: cut where they meet
                const double e = std::min(to, std::floor(u + 1e-9) + 1), s0 = (u - from) / (to - from), s1 = (e - from) / (to - from);
                const int column = (int)std::floor(u + 1e-9), cell = HD_BACK_COLUMNS - 1 - (column % HD_BACK_COLUMNS + HD_BACK_COLUMNS) % HD_BACK_COLUMNS; // seen from inside, the way round runs leftwards
                const double u0 = 1 - (u - column), u1 = 1 - (e - column);
                auto at = [&](double s, double up) { return see(a.out[0] + (b.out[0] - a.out[0]) * s, a.out[1] + (b.out[1] - a.out[1]) * s, foot + up); };
                for (int row = 0; row < 2; row++) {
                    const double top = s_tall - row * s_tall / 2, low = top - s_tall / 2;
                    const int c = cell + row * HD_BACK_COLUMNS;
                    quad(wall, vertex(at(s0, low), u0, 1, WHITE, c), vertex(at(s1, low), u1, 1, WHITE, c), vertex(at(s0, top), u0, 0, WHITE, c), vertex(at(s1, top), u1, 0, WHITE, c));
                }
                u = e;
            }
        }
        const Clip d[4] = {w[0], w[1], see(a.out[0], a.out[1], foot - DEEP_DOWN), see(b.out[0], b.out[1], foot - DEEP_DOWN)}; // below the picture
        if (!hidden(d, 4)) quad(back, vertex(d[0], 0, 0, tint[EVEN], -1), vertex(d[1], 0, 0, tint[EVEN], -1), vertex(d[2], 0, 0, tint[EVEN], -1), vertex(d[3], 0, 0, tint[EVEN], -1));
    };
    if (!cam.strip) {
        size_t from[4], to[4]; // the four sides, without the bends between them
        int sides = 0;
        for (size_t i = 1; i < r.size() && sides < 4; i++) {
            if (r[i].away[0] != r[i - 1].away[0] || r[i].away[1] != r[i - 1].away[1]) continue;
            from[sides] = i - 1;
            while (i + 1 < r.size() && r[i + 1].away[0] == r[i].away[0] && r[i + 1].away[1] == r[i].away[1]) i++;
            to[sides++] = i;
        }
        // where the camera is outside a side, the walls beside it go on straight past their corner with it: it looks along them
        for (int k = 0; k < sides && sides == 4; k++) {
            const Rim& a = r[from[k]], & b = r[to[k]];
            if (!faces(a, b)) continue;
            const double l = std::hypot(b.out[0] - a.out[0], b.out[1] - a.out[1]), dx = (b.out[0] - a.out[0]) / l, dz = (b.out[1] - a.out[1]) / l;
            for (const int end : {-1, 1}) {
                const int n = (k + 4 + end) & 3;
                if (faces(r[from[n]], r[to[n]])) continue;
                Rim c = end < 0 ? a : b;
                c.out[0] += dx * PAST * end; c.out[1] += dz * PAST * end;
                c.along += end * PAST * (b.along - a.along) / l;
                if (end < 0) upright(c, a); else upright(b, c);
            }
        }
        for (size_t i = 1; i < r.size(); i++) if (faces(r[i - 1], r[i])) upright(r[i - 1], r[i]);
    }
    // where the camera is outside: rows of bushes straight down from the rim, where the game has its strip, each row over the
    // one above it. The first one's tops are behind the ground, which is drawn later, so nothing shows between the two.
    // cam.strip: once more where the game draws its strip, cut along the rim, over what is seen of the ground from behind
    auto outside = [&](double x, double z, double dx, double dz) { // that side of an upright plane through x, z
        const Clip p = see(x, z, 0), q = see(x + dx, z + dz, 0), t = see(x, z, 1);
        return p.x * (q.y * t.w - q.w * t.y) - p.y * (q.x * t.w - q.w * t.x) + p.w * (q.x * t.y - q.y * t.x) < 0;
    };
    std::vector<double> way = {0}; // of the rim's points, along it
    for (size_t i = 1; i < r.size(); i++) way.push_back(way.back() + std::hypot(r[i].in[0] - r[i - 1].in[0], r[i].in[1] - r[i - 1].in[1]));
    // how high each bush of the first row stands depends on the rim and its heights alone, not on the camera: kept from one
    // picture to the next for as long as those are the same (an explosion can lower the rim)
    static std::vector<double> rim_was, ups;
    static std::vector<char> known;
    std::vector<double> rim_now;
    rim_now.reserve(r.size() * 5);
    for (const Rim& p : r) for (const double e : {p.in[0], p.in[1], p.away[0], p.away[1], high(p.in)}) rim_now.push_back(e);
    if (rim_now != rim_was) { rim_was.swap(rim_now); known.clear(); }
    for (int row = 0; row < ROWS; row++) {
        const double out = 0.02;
        double next = row & 1 ? 0.6 : 0, at = 0;
        int n = row * 37;
        for (size_t i = 1; i < r.size(); i++) {
            const Rim& a = r[i - 1], & b = r[i];
            const double ax = a.in[0] + a.away[0] * out, az = a.in[1] + a.away[1] * out, bx = b.in[0] + b.away[0] * out, bz = b.in[1] + b.away[1] * out;
            const double l = std::hypot(bx - ax, bz - az);
            if (l < 1e-6) continue;
            const double dx = (bx - ax) / l, dz = (bz - az) / l;
            for (; next < at + l; next += 1.2, n++) {
                const double t = next - at, x = ax + dx * t, z = az + dz * t, size = 0.95 + 0.4 * (hdp::dice(n, row) % 100) / 100;
                if (!outside(x, z, dx, dz)) continue;
                double up = high(a.in) + (high(b.in) - high(a.in)) * t / l + 0.55 - row * 0.62 - 0.25 * (hdp::dice(row, n) % 100) / 100;
                if (!row && (size_t)n < known.size() && known[(size_t)n]) up = ups[(size_t)n];
                else if (!row) {
                    for (size_t j = 1; j < r.size(); j++) { // not below the rim beside its middle, however steep that is
                        const double from = way[j - 1] - way[i - 1] - t, to = way[j] - way[i - 1] - t;
                        if (to - from < 1e-6 || from > HALF || to < -HALF) continue;
                        for (int k = 0; k <= 8; k++) {
                            const double off = std::clamp(from + (to - from) * k / 8, -HALF, HALF);
                            up = std::max(up, high(r[j - 1].in) + (high(r[j].in) - high(r[j - 1].in)) * (off - from) / (to - from) + size - std::sqrt(size * size - off * off) + 0.04);
                        }
                    }
                    if ((size_t)n >= known.size()) { known.resize((size_t)n + 1, 0); ups.resize((size_t)n + 1); }
                    known[(size_t)n] = 1;
                    ups[(size_t)n] = up;
                }
                const Clip box4[4] = {see(x - dx * size, z - dz * size, up), see(x + dx * size, z + dz * size, up), see(x - dx * size, z - dz * size, up - size - DEEP_DOWN), see(x + dx * size, z + dz * size, up - size - DEEP_DOWN)};
                if (hidden(box4, 4)) continue;
                const int STEPS = 14;
                const double half = std::acos(-1.0), thick[4] = {0, 0.07, 0.22, 0.5};
                static double ARC[STEPS + 2][2]; // the cosine and sine of each step of a bush's arc: the same for every bush
                static bool arc_made;
                if (!arc_made) {
                    arc_made = true;
                    for (int q = 0; q <= STEPS; q++) { ARC[q][0] = std::cos(half * q / STEPS); ARC[q][1] = std::sin(half * q / STEPS); }
                    ARC[STEPS + 1][0] = std::cos(half); ARC[STEPS + 1][1] = std::sin(half);
                }
                auto on = [&](int q, double k) { return see(x + dx * k * ARC[q][0], z + dz * k * ARC[q][0], up - size + k * ARC[q][1]); }; // q: step q of STEPS; STEPS + 1 the half turn itself
                for (int c = 0; c < 4; c++) { // line, light band, body, middle: one in the other, all with a straight way down
                    const double k = size - thick[c];
                    if (k <= 0.1) continue;
                    const u8* rgb = tint[c];
                    if (cam.strip) {
                        std::vector<double> whole = {k, -DEEP_DOWN, k, 0}, cut, rest; // along the side from its middle, up from there
                        for (int q = 1; q < STEPS; q++) { whole.push_back(k * std::cos(half * q / STEPS)); whole.push_back(k * std::sin(half * q / STEPS)); }
                        for (const double e : {-k, 0.0, -k, -DEEP_DOWN}) whole.push_back(e);
                        for (size_t j = i > 4 ? i - 4 : 1; j < std::min(r.size(), i + 4); j++) { // the rim's pieces it reaches
                            const Rim& e = r[j - 1], & f = r[j];
                            const double s0 = (e.in[0] - a.in[0]) * dx + (e.in[1] - a.in[1]) * dz - t, s1 = (f.in[0] - a.in[0]) * dx + (f.in[1] - a.in[1]) * dz - t;
                            if (std::fabs((e.in[0] - a.in[0]) * dz - (e.in[1] - a.in[1]) * dx) > 1e-6 || std::fabs((f.in[0] - a.in[0]) * dz - (f.in[1] - a.in[1]) * dx) > 1e-6 || s1 - s0 < 1e-6) continue;
                            const double h0 = high(e.in) - (up - size), slope = (high(f.in) - high(e.in)) / (s1 - s0);
                            cut = whole;
                            for (int side = 0; side < 3; side++) {
                                auto in = [&](size_t n) { const double u = cut[n], v = cut[n + 1]; return side == 0 ? u - s0 : side == 1 ? s1 - u : h0 + slope * (u - s0) - v; };
                                rest.clear();
                                for (size_t n = 0; n < cut.size(); n += 2) {
                                    const size_t m = (n + 2) % cut.size();
                                    const double p = in(n), q = in(m);
                                    if (p >= 0) { rest.push_back(cut[n]); rest.push_back(cut[n + 1]); }
                                    if ((p >= 0) != (q >= 0)) for (int g = 0; g < 2; g++) rest.push_back(cut[n + g] + (cut[m + g] - cut[n + g]) * p / (p - q));
                                }
                                cut.swap(rest);
                            }
                            auto point = [&](size_t n) { return vertex(see(x + dx * cut[n], z + dz * cut[n], up - size + cut[n + 1]), 0, 0, rgb, -1); };
                            for (size_t n = 4; n < cut.size(); n += 2) for (const size_t m : {(size_t)0, n - 2, n}) front.push_back(point(m));
                        }
                        continue;
                    }
                    const HdBackVertex mid = vertex(see(x, z, up - size), 0, 0, rgb, -1);
                    for (int q = 0; q < STEPS; q++)
                        for (const HdBackVertex& v : {mid, vertex(on(q, k), 0, 0, rgb, -1), vertex(on(q + 1, k), 0, 0, rgb, -1)}) front.push_back(v);
                    quad(front, vertex(on(STEPS + 1, k), 0, 0, rgb, -1), vertex(on(0, k), 0, 0, rgb, -1), vertex(see(x - dx * k, z - dz * k, up - size - DEEP_DOWN), 0, 0, rgb, -1),
                         vertex(see(x + dx * k, z + dz * k, up - size - DEEP_DOWN), 0, 0, rgb, -1));
                }
            }
            at += l;
        }
    }
    if (cam.strip) return;
    // the sky's colour behind all of it
    const Clip s[4] = {{box[0], box[1], 1}, {box[2], box[1], 1}, {box[0], box[3], 1}, {box[2], box[3], 1}};
    std::vector<HdBackVertex> sky;
    quad(sky, vertex(s[0], 0, 0, tint[SKY], -1), vertex(s[1], 0, 0, tint[SKY], -1), vertex(s[2], 0, 0, tint[SKY], -1), vertex(s[3], 0, 0, tint[SKY], -1));
    back.insert(back.begin(), sky.begin(), sky.end());
}

void hd_back_draw(const HdView& cam, float ox, float oy, const GpuDrawState& st) {
    static std::vector<HdBackVertex> wall, back, front;
    if (cam.own) {
        if (cam.cell[0] <= 0) return;
        own_sky(cam, back);
        g_renderer->hd_back(back.data(), (int)back.size(), ox, oy, st);
        return;
    }
    const double box[4] = {st.clip_x1 - ox, st.clip_y1 - oy, st.clip_x2 + 1 - ox, st.clip_y2 + 1 - oy};
    hd_back_shapes(cam, box, wall, back, front);
    for (const std::vector<HdBackVertex>* v : {&back, &wall, &front})
        if (!v->empty()) g_renderer->hd_back(v->data(), (int)v->size(), ox, oy, st);
}
