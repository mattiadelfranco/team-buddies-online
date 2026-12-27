// hd_land.cpp - trial of the HD look (TB_HD): the ground of any map, painted by the port. What lies where is read from
// the map the game has loaded: the heights, and what each square's picture shows (hd_cells.inc knows the game's own
// pictures by a hash; an unknown one counts by its colours). hd_ground.cpp paints the one map that has a plan by hand.
//
// Every quarter of a square gets a material, its picture's at that corner: two plain squares meet on the grid's line, and a
// picture that shows two grounds has their border through its middle. Squares whose picture is a wall and
// that rise are the walls, each with a border at its foot and one at its top. All borders are straight, cut at 45
// degrees, or turn on a circle's arc.
#include "hd_paint.h"
#include "hd_props.h"
#include "hd_drawn.h"
#include "hd_emblem.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
#include <unordered_map>

using namespace hdp;

namespace {

// a map's side in squares and in corners: the game's own maps are 64 x 64, a custom one up to 120 (map_size.cpp); the
// tables are made for the largest
const int MAXN = 120, MAXC = MAXN + 1;
int N = 64, C = N + 1;

// ---------------------------------------------------------------- the game's pictures
// kinds: P plain; walls: R rock, T tall rock, M mud, S sand or snow, I ice, C cobbles, H hedge; W liquid, G gravel, D pebbles,
// L leaves, B b O stone, Q paving, V p wood, t stairs, X windows, N metal, K kerb, r road, c concrete, s ripples, Z stripes,
// j bridge, Y wall of logs, w the ends of logs on plain ground, f flowers, o d small things on plain ground, l lines, y hazard stripes, u m plates, h hole, a arrow, A pad
struct CellKind { u64 hash; char kind; };
const CellKind k_cells[] = {
#include "hd_cells.inc"
};
// what lies on it: P newspapers, M m mud, F prints, O o holes, U leaves on a pool, W splinters, S s stones, B b bones; Z z y a raked
// garden: two sets of arcs, straight rows, one set of arcs; I ivy, J with berries; 1-5 the temple's sun, 5 its face
const CellKind k_things[] = {
#include "hd_things.inc"
};
// how rock and earth lie in their pictures: = a side with its top at the picture's; a, b a corner that stands out, high at the
// picture's corner 0 or 1; c, d one that goes in, low at its corner 3 or 2
const CellKind k_rocks[] = {
#include "hd_rocks.inc"
};
const Drawn k_drawn[] = {
#include "hd_drawn.inc"
};
const Emblem k_emblems[] = {
#include "hd_emblem.inc"
};
template <size_t K> char kind_of(const CellKind (&cells)[K], u64 hash, char none) {
    const CellKind* e = std::end(cells);
    const CellKind* p = std::lower_bound(cells, e, hash, [](const CellKind& c, u64 h) { return c.hash < h; });
    return p != e && p->hash == hash ? p->kind : none;
}
// the pictures a pad of 3 x 3 crates is made of (the level editor's: tools/tb_padart.py, _big_cells()), by what they show: the
// pad's corner, a side's middle, its middle; the lamps off or lit
struct PadCell { u64 hash; u8 part; bool lit; };
const PadCell k_pad_cells[] = {
    {0x0568391288E45F75ull, 2, false}, // middle
    {0x206EC2A2D68889CDull, 1, true}, // side
    {0x2D7F2932F7693AA9ull, 1, true}, // side
    {0x434AF6EA07877A45ull, 2, false}, // middle
    {0x4A86994D01183770ull, 0, false}, // corner
    {0x4C8277A096E0F869ull, 1, false}, // side
    {0x4EBBDE60242F061Bull, 0, true}, // corner
    {0x5773945C4FE339B8ull, 0, true}, // corner
    {0x78A3681602A24E55ull, 2, true}, // middle
    {0x82EA265A222A5389ull, 1, true}, // side
    {0xAF4804532CC886C5ull, 2, true}, // middle
    {0xD0E42886B895ADB2ull, 0, true}, // corner
    {0xD87794299CF45635ull, 1, false}, // side
    {0xE5BBD3DFD754E235ull, 2, true}, // middle
    {0xFDFFE6A5138605DEull, 0, false}, // corner
};
const PadCell* pad_cell(u64 hash) { for (const PadCell& c : k_pad_cells) if (c.hash == hash) return &c; return nullptr; }
bool is(char k, const char* of) { return k && std::strchr(of, k); }
const char *const NATURAL = "RTMSICH", *const BUILT = "BbOVptNXKjQmauY";

struct Mark { V2 a, b; float r, w, from, to; bool light; }; // a painted line in a picture, 0..1 across it: from a to b, or with r > 0 an arc around a
struct Look { // a picture with its colours
    char kind = '?', thing = ' ', shape = ' '; // shape: of rock, see k_rocks
    u64 palette = 0;
    Rgb heart = {};      // of a flower
    bool plain[4] = {};  // each corner of the picture (bit 0 right, bit 1 bottom): one colour there, and which
    Rgb corner[4] = {};
    Rgb mean = {};       // of what is not those colours
    Rgb whole = {};      // the same with the fringe over a rock
    bool along = false;  // its lines run left to right
    std::vector<Mark> marks;
    float wide = 0;      // of a plate or a lamp: how far its middle reaches, 0: it is none
    bool round = false;
    Rgb rim = {}, ring[5] = {}; // around it, and from its edge inwards
    bool banded = false; // metal with a band of one colour along it
    Rgb band = {};
    const Emblem* emblem = nullptr; // what else it shows
    std::shared_ptr<const Picture> picture; // the picture itself, for that
    int drawn = -1;      // the first of its shapes in k_drawn
    std::vector<Rgb> colours; // of those
    Rgb dark = {}, light = {}; // of its wood
    bool opens = false;  // one of them is a mouth
};

float apart(Rgb a, Rgb b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b); }

bool painted(Rgb c) { return std::min({c.r, c.g, c.b}) > 225 || std::max({c.r, c.g, c.b}) < 50; }

// The lines painted on a road or a pitch, as exact shapes: rows and columns that are line from side to side, then every
// piece left over as a straight line or as an arc of a circle, whichever fits it.
void read_plate(const u8 (&t)[64][64], const Rgb (&pal)[16], Look& l) {
    auto at = [&](float r, bool round) { // the mean colour that far from the middle
        Rgb c = {};
        int n = 0;
        for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) {
            const float a = std::fabs(u - 31.5f), b = std::fabs(v - 31.5f), d = round ? std::hypot(a, b) : std::max(a, b);
            if (std::fabs(d - r) > 1.6f) continue;
            const Rgb& k = pal[t[v][u]];
            c.r += k.r; c.g += k.g; c.b += k.b; n++;
        }
        return mul(c, 1.f / std::max(1, n));
    };
    const Rgb rim = at(30, false);
    auto reach = [&](bool diagonal) { // from the edge inwards until something else begins
        for (float d = 28; d > 4; d -= 1) {
            Rgb c = {};
            for (int k = 0; k < 4; k++) {
                const float a = k & 1 ? d : -d, b = k & 2 ? d : -d, x = diagonal ? a : k & 1 ? 0 : b, y = diagonal ? b : k & 1 ? a : 0;
                const Rgb& q = pal[t[(int)std::lround(31.5f + y)][(int)std::lround(31.5f + x)]];
                c.r += q.r / 4; c.g += q.g / 4; c.b += q.b / 4;
            }
            if (apart(c, rim) > 70) return d;
        }
        return 0.f;
    };
    const float side = reach(false), corner = reach(true);
    if (side < 10) return;
    l.round = corner < side * 0.86f;
    l.wide = std::min(side, 27.f) / 64;
    l.rim = rim;
    for (int k = 0; k < 5; k++) l.ring[k] = at((side - 2) * (1 - 0.22f * k), l.round);
}

std::vector<Mark> read_marks(const u8 (&t)[64][64], const Rgb (&pal)[16]) {
    std::vector<Mark> marks;
    static thread_local bool on[64][64];
    int light = 0, count = 0;
    for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) { on[v][u] = painted(pal[t[v][u]]); if (on[v][u]) { count++; light += pal[t[v][u]].r > 128; } }
    if (!count || count > 2000) return marks;
    const bool white = light * 2 > count;
    for (int way = 0; way < 2; way++) for (int i = 0; i < 64; i++) { // way 0: rows
        auto at = [&](int k, int j) -> bool& { return way ? on[j][k] : on[k][j]; };
        auto full = [&](int k) { int n = 0; for (int j = 0; j < 64; j++) n += at(k, j); return n >= 58; };
        if (!full(i)) continue;
        int e = i;
        while (e < 64 && full(e)) e++;
        const float m = (i + e) / 128.f, w = (e - i) / 128.f;
        marks.push_back(way ? Mark{{m, 0}, {m, 1}, 0, w, 0, 0, white} : Mark{{0, m}, {1, m}, 0, w, 0, 0, white});
        for (int k = i; k < e; k++) for (int j = 0; j < 64; j++) at(k, j) = false;
        i = e;
    }
    for (int v0 = 0; v0 < 64; v0++) for (int u0 = 0; u0 < 64; u0++) {
        if (!on[v0][u0]) continue;
        std::vector<V2> q = {{(float)u0, (float)v0}};
        on[v0][u0] = false;
        for (size_t i = 0; i < q.size(); i++) for (int k = 0; k < 9; k++) {
            const int u = (int)q[i].x + k % 3 - 1, v = (int)q[i].z + k / 3 - 1;
            if (u < 0 || v < 0 || u > 63 || v > 63 || !on[v][u]) continue;
            on[v][u] = false;
            q.push_back({(float)u, (float)v});
        }
        if (q.size() < 24) continue;
        V2 m = {0, 0};
        for (V2 p : q) { m.x += p.x / q.size(); m.z += p.z / q.size(); }
        double xx = 0, xz = 0, zz = 0;
        for (V2 p : q) { xx += (p.x - m.x) * (p.x - m.x); xz += (p.x - m.x) * (p.z - m.z); zz += (p.z - m.z) * (p.z - m.z); }
        float ang = 0.5f * (float)std::atan2(2 * xz, xx - zz);
        ang = std::round(ang / 0.7853982f) * 0.7853982f; // only straight and at 45 degrees
        const V2 d = {std::cos(ang), std::sin(ang)};
        float lo = 0, hi = 0, off = 0;
        for (V2 p : q) { const float a = (p.x - m.x) * d.x + (p.z - m.z) * d.z; lo = std::min(lo, a); hi = std::max(hi, a); off = std::max(off, std::fabs((p.x - m.x) * d.z - (p.z - m.z) * d.x)); }
        const float w = q.size() / (hi - lo + 1) / 2;
        if (off < w + 2.5f) { marks.push_back({{(m.x + 0.5f + d.x * lo) / 64, (m.z + 0.5f + d.z * lo) / 64}, {(m.x + 0.5f + d.x * hi) / 64, (m.z + 0.5f + d.z * hi) / 64}, 0, w / 64, 0, 0, white}); continue; }
        float best = std::max(3.2f, w + 1.8f), r = 0;
        V2 c = {0, 0};
        for (int j = -8; j <= 10; j++) for (int i = -8; i <= 10; i++) { // its middle lies on a corner, a side's middle or a square's
            const V2 o = {i * 32.f, j * 32.f};
            float a = 1e9f, b = 0;
            for (V2 p : q) { const float e = std::hypot(p.x + 0.5f - o.x, p.z + 0.5f - o.z); a = std::min(a, e); b = std::max(b, e); }
            if (a > 12 && (b - a) / 2 < best) { best = (b - a) / 2; r = (a + b) / 2; c = o; }
        }
        if (r == 0) continue;
        const float mid = std::atan2(m.z + 0.5f - c.z, m.x + 0.5f - c.x);
        float from = 0, to = 0;
        for (V2 p : q) { float a = std::atan2(p.z + 0.5f - c.z, p.x + 0.5f - c.x) - mid; a -= 6.2831853f * std::round(a / 6.2831853f); from = std::min(from, a); to = std::max(to, a); }
        marks.push_back({{c.x / 64, c.z / 64}, {}, r / 64, std::max(1.5f, best) / 64, mid + from, mid + to, white});
    }
    return marks;
}

const Look& read_look(int px, int py, u16 clut) { // the 64 x 64 square at that word and row of video memory
    static std::map<std::pair<u64, u64>, Look> known; // by what it shows and its colours
    // a liquid's pictures come round again many times a second: the one read there last is the same for as long as nothing
    // has written to its words or its colours'
    struct Read { const Look* look = nullptr; u32 at = 0; };
    static std::map<u64, Read> read;
    const int cx = (clut & 63) * 16, cy = clut >> 6 & 511;
    const bool whole = px >= 0 && py >= 0 && px + 16 <= 1024 && py + 64 <= 512 && cx + 16 <= 1024; // none wraps round
    Read* was = whole ? &read[(u64)clut << 32 | (u64)(u32)py << 16 | (u32)px] : nullptr;
    if (was && was->look && std::max(gpu_vram_changed(px, py, 16, 64), gpu_vram_changed(cx, cy, 16, 1)) <= was->at) return *was->look;
    const u32 read_at = gpu_vram_now();
    const u16* vr = gpu_vram();
    u8 t[64][64];
    u64 h = 0xCBF29CE484222325ull, hc = h;
    for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) {
        t[v][u] = vr[((py + v) & 511) * 1024 + ((px + u / 4) & 1023)] >> ((u & 3) * 4) & 15;
        h = (h ^ t[v][u]) * 0x100000001B3ull;
    }
    Rgb pal[16];
    for (int i = 0; i < 16; i++) {
        const u16 c = vr[(clut >> 6 & 511) * 1024 + (((clut & 63) * 16 + i) & 1023)];
        hc = (hc ^ c) * 0x100000001B3ull;
        pal[i] = {(c & 31) * 8.f, (c >> 5 & 31) * 8.f, (c >> 10 & 31) * 8.f};
    }
    auto [it, fresh] = known.try_emplace({h, hc});
    Look& l = it->second;
    if (was) *was = {&l, read_at};
    if (!fresh) return l;
    l.kind = pad_cell(h) ? 'A' : kind_of(k_cells, h, '?');
    l.thing = kind_of(k_things, h, ' ');
    l.shape = kind_of(k_rocks, h, ' ');
    l.palette = hc;
    float most = -1; // the strongest colour in the middle of the picture's first flower
    for (int v = 15; v < 22; v++) for (int u = 15; u < 22; u++) {
        const Rgb& c = pal[t[v][u]];
        const float d = std::max(c.r, c.b) - std::min({c.r, c.g, c.b}) - (c.g > std::max(c.r, c.b) ? 200.f : 0.f);
        if (d > most) { most = d; l.heart = c; }
    }
    if (is(l.thing, "12345")) l.kind = 'd';
    for (const Emblem& e : k_emblems) if (e.hash == h) l.emblem = &e;
    if (l.emblem) {
        auto own = std::make_shared<Picture>();
        std::memcpy(own->t, t, sizeof t);
        std::copy(pal, pal + 16, own->pal);
        l.picture = own;
        if (l.kind == '?') l.kind = l.emblem->kind;
    }
    for (int c = 0; c < 4; c++) {
        int n[16] = {}, best = 0, near = 0;
        for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) n[t[c & 2 ? 63 - v : v][c & 1 ? 63 - u : u]]++;
        for (int i = 1; i < 16; i++) if (n[i] > n[best]) best = i;
        for (int i = 0; i < 16; i++) if (apart(pal[i], pal[best]) < 40) near += n[i];
        l.plain[c] = near >= 50;
        l.corner[c] = pal[best];
    }
    for (int i = (int)std::size(k_drawn); i--;) if (k_drawn[i].hash == h) l.drawn = i;
    if (l.drawn >= 0) for (const Drawn* q = k_drawn + l.drawn; q != std::end(k_drawn) && q->hash == h; q++) {
        l.opens |= q->what == 'h';
        l.colours.push_back(q->colour >> 24 ? richer(pal[t[q->colour & 63][q->colour >> 8 & 63]], 1.1f, 0) : Rgb{(float)(q->colour >> 16 & 255), (float)(q->colour >> 8 & 255), (float)(q->colour & 255)});
    }
    if (l.drawn >= 0) { // the dark and the light of its wood
        std::vector<int> all;
        for (auto& row : t) for (u8 i : row) if (!(l.plain[0] && apart(pal[i], l.corner[0]) < 60) && !(l.plain[2] && apart(pal[i], l.corner[2]) < 60) && pal[i].b < pal[i].r) all.push_back(i);
        std::sort(all.begin(), all.end(), [&](int a, int b) { return pal[a].r + pal[a].g + pal[a].b < pal[b].r + pal[b].g + pal[b].b; });
        for (size_t i = 0; i < all.size(); i++) { Rgb& to = i < all.size() / 2 ? l.dark : l.light; const Rgb& c = pal[all[i]]; const float k = 1.f / std::max<size_t>(1, i < all.size() / 2 ? all.size() / 2 : all.size() - all.size() / 2); to.r += c.r * k; to.g += c.g * k; to.b += c.b * k; }
    }
    auto hole = [&](const Rgb& c) { return l.opens && c.r + c.g + c.b < 116; };
    if (l.opens) for (int c = 0; c < 4; c++) l.plain[c] &= !hole(l.corner[c]);
    double r = 0, g = 0, b = 0, across = 0, down = 0;
    if (is(l.kind, "lr")) { for (int c = 0; c < 4; c++) l.plain[c] &= !painted(l.corner[c]); l.marks = read_marks(t, pal); }
    if (l.kind == 'm') read_plate(t, pal, l);
    int count = 0;
    for (int pass = 0; pass < 2 && count < 64; pass++) {
        r = g = b = 0; count = 0;
        for (auto& row : t) for (u8 i : row) {
            bool ground = false;
            for (int c = 0; c < 4; c++) ground |= l.plain[c] && apart(pal[i], l.corner[c]) < 40;
            if (l.emblem && l.emblem->what == E_SKULL && std::max(pal[i].r, pal[i].g) > pal[i].b + 40) continue; // the stone, not its gold
            if (!pass && (hole(pal[i]) || (ground && !is(l.kind, "Qm")))) continue; // paving: with its border
            r += pal[i].r; g += pal[i].g; b += pal[i].b; count++;
        }
    }
    l.mean = {(float)(r / count), (float)(g / count), (float)(b / count)};
    l.whole = l.mean;
    if (l.shape != ' ') { // the rock alone, below the fringe over it; its hue from its lighter half, as all rock is brown in the cracks
        std::vector<int> all;
        for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) {
            const int i = is(l.shape, "bd") ? 63 - u : u, down = l.shape == '=' ? v : is(l.shape, "ab") ? i + v : i + v - 63;
            if (down > 26 && down < 62) all.push_back(t[v][u]);
        }
        auto sum = [&](int i) { return pal[i].r + pal[i].g + pal[i].b; };
        std::sort(all.begin(), all.end(), [&](int a, int b) { return sum(a) < sum(b); });
        Rgb whole = {}, light = {};
        for (size_t i = 0; i < all.size(); i++) { const Rgb& c = pal[all[i]]; whole = {whole.r + c.r, whole.g + c.g, whole.b + c.b}; if (i >= all.size() / 2) light = {light.r + c.r, light.g + c.g, light.b + c.b}; }
        const float dark = std::max({whole.r, whole.g, whole.b}), bright = 2 * std::max({light.r, light.g, light.b, 0.5f});
        l.mean = mul(light, (dark + bright) / bright / (float)all.size());
    }
    if (is(l.kind, "RT")) { // rock with a fringe of another colour over it: when enough of it is pink, it is that
        Rgb pink = {};
        int n = 0;
        for (auto& row : t) for (u8 i : row) if (const Rgb& c = pal[i]; c.r > c.g + 30 && c.b > c.g * 0.8f && c.b > 40) { pink.r += c.r; pink.g += c.g; pink.b += c.b; n++; }
        if (n * 5 > count && pink.b > pink.g * 0.98f && pink.r > pink.g * 1.7f && l.mean.b < l.mean.g * 0.9f) l.mean = mul(pink, 1.f / n);
    }
    if (l.kind == 'X') l.mean = pal[t[3][3]]; // a house: its plaster
    if (l.kind == 'N') { // metal: the grey of its lighter parts, and the band apart from it
        Rgb grey = {}, band = {};
        int n = 0, k = 0;
        for (auto& row : t) for (u8 i : row) {
            const Rgb& c = pal[i];
            const float high = std::max({c.r, c.g, c.b}), low = std::min({c.r, c.g, c.b});
            if (high - low < 0.3f * high) { if (high > 110 && high < 240) { grey.r += c.r; grey.g += c.g; grey.b += c.b; n++; } }
            else if (high > 150 && high - low > 0.75f * high) { band.r += c.r; band.g += c.g; band.b += c.b; k++; }
        }
        if (n > 300) l.mean = mul(grey, 1.f / n);
        l.banded = n > 300 && k > 250;
        if (l.banded) l.band = mul(band, 1.f / k);
    }
    for (int v = 0; v < 63; v++) for (int u = 0; u < 63; u++) { across += apart(pal[t[v][u]], pal[t[v][u + 1]]); down += apart(pal[t[v][u]], pal[t[v + 1][u]]); }
    l.along = across < down;
    if (l.kind == '?' && l.plain[0] && l.plain[1] && l.plain[2] && l.plain[3] && count < 64) l.kind = 'P';
    return l;
}

// ---------------------------------------------------------------- colours
// The plain grounds of the game and what they become: the plain colour, and that of the wide patches on it.
struct Candy { Rgb game, plain, patch; };
const Candy k_candy[] = {
    {{0, 168, 0}, {22, 148, 40}, {14, 124, 38}}, {{96, 216, 24}, {112, 184, 44}, {30, 146, 32}}, {{184, 232, 24}, {188, 214, 60}, {150, 190, 44}},
    {{48, 216, 88}, {112, 172, 42}, {20, 144, 20}}, {{48, 232, 0}, {78, 178, 106}, {54, 154, 88}}, {{48, 184, 88}, {64, 150, 70}, {40, 124, 58}},
    {{120, 192, 24}, {120, 180, 46}, {40, 144, 40}}, {{48, 160, 0}, {34, 138, 44}, {20, 114, 42}}, {{120, 248, 0}, {150, 208, 62}, {110, 180, 50}},
    {{96, 152, 40}, {72, 148, 52}, {38, 122, 46}}, {{120, 168, 24}, {130, 174, 42}, {92, 146, 38}}, {{48, 168, 32}, {40, 150, 60}, {24, 124, 52}},
    {{96, 184, 0}, {126, 178, 36}, {70, 150, 40}}, {{168, 200, 40}, {150, 188, 58}, {104, 160, 50}}, {{120, 160, 40}, {112, 158, 50}, {74, 132, 46}},
    {{248, 208, 16}, {244, 196, 66}, {232, 172, 46}}, {{248, 224, 0}, {246, 204, 50}, {234, 178, 36}},
    {{248, 248, 248}, {236, 243, 252}, {208, 227, 247}}, {{184, 248, 248}, {142, 222, 240}, {112, 202, 232}}, {{168, 208, 248}, {122, 186, 240}, {96, 164, 230}},
    {{80, 168, 248}, {66, 150, 220}, {46, 128, 204}},
    {{192, 168, 104}, {200, 164, 108}, {178, 138, 86}}, {{224, 192, 120}, {232, 198, 138}, {214, 172, 112}},
    {{128, 120, 96}, {142, 134, 124}, {128, 120, 112}}, {{176, 176, 176}, {186, 188, 198}, {170, 173, 186}},
};
const int ROAD = 23, WATER = 20; // of those
Rgb line_of(Rgb c) { return mul(richer(c, 1.35f, 0), 0.52f); }
Rgb glow_of(Rgb c) { return mix(richer(c, 1.1f, 0), {255, 255, 255}, 0.52f); }
int candy_of(Rgb c) {
    int best = 0;
    float d = 1e9f;
    const float g = (c.r + c.g + c.b) / 3;
    for (int i = 0; i < (int)std::size(k_candy); i++) { // the same colour in shade is still that colour
        const Rgb& o = k_candy[i].game;
        const float og = (o.r + o.g + o.b) / 3, k = std::clamp(og / std::max(1.f, g), 1.f, 1.35f), e = std::min(apart(c, o), apart(mul(c, k), o) + 24);
        if (e < d) { d = e; best = i; }
    }
    return d < 110 ? best : -1;
}

struct Material { char kind; int candy; Rgb plain, patch, line, glow; int uses; };
struct Wall { char kind; Rgb low, high, line, glow; float rise; bool banded = false; Rgb band = {}; }; // what one square's wall is like

Rgb liquid_of(Rgb c) {
    if (c.r > 190 && c.b < 90) return {250, 118, 22};                 // lava
    if (c.b > c.r + 30) return {40, 180, 192}; // water, turquoise as in the PC version's pictures
    if (c.r > c.g * 1.35f && c.g > c.b * 1.3f) return {128, 38, 22};  // mud, dark red
    return richer(c, 1.3f, 130);                                      // poison
}
Wall wall_of(char kind, Rgb c, float rise, float red = 0) { // red: how much more red than green there is in a run of striped rock, which has two colours
    Wall w{kind, {}, {}, {}, {}, rise};
    const float high = std::max({c.r, c.g, c.b}), low = std::min({c.r, c.g, c.b}), sat = (high - low) / std::max(high, 1.f);
    if (kind == 'H') return {kind, {10, 98, 26}, {42, 152, 56}, {8, 70, 20}, {122, 214, 100}, rise};
    if (kind == 'R' && c.r > c.g * 1.25f && c.b > c.g * 0.78f && c.b < c.g * 0.9f && high > 180) return {kind, {150, 82, 62}, {214, 134, 106}, {100, 48, 34}, {250, 210, 188}, rise}; // the snow's coral rock
    if (kind == 'S' && c.b > c.r + 15 && c.r > 180) return {kind, {72, 94, 140}, {130, 158, 208}, {48, 60, 92}, {214, 228, 250}, rise}; // banks of ice
    if (kind == 'T' && c.r >= c.g && c.r < c.g * 1.25f && c.b > c.g * 0.2f && c.b < c.g * 0.4f) return {kind, {116, 122, 24}, {190, 198, 50}, {66, 70, 12}, {232, 234, 124}, rise}; // the jungle's striped rock
    if (kind == 'T' && c.r > c.g * 1.06f && c.b > c.g * 0.88f && c.r > 190 && red > 1.15f) return {kind, {130, 95, 84}, {204, 155, 139}, {84, 54, 50}, {244, 214, 200}, rise};
    if (kind == 'T' && c.r > c.g * 1.06f && c.b > c.g * 0.88f && c.r > 190) return {kind, {126, 122, 74}, {204, 200, 132}, {80, 78, 44}, {240, 238, 200}, rise}; // the farm's, with a white fence on it or without
    if (kind == 'R' && high < 62 && std::fabs(c.r - c.g) < 3) return {kind, {50, 66, 26}, {88, 110, 50}, {30, 42, 14}, {170, 188, 140}, rise}; // the jungle's black rock
    if (kind == 'T' && c.r > 198 && red < 1.08f && c.b > c.g * 0.54f && c.b < c.g * 0.7f) return {kind, {120, 124, 44}, {200, 204, 88}, {74, 76, 26}, {236, 238, 170}, rise}; // the woods' striped rock
    if (is(kind, "RTM") && c.r >= c.g && c.g > c.b * 1.04f && sat > 0.38f && c.r < c.g * 2.1f) return {kind, {128, 74, 14}, {196, 122, 34}, {88, 48, 8}, {236, 180, 96}, rise}; // toffee
    if (is(kind, "RT") && c.r > c.g * 1.7f && std::fabs(c.g - c.b) < 8 && c.r > 120) return {kind, {146, 80, 82}, {208, 134, 126}, {100, 48, 54}, {250, 216, 198}, rise}; // the desert's pink rock
    if (is(kind, "RTMS") && c.r >= c.g && c.g > c.b && sat > 0.38f && high > 150 && c.r < c.g * 1.4f) return {kind, {182, 118, 32}, {238, 180, 70}, {124, 74, 14}, {255, 228, 150}, rise}; // sand
    const bool metal = is(kind, BUILT) && c.g == high && sat < 0.36f && c.b > c.r - 12; // grey, with a green band in its picture
    const Rgb k = richer(c, metal ? 0.25f : sat < 0.12f ? 1.f : is(kind, "RT") && c.g >= c.r * 0.92f ? 1.05f : 1.45f, 0); // rock is not as green as grass
    const float peak = std::max({k.r, k.g, k.b, 1.f});
    w.high = mul(k, (is(kind, "SI") ? 228.f : is(kind, BUILT) ? 214.f : std::clamp(high * 1.45f, 112.f, 204.f)) / peak); // a dark rock stays dark
    w.low = mul(richer(w.high, 1.15f, 0), 0.62f);
    w.line = mul(richer(w.high, 1.25f, 0), 0.40f);
    w.glow = mix(w.high, {255, 255, 255}, 0.55f);
    return w;
}

// ---------------------------------------------------------------- the map
const int MATS = 32;
struct Land {
    float h[MAXC][MAXC];          // squares
    Look look[MAXN][MAXN];
    u8 turn[MAXN][MAXN][4];       // which corner of the picture each corner of the square shows
    int mat[MAXC][MAXC];          // rank, 0 the lowest: what most of the squares around a corner show there
    int part[MAXN][MAXN][4];      // the same for each quarter of a square, as its own picture has it
    bool patch[MAXC][MAXC];
    float light[MAXC][MAXC];      // of ground that rises without a wall
    std::vector<Material> mats;
    bool wall[MAXN][MAXN];
    Wall what[MAXN][MAXN];
    u8 up[MAXN][MAXN];            // of a wall: its high corners
    bool deck[MAXN][MAXN];        // drawn whole from its picture: a station's deck or wall, or stairs
};
Land s;
bool s_on, s_neon; // s_neon: a virtual map, hd_neon.cpp paints it

float rise_of(int x, int z) {
    const float a = s.h[z][x], b = s.h[z][x + 1], c = s.h[z + 1][x], d = s.h[z + 1][x + 1];
    return std::max({a, b, c, d}) - std::min({a, b, c, d});
}
u8 high_of(int x, int z) {
    const float v[4] = {s.h[z][x], s.h[z][x + 1], s.h[z + 1][x], s.h[z + 1][x + 1]};
    const float mid = (std::max({v[0], v[1], v[2], v[3]}) + std::min({v[0], v[1], v[2], v[3]})) / 2;
    u8 m = 0;
    for (int c = 0; c < 4; c++) if (v[c] > mid) m |= (u8)(1 << c);
    if (is(s.look[z][x].kind, "RTM") && (m == 3 || m == 12 || m == 5 || m == 10)) { // a bank that also falls along itself: its picture stands with its top up
        u8 top = 0;
        for (int c = 0; c < 4; c++) if (s.turn[z][x][c] < 2) top |= (u8)(1 << c);
        const int across = top == 3 || top == 12 ? 2 : top == 5 || top == 10 ? 1 : 0;
        bool rises = across != 0;
        for (int c = 0; c < 4; c++) if (top >> c & 1) rises &= v[c] - v[c ^ across] > 0.1f;
        if (rises) m = top;
    }
    return m;
}
bool split_by_wall(int x0, int z0, int x1, int z1) { // two neighbouring corners with a wall going up between them
    if (std::fabs(s.h[z0][x0] - s.h[z1][x1]) < 0.12f) return false;
    const int x = std::min(x0, x1), z = std::min(z0, z1), down = z0 != z1, step = down ? 2 : 1;
    auto parts = [&](int i, int j, int c) { return i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i] && (s.up[j][i] >> c & 1) != (s.up[j][i] >> (c + step) & 1); };
    return parts(x, z, 0) || (down ? parts(x - 1, z, 1) : parts(x, z - 1, 2));
}

int material(char kind, Rgb c, bool make = true) { // its number in s.mats; made when new, or -1
    const char group = kind == 'P' ? 'P' : is(kind, "BbOQmuX") ? 'B' : is(kind, "Vptj") ? 'V' : is(kind, "NaK") ? 'N' : kind == 'l' ? 'B' : kind == 'c' ? 'G' : kind;
    int candy = group == 'P' || group == 'r' || is(kind, "Qs") ? candy_of(c) : -1;
    const Rgb full = group == 'W' ? liquid_of(c) : candy >= 0 ? k_candy[candy].plain : richer(c, 1.35f, group == 'B' || group == 'N' ? 196.f : group == 'G' ? std::clamp(std::max({c.r, c.g, c.b}) * 1.6f - 48, 72.f, 150.f) : 150.f);
    for (size_t i = 0; i < s.mats.size(); i++) {
        const Material& m = s.mats[i];
        if (m.kind == (group == 'r' ? 'P' : group) && (candy >= 0 || m.candy >= 0 ? m.candy == candy : apart(m.plain, full) < 75)) return (int)i;
    }
    if (!make) return -1;
    Material m{group == 'r' ? 'P' : group, candy, full, candy >= 0 ? k_candy[candy].patch : mul(full, 0.86f), line_of(full), glow_of(full), 0};
    if (candy == ROAD) { m.line = {206, 204, 200}; m.glow = {246, 210, 84}; } // its kerb, and the yellow line inside
    s.mats.push_back(m);
    return (int)s.mats.size() - 1;
}

bool beyond(const Look& l) { return l.emblem && half_ground(*l.emblem) && (l.kind != 'N' || apart(l.corner[3], {248, 248, 248}) > 24); } // not a station's white floor
bool cobbled(const Look& l, int c, Rgb& mean) { // that corner of its picture is not one colour: the mean of its stones
    int n[16] = {}, all = 0;
    mean = {0, 0, 0};
    for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) n[l.picture->t[c & 2 ? 63 - v : v][c & 1 ? 63 - u : u] & 15]++;
    for (int i = 0; i < 16; i++) { const Rgb& k = l.picture->pal[i]; mean = {mean.r + k.r * (float)n[i] / 64, mean.g + k.g * (float)n[i] / 64, mean.b + k.b * (float)n[i] / 64}; all = std::max(all, n[i]); }
    return all <= 52;
}
void lay_decks() { // those pictures, and a station's plain white floor from there on
    std::vector<int> run;
    for (int i = 0; i < N * N; i++) {
        const Look& l = s.look[i / N][i % N];
        s.deck[i / N][i % N] = l.emblem && built(l.emblem->what);
        if (s.deck[i / N][i % N] && l.kind == 'N') run.push_back(i);
    }
    for (size_t k = 0; k < run.size(); k++) for (int way = 0; way < 4; way++) {
        const int x = run[k] % N + (way == 0) - (way == 1), z = run[k] / N + (way == 2) - (way == 3);
        if (x < 0 || z < 0 || x >= N || z >= N || s.deck[z][x] || s.look[z][x].kind != 'P' || apart(s.look[z][x].mean, {248, 248, 248}) > 24) continue;
        s.deck[z][x] = true;
        run.push_back(z * N + x);
    }
}

void lay_materials() {
    s.mats.clear();
    static std::array<std::array<int, MATS>, MAXC * MAXC> votes; // by material: more kinds than that on one map are left out
    for (auto& row : s.part) for (auto& q : row) for (int& m : q) m = -1;
    static u8 stony[MAXN][MAXN]; // which corners of a border of blocks are gravel
    std::memset(stony, 0, sizeof stony);
    static int own[MAXN][MAXN][4]; // of a wall of rock: what its own picture shows there
    for (auto& row : own) for (auto& q : row) for (int& m : q) m = -1;
    std::vector<Rgb> pebbly; // what a corner of a picture full of gravel looks like
    Rgb pebbles = {}, stones;
    for (auto& row : s.look) for (const Look& l : row) if (l.kind == 'G') for (int c = 0; c < 4; c++) if (!l.plain[c]) {
        pebbles = l.mean;
        if (std::none_of(pebbly.begin(), pebbly.end(), [&](Rgb k) { return apart(k, l.corner[c]) < 1; })) pebbly.push_back(l.corner[c]);
    }
    for (auto& v : votes) v.fill(0);
    for (int pass = 0; pass < 2; pass++) for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        const Look& l = s.look[z][x];
        const bool sure = !s.wall[z][x] && is(l.kind, "PdfKrsZWw"); // other pictures only show plain grounds that these have
        if (sure == (pass == 1)) continue;
        if (s.deck[z][x]) {
            if (const int g = beyond(l) ? ground_corner(*l.emblem) : -1; g >= 0) for (int c = 0, m = cobbled(l, g, stones) ? material('G', stones) : material('P', l.corner[g]); c < 4 && m < MATS; c++) { // the ground beside it
                s.part[z][x][c] = m;
                if (half_ground(*l.emblem) >> s.turn[z][x][c] & 1) votes[(size_t)((z + (c >> 1)) * C + x + (c & 1))][(size_t)m] += 3;
            }
            continue;
        }
        if (l.kind == 'A') continue; // a pad shows its team, not the ground
        for (int c = 0; c < 4; c++) {
            const int t = s.turn[z][x][c];
            int m = -1, w = 3;
            bool gravel = false;
            const Rgb k = l.corner[t];
            if (is(l.kind, "Ny")) { // the panels in a metal floor are metal
                int metal = 0, floor = 0;
                for (int q = 0; q < 4; q++) {
                    const int i = x + (c & 1) - (q & 1), j = z + (c >> 1) - (q >> 1);
                    if (i < 0 || j < 0 || i >= N || j >= N) continue;
                    metal += s.look[j][i].kind == 'N'; floor += !is(s.look[j][i].kind, "Nym");
                }
                if (metal && !floor) { if (l.kind == 'N') votes[(size_t)((z + (c >> 1)) * C + x + (c & 1))][(size_t)material('N', l.mean)] += 3; continue; }
            }
            if (s.wall[z][x] && l.kind == 'M' && !l.plain[t] && (k.b > k.r + 40 || (k.r > 190 && k.g < 190 && k.b < 60))) { m = material('W', k); w = 8; }
            else if (l.plain[t] && !is(l.kind, "WNX")) {
                if (s.wall[z][x] && apart(k, l.mean) < 60) continue; // the wall itself
                m = material('P', k, sure);
                if (s.wall[z][x] && is(l.kind, BUILT)) w = 1;
            }
            if (l.kind == 'Q') { m = material('P', {176, 176, 176}); w = 2; }
            if (m < 0 && !(s.wall[z][x] && is(l.kind, NATURAL)) && is(l.kind, "WGDLBbOQVptNrcsZmXjl")) { 
                if (is(l.kind, "Nl") && (l.plain[0] || l.plain[1] || l.plain[2] || l.plain[3])) continue; // a trim along something plain
                if (s.wall[z][x] && !(s.up[z][x] >> c & 1)) continue; // a built wall is made of what lies on top of it
                auto pebble = [&](Rgb a) { return std::any_of(pebbly.begin(), pebbly.end(), [&](Rgb b) { return apart(a, b) < 1; }); };
                gravel = !s.wall[z][x] && is(l.kind, "Bb") && pebble(k); // stones up to a border of blocks, but not where that lies on plain ground or against a house
                for (int q = 1; q < 4 && gravel; q++) {
                    const int i = x + (q & 1 ? c & 1 ? 1 : -1 : 0), j = z + (q & 2 ? c >> 1 ? 1 : -1 : 0);
                    if (i < 0 || j < 0 || i >= N || j >= N || s.wall[j][i]) continue;
                    const Look& o = s.look[j][i];
                    gravel = !is(o.kind, "VtXYjN") && !(is(o.kind, "Pd") && o.plain[s.turn[j][i][c ^ q]]);
                }
                m = gravel ? material('G', pebbles) : material(l.kind, l.mean);
                w = l.kind == 'W' ? 8 : s.wall[z][x] ? 1 : 2; // a stream may be one square wide
            }
            if (m < 0 && l.kind == '?') { m = material('P', l.mean); w = 1; }
            if (m < 0 || m >= MATS) continue;
            votes[(size_t)((z + (c >> 1)) * C + x + (c & 1))][(size_t)m] += w;
            if (s.wall[z][x] && (is(l.kind, "RT") || l.shape != ' ') && l.plain[t]) own[z][x][c] = m;
            if (!s.wall[z][x] && (is(l.kind, "PdlGBbOVpWQ") || (is(l.kind, NATURAL) && l.plain[t]))) s.part[z][x][c] = m;
            stony[z][x] |= (u8)(gravel << c);
        }
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (const char f = s.look[z][x].shape; is(f, "abcd")) { // the half of a corner's square that is ground is all of one kind
        const int far = f == 'a' ? 3 : f == 'b' ? 2 : f == 'c' ? 0 : 1;
        int m = -1;
        for (int c = 0; c < 4; c++) if (s.turn[z][x][c] == far || (s.turn[z][x][c] != 3 - far && m < 0)) m = std::max(m, own[z][x][c]);
        for (int c = 0; c < 4; c++) if (s.turn[z][x][c] != 3 - far) own[z][x][c] = m;
    }
    int unknown = 0;
    for (int i = 0; i < C * C; i++) {
        int best = 0;
        for (int m = 1; m < MATS; m++) if (votes[(size_t)i][(size_t)m] > votes[(size_t)i][(size_t)best]) best = m;
        s.mat[i / C][i % C] = votes[(size_t)i][(size_t)best] ? best : -1;
        unknown += !votes[(size_t)i][(size_t)best];
    }
    if (s.mats.empty()) material('P', {0, 168, 0});
    for (int round = 0; unknown && round < 128; round++) { // from beside: from the same height first
        std::vector<std::pair<int, int>> found;
        for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) if (s.mat[z][x] < 0)
            for (int k = 0, best = 99; k < 4; k++) {
                const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3);
                if (i < 0 || j < 0 || i > N || j > N || s.mat[j][i] < 0) continue;
                const int cost = std::fabs(s.h[j][i] - s.h[z][x]) < 0.12f ? 0 : 1;
                if (cost == 1 && round < 6) continue;
                if (cost < best) { best = cost; found.push_back({z * C + x, s.mat[j][i]}); }
            }
        for (auto& f : found) { if (s.mat[f.first / C][f.first % C] < 0) unknown--; s.mat[f.first / C][f.first % C] = f.second; }
    }
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) { // one corner of a trim or a paving alone would be a ball
        const int m = s.mat[z][x];
        if (m < 0 || !is(s.mats[(size_t)m].kind, "NBV")) continue;
        int near[4], best = -1, most = 0;
        bool alone = true, kerb = s.mats[(size_t)m].kind == 'N';
        for (int k = 0; k < 4; k++) { const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3); kerb |= i >= 0 && j >= 0 && i <= N && j <= N && s.mat[j][i] >= 0 && s.mats[(size_t)s.mat[j][i]].candy == ROAD; }
        for (int k = 0; k < 9; k++) if (const int i = x + k % 3 - 1, j = z + k / 3 - 1; k != 4 && i >= 0 && j >= 0 && i <= N && j <= N) alone &= s.mat[j][i] != m || (kerb && !(k & 1)); // a trim also when they touch at a corner
        if (!alone) continue;
        for (int k = 0; k < 4; k++) {
            const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3);
            near[k] = i < 0 || j < 0 || i > N || j > N ? -1 : s.mat[j][i];
        }
        for (int k = 0; k < 4; k++) if (near[k] >= 0) { const int n = (int)std::count(near, near + 4, near[k]); if (n > most) { most = n; best = near[k]; } }
        if (best >= 0) s.mat[z][x] = best;
    }
    for (int i = 0; i < C * C; i++) s.mat[i / C][i % C] = std::max(s.mat[i / C][i % C], 0); // not beyond this map: a larger one's numbers stay there
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) { // where only single corners meet it is the joint between the blocks
        bool joint = true;
        for (int c = 0; c < 4; c++) if (const int i = x - (c & 1), j = z - (c >> 1); i >= 0 && j >= 0 && i < N && j < N) joint &= s.look[j][i].kind != 'G' && !(stony[j][i] & (stony[j][i] - 1));
        for (int c = 0; joint && c < 4; c++) if (const int i = x - (c & 1), j = z - (c >> 1); i >= 0 && j >= 0 && i < N && j < N && stony[j][i] >> c & 1) { stony[j][i] = 0; s.part[j][i][c] = s.mats[(size_t)s.mat[z][x]].kind == 'G' ? material('B', s.look[j][i].mean) : -1; }
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) for (int c = 0; c < 4; c++) {
        int& m = s.part[z][x][c];
        const int most = s.mat[z + (c >> 1)][x + (c & 1)];
        if (!s.wall[z][x] && !c && !stony[z][x] && !is(s.look[z][x].kind, NATURAL)) { // a picture of two grounds agrees with those around it; one of a single ground is what it is
            int (&q)[4] = s.part[z][x];
            if (s.look[z][x].kind == 'l') for (int k = 0; k < 8; k++) if (q[k & 3] < 0) q[k & 3] = std::max(q[(k & 3) ^ 1], q[(k & 3) ^ 2]); // under the painted lines too
            if (q[0] != q[1] || q[0] != q[2] || q[0] != q[3]) q[0] = q[1] = q[2] = q[3] = -1;
        }
        if (s.wall[z][x] && !beyond(s.look[z][x])) for (int k = 0; k < 3; k++) { // beside a wall lies what the ground there shows
            const int i = x + (k == 1 ? 0 : c & 1 ? 1 : -1), j = z + (k == 0 ? 0 : c >> 1 ? 1 : -1), e = c ^ (k == 0 ? 1 : k == 1 ? 2 : 3);
            if (i < 0 || j < 0 || i >= N || j >= N || s.wall[j][i] || s.part[j][i][e] < 0) continue;
            if (m < 0 || s.part[j][i][e] == most) m = s.part[j][i][e];
        }
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) for (int c = 0; c < 4; c++) {
        int& m = s.part[z][x][c];
        if (m < 0) m = s.mat[z + (c >> 1)][x + (c & 1)];
        if (s.wall[z][x] && (s.look[z][x].shape != ' ' ? s.mats[(size_t)m].kind != 'P' : s.mats[(size_t)m].kind == 'W') && own[z][x][c] >= 0) m = own[z][x][c]; // a liquid or a paving lies beside it, not on it
        s.mats[(size_t)m].uses++;
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (is(s.look[z][x].shape, "cd")) for (int c = 0; c < 4; c++) // nor below one that goes in, where only rock shows
        if (s.turn[z][x][c] == (s.look[z][x].shape == 'c' ? 3 : 2)) s.part[z][x][c] = s.part[z][x][3 - c];
    for (int z = 1; z < N - 1; z++) for (int x = 1; x < N - 1; x++) if (const Look& l = s.look[z][x]; l.kind == 'R' && is(l.shape, "cd")) // rock that runs out before a bank lies in the ground on top of both
        for (int k = 0; k < 2; k++) {
            const Look &a = s.look[z - k][x - !k], &b = s.look[z + k][x + !k];
            auto bank = [](const Look& a, const Look& b) { return a.kind == 'M' && a.shape == '=' && b.kind == 'R' && is(b.shape, "cd"); };
            if (!bank(a, b) && !bank(b, a)) continue;
            for (int c = 0; c < 4; c++) if (s.turn[z][x][c] == (l.shape == 'c' ? 0 : 1)) for (int e = 0, m = s.part[z][x][c]; e < 4; e++) s.part[z][x][e] = m;
        }
    for (Material& m : s.mats) m.uses = (m.uses + 3) / 4;
    auto all = [&](auto put) {
        for (int i = 0; i < C * C; i++) put(s.mat[i / C][i % C]);
        for (int i = 0; i < N * N; i++) for (int& m : s.part[i / N][i % N]) put(m);
    };
    // plain ground lies lowest, the commonest first; then what lies on it, liquids last
    std::vector<int> order, rank;
    for (size_t i = 0; i < s.mats.size(); i++) if (s.mats[i].uses) order.push_back((int)i);
    auto weight = [&](int i) { const Material& m = s.mats[(size_t)i]; return (m.kind == 'P' ? 0 : m.kind == 'W' ? 2 : 1) * 100000 - m.uses; };
    std::sort(order.begin(), order.end(), [&](int a, int b) { return weight(a) < weight(b); });
    rank.assign(s.mats.size(), 0);
    std::vector<Material> sorted;
    for (int i : order) { rank[(size_t)i] = (int)sorted.size(); sorted.push_back(s.mats[(size_t)i]); }
    s.mats.swap(sorted);
    all([&](int& m) { m = rank[(size_t)m]; });
    while (s.mats.size() > 16) { // the rarest one becomes the one most like it
        size_t least = 0, like = 0;
        for (size_t i = 1; i < s.mats.size(); i++) if (s.mats[i].uses < s.mats[least].uses) least = i;
        float d = 1e9f;
        for (size_t i = 0; i < s.mats.size(); i++) if (i != least && apart(s.mats[i].plain, s.mats[least].plain) < d) { d = apart(s.mats[i].plain, s.mats[least].plain); like = i; }
        s.mats[like].uses += s.mats[least].uses;
        all([&](int& m) { if (m == (int)least) m = (int)like; if (m > (int)least) m--; });
        s.mats.erase(s.mats.begin() + (long)least);
    }
}

void lay_walls() {
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        const Look& l = s.look[z][x];
        const float r = rise_of(x, z);
        s.wall[z][x] = is(l.kind, NATURAL) ? r > (l.kind == 'S' ? 0.3f : 0.1f) : is(l.kind, BUILT) ? r > 0.3f : l.kind == '?' && r > 0.6f;
        s.up[z][x] = high_of(x, z);
        if (l.shape == ' ') continue; // rock is where its picture has it
        s.wall[z][x] = true;
        s.up[z][x] = 0;
        for (int c = 0; c < 4; c++) if (const int t = s.turn[z][x][c]; l.shape == '=' ? t < 2 : l.shape == 'a' ? t == 0 : l.shape == 'b' ? t == 1 : l.shape == 'c' ? t != 3 : t != 2) s.up[z][x] |= (u8)(1 << c);
    }
    // A side of a built wall's square that is clearly above the other is its top, however uneven the ground at the foot and also
    // where the wall climbs along itself; where it climbs as much as it rises, the walls beside tell which way it runs.
    static bool open[MAXN][MAXN];
    std::memset(open, 0, sizeof open);
    auto built = [&](int x, int z) { return x >= 0 && z >= 0 && x < N && z < N && s.wall[z][x] && is(s.look[z][x].kind, BUILT); };
    for (int pass = 0; pass < 4; pass++) for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        if (!built(x, z) || (pass && !open[z][x])) continue;
        static const int SIDE[4][2] = {{0, 1}, {2, 3}, {0, 2}, {1, 3}};
        auto h = [&](int c) { return s.h[z + (c >> 1)][x + (c & 1)]; };
        for (int k = 0; k < 4; k++) {
            const int a = SIDE[k][0], b = SIDE[k][1], across = k < 2 ? 2 : 1, dx = k < 2, dz = !dx; // dx, dz: along it
            const u8 up = (u8)(1 << a | 1 << b);
            const float rise = std::min(h(a) - h(a ^ across), h(b) - h(b ^ across)), top = std::fabs(h(a) - h(b)), climb = std::max(top, std::fabs(h(a ^ across) - h(b ^ across)));
            const bool sure = (std::min(h(a), h(b)) - std::max(h(a ^ across), h(b ^ across)) > 0.3f && top < 0.2f) || (rise > 0.3f && rise > 1.5f * climb);
            if (!pass) { if (sure) { s.up[z][x] = up; open[z][x] = false; break; } open[z][x] |= rise > 0.3f && rise > 0.8f * climb; continue; }
            if (rise <= 0.3f || rise <= 0.8f * climb) continue;
            const bool before = built(x - dx, z - dz), after = built(x + dx, z + dz);
            auto same = [&](int i, int j) { // one that climbs too: beside a level one this is a corner
                if (!built(i, j) || open[j][i] || s.up[j][i] != up) return false;
                return std::fabs(s.h[j + (a >> 1)][i + (a & 1)] - s.h[j + (b >> 1)][i + (b & 1)]) > 0.3f;
            };
            if (pass == 3 ? same(x - dz, z - dx) || same(x + dz, z + dx) : pass == 1 ? before && after && !(built(x - dz, z - dx) && built(x + dz, z + dx)) : same(x - dx, z - dz) || same(x + dx, z + dz)) { s.up[z][x] = up; open[z][x] = false; break; }
        }
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if ((s.look[z][x].wide > 0 && rise_of(x, z) < 1.3f) || is(s.look[z][x].kind, "ty")) s.wall[z][x] = false; // plates lie flat, stairs are drawn whole
    // A step on top of a built wall, and what an explosion has pushed in or up on a built floor, is no wall of its own.
    static bool seen[MAXN][MAXN], tall[MAXN][MAXN];
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) tall[z][x] = s.wall[z][x] && is(s.look[z][x].kind, BUILT) && rise_of(x, z) > 0.8f;
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (s.wall[z][x] && is(s.look[z][x].kind, BUILT) && rise_of(x, z) < 0.62f)
        for (int k = 0; k < 9; k++) { const int a = x + k % 3 - 1, b = z + k / 3 - 1; if (a >= 0 && b >= 0 && a < N && b < N && tall[b][a]) s.wall[z][x] = false; }
    std::memset(seen, 0, sizeof seen);
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        if (!s.wall[z][x] || seen[z][x]) continue;
        std::vector<int> all = {z * N + x};
        seen[z][x] = true;
        bool built = true;
        float lo = 1e9f, hi = -1e9f, most = 0; // of the corners that also belong to ground
        for (size_t i = 0; i < all.size(); i++) {
            const int a = all[i] % N, b = all[i] / N;
            built &= is(s.look[b][a].kind, BUILT);
            most = std::max(most, rise_of(a, b));
            for (int k = 0; k < 9; k++) { const int c = a + k % 3 - 1, d = b + k / 3 - 1; if (c >= 0 && d >= 0 && c < N && d < N && s.wall[d][c] && !seen[d][c]) { seen[d][c] = true; all.push_back(d * N + c); } }
            for (int c = 0; c < 4; c++) {
                const int vx = a + (c & 1), vz = b + (c >> 1);
                for (int k = 0; k < 4; k++) { const int e = vx - (k & 1), f = vz - (k >> 1); if (e >= 0 && f >= 0 && e < N && f < N && !s.wall[f][e]) { lo = std::min(lo, s.h[vz][vx]); hi = std::max(hi, s.h[vz][vx]); break; } }
            }
        }
        if (built && ((most < 1.3f && all.size() <= 25 && hi - lo < 0.45f) || (most < 0.9f && all.size() <= 6))) for (int i : all) s.wall[i / N][i % N] = false;
    }
    // one colour for a whole run of walls: the middle one of its squares, whose pictures also show what lies beside
    static int size[MAXN][MAXN];
    static float red[MAXN][MAXN]; // of the middle one of its squares, with its fringe
    std::vector<std::vector<int>> few;
    std::memset(seen, 0, sizeof seen);
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        if (!s.wall[z][x] || seen[z][x]) continue;
        auto kind = [&](int i) { const char k = s.look[i / N][i % N].kind; return k == '?' ? 'R' : k; };
        auto hue = [&](int i) { const Rgb c = s.look[i / N][i % N].mean; return mul(c, 160 / std::max({c.r, c.g, c.b, 1.f})); };
        std::vector<int> run = {z * N + x};
        seen[z][x] = true;
        for (size_t i = 0; i < run.size(); i++) for (int k = 0; k < 9; k++) {
            const int a = run[i] % N + k % 3 - 1, b = run[i] / N + k / 3 - 1;
            if (a < 0 || b < 0 || a >= N || b >= N || seen[b][a] || !s.wall[b][a] || kind(b * N + a) != kind(run[i])) continue;
            if (!is(kind(run[i]), "MSICH") && apart(hue(b * N + a), hue(run[i])) > 62) continue;
            seen[b][a] = true;
            run.push_back(b * N + a);
        }
        std::vector<float> c[3];
        for (int i : run) { const Rgb m = s.look[i / N][i % N].mean; c[0].push_back(m.r); c[1].push_back(m.g); c[2].push_back(m.b); }
        for (auto& v : c) std::nth_element(v.begin(), v.begin() + (long)(v.size() / 2), v.end());
        const Rgb m = {c[0][run.size() / 2], c[1][run.size() / 2], c[2][run.size() / 2]};
        for (int i : run) { s.what[i / N][i % N] = wall_of(kind(i), m, rise_of(i % N, i / N)); size[i / N][i % N] = (int)run.size(); }
        std::vector<float> redder;
        for (int i : run) { const Rgb& w = s.look[i / N][i % N].whole; redder.push_back(w.r / std::max(w.g, 1.f)); }
        std::nth_element(redder.begin(), redder.begin() + (long)(run.size() / 2), redder.end());
        for (int i : run) red[i / N][i % N] = redder[run.size() / 2];
        if (is(kind(run[0]), BUILT)) for (int i : run) { // as high as beside, so that the shade stays the same along it
            float high = 0;
            for (int k = 0; k < 9; k++) { const int a = i % N + k % 3 - 1, b = i / N + k / 3 - 1; if (a >= 0 && b >= 0 && a < N && b < N && s.wall[b][a] && is(s.look[b][a].kind, BUILT)) high = std::max(high, rise_of(a, b)); }
            s.what[i / N][i % N].rise = high;
        }
        if (run.size() <= 4 && is(kind(run[0]), NATURAL)) few.push_back(run);
    }
    std::map<std::pair<char, u64>, std::pair<Rgb, int>> rocks; // rock and earth: one colour for every palette they come in
    auto kin = [](const Look& l) { return std::make_pair(is(l.kind, "RT") ? 'R' : l.kind, l.palette); };
    for (auto& row : s.look) for (const Look& l : row) if (l.shape != ' ') { auto& q = rocks[kin(l)]; q.first = {q.first.r + l.mean.r, q.first.g + l.mean.g, q.first.b + l.mean.b}; q.second++; }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (const Look& l = s.look[z][x]; l.shape != ' ') { const auto& q = rocks[kin(l)]; s.what[z][x] = wall_of(l.kind, mul(q.first, 1.f / (float)q.second), rise_of(x, z), red[z][x]); }
    for (int z = 1; z < N - 1; z++) for (int x = 1; x < N - 1; x++) if (s.look[z][x].shape != ' ' && is(s.look[z][x].kind, "RT")) { // one square of rock in a bank of earth is of that bank
        int rock = 0, earth = -1;
        for (int k = 0; k < 4; k++) if (const int i = z * N + x + (k == 0) - (k == 1) + N * ((k == 2) - (k == 3)); s.look[i / N][i % N].shape != ' ') { if (is(s.look[i / N][i % N].kind, "RT")) rock++; else if (s.look[i / N][i % N].kind == 'M') earth = i; }
        if (rock || earth < 0) continue;
        const float rise = s.what[z][x].rise;
        s.what[z][x] = s.what[earth / N][earth % N]; s.what[z][x].rise = rise;
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (s.wall[z][x] && s.what[z][x].kind == 'N') // the band goes on where a picture has none
        for (int k = 0, best = 99; k < 25; k++) {
            const int a = x + k % 5 - 2, b = z + k / 5 - 2, far = std::abs(a - x) + std::abs(b - z);
            if (a < 0 || b < 0 || a >= N || b >= N || far >= best || !s.wall[b][a] || !s.look[b][a].banded) continue;
            best = far; s.what[z][x].banded = true; s.what[z][x].band = richer(s.look[b][a].band, 1.f, 224);
        }
    for (const std::vector<int>& run : few) { // a few squares in the middle of another wall are part of it
        int from = -1, most = (int)run.size() * 2;
        for (int i : run) for (int k = 0; k < 9; k++) {
            const int a = i % N + k % 3 - 1, b = i / N + k / 3 - 1;
            if (a < 0 || b < 0 || a >= N || b >= N || !s.wall[b][a] || size[b][a] <= most || !is(s.what[b][a].kind, NATURAL)) continue;
            most = size[b][a]; from = b * N + a;
        }
        if (from < 0) continue;
        const Wall w = s.what[from / N][from % N];
        for (int i : run) if (s.look[i / N][i % N].shape == ' ') { const float rise = s.what[i / N][i % N].rise; s.what[i / N][i % N] = w; s.what[i / N][i % N].rise = rise; }
    }
}

void lay_light() {
    static float sum[MAXC][MAXC];
    static int n[MAXC][MAXC];
    std::memset(sum, 0, sizeof sum); std::memset(n, 0, sizeof n);
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (!s.wall[z][x]) {
        const float gx = (s.h[z][x + 1] + s.h[z + 1][x + 1] - s.h[z][x] - s.h[z + 1][x]) / 2, gz = (s.h[z + 1][x] + s.h[z + 1][x + 1] - s.h[z][x] - s.h[z][x + 1]) / 2;
        const float l = 0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz);
        for (int c = 0; c < 4; c++) { sum[z + (c >> 1)][x + (c & 1)] += l; n[z + (c >> 1)][x + (c & 1)]++; }
    }
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) s.light[z][x] = n[z][x] ? std::clamp(sum[z][x] / n[z][x], 0.6f, 1.08f) : 1.f;
}

// The wide patches of a second tone: rectangles laid over each other, away from other materials.
void lay_patches() {
    std::memset(s.patch, 0, sizeof s.patch);
    for (int j = -1; j < 10; j++) for (int i = -1; i < 10; i++) {
        const u32 d = dice(i + 31, j + 57);
        if (d % 100 >= 46) continue;
        const int x = i * 7 + (int)(d >> 8) % 5, z = j * 7 + (int)(d >> 12) % 5, w = 3 + (int)(d >> 16) % 6, h = 3 + (int)(d >> 20) % 6;
        for (int b = std::max(0, z); b < std::min(C, z + h); b++) for (int a = std::max(0, x); a < std::min(C, x + w); a++) s.patch[b][a] = true;
    }
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) if (s.wall[z][x]) for (int c = 0; c < 4; c++) if (s.up[z][x] >> c & 1 || beyond(s.look[z][x])) s.patch[z + (c >> 1)][x + (c & 1)] = false;
    static bool keep[MAXC][MAXC];
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) {
        const Material& m = s.mats[(size_t)s.mat[z][x]];
        keep[z][x] = s.patch[z][x] && m.kind == 'P' && m.uses > 60 && !(m.plain.b > m.plain.r + 80 && m.plain.b > m.plain.g + 40);
        for (int b = std::max(0, z - 1); b <= std::min(N, z + 1); b++) for (int a = std::max(0, x - 1); a <= std::min(N, x + 1); a++)
            for (int c = 0; c < 4; c++) if (const int i = a - (c & 1), j = b - (c >> 1); i >= 0 && j >= 0 && i < N && j < N && s.look[j][i].shape == ' ') keep[z][x] &= s.part[j][i][c] == s.mat[z][x] || std::fabs(s.h[b][a] - s.h[z][x]) > 0.12f;
    }
    std::memcpy(s.patch, keep, sizeof keep);
    static bool seen[MAXC][MAXC];
    std::memset(seen, 0, sizeof seen);
    for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) { // the small ones go, and those that would fill half a hollow
        if (!s.patch[z][x] || seen[z][x]) continue;
        std::vector<V2> at = {{(float)x, (float)z}};
        seen[z][x] = true;
        for (size_t i = 0; i < at.size(); i++) for (int k = 0; k < 4; k++) {
            const int a = (int)at[i].x + (k == 0) - (k == 1), b = (int)at[i].z + (k == 2) - (k == 3);
            if (a < 0 || b < 0 || a > N || b > N || seen[b][a] || !s.patch[b][a] || split_by_wall((int)at[i].x, (int)at[i].z, a, b)) continue;
            seen[b][a] = true;
            at.push_back({(float)a, (float)b});
        }
        std::vector<V2> room = at; // the level ground it lies on
        static bool level[MAXC][MAXC];
        std::memset(level, 0, sizeof level);
        for (V2 q : at) level[(int)q.z][(int)q.x] = true;
        for (size_t i = 0; i < room.size() && room.size() < 100; i++) for (int k = 0; k < 4; k++) {
            const int c = (int)room[i].x, d = (int)room[i].z, a = c + (k == 0) - (k == 1), b = d + (k == 2) - (k == 3);
            if (a < 0 || b < 0 || a > N || b > N || level[b][a] || split_by_wall(c, d, a, b) || std::fabs(s.h[b][a] - s.h[d][c]) > 0.12f) continue;
            level[b][a] = true;
            room.push_back({(float)a, (float)b});
        }
        int foot = 0; // how many of its corners lie at a wall
        for (V2 q : at) for (int c = 0; c < 4; c++) if (const int i = (int)q.x - (c & 1), j = (int)q.z - (c >> 1); i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i]) { foot++; break; }
        if (at.size() < 9 || (room.size() < 100 && foot * 2 > (int)at.size())) for (V2 q : at) s.patch[(int)q.z][(int)q.x] = false;
    }
}

// ---------------------------------------------------------------- borders
enum { FOOT, TOP, PATCH, MATTER, MOST = MATTER + 16 }; // MATTER + rank: that material and all above it
const float REACH = 1.5f;
struct Edge { V2 a, b; int tile; float turn; bool rock = false, face = false, shut = false; }; // rock: of a wall of rock or earth, which ends where a built one begins; face: painted on its own face (hd_face.h); shut: with another wall right at its foot
struct Line { V2 a, b, c; float r; bool arc, in; int tile; float len; }; // as Stroke, and the square of the wall
bool s_half[MAXN][MAXN][2], s_other[MAXN][MAXN]; // of a wall's square: which halves rise, and how it is cut
std::vector<Line> s_lines[MOST], s_rims; // rims: along the foot and the ends of every built wall, whatever lies beside it
std::vector<u16> s_near[MOST][MAXN][MAXN], s_near_rim[MAXN][MAXN];

void round_off(const std::vector<Edge>& edges, std::vector<Line>& to, bool stairs) { // stairs: steps of one square become a cut at 45 degrees
    auto key = [](V2 p) { return (int)std::lround(p.z * 2 + 4) * 1000 + (int)std::lround(p.x * 2 + 4); };
    std::unordered_map<int, std::vector<int>> from;
    for (size_t i = 0; i < edges.size(); i++) from[key(edges[i].a)].push_back((int)i);
    std::vector<float> ta(edges.size(), 0.f), tb(edges.size(), 0.f);
    auto dir = [&](size_t i, float& len) { const Edge& e = edges[i]; len = std::hypot(e.b.x - e.a.x, e.b.z - e.a.z); return V2{(e.b.x - e.a.x) / len, (e.b.z - e.a.z) / len}; };
    std::vector<Line> arcs;
    std::vector<int> after(edges.size(), -1), before(edges.size(), -1), bend(edges.size(), 0); // bend: at an edge's end
    for (int pass = 0; pass < 2; pass++) for (size_t i = 0; i < edges.size(); i++) {
        auto f = from.find(key(edges[i].b));
        if (f == from.end()) continue;
        float l0, l1, best = 1e9f;
        const V2 d = dir(i, l0);
        size_t next = 0;
        for (int j : f->second) {
            const V2 e = dir((size_t)j, l1);
            float ang = std::atan2(e.x * -d.z - e.z * -d.x, -e.x * d.x - e.z * d.z);
            if (ang <= 1e-3f) ang += 6.2831853f;
            if (ang < best) { best = ang; next = (size_t)j; }
        }
        const V2 e = dir(next, l1);
        const float side = d.x * e.z - d.z * e.x, turn = std::atan2(std::fabs(side), d.x * e.x + d.z * e.z);
        if (turn < 0.01f || turn > 3.1f || edges[i].rock != edges[next].rock) continue;
        if (!pass) { after[i] = (int)next; before[next] = (int)i; bend[i] = side > 0 ? 1 : -1; continue; }
        const bool exact = stairs && edges[i].turn < 0.5f && edges[next].turn < 0.5f && l0 > 0.51f && l1 > 0.51f; // two plain squares meet there: the game's own corner
        const bool cut = stairs && !exact && ((l0 < 1.01f && before[i] >= 0 && bend[(size_t)before[i]] == -bend[i]) || (l1 < 1.01f && after[next] >= 0 && bend[next] == -bend[i]));
        float t = std::min({edges[i].turn, edges[next].turn, l0 / 2, l1 / 2});
        if (side > 0 && edges[i].face && edges[next].face && edges[i].shut != edges[next].shut) continue; // there is no ground for its corner to go round on
        if (side > 0 && (edges[i].face || edges[next].face)) t = std::min(t, 0.14f / std::tan(turn / 4)); // no further from the corner than the foot reaches out on the ground
        const float r = t / std::tan(turn / 2), k = side > 0 ? 1.f : -1.f;
        const V2 p = edges[i].b, p1 = {p.x - d.x * t, p.z - d.z * t}, p2 = {p.x + e.x * t, p.z + e.z * t};
        if (cut) arcs.push_back({p1, p2, {}, 0, false, true, edges[i].tile, std::hypot(p2.x - p1.x, p2.z - p1.z)});
        else arcs.push_back({p1, p2, {p1.x - d.z * k * r, p1.z + d.x * k * r}, r, true, side > 0, edges[i].tile, r * turn});
        tb[i] = t; ta[next] = t;
    }
    for (size_t i = 0; i < edges.size(); i++) {
        float l;
        const V2 d = dir(i, l);
        if (ta[i] + tb[i] > l - 1e-4f) continue;
        to.push_back({{edges[i].a.x + d.x * ta[i], edges[i].a.z + d.z * ta[i]}, {edges[i].b.x - d.x * tb[i], edges[i].b.z - d.z * tb[i]}, {}, 0, false, true, edges[i].tile, l - ta[i] - tb[i]});
    }
    to.insert(to.end(), arcs.begin(), arcs.end());
}

void lay_lines(int m, const std::vector<Edge>& edges) {
    s_lines[m].clear();
    round_off(edges, s_lines[m], m > PATCH);
    for (auto& row : s_near[m]) for (auto& v : row) v.clear();
    for (size_t i = 0; i < s_lines[m].size(); i++) {
        const Line& l = s_lines[m][i];
        const float g = (m <= TOP ? REACH : 0.8f) + 0.2f;
        for (int z = std::max(0, (int)std::floor(std::min(l.a.z, l.b.z) - g)); z <= std::min(N - 1, (int)std::floor(std::max(l.a.z, l.b.z) + g)); z++)
            for (int x = std::max(0, (int)std::floor(std::min(l.a.x, l.b.x) - g)); x <= std::min(N - 1, (int)std::floor(std::max(l.a.x, l.b.x) + g)); x++) s_near[m][z][x].push_back((u16)i);
    }
}

void lay_borders() {
    std::vector<Edge> edges[2], flat, rims;
    auto turned = [](V2 a, V2 b, V2 inside, int tile, float turn) {
        if ((b.x - a.x) * (inside.z - a.z) - (b.z - a.z) * (inside.x - a.x) < 0) std::swap(a, b);
        return Edge{a, b, tile, turn, false};
    };
    // a wall's square is cut so that a corner alone on its height stands apart; the half that is level is ground
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        s_half[z][x][0] = s_half[z][x][1] = s.wall[z][x];
        const u8 up = s.up[z][x];
        s_other[z][x] = up == 1 || up == 14 || up == 8 || up == 7; // the cut runs from x + 1, z to x, z + 1
        if (!s.wall[z][x]) continue;
        if (const char shape = s.look[z][x].shape; shape != ' ') { // of a corner's square only the half with that corner is rock
            if (shape != '=') for (int k = 0; k < 2; k++) { const int far = s_other[z][x] ? (k ? 3 : 0) : (k ? 2 : 1); s_half[z][x][k] = (up >> far & 1) == (is(shape, "ab") ? 1 : 0); }
            continue;
        }
        for (int k = 0; k < 2; k++) {
            const int out = s_other[z][x] ? (k ? 0 : 3) : (k ? 1 : 2);
            float lo = 1e9f, hi = -1e9f;
            for (int c = 0; c < 4; c++) if (c != out) { const float h = s.h[z + (c >> 1)][x + (c & 1)]; lo = std::min(lo, h); hi = std::max(hi, h); }
            const int with = up & (15 & ~(1 << out)); // of a built wall, a half that is all foot or all top is ground too
            float even = 0.2f; // of its rise; more where the ground beside a drawn wall's slant bends up to it
            for (int c = 0; c < 4; c++) if (c != out) for (int q = 0; q < 4; q++) if (const int i = x + (c & 1) - (q & 1), j = z + (c >> 1) - (q >> 1); i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i] && is(s.what[z][x].kind, NATURAL) && s.up[z][x] >> (3 - out) & 1 && beyond(s.look[j][i])) even = 0.45f;
            if (hi - lo < 0.12f || (hi - lo) < even * s.what[z][x].rise || (is(s.what[z][x].kind, BUILT) && (!with || with == (15 & ~(1 << out))))) s_half[z][x][k] = false;
        }
    }
    // the half of a square that has the side between two of its corners
    auto by = [&](int x, int z, int c0, int c1) { const int out1 = s_other[z][x] ? 0 : 1; return s_half[z][x][out1 == c0 || out1 == c1 ? 0 : 1]; };
    auto border = [&](int x, int z, int c0, int c1, V2 inside) { // of the wall in square x, z
        const bool top = (s.up[z][x] >> c0 & 1) && (s.up[z][x] >> c1 & 1);
        if (s.look[z][x].shape != ' ' && (s.up[z][x] >> c0 & 1) != (s.up[z][x] >> c1 & 1)) { // a face just ends there, but for a bank along what flows past it
            const int i = x + (c0 & c1 & 1 ? 1 : (c0 | c1) & 1 ? 0 : -1), j = z + (c0 & c1 & 2 ? 1 : (c0 | c1) & 2 ? 0 : -1);
            if (i < 0 || j < 0 || i >= N || j >= N || (i == x) == (j == z) || s.wall[j][i] || s.look[j][i].kind != 'W' || std::fabs(s.h[z + (c0 >> 1)][x + (c0 & 1)] - s.h[z + (c1 >> 1)][x + (c1 & 1)]) > 0.6f) return;
        }
        edges[top].push_back(turned({(float)(x + (c0 & 1)), (float)(z + (c0 >> 1))}, {(float)(x + (c1 & 1)), (float)(z + (c1 >> 1))}, inside, z * N + x, is(s.what[z][x].kind, NATURAL) ? 0.5f : 0.14f));
        edges[top].back().face = s.look[z][x].shape != ' ';
        edges[top].back().rock = is(s.what[z][x].kind, NATURAL);
        if (const int across = c0 ^ c1; !top && across != 3) { // not for the cut through a corner's square
            const int over = 3 ^ across, d = c0 & over ? 1 : -1, i = x + (over & 1 ? d : 0), j = z + (over & 2 ? d : 0);
            edges[top].back().shut = i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i] && by(i, j, c0 ^ over, c1 ^ over);
        }
    };
    auto step = [&](int x, int z, int c0, int c1) { return ((s.up[z][x] >> c0 & 1) << 1) | (s.up[z][x] >> c1 & 1); };
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        const float X = (float)x, Z = (float)z;
        if (s.wall[z][x] && s_half[z][x][0] != s_half[z][x][1]) {
            const bool first = s_half[z][x][0]; // it has corner 0 (other cut) or 1
            const int c0 = s_other[z][x] ? 1 : 0, c1 = 3 - c0;
            const V2 in = s_other[z][x] ? (first ? V2{X, Z} : V2{X + 1, Z + 1}) : first ? V2{X + 1, Z} : V2{X, Z + 1};
            if (is(s.what[z][x].kind, BUILT) && step(x, z, c0, c1) == 0) rims.push_back(turned({(float)(x + (c0 & 1)), (float)(z + (c0 >> 1))}, {(float)(x + (c1 & 1)), (float)(z + (c1 >> 1))}, in, z * N + x, 0.14f));
            if (s_other[z][x]) border(x, z, 1, 2, first ? V2{X, Z} : V2{X + 1, Z + 1}); else border(x, z, 0, 3, first ? V2{X + 1, Z} : V2{X, Z + 1});
        }
        for (int k = 0; k < 2; k++) { // the side to the right, the one below
            const int i = x + (k == 0), j = z + (k == 1), a0 = k ? 2 : 1, a1 = 3, b0 = 0, b1 = k ? 1 : 2;
            if (i >= N || j >= N) continue;
            const bool a = by(x, z, a0, a1), b = by(i, j, b0, b1);
            const V2 in = {X + 0.5f, Z + 0.5f}, out = {(float)i + 0.5f, (float)j + 0.5f};
            const bool stacked = a && b && ((step(x, z, a0, a1) == 3 && step(i, j, b0, b1) == 0) || (step(x, z, a0, a1) == 0 && step(i, j, b0, b1) == 3));
            for (int e = 0; e < 2; e++) {
                const int u = e ? i : x, v = e ? j : z, c0 = e ? b0 : a0, c1 = e ? b1 : a1;
                if (!(e ? b : a) || !is(s.what[v][u].kind, BUILT) || step(u, v, c0, c1) == 3) continue;
                const bool other = e ? a : b;
                if (other && is(s.what[e ? z : j][e ? x : i].kind, BUILT)) continue;
                rims.push_back(turned({(float)(u + (c0 & 1)), (float)(v + (c0 >> 1))}, {(float)(u + (c1 & 1)), (float)(v + (c1 >> 1))}, e ? out : in, v * N + u, other ? 0.03f : 0.14f));
            }
            if (a && (!b || stacked)) border(x, z, a0, a1, in);
            if (b && (!a || stacked)) border(i, j, b0, b1, out);
        }
    }
    lay_lines(FOOT, edges[0]);
    lay_lines(TOP, edges[1]);
    s_rims.clear();
    round_off(rims, s_rims, false);
    for (auto& row : s_near_rim) for (auto& v : row) v.clear();
    for (size_t i = 0; i < s_rims.size(); i++) {
        const Line& l = s_rims[i];
        for (int z = std::max(0, (int)std::floor(std::min(l.a.z, l.b.z) - 0.1f)); z <= std::min(N - 1, (int)std::floor(std::max(l.a.z, l.b.z) + 0.1f)); z++)
            for (int x = std::max(0, (int)std::floor(std::min(l.a.x, l.b.x) - 0.1f)); x <= std::min(N - 1, (int)std::floor(std::max(l.a.x, l.b.x) + 0.1f)); x++) s_near_rim[z][x].push_back((u16)i);
    }
    auto between = [&](auto inside, auto skip, int layer) {
        flat.clear();
        for (int z = 0; z < C; z++) for (int x = 0; x < C; x++) {
            const float X = (float)x, Z = (float)z;
            const bool d = inside(x, z);
            if (x < N && d != inside(x + 1, z) && !skip(x, z, x + 1, z)) flat.push_back(turned({X + 0.5f, Z - 0.5f}, {X + 0.5f, Z + 0.5f}, {X + (d ? 0.f : 1.f), Z}, 0, 0.5f));
            if (z < N && d != inside(x, z + 1) && !skip(x, z, x, z + 1)) flat.push_back(turned({X - 0.5f, Z + 0.5f}, {X + 0.5f, Z + 0.5f}, {X, Z + (d ? 0.f : 1.f)}, 0, 0.5f));
        }
        lay_lines(layer, flat);
    };
    between([](int x, int z) { return s.patch[z][x]; }, split_by_wall, PATCH);
    for (int r = 1; r < 16; r++) { // between the quarters of the squares, whole runs at a time
        flat.clear();
        auto in = [&](int i, int j) { return s.part[j >> 1][i >> 1][(i & 1) | (j & 1) << 1] >= r; };
        for (int way = 0; way < 2; way++) for (int line = 1; line < 2 * N; line++) for (int k = 0, from = 0, was = 0; k <= 2 * N; k++) {
            int side = 0; // of the border there: 1 the material lies before the line, 2 behind it
            if (k < 2 * N) {
                const int i = way ? k : line, j = way ? line : k, a = way ? k : line - 1, b = way ? line - 1 : k;
                const bool d = in(a, b);
                if (d != in(i, j) && !((a | 1) != (i | 1) || (b | 1) != (j | 1) ? false : split_by_wall((a + 1) / 2, (b + 1) / 2, (i + 1) / 2, (j + 1) / 2))) side = d ? 1 : 2;
            }
            if (side == was) continue;
            if (was) {
                const float at = line / 2.f, a = from / 2.f, b = k / 2.f, e = at + (was == 1 ? -0.5f : 0.5f);
                flat.push_back(turned(way ? V2{a, at} : V2{at, a}, way ? V2{b, at} : V2{at, b}, way ? V2{a, e} : V2{e, a}, 0, line & 1 ? 0.5f : 0.16f));
            }
            from = k; was = side;
        }
        lay_lines(MATTER + r, flat);
    }
}

struct Off { float f; V2 n; float at = 0; const Line* by = nullptr; bool past = false; }; // past: off the end of a border
int corner_at(float x, float z); // the nearest corner of the grid that no wall parts from there
int matter(float x, float z);    // the material there
Off off(int m, float x, float z, bool rock = false) { // how far inside a layer (negative: outside), and the way in; `by` is null when no border is near
    const int tx = std::clamp((int)x, 0, N - 1), tz = std::clamp((int)z, 0, N - 1);
    Off o{REACH, {0, 0}};
    for (u16 i : s_near[m][tz][tx]) {
        const Line& l = s_lines[m][i];
        if (rock && !is(s.what[l.tile / N][l.tile % N].kind, NATURAL)) continue; // only the borders of rock and earth
        float f, at;
        V2 n;
        bool past = false;
        if (l.arc) {
            const V2 p = {x - l.c.x, z - l.c.z}, a = {l.a.x - l.c.x, l.a.z - l.c.z}, b = {l.b.x - l.c.x, l.b.z - l.c.z};
            const float w = a.x * b.z - a.z * b.x > 0 ? 1.f : -1.f, d = std::hypot(p.x, p.z);
            if ((a.x * p.z - a.z * p.x) * w < -1e-5f || (p.x * b.z - p.z * b.x) * w < -1e-5f) continue;
            f = l.in ? l.r - d : d - l.r;
            n = d < 1e-5f ? V2{0, 0} : l.in ? V2{-p.x / d, -p.z / d} : V2{p.x / d, p.z / d};
            at = l.r * std::atan2(std::fabs(a.x * p.z - a.z * p.x), a.x * p.x + a.z * p.z);
        } else {
            const V2 d = {l.b.x - l.a.x, l.b.z - l.a.z};
            const float len = l.len, u = ((x - l.a.x) * d.x + (z - l.a.z) * d.z) / len;
            const float side = (d.x * (z - l.a.z) - d.z * (x - l.a.x)) / len, over = u < 0 ? -u : u > len ? u - len : 0;
            f = over > 0 ? std::copysign(std::hypot(side, over), side) : side;
            n = {-d.z / len, d.x / len};
            at = std::clamp(u, 0.f, len);
            past = over > 0.02f;
        }
        if (std::fabs(f) < std::fabs(o.f)) o = {f, n, at, &l, past};
    }
    if (m <= TOP || (o.by && !o.past && std::fabs(o.f) < 0.36f)) return o; // where a border ends at a wall or lies beyond one, the corner tells
    const int v = corner_at(x, z);
    if (!(m == PATCH ? s.patch[v / C][v % C] : matter(x, z) >= m - MATTER)) o.f = -std::fabs(o.f); else o.f = std::fabs(o.f);
    return o;
}

// ---------------------------------------------------------------- the painting
const V2 GLOW = {-0.8f, -0.6f}; // where the light on borders comes from
float facing(V2 in) { return std::clamp(-(in.x * GLOW.x + in.z * GLOW.z), 0.f, 1.f); }

struct Cell { float u, wide; u32 luck; };
Cell cell_of(const Off& o, float per) { // where along a border's piece, with a whole number of cells to every piece
    if (!o.by) return {0, 1, 0};
    const int n = std::max(1, (int)std::lround(o.by->len * per));
    const float v = std::clamp(o.at / o.by->len, 0.f, 1.f) * n;
    const int i = std::min(n - 1, (int)v);
    return {v - i, o.by->len / n, dice((int)std::lround((o.by->a.x + o.by->b.x) * 8) + i * 7, (int)std::lround((o.by->a.z + o.by->b.z) * 8) + i * 3)};
}
float scallop(const Off& o) { const float u = 2 * cell_of(o, 4).u - 1; return std::sqrt(std::max(0.f, 1 - u * u)); } // half circles in a row

// A wall's square as it is built, foot 0 and top 1: flat halves, so that it runs along the grid or at 45 degrees and nothing else.
struct Slope { V2 at; float v, gx, gz; bool even; float of(V2 q) const { return v + gx * (q.x - at.x) + gz * (q.z - at.z); } };
bool second_half(int x, int z, V2 q) { return s_other[z][x] ? q.x + q.z > 1 : q.x <= q.z; }
Slope slope_of(int x, int z, bool second) { // even: its corners all belong to the foot or all to the top, only their heights tell
    const int out = s_other[z][x] ? (second ? 0 : 3) : (second ? 1 : 2), p = 3 - out, a = p ^ 1, b = p ^ 2;
    float v[4], lo = 1e9f, hi = -1e9f;
    for (int c = 0; c < 4; c++) { v[c] = (float)(s.up[z][x] >> c & 1); lo = std::min(lo, s.h[z + (c >> 1)][x + (c & 1)]); hi = std::max(hi, s.h[z + (c >> 1)][x + (c & 1)]); }
    const bool even = v[a] == v[p] && v[b] == v[p];
    if (even) for (int c = 0; c < 4; c++) v[c] = (s.h[z + (c >> 1)][x + (c & 1)] - lo) / std::max(0.01f, hi - lo);
    return {{(float)(p & 1), (float)(p >> 1)}, v[p], p & 1 ? v[p] - v[a] : v[a] - v[p], p >> 1 ? v[p] - v[b] : v[b] - v[p], even};
}

const float LEDGE = 0.34f; // the least ground between a wall's foot and the top of the one below it
struct At { Off f, t; bool wall, low; float lower; bool stack = false, ledge = false; float foot = 0, top = 0; }; // at a point: the wall's foot and top as seen from there; on ground, whether it is that below a wall
// stack: a wall right on top of another one; foot, top: how far inside the upper one's foot and the lower one's top; ledge: between the two
float level_of(const Off& o, bool top, float x, float z) { // how high that wall's top or foot lies there
    const int i = o.by->tile % N, j = o.by->tile / N;
    float d = 1e9f, h = 0;
    for (int c = 0; c < 4; c++) if ((s.up[j][i] >> c & 1) == top) if (const float e = std::hypot(x - i - (c & 1), z - j - (c >> 1)); e < d) { d = e; h = s.h[j + (c >> 1)][i + (c & 1)]; }
    return h;
}
At wall_at(float x, float z) {
    At a{off(FOOT, x, z), off(TOP, x, z), false, true, 1};
    const float f = a.f.f, t = a.t.f;
    if (a.t.by && t < 0) a.lower = a.f.by && f < 0 ? smooth(-0.3f, 0.3f, f - t) : 0; // on a narrow step: how much it belongs to the wall above it
    if (a.f.by && a.t.by) {
        if (f >= 0 && t >= 0) a.wall = true;
        else if (f < 0 && t >= 0) { if (t <= -f + 0.3f) { a.wall = true; a.f.f = REACH; } }              // the next step's foot is nearer than the own one
        else if (t < 0 && f >= 0) { if (f <= -t + 0.3f) { a.wall = true; a.t.f = REACH; } else a.low = false; }
        else if (-t < -f) a.low = false;
    } else if (a.f.by) a.wall = f >= 0;
    else if (a.t.by) { a.wall = t >= 0; a.low = a.wall; }
    // where borders end or cross that may be wrong: round corners never move a border further than this, sharp ones the most
    auto sure = [](const Off& o) { return !o.by || std::fabs(o.f) > (o.by->arc ? std::max(0.22f, o.by->r / std::cos(o.by->len / o.by->r / 2) - o.by->r + 0.02f) : 0.03f); };
    const int i = std::clamp((int)x, 0, N - 1), j = std::clamp((int)z, 0, N - 1);
    auto ends = [&](const Off& o) { return o.past && !(s.wall[j][i] && (s.what[o.by->tile / N][o.by->tile % N].kind == 'H') != (s.what[j][i].kind == 'H')); }; // where a hedge meets another wall only its own border counts
    const Off& near = std::fabs(f) < std::fabs(t) ? a.f : a.t; // right beside a round corner that one tells, not the end of a border further off
    if ((a.f.by || a.t.by) && (((ends(a.f) || ends(a.t)) && (near.past || !near.by || !near.by->arc || sure(near))) || (sure(a.f) && sure(a.t)))) {
        const bool in = s_half[j][i][s_other[j][i] ? x - i + z - j > 1 : x - i <= z - j];
        if (in != a.wall) { // the nearer one tells on which side
            a.wall = in;
            if (in) a.low = true;
            if (in) { a.f.f = std::fabs(f); a.t.f = std::fabs(t); } else { a.f.f = -std::fabs(f); a.t.f = REACH; a.low = std::fabs(f) <= std::fabs(t); if (!a.low) { a.f.f = REACH; a.t.f = -std::fabs(t); } }
        }
    }
    // Where a wall stands right on another one's top their borders are the same line: the ground's edge moves down there, so that
    // the upper one's foot has room, as round the corners where the two lines part.
    const float gap = -(f + t);
    auto rock = [](const Off& o) { return is(s.what[o.by->tile / N][o.by->tile % N].kind, NATURAL); }; // steps that are built meet edge to edge
    if (a.f.by && a.t.by && s.look[a.t.by->tile / N][a.t.by->tile % N].shape == ' ' && (rock(a.f) || rock(a.t)) && gap > -0.35f && gap < LEDGE && a.f.n.x * a.t.n.x + a.f.n.z * a.t.n.z < -0.3f && std::fabs(level_of(a.t, true, x, z) - level_of(a.f, false, x, z)) < 0.3f) {
        const float top = t - (LEDGE - gap);
        a.stack = true; a.foot = f; a.top = top;
        a.wall = f >= 0 || top >= 0; a.low = f >= 0 || top >= 0 || top <= f;
        a.f.f = f < 0 && top >= 0 ? REACH : f;
        a.t.f = f >= 0 ? REACH : top;
        a.lower = smooth(-0.3f, 0.3f, f - top);
        a.ledge = !a.wall;
    }
    return a;
}
const Wall& of(const Off& o) { return s.what[o.by->tile / N][o.by->tile % N]; }
bool unlike(const Wall& a, const Wall& b) { return apart(a.high, b.high) > 90; }
Wall hue(Wall w, float x, float z) { // its colours there: from one wall's into the next one's across a square
    const int i = std::clamp((int)x, 0, N - 1), j = std::clamp((int)z, 0, N - 1);
    const float a = x - i, b = z - j, share[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
    Rgb low = {}, high = {}, line = {}, glow = {};
    float sum = 0, rise = 0;
    auto more = [](Rgb& to, Rgb c, float k) { to.r += c.r * k; to.g += c.g * k; to.b += c.b * k; };
    bool even = true;
    for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++) {
        const int e = i + (c & 1) - (k & 1), f = j + (c >> 1) - (k >> 1);
        if (e < 0 || f < 0 || e >= N || f >= N || !s.wall[f][e]) continue;
        const Wall& o = s.what[f][e];
        if (is(o.kind, NATURAL) != is(w.kind, NATURAL) || (o.kind == 'H') != (w.kind == 'H') || unlike(o, w)) continue;
        const float g = share[c] + 1e-4f;
        even &= apart(o.low, w.low) < 2 && o.rise == w.rise;
        more(low, o.low, g); more(high, o.high, g); more(line, o.line, g); more(glow, o.glow, g);
        rise += o.rise * g; sum += g;
    }
    if (even || sum <= 0) return w;
    w.low = mul(low, 1 / sum); w.high = mul(high, 1 / sum); w.line = mul(line, 1 / sum); w.glow = mul(glow, 1 / sum); w.rise = rise / sum;
    return w;
}
float apron(const Wall& w) { return w.kind == 'H' ? 0.08f : is(w.kind, NATURAL) ? 0.15f : 0.05f; }
int beside(const Off& o, float x, float z, bool above) { // the material that lies above or below the wall there
    const int i = o.by->tile % N, j = o.by->tile / N;
    int best = 0;
    float d = 1e9f;
    for (int c = 0; c < 4; c++) if ((s.up[j][i] >> c & 1) == above) {
        const int m = s.part[j][i][c];
        const float e = std::hypot(x - i - (c & 1), z - j - (c >> 1)) + (above && s.mats[(size_t)m].kind == 'W' ? 9 : 0); // a river beside a bank does not lie on it
        if (e < d) { d = e; best = e < 9 ? m : 0; }
    }
    return best;
}
int corner_at(float x, float z) {
    const int tx = std::clamp((int)x, 0, N - 1), tz = std::clamp((int)z, 0, N - 1);
    int sides = 15;
    if (s.wall[tz][tx]) {
        const bool other = s_other[tz][tx], second = other ? x - tx + z - tz > 1 : x - tx <= z - tz;
        if (!s_half[tz][tx][second]) sides = 15 & ~(1 << (other ? (second ? 0 : 3) : (second ? 1 : 2))); // the level half
        else {
            const At a = wall_at(x, z);
            sides = std::fabs(a.f.f) <= std::fabs(a.t.f) ? 15 & ~s.up[tz][tx] : s.up[tz][tx];
            if (a.ledge) { // the corners between the two walls
                int on = 0;
                for (int c = 0; c < 4; c++) if (const Off o = off(FOOT, (float)(tx + (c & 1)), (float)(tz + (c >> 1))); o.by && std::fabs(o.f) < 0.3f) on |= 1 << c;
                if (on) sides = on;
            }
        }
    }
    int best = 0;
    float d = 1e9f;
    for (int c = 0; c < 4; c++) if (sides >> c & 1) {
        const float e = std::hypot(x - tx - (c & 1), z - tz - (c >> 1));
        if (e < d) { d = e; best = (tz + (c >> 1)) * C + tx + (c & 1); }
    }
    return best;
}
int matter(float x, float z) {
    const int v = corner_at(x, z), i = std::clamp((int)x, 0, N - 1), j = std::clamp((int)z, 0, N - 1);
    return s.part[j][i][(v % C - i) | (v / C - j) << 1];
}

void disc(Painter& p, V2 c, float r, Rgb in, Rgb out, V2 lit, float shade) {
    const int M = r > 0.3f ? 28 : r > 0.12f ? 16 : 10;
    const V2 h = {c.x + lit.x, c.z + lit.z};
    for (int i = 0; i < M; i++) {
        auto on = [&](int k) { const float a = 6.2831853f * k / M; return V2{c.x + r * std::cos(a), c.z + r * std::sin(a)}; };
        p.add({h, on(i), on(i + 1)}, [&](V2 q) { return mul(mix(in, out, std::min(1.f, std::hypot(q.x - h.x, q.z - h.z) / (r * 1.1f))), shade); });
    }
}
void slab(Painter& p, float x0, float z0, float x1, float z1, Rgb body, float shade) { // a flat stone or board: line, thread of light, body
    const float g = 0.028f, w = 0.04f;
    p.flat({{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}, mul(line_of(body), shade * 1.15f));
    x0 += g; z0 += g; x1 -= g; z1 -= g;
    p.flat({{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}, mul(mix(body, glow_of(body), 0.8f), shade));
    p.flat({{x0 + w, z0 + w}, {x1, z0 + w}, {x1, z1}, {x0 + w, z1}}, mul(body, shade));
}
void star(Painter& p, V2 m, float turn, const Material& c) {
    V2 v[10];
    for (int i = 0; i < 10; i++) { const float a = turn + 6.2831853f * i / 10, r = i & 1 ? 0.17f : 0.40f; v[i] = {m.x + r * std::cos(a), m.z + r * std::sin(a)}; }
    for (int i = 0; i < 10; i++) p.flat(capsule(v[i], v[(i + 1) % 10], 0.045f), line_of(c.patch));
    for (int i = 0; i < 10; i++) p.flat({m, v[i], v[(i + 1) % 10]}, mix(c.patch, glow_of(c.patch), i & 1 ? 0.12f : 0.f));
}

Off inside(int r, float x, float z) { // how far inside what shows of a material, and the way in
    Off o = off(MATTER + r, x, z);
    for (int q = r + 1; q < (int)s.mats.size(); q++) { const Off b = off(MATTER + q, x, z); if ((b.by || b.f > 0) && -b.f < o.f) o = {-b.f, {-b.n.x, -b.n.z}, b.at, b.by, b.past}; }
    if ((!o.by || o.past || o.f > 0.36f) && matter(x, z) != r) o.f = -REACH; // beyond a wall
    return o;
}
bool water(const Material& m) { return m.kind == 'W' && m.plain.b > m.plain.r + 60; }
Rgb liquid_tone(const Material& m, float in, float x, float z) { // darker towards the shore; water in wide soft bands of two tones
    const Rgb shore = m.plain.r > 200 ? Rgb{200, 52, 12} : mul(m.plain, 0.74f);
    const Rgb full = water(m) ? mix(m.plain, {104, 208, 202}, 0.5f + 0.5f * std::sin((x + 0.55f * z) * 0.95f + 0.9f * std::sin((z - 0.4f * x) * 0.5f))) : m.plain;
    return in < 0.12f ? mix(shore, mix(shore, full, 0.7f), std::clamp((in - 0.026f) / 0.094f, 0.f, 1.f)) : mix(mix(shore, full, 0.7f), full, std::min(1.f, (in - 0.12f) / 0.18f));
}
float in_liquid(int r, float x, float z) { // how far that point is from the shore of material r, 0 outside
    const float f = std::min(inside(r, x, z).f, REACH);
    const At w = wall_at(x, z);
    if (w.wall) return 0;
    return std::max(0.f, w.low && w.f.by ? std::min(f, -w.f.f - apron(of(w.f))) : f);
}
template <class F, class C> void net(Painter& p, Poly q, F in, C colour) { // points HD_NET to a square
    const size_t from = p.out.pts.size();
    for (V2& e : q) e = {e.x / HD_NET, e.z / HD_NET};
    p.add(q, colour);
    for (size_t i = from; i < p.out.pts.size(); i++) p.out.pts[i].net = (u8)(127 * smooth(0.02f, 0.2f, in({p.out.pts[i].x, p.out.pts[i].z})));
}

// leaves out, of the first `below` shapes, those that lie wholly under squares of the net, which hide them
void drop_hidden(HdPiece& out, size_t below, const bool (&netted)[HD_NET][HD_NET]) {
    auto hidden = [&](const HdShape& sh) {
        const HdPoint* q = &out.pts[sh.first];
        float x0 = 1, x1 = 0, z0 = 1, z1 = 0, area = 0;
        for (int k = 0; k < sh.n; k++) {
            const HdPoint &a = q[k], &b = q[(k + 1) % sh.n];
            x0 = std::min(x0, a.x); x1 = std::max(x1, a.x); z0 = std::min(z0, a.z); z1 = std::max(z1, a.z);
            area += a.x * b.z - b.x * a.z;
        }
        auto cell = [](float v) { return std::clamp((int)std::floor(v * HD_NET), 0, HD_NET - 1); };
        for (int j = cell(z0 + 1e-5f); j <= cell(z1 - 1e-5f); j++) for (int i = cell(x0 + 1e-5f); i <= cell(x1 - 1e-5f); i++) {
            if (netted[j][i]) continue;
            bool apart = false; // an edge of the shape has the whole square on its outer side
            for (int k = 0; k < sh.n && !apart; k++) {
                const HdPoint &a = q[k], &b = q[(k + 1) % sh.n];
                float most = -1;
                for (int c = 0; c < 4; c++) most = std::max(most, ((b.x - a.x) * ((float)(j + (c >> 1)) / HD_NET - a.z) - (b.z - a.z) * ((float)(i + (c & 1)) / HD_NET - a.x)) * (area < 0 ? -1.f : 1.f));
                apart = most < 1e-7f;
            }
            if (!apart) return false;
        }
        return true;
    };
    std::vector<HdPoint> pts;
    std::vector<HdShape> shapes;
    for (size_t i = 0; i < out.shapes.size(); i++) {
        const HdShape sh = out.shapes[i];
        if (i < below && hidden(sh)) continue;
        shapes.push_back({(u16)pts.size(), sh.n});
        pts.insert(pts.end(), out.pts.begin() + sh.first, out.pts.begin() + sh.first + sh.n);
    }
    out.pts = std::move(pts);
    out.shapes = std::move(shapes);
}

struct Ball { V2 at; float r; int tile; };
std::vector<Ball> s_logs;   // on top of walls of logs
// What makes up leaves, gravel and cobbles, and what lies about, piece by piece: each belongs to the map, not to a square.
struct Prop { char kind; bool wall; Poly shape; V2 at; float turn, len, wide, light; Rgb body, heart = {}; }; // kind: L a leaf from `at`, o a stone, f a flower, v ivy, H the sun
std::vector<Prop> s_props;
std::vector<int> s_props_in[MAXN][MAXN];
std::vector<V2> s_stars;
std::vector<int> s_pads;
struct Glint { V2 a, b; float len, wide, waist, phase; int of; }; // a stroke of light on water; waist: where it is widest
std::vector<Glint> s_glints[MAXN][MAXN];

float from_pad(V2 w) {
    float d = 1e9f;
    for (int p : s_pads) { const float a = w.x - (p % N) - 0.5f, b = w.z - (p / N) - 0.5f; d = std::min(d, std::hypot(std::max(0.f, std::fabs(a) - 0.5f), std::max(0.f, std::fabs(b) - 0.5f))); }
    return d;
}

float shade_there(float x, float z) { // on the ground, the same from every square that asks
    const int i = std::clamp((int)x, 0, N - 1), j = std::clamp((int)z, 0, N - 1);
    const float a = std::clamp(x - i, 0.f, 1.f), b = std::clamp(z - j, 0.f, 1.f);
    float l = (s.light[j][i] * (1 - a) + s.light[j][i + 1] * a) * (1 - b) + (s.light[j + 1][i] * (1 - a) + s.light[j + 1][i + 1] * a) * b;
    l *= hd_tree_shade(x, z) * (1 - 0.28f * (1 - smooth(-0.04f, 0.30f, from_pad({x + GLOW.x * 0.07f, z + GLOW.z * 0.07f}))));
    const At w = wall_at(x, z);
    if (w.wall || !w.f.by || w.f.f > 0) return l;
    const float away = 0.5f + 0.5f * (w.f.n.x * GLOW.x + w.f.n.z * GLOW.z), k = std::clamp(0.35f + 0.5f * of(w.f).rise, 0.f, 1.f);
    return l * (1 - w.lower * k * (0.16f + 0.18f * away) * (1 - smooth(0.f, 0.45f + 0.35f * k, -w.f.f - apron(of(w.f)))));
}

#include "hd_face.h"

void paint(int x, int z, int out, HdPiece& piece) {
    if (s_neon) { hd_neon_paint(x, z, out, piece); return; }
    piece = {};
    piece.made = true;
    Painter p{piece, {}};
    for (int c = 0, k = 0; c < 4; c++) if (c != out) p.t[k++] = {(float)(c & 1), (float)(c >> 1)};
    if ((p.t[1].x - p.t[0].x) * (p.t[2].z - p.t[0].z) - (p.t[1].z - p.t[0].z) * (p.t[2].x - p.t[0].x) < 0) std::swap(p.t[1], p.t[2]);
    const float X = (float)x, Z = (float)z;
    const Look& look = s.look[z][x];
    const bool trees = hd_tree_near(x, z), pads = from_pad({X + 0.5f, Z + 0.5f}) < 1;
    const bool walls = !s_near[FOOT][z][x].empty() || !s_near[TOP][z][x].empty();
    auto lift = [&](V2 q) { const float* a = &s.light[z][x], *b = &s.light[z + 1][x]; return (a[0] * (1 - q.x) + a[1] * q.x) * (1 - q.z) + (b[0] * (1 - q.x) + b[1] * q.x) * q.z; };
    bool level = true;
    for (int c = 0; c < 4; c++) level &= std::fabs(s.light[z + (c >> 1)][x + (c & 1)] - 1) < 0.004f;

    // the points of the pieces lie 32 to a square: each border is measured once there
    static thread_local Off known[MOST][33 * 33];
    static thread_local At wknown[33 * 33];
    static thread_local u32 when[MOST][33 * 33], wwhen[33 * 33], now;
    now++;
    auto slot = [](V2 q) { const float a = q.x * 32, b = q.z * 32; const int i = (int)a, j = (int)b; return (float)i != a || (float)j != b || i < 0 || j < 0 || i > 32 || j > 32 ? -1 : j * 33 + i; };
    // a liquid that flows past a face fills its square, with a border where ground lies beside it
    int flows = 0, bank[4] = {}; // its material's rank; the ways to that ground
    if (const int m = s.part[z][x][0]; !s.wall[z][x] && s.mats[(size_t)m].kind == 'W' && s.part[z][x][1] == m && s.part[z][x][2] == m && s.part[z][x][3] == m)
        for (int k = 0; k < 4; k++) {
            const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3);
            if (i < 0 || j < 0 || i >= N || j >= N) continue;
            if (s.wall[j][i]) {
                if (s.look[j][i].shape == ' ') continue;
                flows = m;
                const int c0 = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : 2, c1 = c0 + (k < 2 ? 2 : 1); // that face's side here: steep, or its whole top or half that is ground
                bank[k] = (s.up[j][i] >> c0 & 1) || (s.up[j][i] >> c1 & 1);
            } else bank[k] = s.look[j][i].kind != 'W' && s.part[j][i][0] != m && s.part[j][i][3] != m;
        }
    int narrow[4][2] = {}; // whether the bank on that side goes on past that end of it as no more than a line, where the liquid falls a step; 2: and has a foot in here
    for (int k = 0; k < 4 && flows; k++) for (int e = 0; e < 2; e++) {
        const int di = (k == 0) - (k == 1), dj = (k == 2) - (k == 3), i = x + (di ? 0 : 2 * e - 1), j = z + (dj ? 0 : 2 * e - 1);
        if (bank[k] || x + di < 0 || z + dj < 0 || x + di >= N || z + dj >= N || !s.wall[z + dj][x + di] || i < 0 || j < 0 || i >= N || j >= N) continue;
        if (s.wall[j][i] || s.part[j][i][0] != flows || s.part[j][i][3] != flows || i + di < 0 || j + dj < 0 || i + di >= N || j + dj >= N || !s.wall[j + dj][i + di] || s.look[j + dj][i + di].shape == ' ') continue;
        const int c0 = k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0 : 2, c1 = c0 + (k < 2 ? 2 : 1);
        if ((s.up[j + dj][i + di] >> c0 & 1) || (s.up[j + dj][i + di] >> c1 & 1)) narrow[k][e] = s.look[z + dj][x + di].shape == '=' ? 2 : 1;
    }
    int shut = -1; // the way to the foot at which a channel one square wide ends: in half a circle
    for (int k = 0; k < 4 && flows; k++) {
        const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3), a = k < 2 ? 2 : 0;
        if (!bank[k] && bank[a] && bank[a + 1] && i >= 0 && j >= 0 && i < N && j < N && s.wall[j][i] && s.look[j][i].shape == '=') shut = shut < 0 ? k : 4;
    }
    if (shut > 3) shut = -1;
    auto in_end = [&](V2 q) { // how far within its border
        const float d[4] = {1 - q.x, q.x, 1 - q.z, q.z}, across = std::fabs(0.5f - d[shut < 2 ? 2 : 0]);
        return 0.5f - (d[shut] < 0.5f ? std::hypot(across, 0.5f - d[shut]) : across);
    };
    auto to = [&](int m, V2 q) -> Off {
        if (flows && m == MATTER + flows) {
            const float d[4] = {1 - q.x, q.x, 1 - q.z, q.z};
            static const Line side{};
            Off o{REACH, {0, 0}, 0, &side};
            for (int k = 0; k < 4; k++) if (bank[k] && d[k] < o.f) { o.f = d[k]; o.n = {(float)((k == 1) - (k == 0)), (float)((k == 3) - (k == 2))}; }
            for (int k = 0; k < 4; k++) for (int e = 0; e < 2; e++) if (narrow[k][e]) { // and round where such a border next to it ends
                const V2 c = k < 2 ? V2{k ? 0.f : 1.f, (float)e} : V2{(float)e, k == 3 ? 0.f : 1.f}, w = {q.x - c.x, q.z - c.z};
                if (const float l = std::hypot(w.x, w.z); l < o.f && l > 0) { o.f = l; o.n = {w.x / l, w.z / l}; }
            }
            return o;
        }
        const int n = slot(q);
        if (n < 0) return off(m, X + q.x, Z + q.z);
        if (when[m][n] != now) { when[m][n] = now; known[m][n] = off(m, X + q.x, Z + q.z); }
        return known[m][n];
    };
    auto wall_of_point = [&](V2 q) -> At {
        auto get = [&] {
            At w = wall_at(X + q.x, Z + q.z);
            if (flows && w.wall) { // beside where a bank ends its side can be the nearest border: no wall reaches in here
                w.f = off(FOOT, X + q.x, Z + q.z);
                w.f.f = -std::fabs(w.f.f);
                w.t = {REACH, {0, 0}};
                w.wall = false; w.low = true; w.lower = 1;
            }
            return w;
        };
        const int n = slot(q);
        if (n < 0) return get();
        if (wwhen[n] != now) { wwhen[n] = now; wknown[n] = get(); }
        return wknown[n];
    };
    auto thin_line = [&](V2 q) { // that line, for the last part of a foot, where its own border has ended
        float f = -REACH;
        if (shut >= 0) return 0.026f - in_end(q);
        for (int k = 0; k < 4; k++) for (int e = 0; e < 2; e++) if (const float along = k < 2 ? q.z : q.x; narrow[k][e] == 2 && (e ? 1 - along : along) < 0.6f) f = std::max(f, 0.026f - (k == 0 ? 1 - q.x : k == 1 ? q.x : k == 2 ? 1 - q.z : q.z));
        return f;
    };
    auto drawn_in = [&](V2 q, float f) { // a bank's border goes over into that line
        const float d[4] = {1 - q.x, q.x, 1 - q.z, q.z}, LINE = 0.026f;
        if (shut >= 0) return LINE - in_end(q);
        for (int k = 0; k < 4; k += 2) if (bank[k] && bank[k + 1]) return LINE - std::min(d[k], d[k + 1]); // between two of them there is nothing else
        for (int k = 0; k < 4; k++) for (int e = 0; e < 2; e++) if (narrow[k][e] == 2 && d[k] < 0.5f) {
            const float along = k < 2 ? q.z : q.x, k1 = smooth(0.f, 0.6f, e ? 1 - along : along);
            if (f > -REACH) f = std::min(f, LINE - d[k] + (f + d[k] - LINE) * k1);
        }
        for (int k = 0; k < 4; k++) if (bank[k] && d[k] < 0.5f && f > -REACH) f = std::min(f, LINE - d[k] + (f + d[k] - LINE) * smooth(0.3f, 0.6f, d[k])); // nor does one reach in where there is that line
        return f;
    };
    auto under = [&](V2 q) {
        float l = trees ? hd_tree_shade(X + q.x, Z + q.z) : 1.f;
        if (pads) l *= 1 - 0.28f * (1 - smooth(-0.04f, 0.30f, from_pad({X + q.x + GLOW.x * 0.07f, Z + q.z + GLOW.z * 0.07f})));
        return l;
    };
    auto shade = [&](V2 q) { // on the ground: more on the side of a wall that is away from the light
        float l = under(q) * (level ? 1.f : lift(q));
        if (!walls) return l;
        const At a = wall_of_point(q);
        const bool drawn = a.f.by && a.f.f < 0.3f && s.deck[a.f.by->tile / N][a.f.by->tile % N] && (!s.deck[z][x] || beyond(look)); // up to its picture's edge
        if (!a.f.by || (!drawn && (a.wall || a.f.f > 0))) return l;
        const Wall& w = of(a.f);
        const float away = 0.5f + 0.5f * (a.f.n.x * GLOW.x + a.f.n.z * GLOW.z), k = std::clamp(0.35f + 0.5f * w.rise, 0.f, 1.f);
        return l * (1 - a.lower * k * (0.16f + 0.18f * away) * (1 - smooth(0.f, 0.45f + 0.35f * k, drawn ? std::max(0.f, -a.f.f) : -a.f.f - apron(w))));
    };
    auto calm = [&](V2 q) { // on a liquid, which shines alike wherever it falls and however high its banks are
        const At a = walls ? wall_of_point(q) : At{};
        if (!walls || a.wall || !a.f.by || a.f.f > 0) return under(q);
        return under(q) * (1 - a.lower * (0.10f + 0.16f * (0.5f + 0.5f * (a.f.n.x * GLOW.x + a.f.n.z * GLOW.z))) * (1 - smooth(0.f, 0.7f, -a.f.f - apron(of(a.f)))));
    };
    auto deck = [&] { // each half of a slant falls as it does in the game
        V2 v[4] = {};
        for (int c = 0; c < 4; c++) v[s.turn[z][x][c]] = {(float)(c & 1), (float)(c >> 1)};
        const float* a = &s.h[z][x], *b = &s.h[z + 1][x];
        float gx = out < 2 ? b[1] - b[0] : a[1] - a[0], gz = out & 1 ? b[0] - a[0] : b[1] - a[1];
        if (look.emblem && !slants(*look.emblem)) { gx = (b[1] - b[0] + a[1] - a[0]) / 2; gz = (b[0] - a[0] + b[1] - a[1]) / 2; }
        const float steep = std::hypot(gx, gz);
        const float high = std::min(3.f, 0.5f + steep * 0.9f) / std::max(steep, 1e-3f), ux = gx * high, uz = gz * high;
        const float l = 0.45f + 0.55f * (0.79f + 0.30f * (0.420f * ux + 0.700f + 0.579f * uz) / std::sqrt(ux * ux + 1 + uz * uz));
        const bool falls = steep > 0.3f && !is(look.kind, "ty");
        auto light = [&](V2 q) { return falls ? l * under(q) : shade(q); };
        const int fine = walls ? 10 : trees || pads || !level ? 4 : 1;
        if (look.emblem) return emblem(p, *look.emblem, *look.picture, half_ground(*look.emblem) && beyond(look) ? s.mats[(size_t)s.part[z][x][0]].plain : look.mean, v, light, fine);
        const float w = 1.f / (float)fine;
        for (int k = 0; k < fine * fine; k++) { const float i = (float)(k % fine) * w, j = (float)(k / fine) * w; p.add({{i, j}, {i + w, j}, {i + w, j + w}, {i, j + w}}, [&](V2 q) { return mul(DECK, light(q)); }); }
    };
    if (look.emblem ? covers(look.emblem->what) && !beyond(look) && (!s.wall[z][x] || s.deck[z][x]) : s.deck[z][x]) return deck(); // nothing of the ground shows
    auto crest = [&](V2 q, Rgb c, Rgb glow) { // the light along a wall's top
        if (!walls) return c;
        const At a = wall_of_point(q);
        if (!a.t.by || s.deck[a.t.by->tile / N][a.t.by->tile % N] || a.t.f > REACH - 0.01f) return c;
        if (a.t.f >= 0) return a.wall ? mix(c, glow, 0.5f) : c;
        return mix(c, glow, 0.5f * (1 - a.lower) * (1 - smooth(-0.05f, 0.5f, -a.t.f)));
    };

    // which materials show here, from the lowest that is not covered whole
    int base = 0, layers[16], count = 0;
    for (int r = 1; r < (int)s.mats.size(); r++) {
        if (s.mats[(size_t)r].kind == 'W' && s.wall[z][x] && is(look.kind, "RT")) continue; // it lies at the foot of that
        if (!s_near[MATTER + r][z][x].empty()) {
            bool here = false; // else its border is that of the next one, which lies over it
            for (int j = std::max(0, z - 1); j <= std::min(N - 1, z + 1); j++) for (int i = std::max(0, x - 1); i <= std::min(N - 1, x + 1); i++) for (int m : s.part[j][i]) here |= m == r;
            if (here) layers[count++] = r;
            continue;
        }
        int in = 0;
        for (int c = 0; c < 4; c++) in += s.part[z][x][c] >= r;
        if (in == 4) { base = r; count = 0; } else if (in) layers[count++] = r;
    }
    if (flows) { base = 0; layers[0] = flows; count = 1; }
    const bool patches = !s_near[PATCH][z][x].empty() || s.patch[z][x] || s.patch[z][x + 1] || s.patch[z + 1][x] || s.patch[z + 1][x + 1];
    static const float AS[] = {-0.12f, -0.034f, -0.026f, 0.026f, 0.044f, 0.082f, 0.115f, 0.34f};
    auto spread = [&](const std::vector<V2>& a, int layer, float from, Rgb line, Rgb glow, Rgb plain) {
        std::vector<P> e;
        for (const V2& q : a) { const Off o = to(layer, q); e.push_back({q, o.f, facing(o.n)}); }
        across(p, e, from, AS, 8, [&](const P& q) {
            const Rgb c = layer > MATTER && s.mats[(size_t)(layer - MATTER)].kind == 'W' ? plain : crest(q.q, plain, glow);
            return icing(line, glow, c, q.g).of(q.f);
        }, shade);
    };
    // a liquid gets darker towards what it lies against
    auto liquid = [&](const std::vector<V2>& a, int r) {
        const Material& m = s.mats[(size_t)r];
        std::vector<P> e;
        for (const V2& q : a) {
            float d = r ? to(MATTER + r, q).f : REACH;
            if (walls) { const At w = wall_of_point(q); if (flows && (w.wall || w.f.past)) {} else if (w.low && !w.wall && w.f.by) d = std::min(d, 0.03f - drawn_in(q, w.f.f + apron(of(w.f)))); else if (w.wall) d = std::min(d, 0.03f); }
            e.push_back({q, d, 0});
        }
        static const float WS[] = {0.026f, 0.12f, 0.3f};
        across(p, e, 0.026f, WS, 3, [&](const P& q) { return liquid_tone(m, q.f, X + q.q.x, Z + q.q.z); }, calm);
    };
    auto lay = [&](const std::vector<V2>& a, int r, bool whole) {
        const Material& m = s.mats[(size_t)r];
        const bool deep_down = is(m.kind, "GDL"); // what makes it up lies on the dark between
        const Rgb plain = deep_down ? deep(m.plain, m.kind == 'L' ? 0.46f : m.kind == 'D' ? 0.78f : 0.60f) : m.plain, glow = deep_down ? mul(plain, 1.15f) : m.glow;
        if (whole) p.put(a, [&](V2 q) { return mul(m.kind == 'W' ? plain : crest(q, plain, glow), shade(q)); });
        else spread(a, MATTER + r, -0.032f, deep_down ? plain : m.line, glow, plain);
        if (m.kind == 'W') liquid(a, r);
        if (patches && m.kind == 'P') {
            const V2 c = {X + (a[0].x + a[1].x + a[2].x) / 3, Z + (a[0].z + a[1].z + a[2].z) / 3};
            if (matter(c.x, c.z) == r) spread(a, PATCH, -0.032f, line_of(m.patch), glow_of(m.patch), m.patch);
        }
    };

    V2 mouth = {0, 0}; // the way to a mouth something flows out of into this square
    for (int k = 0; k < 4 && !s.wall[z][x] && look.kind == 'W'; k++) {
        const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3);
        if (i >= 0 && j >= 0 && i < N && j < N && s.look[j][i].opens) mouth = {(float)(i - x), (float)(j - z)};
    }
    const bool below_mouth = mouth.x != 0 || mouth.z != 0;
    auto bank_at = [&](V2 q) { // the wall on that side of it
        const float c = (q.x - 0.5f) * mouth.z + (q.z - 0.5f) * mouth.x;
        const int way = c < 0 ? -1 : 1, i = std::clamp(x + way * (int)mouth.z, 0, N - 1), j = std::clamp(z + way * (int)mouth.x, 0, N - 1);
        return s.wall[j][i] ? &s.what[j][i] : &s.what[z + (int)mouth.z][x + (int)mouth.x];
    };
    auto rock = [&](V2 q) { Off o = off(FOOT, X + q.x, Z + q.z, true); if (o.past && !(s.wall[z][x] && s_half[z][x][second_half(x, z, q)])) o.f = -std::fabs(o.f); return o; };
    auto on_face = [](const Off& o) { return o.by && s.look[o.by->tile / N][o.by->tile % N].shape != ' '; };
    struct Sole { V2 a, b; const Wall* of; }; // the feet of the faces around, square by square
    std::vector<Sole> soles;
    for (int j = z - 1; j <= z + 1; j++) for (int i = x - 1; i <= x + 1; i++) {
        Face q;
        if (!walls || !face_of(i, j, q)) continue;
        if (q.shape == 'c') continue; // its foot is one corner
        const V2 a = q.of(0, 1), b = q.of(1, 1);
        soles.push_back({{a.x + (float)(i - x), a.z + (float)(j - z)}, {b.x + (float)(i - x), b.z + (float)(j - z)}, &s.what[j][i]});
    }
    auto foot_hue = [&](Wall w, V2 q) { // the border along a foot goes over from one square's rock into the next one's
        Rgb low = {}, high = {}, line = {}, glow = {};
        float sum = 0;
        for (const Sole& e : soles) {
            const float dx = e.b.x - e.a.x, dz = e.b.z - e.a.z, l = dx * dx + dz * dz, t = l > 0 ? std::clamp(((q.x - e.a.x) * dx + (q.z - e.a.z) * dz) / l, 0.f, 1.f) : 0.f;
            const float x = q.x - e.a.x - dx * t, z = q.z - e.a.z - dz * t, k = 1 / ((x * x + z * z + 0.02f) * (x * x + z * z + 0.02f));
            auto more = [&](Rgb& to, Rgb c) { to = {to.r + c.r * k, to.g + c.g * k, to.b + c.b * k}; };
            more(low, e.of->low); more(high, e.of->high); more(line, e.of->line); more(glow, e.of->glow);
            sum += k;
        }
        if (sum > 0) { w.low = mul(low, 1 / sum); w.high = mul(high, 1 / sum); w.line = mul(line, 1 / sum); w.glow = mul(glow, 1 / sum); }
        return w;
    };
    // where a foot ends on open ground it does so in half a circle, further on where a corner with the same foot follows
    struct End { Off o; V2 at, way; float more; bool fades; };
    std::vector<End> ends;
    bool wet = flows != 0;
    for (int m : s.part[z][x]) wet |= s.mats[(size_t)m].kind == 'W';
    if (!wet) for (u16 k : s_near[FOOT][z][x]) {
        const Line& l = s_lines[FOOT][k];
        const Off o{0, {0, 0}, 0, &l};
        if (l.arc || !on_face(o)) continue;
        for (int e = 0; e < 2; e++) {
            const V2 at = e ? l.b : l.a, from = e ? l.a : l.b, way = {(at.x - from.x) / l.len, (at.z - from.z) / l.len};
            bool goes_on = false;
            for (u16 q : s_near[FOOT][z][x]) if (const Line& n = s_lines[FOOT][q]; &n != &l) goes_on |= std::hypot(n.a.x - at.x, n.a.z - at.z) < 0.01f || std::hypot(n.b.x - at.x, n.b.z - at.z) < 0.01f;
            for (int c = 0; c < 4; c++) if (const int i = (int)std::lround(at.x) - (c & 1), j = (int)std::lround(at.z) - (c >> 1); i >= 0 && j >= 0 && i < N && j < N) for (int m : s.part[j][i]) goes_on |= s.mats[(size_t)m].kind == 'W'; // there its bank does
            if (goes_on) continue;
            const int dx = (int)std::lround(way.x), dz = (int)std::lround(way.z), i = l.tile % N + dx, j = l.tile / N + dz, u = (int)std::lround(at.x), v = (int)std::lround(at.z);
            const bool corner = !(dx && dz) && i >= 0 && j >= 0 && i < N && j < N && is(s.look[j][i].shape, "cd") && u + dx >= 0 && v + dz >= 0 && u + dx <= N && v + dz <= N && std::fabs(s.h[v][u] - s.h[v + dz][u + dx]) < 0.3f;
            Face q;
            bool fades = false; // the wall runs out there
            if (face_of(l.tile % N, l.tile / N, q)) for (int k = 0; k < 2; k++) if (const V2 b = q.of((float)k, 1); std::hypot(b.x + q.x - at.x, b.z + q.z - at.z) < 0.5f && (q.shape == 'a' || q.drop[k] < 0.15f)) fades = true;
            ends.push_back({o, at, way, corner ? 0.6f : 0.f, fades});
        }
    }
    auto thinner = [&](V2 q) { // how much of a foot's border is left out where its wall runs out
        float k = 0;
        for (const End& e : ends) if (e.fades) k = std::max(k, 0.2f * (1 - smooth(0.f, 0.8f, std::hypot(X + q.x - e.at.x, Z + q.z - e.at.z))));
        return k;
    };
    auto round_end = [&](V2 q, const End** which = nullptr) {
        float f = -REACH;
        for (const End& e : ends) {
            const V2 w = {X + q.x - e.at.x, Z + q.z - e.at.z};
            const float on = w.x * e.way.x + w.z * e.way.z, r = apron(of(e.o)) - std::hypot(std::max(0.f, on - e.more), w.x * e.way.z - w.z * e.way.x);
            if (!e.fades && on > 0 && r > f) { f = r; if (which) *which = &e; }
        }
        return f;
    };
    auto wall_part = [&](const std::vector<V2>& a, bool cap = false, bool upper = false) { // cap: the end of a rock's foot beside a built wall's; upper: of two walls right on each other
        const V2 mid = {(a[0].x + a[1].x + a[2].x) / 3, (a[0].z + a[1].z + a[2].z) / 3};
        const At w0 = wall_of_point(mid);
        const Off end = cap ? rock(mid) : Off{REACH, {0, 0}};
        const bool lower = w0.stack && !upper;
        const End* end_of = nullptr;
        const bool tip = !w0.wall && !w0.stack && !cap && round_end(mid, &end_of) > -0.1f && (w0.f.past || !w0.low || -w0.f.f > 0.2f), line = flows && thin_line(mid) > -0.1f, reach = !cap && !w0.stack && !w0.wall && on_face(w0.f) && (line || (on_face(w0.t) && !w0.f.past && std::fabs(w0.f.f) < 0.2f)); // a foot reaches out here, also where the top is nearer
        const Off& near = cap ? end : tip ? end_of->o : reach ? w0.f : w0.stack ? (upper ? w0.f : w0.t) : w0.f.by && (!w0.t.by || std::fabs(w0.f.f) < std::fabs(w0.t.f)) ? w0.f : w0.t;
        const bool half = second_half(x, z, mid), own = s.wall[z][x] && s_half[z][x][half] && !(upper && w0.foot < 0); // else what comes over its borders
        const bool earth = near.by && is((own ? s.what[z][x] : of(near)).kind, NATURAL);
        if (!own && !tip && &near == &w0.t && on_face(near)) return; // its rim is on its face
        if (is(look.shape, "cd") && (own || (near.by && near.by->tile == z * N + x))) return; // all of its own is there too
        if (!own && &near == &w0.f && near.past && on_face(near) && !line) return;
        if (!own && (tip || &near == &w0.f) && on_face(near)) { // only where that foot stands on this ground, not above or below it
            const int i = near.by->tile % N, j = near.by->tile / N;
            bool stands = false, high = false, low = false; // high, low: whether that face's side goes up along this ground's
            for (int c = 0; c < 4; c++) for (int e = 0; e < 4; e++) {
                if (e == out) continue;
                const bool up = s.up[j][i] >> c & 1;
                stands |= !up && std::fabs(s.h[j + (c >> 1)][i + (c & 1)] - s.h[z + (e >> 1)][x + (e & 1)]) < 0.6f;
                if (i + (c & 1) == x + (e & 1) && j + (c >> 1) == z + (e >> 1)) (up ? high : low) = true;
            }
            if (high && low && !flows && near.by->tile != z * N + x) return;
            if (!stands) return;
        }
        if (own ? s.deck[z][x] : near.by && s.deck[near.by->tile / N][near.by->tile % N]) return; // it is drawn whole
        bool any = false;
        std::vector<P> e;
        for (const V2& q : a) {
            const At w = wall_of_point(q);
            if (w0.stack && !cap && (w.stack || !upper || w0.foot < 0)) {
                const float f = !upper ? REACH : (w.stack ? w.foot : off(FOOT, X + q.x, Z + q.z).f) + apron(of(w0.f)), t = upper ? REACH : w.stack ? w.top : off(TOP, X + q.x, Z + q.z).f;
                any |= f > -0.032f && t > -0.05f;
                e.push_back({q, f, t});
                continue;
            }
            if (earth && (cap || (w.f.by && is(of(w.f).kind, BUILT)) || (w.t.by && is(of(w.t).kind, BUILT)))) {
                const Off o = rock(q);
                const float f = o.by ? o.f + 0.15f : own ? REACH : -REACH, t = cap || (!own && near.by && &near == &w0.f && w0.low) ? REACH : off(TOP, X + q.x, Z + q.z, true).f;
                any |= f > -0.032f && t > -0.05f;
                e.push_back({q, f, t});
                continue;
            }
            const bool foot = w.f.by && (w.wall || w.low || (&near == &w0.f && !w0.wall && w0.low && w.f.f < 0)); // also past the middle of the ground between two walls: its foot ends as far from the border everywhere
            float f = foot ? w.f.f + apron(of(w.f)) : w.wall ? REACH : -REACH;
            if (foot && !own && w.f.past && s.look[w.f.by->tile / N][w.f.by->tile % N].shape != ' ') f = -REACH; // the bank along a face's side ends with it
            if (!w.wall && w.f.by && w.t.by && std::fabs(w.f.f) < 0.3f && std::fabs(w.t.f) < 0.3f) f = std::min(w.f.f + apron(of(w.f)), 2 * (w.f.f - w.t.f)); // between two walls close by
            if (w0.wall && w0.f.by && w0.f.f < 0.2f && f >= REACH) { const Off o = off(FOOT, X + q.x, Z + q.z); if (o.by && std::fabs(o.f) < 0.06f && of(o).kind == of(w0.f).kind) f = o.f + apron(of(o)); } // right on another wall's top
            if (foot && !own && f > -REACH && !ends.empty() && on_face(w.f)) f -= thinner(q);
            if (flows && foot && !own) f = f <= -REACH ? thin_line(q) : drawn_in(q, f);
            else if (tip) f = std::max(f, round_end(q));
            const float t = tip ? REACH : w.wall ? (w.t.by ? w.t.f : REACH) : foot ? REACH : w.t.by ? w.t.f : -REACH;
            any |= f > -0.032f && t > -0.05f;
            e.push_back({q, f, t});
        }
        if (!any) return;
        bool rim = false;
        for (u16 i : s_near_rim[z][x]) rim |= s_rims[i].tile == z * N + x;
        if (own && !earth && rim) for (P& q : e) q.f = std::min(REACH, (q.f + 0.032f) * 8 - 0.032f); // as far as the rim
        clip(e, [](const P& q) { return q.g; });
        if (e.size() < 3) return;
        if (!near.by || (!own && !cap && &near == &w0.f && is(of(near).kind, BUILT))) return; // the rim is laid on its own
        const Wall& what = own ? s.what[z][x] : below_mouth ? *bank_at(mid) : of(near);
        const Slope slope = slope_of(x, z, half);
        const Wall w = !own && on_face(near) ? foot_hue(what, mid) : hue(what, X + mid.x, Z + mid.z);
        const float steep = std::sqrt(1 + w.rise * w.rise), high = std::min(3.f, 0.5f + w.rise * 0.9f);
        const bool built = !is(w.kind, NATURAL);
        auto part = [&](const At& q) { const float f = q.f.by ? std::max(0.f, q.f.f + apron(w)) : REACH, t = q.t.by && (q.wall || !q.low || q.t.f > 0) ? std::max(0.f, q.t.f) : REACH; return f / std::max(1e-3f, f + t); };
        struct Lean { V2 n; float u; }; // the way up there, and how far up
        struct Kept { V2 v; Lean l; };
        std::array<Kept, 64> kept, near_by; // asked again and again for the same places: the results, and the places around them
        for (auto* t : {&kept, &near_by}) for (Kept& k : *t) k.v.x = 1e9f;
        auto once = [](std::array<Kept, 64>& in, V2 v, auto get) {
            Kept& k = in[(size_t)((int)(v.x * 32) * 5 + (int)(v.z * 32) * 23) & 63];
            if (k.v.x != v.x || k.v.z != v.z) k = {v, get(v)};
            return k.l;
        };
        auto lean_at = [&](V2 v) {
            auto at = [&](V2 v) { const At q = wall_of_point(v); const float u = part(q); return Lean{{q.f.n.x * (1 - u) - q.t.n.x * u, q.f.n.z * (1 - u) - q.t.n.z * u}, u}; };
            Lean l = at(v);
            if (built || !own) return l;
            float sum = 1; // where another border becomes the nearest one the rock turns, not all at once
            const V2 mid = l.n, grid = {std::round(v.x * 32) / 32, std::round(v.z * 32) / 32}; // where the borders are known already
            for (int k = 0; k < 12; k++) {
                static const V2 WAY[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
                if (k == 4 && std::hypot(l.n.x / sum - mid.x, l.n.z / sum - mid.z) < 0.02f) break; // it does not turn near here
                const float r = (float)(3 - k / 4) * 0.125f;
                const V2 q = {grid.x + WAY[k & 3].x * r, grid.z + WAY[k & 3].z * r};
                if (X + q.x < 0 || Z + q.z < 0 || X + q.x > N || Z + q.z > N || !wall_of_point(q).wall) continue;
                const Lean m = once(near_by, q, at);
                l.n.x += m.n.x; l.n.z += m.n.z; l.u += m.u; sum++;
            }
            return Lean{{l.n.x / sum, l.n.z / sum}, l.u / sum};
        };
        auto lean = [&](V2 v) { return once(kept, v, lean_at); };
        auto light = [&](V2 v) {
            V2 n = lean(v).n;
            if (built && own && !slope.even) n = {slope.gx, slope.gz};
            const float l = std::max(built || !own ? 1e-3f : 0.4f, std::hypot(n.x, n.z)), gx = n.x / l * high, gz = n.z / l * high;
            return (0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz)) * under(v);
        };
        auto body = [&](V2 v) {
            const At q = wall_of_point(v);
            const float u = !built ? lean(v).u : own ? std::clamp(slope.of(v), 0.f, 1.f) : &near == &w0.f ? 0.f : 1.f;
            const Wall w = hue(what, X + v.x, Z + v.z);
            if (w.kind == 'H') return mix(w.low, w.high, own ? 0.05f : u);
            if (w.kind == 'C') return mix(deep(w.low, 0.6f), deep(w.high, 0.6f), u); // between its stones
            float k = 1;
            if (is(w.kind, "RTI") && q.t.by) k = 1 + (w.kind == 'R' ? 0.06f : 0.10f) * std::cos(6.2831853f * cell_of(q.t, 2).u) * (1 - smooth(0.35f, 0.8f, q.t.f));
            return mul(mix(w.low, w.high, 0.2f + 0.8f * u), k);
        };
        across(p, e, -0.032f, AS, 8, [&](const P& q) { return icing(w.line, w.glow, body(q.q), facing(wall_of_point(q.q).f.n)).of(q.f); }, light);
        // what lies above comes over the edge
        const Off& t0 = w0.t;
        auto edge = [&](V2 q) { // the top of the wall that is at that point: not of the next one, below its foot
            const At a = wall_of_point(q);
            Off o = a.t;
            if (a.stack && w0.stack) o.f = lower ? a.top : REACH;
            else if (!a.wall && a.low && o.f < 0 && (w0.wall || w0.low)) o.f = REACH;
            if (o.f >= REACH && w0.wall && t0.by && t0.f < 0.2f) if (const Off e = off(TOP, X + q.x, Z + q.z); e.by && std::fabs(e.f) < 0.06f && of(e).kind == of(t0).kind) return e; // the next one's foot is right on it
            return o;
        };
        if (built) {
            if (!w0.wall) return;
            std::vector<P> j;
            if (own && !slope.even && w.kind == 'Y') { // logs that stand side by side, each tied with a rope
                const bool slant = slope.gx != 0 && slope.gz != 0;
                const float every = slant ? 2 / 3.f : 0.5f, len = slant ? 1.4142f : 1.f;
                auto over = [&](V2 q) { return (X + q.x) * -slope.gz + (Z + q.z) * slope.gx; };
                float lo = 1e9f, hi = -1e9f;
                for (const P& q : e) { lo = std::min(lo, over(q.q)); hi = std::max(hi, over(q.q)); }
                const float sun = (-slope.gz * GLOW.x + slope.gx * GLOW.z) < 0 ? 0.3f : 0.7f; // where across a log the light lies
                auto piece = [&](float first, auto more, const float* stops, int n, auto colour) { // the part of a log more() leaves
                    j.clear();
                    for (const P& q : e) j.push_back({q.q, (over(q.q) - first) / every, slope.of(q.q)});
                    clip(j, [](const P& q) { return q.f; });
                    clip(j, [](const P& q) { return 1 - q.f; });
                    more(j);
                    if (j.size() >= 3) across(p, j, 0.f, stops, n, colour, light);
                };
                static const float LOG[] = {0.f, 0.055f, 0.075f, 0.3f, 0.5f, 0.7f, 0.925f, 0.945f};
                const Rgb wood = mix(w.low, w.high, 0.75f), lit = mix(w.high, w.glow, 0.45f), rope = {250, 206, 134};
                auto round = [&](float f, Rgb dark, Rgb mid, Rgb bright) { const float d = std::fabs(f - sun); return d < 0.25f ? mix(bright, mid, smooth(0.f, 0.25f, d)) : mix(mid, dark, smooth(0.25f, 0.75f, d)); };
                for (int k = (int)std::floor(lo / every); k * every < hi; k++) {
                    const float first = k * every, wide = 0.042f;
                    piece(first, [](std::vector<P>&) {}, LOG, 8, [&](const P& q) { return q.f < 0.056f || q.f > 0.944f ? w.line : round(q.f, mul(w.low, 0.72f), wood, lit); });
                    for (const float tie : {k & 1 ? 0.24f : 0.34f, k & 1 ? 0.66f : 0.76f}) {
                        for (int dark = 1; dark >= 0; dark--) {
                            const float r = wide + (dark ? 0.018f : 0.f);
                            piece(first, [&](std::vector<P>& a) { clip(a, [&](const P& q) { return q.g - tie + r; }); clip(a, [&](const P& q) { return tie + r - q.g; }); }, LOG, 8, [&](const P& q) { return dark ? w.line : round(q.f, mul(rope, 0.62f), mul(rope, 0.9f), {255, 238, 200}); });
                        }
                        for (int t = -1; t < 6; t++) piece(first, [&](std::vector<P>& a) { // its strands
                            clip(a, [&](const P& q) { return q.g - tie + wide; }); clip(a, [&](const P& q) { return tie + wide - q.g; });
                            auto on = [&](const P& q) { return q.f - 0.2f * t - 0.10f - (q.g - tie) * 1.4f / len; };
                            clip(a, [&](const P& q) { return on(q) + 0.028f; }); clip(a, [&](const P& q) { return 0.028f - on(q); });
                        }, LOG, 1, [&](const P&) { return mix(w.line, rope, 0.15f); });
                    }
                }
            } else if (own && !slope.even && w.kind == 'V') { // boards and logs that lie on each other
                if (look.drawn >= 0) return; // drawn from its picture
                for (int k = 0; k < 2; k++) {
                    j.clear();
                    for (const P& q : e) j.push_back({q.q, slope.of(q.q) * 2 - k, 0});
                    clip(j, [](const P& q) { return q.f; });
                    clip(j, [](const P& q) { return 1 - q.f; });
                    static const float BOARD[] = {0.f, 0.05f, 0.07f, 0.35f, 0.65f, 0.93f, 0.95f};
                    const Rgb wood = mix(w.low, w.high, 0.8f), lit = mix(w.high, w.glow, 0.5f);
                    if (j.size() >= 3) across(p, j, 0.f, BOARD, 7, [&](const P& q) { return q.f < 0.051f || q.f > 0.949f ? w.line : q.f > 0.65f ? mix(lit, wood, smooth(0.7f, 0.93f, q.f)) : mix(mul(w.low, 0.9f), lit, smooth(0.05f, 0.65f, q.f)); }, light);
                }
            } else if (own && !slope.even && w.kind != 'X') { // the joints: along the wall halfway up, and straight up it, every other row half a stone further
                const bool slant = slope.gx != 0 && slope.gz != 0;
                auto over = [&](V2 q) { return (X + q.x) * -slope.gz + (Z + q.z) * slope.gx; }; // the way along it
                auto joint = [&](auto from, float wide, int row) { // from: the way from its middle; row: 0 the lower one, 1 the upper one, 2 both
                    j.clear();
                    for (const P& q : e) j.push_back({q.q, from(q.q), slope.of(q.q) - 0.5f});
                    clip(j, [&](const P& q) { return q.f + wide; });
                    clip(j, [&](const P& q) { return wide - q.f; });
                    if (row < 2) clip(j, [&](const P& q) { return row ? q.g : -q.g; });
                    if (j.size() < 3) return;
                    std::vector<V2> v;
                    for (const P& q : j) v.push_back(q.q);
                    p.put(v, [&](V2 q) { return mul(mix(w.low, w.line, 0.6f), light(q)); });
                };
                joint([&](V2 q) { return slope.of(q) - 0.5f; }, 0.026f, 2);
                float lo = 1e9f, hi = -1e9f;
                for (const P& q : e) { lo = std::min(lo, over(q.q)); hi = std::max(hi, over(q.q)); }
                const float every = slant ? 1.f : 0.5f, wide = slant ? 0.022f * 1.4142f : 0.022f;
                for (int row = 0; row < 2; row++) {
                    const float first = slant ? row * 0.5f : row ? 0.125f : 0.375f;
                    for (int k = (int)std::ceil((lo - wide - first) / every); first + k * every < hi + wide; k++) joint([&](V2 q) { return over(q) - first - k * every; }, wide, row);
                }
            }
            if (t0.by) { // the lip
                j.clear();
                for (const P& q : e) j.push_back({q.q, 0.10f - edge(q.q).f, 0});
                static const float LS[] = {0.f, 0.03f, 0.045f, 0.075f};
                if (w.banded) { // a broad one in the band's colour
                    for (P& q : j) q.f += 0.12f;
                    static const float BS[] = {0.f, 0.03f, 0.045f, 0.08f, 0.095f};
                    const Rgb line = line_of(w.band), glow = glow_of(w.band);
                    across(p, j, 0.f, BS, 5, [&](const P& q) { return q.f < 0.031f ? line : q.f < 0.081f ? glow : w.band; }, light);
                } else across(p, j, 0.f, LS, 4, [&](const P& q) { return q.f < 0.031f ? w.line : mix(w.high, w.glow, 0.7f); }, light);
            }
            return;
        }
        if (w.kind == 'H' && own && !slope.even) {
            static const float S[] = {0.f, 0.03f, 0.045f, 0.075f, 0.10f, 0.28f};
            for (int n = 0; n < 3; n++) { // clipped in steps, each with a scalloped edge that catches the light
                std::vector<P> j;
                for (const P& q : e) {
                    const float along = ((X + q.q.x) * -slope.gz + (Z + q.q.z) * slope.gx) * (slope.gx != 0 && slope.gz != 0 ? 3 : 4), u = 2 * (along - std::floor(along)) - 1;
                    j.push_back({q.q, slope.of(q.q) - (0.22f + 0.25f * n) + 0.09f * std::sqrt(1 - u * u), facing({slope.gx, slope.gz})});
                }
                clip(j, [](const P& q) { return q.f; });
                if (j.size() < 3) continue;
                const Rgb step = mix(w.low, w.high, 0.35f + 0.32f * n), rim = mix(step, w.glow, 0.45f);
                across(p, j, 0.f, S, 6, [&](const P& q) { return q.f < 0.031f ? w.line : q.f < 0.076f ? mix(step, rim, 0.4f + 0.6f * q.g) : mix(mul(step, 0.92f), step, smooth(0.09f, 0.28f, q.f)); }, light);
            }
        }
        if (cap || !t0.by || upper || s.deck[t0.by->tile / N][t0.by->tile % N] || (!w0.stack && !w0.wall && (w0.low || t0.f < -0.1f))) return;
        const Material& g = s.mats[(size_t)beside(t0, X + mid.x, Z + mid.z, true)];
        std::vector<P> j;
        const bool leaves = w.kind == 'H';
        for (const P& q : e) {
            const Off o = edge(q.q);
            j.push_back({q.q, leaves ? 0.04f + 0.12f * scallop(o) - o.f * steep : 0.13f - o.f, facing(o.n)});
        }
        static const float S[] = {-0.10f, -0.032f, -0.024f, 0.024f, 0.045f, 0.085f, 0.13f, 0.3f};
        const Rgb top = mix(g.plain, g.glow, 0.5f), low = mul(g.plain, 0.93f);
        across(p, j, -0.10f, S, 8, [&](const P& q) {
            const Rgb b = body(q.q), thread = mix(mul(g.plain, 0.9f), g.glow, q.g), full = mix(low, top, smooth(0.55f, 0.f, edge(q.q).f * steep));
            const Ramp m = {{{-0.10f, b}, {-0.032f, mul(b, leaves ? 0.8f : 0.6f)}, {-0.024f, g.line}, {0.024f, g.line}, {0.045f, thread}, {0.085f, thread}, {0.13f, mix(full, thread, 0.25f)}, {0.3f, full}}, 8};
            return m.of(q.f);
        }, [&](V2 q) { return under(q) * (1 + (light(q) / std::max(0.01f, under(q)) - 1) * smooth(0.f, 0.4f, edge(q).f)); });
    };

    auto wall = [&](const std::vector<V2>& a) { // apart on the two sides of the square's cut, where the game cuts it the other way
        auto with_cap = [&](const std::vector<V2>& a) {
            const V2 mid = {(a[0].x + a[1].x + a[2].x) / 3, (a[0].z + a[1].z + a[2].z) / 3};
            if (const At m = wall_of_point(mid); m.stack) { if (m.foot < 0) wall_part(a); if (m.foot > -0.3f) wall_part(a, false, true); return; }
            wall_part(a);
            if (s.wall[z][x] && s_half[z][x][second_half(x, z, mid)]) return;
            const At w = wall_of_point(mid);
            if (w.f.by && is(of(w.f).kind, BUILT)) { const Off o = rock(mid); if (o.by && std::fabs(o.f) < 0.4f) wall_part(a, true); }
        };
        if (!s.wall[z][x]) { with_cap(a); return; }
        for (float side : {1.f, -1.f}) {
            std::vector<P> e;
            for (const V2& q : a) e.push_back({q, side * (s_other[z][x] ? q.x + q.z - 1 : q.z - q.x), 0});
            clip(e, [](const P& q) { return q.f; });
            std::vector<V2> v;
            float most = 0;
            for (const P& q : e) { v.push_back(q.q); most = std::max(most, q.f); }
            if (v.size() >= 3 && most > 1e-4f) with_cap(v);
        }
    };

    // Straight borders are cut exactly at any size; small pieces are for arcs, corners and leaves.
    auto one = [](const Off& a, const Off& b, const Off& c) { return a.by == b.by && b.by == c.by && (!a.by || (!a.by->arc && !a.past && !b.past && !c.past)); };
    auto busy = [&](V2 m, float size, V2 a0, V2 b0, V2 c0, bool ground) {
        const float r = size * 0.8f;
        if (pads && size > 1 / 17.f && from_pad({X + m.x, Z + m.z}) < 0.32f + r) return true;
        auto by = [&](float f, float lo, float hi) { return f > lo - r && f < hi + r; };
        if (ground && size > 1 / 17.f) {
            for (int i = 0; i < count; i++) if (!one(to(MATTER + layers[i], a0), to(MATTER + layers[i], b0), to(MATTER + layers[i], c0)) && by(to(MATTER + layers[i], m).f, -0.04f, s.mats[(size_t)layers[i]].kind == 'W' ? 0.3f : 0.12f)) return true;
            if (patches && !one(to(PATCH, a0), to(PATCH, b0), to(PATCH, c0)) && by(to(PATCH, m).f, -0.04f, 0.12f)) return true;
        }
        if (!walls) return false;
        const At a = wall_of_point(m);
        if (!ground && !ends.empty() && size > 1 / 17.f && by(round_end(m), -0.04f, 0.12f)) return true;
        const Off& near = a.f.by && (!a.t.by || std::fabs(a.f.f) < std::fabs(a.t.f)) ? a.f : a.t;
        if (!near.by) return false;
        if (!ground && size > 1 / 17.f && !(s.wall[z][x] && s_half[z][x][second_half(x, z, m)]) && is(of(near).kind, BUILT)) { const Off o = rock(m); if (o.by && by(o.f + 0.15f, -0.04f, 0.12f)) return true; }
        const Wall& w = of(near);
        const At a1 = wall_of_point(a0), b1 = wall_of_point(b0), c1 = wall_of_point(c0);
        const bool natural = is(w.kind, NATURAL), plain = one(a1.f, b1.f, c1.f) && one(a1.t, b1.t, c1.t) && a1.wall == b1.wall && b1.wall == c1.wall && a1.low == b1.low && b1.low == c1.low && a1.stack == b1.stack && b1.stack == c1.stack && (a1.wall || a1.ledge == b1.ledge) && b1.ledge == c1.ledge;
        if (ground) { // only its shade there, a liquid's shore, and the light along a top
            if (a.wall) return false;
            if (a.low && a.f.by && s.mats[(size_t)matter(X + m.x, Z + m.z)].kind == 'W' && !plain) return size > 1 / 17.f && by(a.f.f, -0.6f, 0);
            return size > 1 / 5.f && ((a.low && a.f.by && a.f.f > -0.7f - r) || (a.t.by && a.t.f > -0.5f - r));
        }
        if (a.f.by && (a.low || a.wall)) { if (a.f.f + apron(w) < -0.04f - r) return false; } else if (!a.wall && a.t.by && a.t.f < -0.02f - r) return false;
        if (size > 1 / 5.f || w.kind == 'H') return true;
        if (!plain && size > 1 / 17.f && ((a.f.by && by(a.f.f + apron(w), -0.04f, 0.12f)) || (a.t.by && by(a.t.f, -0.02f, natural ? 0.2f : 0.12f)))) return true;
        return false;
    };
    auto cut = [&](auto& self, V2 a, V2 b, V2 c, float size, bool ground) -> void {
        const V2 m = {(a.x + b.x + c.x) / 3, (a.z + b.z + c.z) / 3};
        if (size > 1 / 3.f || (size > 1 / 15.f && busy(m, size, a, b, c, ground))) {
            const V2 ab = {(a.x + b.x) / 2, (a.z + b.z) / 2}, bc = {(b.x + c.x) / 2, (b.z + c.z) / 2}, ca = {(c.x + a.x) / 2, (c.z + a.z) / 2};
            self(self, a, ab, ca, size / 2, ground); self(self, ab, b, bc, size / 2, ground); self(self, ca, bc, c, size / 2, ground); self(self, ab, bc, ca, size / 2, ground);
            return;
        }
        const std::vector<V2> t = {a, b, c};
        if (!ground) { wall(t); return; }
        bool shown = !walls || s.deck[z][x]; // under a wall's middle no ground is needed
        for (const V2& q : t) if (!shown) { const At w = wall_of_point(q); shown = !w.wall || (w.f.by && w.f.f < 0.1f) || (w.t.by && w.t.f < 0.1f); }
        shown |= !(s.wall[z][x] && s_half[z][x][second_half(x, z, m)]); // a wall fills only its own squares
        if (!shown) return;
        int first = count; // what is covered whole is left out
        for (; first > 0; first--) if (std::min({to(MATTER + layers[first - 1], a).f, to(MATTER + layers[first - 1], b).f, to(MATTER + layers[first - 1], c).f}) > 0.35f) break;
        lay(t, first ? layers[first - 1] : base, true);
        for (int i = first; i < count; i++) lay(t, layers[i], false);
    };
    const Material& ground = s.mats[(size_t)base];
    const bool face = s.wall[z][x] && look.shape != ' ' && (look.shape == '=' || (out == (s_other[z][x] ? s_half[z][x][0] ? 3 : 0 : s_half[z][x][0] ? 2 : 1)));
    const bool part_face = !face && s.wall[z][x] && look.shape != ' ' && s_other[z][x] != (out == 0 || out == 3); // the game cuts it the other way: each half has some of both
    if (face) paint_face(p, x, z, under);
    else if (!walls && !trees && !pads && !count && level && ground.kind != 'W' && s_near[PATCH][z][x].empty()) p.flat({p.t[0], p.t[1], p.t[2]}, s.patch[z][x] && ground.kind == 'P' ? ground.patch : ground.plain);
    else {
        if (s.wall[z][x]) p.flat({p.t[0], p.t[1], p.t[2]}, look.shape != ' ' ? s.mats[(size_t)s.part[z][x][3 - out]].plain : mul(s.what[z][x].low, 0.9f)); // below everything, so that no crumb between borders stays empty
        cut(cut, p.t[0], p.t[1], p.t[2], 1, true);
    }

    // the net of light on lava and mud, which moves (hd_net.cpp)
    bool netted[HD_NET][HD_NET] = {}, any_net = false;
    const size_t below = p.out.shapes.size();
    for (int i = -1; i < count && !face; i++) {
        const int r = i < 0 ? base : layers[i];
        const Material& m = s.mats[(size_t)r];
        if (m.kind != 'W' || water(m)) continue;
        float in[HD_NET + 1][HD_NET + 1]; // how far from the shore
        for (int b = 0; b <= HD_NET; b++) for (int a = 0; a <= HD_NET; a++) {
            in[b][a] = in_liquid(r, X + (float)a / HD_NET, Z + (float)b / HD_NET);
            if (const V2 q = {(float)a / HD_NET, (float)b / HD_NET}; flows && r == flows) if (const At w = wall_of_point(q); w.f.by) in[b][a] = std::max(0.f, w.f.past ? to(MATTER + r, q).f : std::min(to(MATTER + r, q).f, -drawn_in(q, w.f.f + apron(of(w.f)))));
        }
        auto there = [&](V2 q) { return in[std::clamp((int)std::lround(q.z * HD_NET), 0, HD_NET)][std::clamp((int)std::lround(q.x * HD_NET), 0, HD_NET)]; };
        for (int b = 0; b < HD_NET; b++) for (int a = 0; a < HD_NET; a++) if (std::max({in[b][a], in[b][a + 1], in[b + 1][a], in[b + 1][a + 1]}) > 0.04f && std::min({in[b][a], in[b][a + 1], in[b + 1][a], in[b + 1][a + 1]}) > 0.02f) {
            net(p, {{(float)a, (float)b}, {a + 1.f, (float)b}, {a + 1.f, b + 1.f}, {(float)a, b + 1.f}}, there, [&](V2 q) { return mul(liquid_tone(m, there(q), X + q.x, Z + q.z), calm(q)); });
            netted[b][a] = any_net = true;
        }
    }
    if (any_net) drop_hidden(p.out, below, netted);

    for (const Glint& g : s_glints[z][x]) { // white strokes on water, which come and go along their length (hd_net.cpp)
        const V2 a = {g.a.x - X, g.a.z - Z}, d = {(g.b.x - g.a.x) / g.len, (g.b.z - g.a.z) / g.len};
        auto at = [&](float t, float side) { const float w = side * g.wide * (t < g.waist ? 0.15f + 0.85f * t / g.waist : 1 - 0.9f * (t - g.waist) / (1 - g.waist)); return V2{a.x + d.x * t * g.len - d.z * w, a.z + d.z * t * g.len + d.x * w}; };
        const size_t from = p.out.pts.size();
        for (int k = 0; k < 8; k++) {
            const float t = k / 8.f, e = (k + 1) / 8.f;
            p.add({at(t, -1), at(e, -1), at(e, 1), at(t, 1)}, [&](V2 q) { return mul(liquid_tone(s.mats[(size_t)g.of], REACH, X + q.x, Z + q.z), calm(q)); });
        }
        for (size_t i = from; i < p.out.pts.size(); i++) {
            HdPoint& q = p.out.pts[i];
            const float v = g.phase + 0.2f * ((q.x - a.x) * d.x + (q.z - a.z) * d.z) / g.len;
            q.net = (u8)(HD_GLINT + (int)std::lround((v - std::floor(v)) * 127));
        }
    }

    // the things that lie on the ground, whole squares of one material only
    auto free = [&](V2 q, float r) { // no border or wall that near
        for (int i = 0; i < count; i++) if (std::fabs(to(MATTER + layers[i], q).f) < r + 0.05f) return false;
        if (walls) { const At a = wall_of_point(q); if (a.wall || (a.f.by && a.low && -a.f.f < r + 0.2f) || (a.t.by && !a.low && -a.t.f < r + 0.04f)) return false; }
        return true;
    };
    if (!s.wall[z][x] && !(look.drawn >= 0 && is(look.kind, "dp"))) {
        const int m = s.part[z][x][0];
        const Material& c = s.mats[(size_t)m];
        const bool same = m == s.part[z][x][1] && m == s.part[z][x][2] && m == s.part[z][x][3];
        if (!same) {}
        else if (c.kind == 'B') {
            for (int k = 0; k < 2; k++) for (int e = -1; e < 2; e++) {
                const float z0 = 0.5f * k, x0 = std::max(0.f, e + 0.5f * (k ^ (z & 0))), x1 = std::min(1.f, e + 1 + 0.5f * (k ^ (z & 0)));
                if (x1 > x0 && free({(x0 + x1) / 2, z0 + 0.25f}, 0.1f)) slab(p, x0 - (x0 == 0 && e < 0 ? 0.1f : 0), z0, x1 + (x1 == 1 && e + 1 + 0.5f * k > 1 ? 0.1f : 0), z0 + 0.5f, c.plain, shade({(x0 + x1) / 2, z0 + 0.25f}));
            }
        } else if (c.kind == 'V') {
            const bool east = look.along == (((s.turn[z][x][0] ^ s.turn[z][x][1]) & 1) != 0);
            for (int k = 0; k < 3; k++) { const float a = k / 3.f, b = (k + 1) / 3.f; if (east) slab(p, -0.1f, a, 1.1f, b, c.plain, shade({0.5f, (a + b) / 2})); else slab(p, a, -0.1f, b, 1.1f, c.plain, shade({(a + b) / 2, 0.5f})); }
        } else if (c.kind == 'Z') { // a ploughed field
            for (int k = 0; k < 4; k++) { const float a = 0.125f + 0.25f * k; p.flat({{-0.1f, a - 0.06f}, {1.1f, a - 0.06f}, {1.1f, a + 0.06f}, {-0.1f, a + 0.06f}}, c.line); p.flat({{-0.1f, a - 0.06f}, {1.1f, a - 0.06f}, {1.1f, a - 0.02f}, {-0.1f, a - 0.02f}}, mix(c.plain, c.glow, 0.4f)); }
        } else if (c.kind == 's') { // ripples, at 45 degrees
            static const V2 R[4] = {{0, 0.25f}, {0.25f, 0}, {0.75f, 0.5f}, {1, 0.25f}};
            for (int k = 0; k < 2; k++) for (int n = 0; n < 3; n++) for (int g = 0; g < 2; g++) {
                const float a = 0.5f * k + (g ? -0.035f : 0.02f);
                p.flat(capsule({R[n].x, R[n].z + a}, {R[n + 1].x, R[n + 1].z + a}, g ? 0.025f : 0.04f), g ? mix(c.plain, c.glow, 0.7f) : mix(c.plain, c.line, 0.45f));
            }
        } else if (c.kind == 'N') {
            slab(p, 0, 0, 1, 1, c.plain, shade({0.5f, 0.5f}));
            for (int k = 0; k < 4; k++) disc(p, {0.14f + 0.72f * (k & 1), 0.14f + 0.72f * (k >> 1)}, 0.045f, c.glow, c.line, {}, 1);
        }
    }
    if (!s.wall[z][x] && !(look.emblem && look.kind == 'r') && (!look.marks.empty() || look.kind == 'y')) { // painted lines, where the square's picture has them
        V2 o = {0, 0}, u = {0, 0}, v = {0, 0}; // the picture's corners 0, 1 and 2 in the square
        for (int c = 0; c < 4; c++) { const V2 q = {(float)(c & 1), (float)(c >> 1)}; if (s.turn[z][x][c] == 0) o = q; if (s.turn[z][x][c] == 1) u = q; if (s.turn[z][x][c] == 2) v = q; }
        auto in = [&](V2 q) { return V2{o.x + (u.x - o.x) * q.x + (v.x - o.x) * q.z, o.z + (u.z - o.z) * q.x + (v.z - o.z) * q.z}; };
        for (const Mark& m : look.marks) {
            const Rgb c = m.light ? Rgb{250, 250, 246} : Rgb{40, 60, 92};
            if (m.r == 0) {
                const float l = std::hypot(m.b.x - m.a.x, m.b.z - m.a.z);
                const V2 n = {-(m.b.z - m.a.z) / l * m.w, (m.b.x - m.a.x) / l * m.w};
                p.flat({in({m.a.x + n.x, m.a.z + n.z}), in({m.b.x + n.x, m.b.z + n.z}), in({m.b.x - n.x, m.b.z - n.z}), in({m.a.x - n.x, m.a.z - n.z})}, c);
            } else for (int k = 0; k < 12; k++) {
                auto on = [&](int i, float r) { const float a = m.from + (m.to - m.from) * i / 12; return in({m.a.x + r * std::cos(a), m.a.z + r * std::sin(a)}); };
                p.flat({on(k, m.r - m.w), on(k + 1, m.r - m.w), on(k + 1, m.r + m.w), on(k, m.r + m.w)}, c);
            }
        }
        if (look.kind == 'y') for (int c = 0; c < 4; c++) if (!look.plain[s.turn[z][x][c]] || apart(look.corner[s.turn[z][x][c]], {248, 248, 0}) < 120 || painted(look.corner[s.turn[z][x][c]])) {
            const float a = 0.5f * (c & 1), b = 0.5f * (c >> 1);
            p.flat({{a, b}, {a + 0.5f, b}, {a + 0.5f, b + 0.5f}, {a, b + 0.5f}}, {248, 206, 40});
            for (int k = -2; k < 2; k++) { // stripes at 45 degrees, four to a square
                const float e = 0.25f * k;
                Poly q = {{a + e, b}, {a + e + 0.125f, b}, {a + e + 0.625f, b + 0.5f}, {a + e + 0.5f, b + 0.5f}};
                cut_half(q, {a, b + 0.5f}, {a, b});
                cut_half(q, {a + 0.5f, b}, {a + 0.5f, b + 0.5f});
                if (q.size() > 2) p.flat(q, {58, 50, 52});
            }
        }
    }
    if (!s.wall[z][x] && look.wide > 0 && !look.emblem) { // a plate or a lamp, its colours in rings
        slab(p, 0.02f, 0.02f, 0.98f, 0.98f, look.rim, shade({0.5f, 0.5f}));
        auto inner = [&](float r, Rgb c) { if (look.round) disc(p, {0.5f, 0.5f}, r, c, c, {}, 1); else p.flat({{0.5f - r, 0.5f - r}, {0.5f + r, 0.5f - r}, {0.5f + r, 0.5f + r}, {0.5f - r, 0.5f + r}}, c); };
        inner(look.wide + 0.02f, line_of(look.ring[0]));
        for (int k = 0; k < 5; k++) if (!k || apart(look.ring[k], look.ring[k - 1]) > 24) inner(look.wide * (1 - 0.2f * k), richer(look.ring[k], 1.25f, 0));
    }
    auto props = [&](bool wall) {
        for (int i : s_props_in[z][x]) {
            const Prop& q = s_props[(size_t)i];
            if (q.wall != wall) continue;
            const float l = wall ? q.light : shade_there(q.at.x, q.at.z);
            if (q.kind == 'L') leaf_at(p, {q.at.x - X, q.at.z - Z}, q.turn, q.len, q.wide, q.body, l);
            else if (q.kind == 'o') stone(p, q.shape, {X, Z}, q.body, l, q.wide);
            else if (q.kind == 'f') blossom(p, {q.at.x - X, q.at.z - Z}, q.len, q.turn, q.wide > 0 ? 6 : 8, q.body, q.heart);
            else if (q.kind == 'v') { // stems from side to side of a half square, as quarters of circles
                const V2 o = {q.at.x - q.len / 2 - X, q.at.z - q.len / 2 - Z};
                for (int k = 0; k < 4; k++) {
                    const bool far = k & 1, flip = q.turn > 0;
                    const V2 c = {o.x + ((far != flip) ? q.len : 0), o.z + (far ? q.len : 0)};
                    const float a = std::atan2(far ? -1.f : 1.f, far != flip ? -1.f : 1.f);
                    tube(p, c, q.len * (k < 2 ? 0.75f : 0.25f), a - 0.7854f, a + 0.7854f, q.body, l);
                }
            } else if (q.kind == 'H') {
                const int i = (int)q.at.x, j = (int)q.at.z;
                V2 v[4];
                for (int c = 0; c < 4; c++) v[s.turn[j][i][c]] = {(float)(c & 1), (float)(c >> 1)};
                sun(p, {q.at.x - X, q.at.z - Z}, [&](V2 d) { return V2{(v[1].x - v[0].x) * d.x + (v[2].x - v[0].x) * d.z, (v[1].z - v[0].z) * d.x + (v[2].z - v[0].z) * d.z}; }, s.mats[(size_t)base].plain, l);
            }
        }
    };
    if (!s.wall[z][x] && look.thing != ' ') {
        V2 v[4] = {}; // where the picture's corners are
        for (int c = 0; c < 4; c++) v[s.turn[z][x][c]] = {(float)(c & 1), (float)(c >> 1)};
        auto in = [&](V2 q) { return V2{v[0].x + (v[1].x - v[0].x) * q.x + (v[2].x - v[0].x) * q.z, v[0].z + (v[1].z - v[0].z) * q.x + (v[2].z - v[0].z) * q.z}; };
        const float l = shade_there(X + 0.5f, Z + 0.5f);
        const Rgb body = {206, 200, 186}, low = mul(body, l);
        const V2 a = in({0, 0}), b = in({1, 1});
        if (look.thing == 'Z') {
            p.flat({{0, 0}, {1, 0}, {1, 1}, {0, 1}}, low);
            furrow(p, a, 0.875f, body, l);
            round_spot(p, b, 0.9375f, low, low);
            for (int k = 7; k > 0; k--) furrow(p, b, k / 8.f, body, l);
            round_spot(p, a, 0.8125f, low, low);
            for (int k = 6; k > 0; k--) furrow(p, a, k / 8.f, body, l);
        } else if (look.thing == 'y') {
            round_spot(p, b, 0.95f, low, low);
            for (int k = 7; k > 0; k--) furrow(p, b, k / 8.f, body, l);
        } else if (look.thing == 'z') {
            p.flat({{0, 0}, {1, 0}, {1, 1}, {0, 1}}, low);
            for (int k = 1; k < 8; k++) for (int light = 1; light >= 0; light--) {
                const V2 e = in({-0.1f, k / 8.f}), f = in({1.1f, k / 8.f});
                const float g = light ? -0.026f : 0;
                p.flat(capsule({e.x + g * SUNWARD.x, e.z + g * SUNWARD.z}, {f.x + g * SUNWARD.x, f.z + g * SUNWARD.z}, light ? 0.020f : 0.024f), light ? mul(pale(body, 0.55f), l) : deep(body, 0.50f * l));
            }
        }
    }
    if (s.deck[z][x] && beyond(look) && s.mats[(size_t)s.part[z][x][0]].kind == 'G') {
        Pen<decltype(shade)> d{p, {0, 0}, {1, 0}, {0, 1}, shade};
        cobbles(d, s.mats[(size_t)s.part[z][x][0]].plain);
    }
    if (!face) props(false);
    if (!s.wall[z][x] && look.thing != ' ' && !look.emblem) {
        V2 v[4] = {};
        for (int c = 0; c < 4; c++) v[s.turn[z][x][c]] = {(float)(c & 1), (float)(c >> 1)};
        thing(p, look.thing, [&](V2 q) { return V2{v[0].x + (v[1].x - v[0].x) * q.x + (v[2].x - v[0].x) * q.z, v[0].z + (v[1].z - v[0].z) * q.x + (v[2].z - v[0].z) * q.z}; },
            [&](int k) { return (dice(x * 7 + k, z * 5 - k) % 1000) / 1000.f; }, richer(look.mean, 1.3f, 120), s.mats[(size_t)matter(X + 0.5f, Z + 0.5f)].plain, shade_there(X + 0.5f, Z + 0.5f));
    }
    for (const V2& t : s_stars) if (std::fabs(t.x - X - 0.5f) < 1 && std::fabs(t.z - Z - 0.5f) < 1) star(p, {t.x - X, t.z - Z}, (float)(dice((int)t.x, (int)t.z) % 100) * 0.0628f, s.mats[(size_t)matter(t.x, t.z)]);

    if (walls) {
        if (!face) cut(cut, p.t[0], p.t[1], p.t[2], 1, false);
        if (part_face) paint_face(p, x, z, under);
        // where a hedge stands right on another wall's top their round corners leave a crack, too thin for the borders above: ground, then both borders once more
        bool crack = false;
        for (int k = 0; k < 18 && !crack && !face; k++) { // two squares side by side, one in each of the nine around
            const int a = x + k % 3 - 1, b = z + k / 3 % 3 - 1, e = a + (k < 9), f = b + (k >= 9);
            if (a < 0 || b < 0 || e >= N || f >= N || !s.wall[b][a] || !s.wall[f][e] || (s.what[b][a].kind == 'H') == (s.what[f][e].kind == 'H')) continue;
            const bool first = s.what[b][a].kind == 'H'; // the hedge
            const u8 of_first = k < 9 ? 10 : 12, of_second = k < 9 ? 5 : 3; // their corners on the side they share
            const u8 h = first ? s.up[b][a] & of_first : s.up[f][e] & of_second, o = first ? s.up[f][e] & of_second : s.up[b][a] & of_first;
            crack = !h && o == (first ? of_second : of_first);
        }
        for (int c = 0; crack && c < 256; c++) {
            std::vector<P> e;
            bool near = true;
            for (int k = 0; k < 4; k++) {
                const V2 q = {(c % 16 + (k == 1 || k == 2)) / 16.f, (c / 16 + (k > 1)) / 16.f};
                const Off f = off(FOOT, X + q.x, Z + q.z), t = off(TOP, X + q.x, Z + q.z);
                near &= f.by && t.by && of(f).kind == 'H' && of(t).kind != 'H' && is(of(t).kind, NATURAL) && std::fabs(f.f) < 0.24f && std::fabs(t.f) < 0.24f;
                if (!near) break;
                e.push_back({q, f.f, t.f});
            }
            if (!near) continue;
            for (const std::vector<P>& half : {std::vector<P>{e[0], e[1], e[2]}, std::vector<P>{e[0], e[2], e[3]}}) {
                const V2 m = {X + (half[0].q.x + half[1].q.x + half[2].q.x) / 3, Z + (half[0].q.z + half[1].q.z + half[2].q.z) / 3};
                const Off f = off(FOOT, m.x, m.z), t = off(TOP, m.x, m.z);
                const Wall h = of(f), &o = of(t);
                const Material& g = s.mats[(size_t)beside(t, m.x, m.z, true)];
                const float steep = std::sqrt(1 + o.rise * o.rise), high = std::min(3.f, 0.5f + h.rise * 0.9f);
                const Rgb top = mix(g.plain, g.glow, 0.5f);
                std::vector<P> j;
                for (const P& q : half) j.push_back({q.q, 0.13f - std::max(q.g, 0.f) * steep, facing(t.n)});
                static const float TS[] = {0.024f, 0.045f, 0.085f, 0.13f};
                across(p, j, 0.024f, TS, 4, [&](const P& q) { return mix(top, mix(mul(g.plain, 0.9f), g.glow, q.g), smooth(0.13f, 0.085f, q.f)); }, under);
                j.clear();
                for (const P& q : half) j.push_back({q.q, q.f + apron(h), facing(f.n)});
                clip(j, [](const P& q) { return 0.18f - q.f; });
                if (j.size() < 3) continue;
                const float gx = f.n.x * high, gz = f.n.z * high, l = 0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz);
                across(p, j, -0.032f, AS, 8, [&](const P& q) { return icing(h.line, h.glow, h.low, q.g).of(q.f); }, [&](V2 q) { return l * under(q); });
            }
        }
        // the foot of a built wall: one line of one width all along it, over everything it stands on
        for (u16 i : s_near_rim[z][x]) {
            const Line& l = s_rims[i];
            if (s.deck[l.tile / N][l.tile % N]) continue;
            const Wall& w = s.what[l.tile / N][l.tile % N];
            const float high = std::min(3.f, 0.5f + w.rise * 0.9f);
            auto strip = [&](float from, float to, Rgb c0, Rgb c1) { // from and to: how far outside
                const int steps = l.arc ? 6 : 1;
                for (int k = 0; k < steps; k++) {
                    V2 q[4], n = {0, 0};
                    for (int e = 0; e < 2; e++) {
                        V2 on, out;
                        if (l.arc) {
                            const V2 a = {l.a.x - l.c.x, l.a.z - l.c.z}, b = {l.b.x - l.c.x, l.b.z - l.c.z};
                            const float g = std::atan2(a.x * b.z - a.z * b.x, a.x * b.x + a.z * b.z) * (k + e) / steps, c = std::cos(g), d = std::sin(g);
                            const V2 v = {a.x * c - a.z * d, a.x * d + a.z * c};
                            on = {l.c.x + v.x, l.c.z + v.z};
                            out = {(l.in ? v.x : -v.x) / l.r, (l.in ? v.z : -v.z) / l.r};
                        } else {
                            on = e ? l.b : l.a;
                            out = {(l.b.z - l.a.z) / l.len, -(l.b.x - l.a.x) / l.len};
                        }
                        const float most = l.arc && !l.in ? l.r : 1e9f, least = l.arc && l.in ? -l.r : -1e9f; // not past an arc's middle
                        const float f = std::clamp(from, least, most), t = std::clamp(to, least, most);
                        q[e ? 1 : 0] = {on.x + out.x * f - X, on.z + out.z * f - Z};
                        q[e ? 2 : 3] = {on.x + out.x * t - X, on.z + out.z * t - Z};
                        n = {n.x - out.x / 2, n.z - out.z / 2};
                    }
                    const float gx = n.x * high, gz = n.z * high, light = 0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz);
                    const V2 m = {(q[0].x + q[1].x) / 2, (q[0].z + q[1].z) / 2};
                    p.add({q[0], q[1], q[2], q[3]}, [&](V2 v) { return mul(mix(c0, c1, smooth(from, to, (v.x - m.x) * -n.x + (v.z - m.z) * -n.z + from)), light * under(v)); });
                }
            };
            if (l.arc && !l.in) { // the wall fills the corner of the ground
                const V2 a = {l.a.x - l.c.x, l.a.z - l.c.z}, b = {l.b.x - l.c.x, l.b.z - l.c.z};
                const float k = 1 / (1 + (a.x * b.x + a.z * b.z) / (l.r * l.r)), g = std::atan2(a.x * b.z - a.z * b.x, a.x * b.x + a.z * b.z);
                Poly q = {{l.c.x + (a.x + b.x) * k - X, l.c.z + (a.z + b.z) * k - Z}};
                for (int e = 0; e < 6; e++) { // as triangles: it is hollow
                    auto on = [&](int i) { const float c = std::cos(g * i / 6), d = std::sin(g * i / 6); return V2{l.c.x + a.x * c - a.z * d - X, l.c.z + a.x * d + a.z * c - Z}; };
                    p.add({q[0], on(e), on(e + 1)}, [&](V2 v) { return mul(w.low, 0.9f * under(v)); });
                }
            }
            strip(0.082f, 0.024f, w.line, w.line);
            const V2 d = {l.b.x - l.a.x, l.b.z - l.a.z};
            const Rgb thread = icing(w.line, w.glow, w.low, facing({-d.z / std::max(0.01f, std::hypot(d.x, d.z)), d.x / std::max(0.01f, std::hypot(d.x, d.z))})).of(0.06f);
            strip(0.024f, 0.006f, w.line, thread);
            strip(0.006f, -0.032f, thread, thread);
            strip(-0.032f, -0.065f, thread, mix(w.low, w.high, 0.25f));
        }
        props(true);
        for (const Ball& b : s_logs) if (std::fabs(b.at.x - X - 0.5f) < 0.8f && std::fabs(b.at.z - Z - 0.5f) < 0.8f) { // a log's end with its rings
            const Wall& w = s.what[b.tile / N][b.tile % N];
            const V2 q = {b.at.x - X, b.at.z - Z};
            const Rgb light = mix(w.high, {255, 222, 160}, 0.75f), dark = mix(w.high, w.low, 0.35f);
            disc(p, q, b.r + 0.03f, w.line, w.line, {}, 1);
            for (int k = 0; k < 4; k++) disc(p, q, b.r * (1 - 0.25f * k), k & 1 ? dark : light, k & 1 ? dark : light, {}, 1);
        }
    }
    // what a picture shows besides: over everything, an opening also over the foot of its wall in the next square
    for (int k = 0; k < 5; k++) {
        const int i = x + (k == 1) - (k == 2), j = z + (k == 3) - (k == 4);
        if (i < 0 || j < 0 || i >= N || j >= N || (!s.look[j][i].emblem && s.look[j][i].drawn < 0)) continue;
        const Look& there = s.look[j][i];
        if (k && !there.opens) continue;
        V2 v[4] = {};
        for (int c = 0; c < 4; c++) v[s.turn[j][i][c]] = {(float)(c & 1), (float)(c >> 1)};
        const V2 up = {v[0].x - v[2].x, v[0].z - v[2].z}; // the way up in the picture
        const Wall& w = s.what[j][i];
        const float high = std::min(3.f, 0.5f + w.rise * 0.9f);
        const float l = 0.79f + 0.30f * (0.420f * up.x * high + 0.700f + 0.579f * up.z * high) / std::sqrt(high * high + 1);
        auto light = [&](V2 q) { return s.wall[j][i] ? l * under(q) : shade(q); };
        for (V2& q : v) q = {q.x + i - x, q.z + j - z};
        const Rgb stone = s.wall[j][i] ? mix(w.high, w.glow, 0.3f) : there.mean;
        if (there.drawn >= 0) draw(p, k_drawn + there.drawn, std::end(k_drawn), there.colours.data(), {there.dark, there.light, stone}, v, light);
        if (there.opens) { // what flows out of it: from in the dark as far as its banks run straight
            const int a = i - (int)up.x, b = j - (int)up.z; // the square at its foot
            const int r = a < 0 || b < 0 || a >= N || b >= N || s.wall[b][a] ? 0 : matter(a + 0.5f, b + 0.5f);
            if (s.mats[(size_t)r].kind == 'W' && is(there.kind, NATURAL)) { // a built wall stands in it
                const V2 o = {a + 0.5f - up.x * 0.35f, b + 0.5f - up.z * 0.35f}, side = {-up.z, up.x};
                auto bank = [&](float way) { for (float d = 0; d < 0.5f; d += 1 / 64.f) if (in_liquid(r, o.x + side.x * d * way, o.z + side.z * d * way) < 0.05f) return d; return 0.5f; };
                const float left = -bank(-1), right = bank(1);
                auto at = [&](float across, float down) { return V2{o.x + side.x * across + up.x * (0.35f - down) - x, o.z + side.z * across + up.z * (0.35f - down) - z}; }; // down: from that square's middle
                auto lit = [&](V2 q) { const float c = (q.x + x - o.x) * side.x + (q.z + z - o.z) * side.z; return calm(at(c, 0.36f)); }; // as where it joins the river
                auto tone = [&](V2 q, float deep) { return mix({24, 16, 17}, mul(liquid_tone(s.mats[(size_t)r], deep, q.x + x, q.z + z), lit(q)), smooth(-0.85f, -0.4f, -((q.x + x - a - 0.5f) * up.x + (q.z + z - b - 0.5f) * up.z))); }; // lost in the dark
                auto strip = [&](float c, float d, Rgb e) { p.flat({at(c, -0.2f), at(d, -0.2f), at(d, 0.35f), at(c, 0.35f)}, e); };
                for (int way = -1; way < 2; way += 2) { // its banks, down to the foot of the wall
                    const int e = a + (int)side.x * way, f = b + (int)side.z * way;
                    const float edge = way < 0 ? left : right;
                    if (std::fabs(edge) > 0.49f || e < 0 || f < 0 || e >= N || f >= N || !s.wall[f][e]) continue;
                    const Wall& bank = s.what[f][e];
                    const float h = std::min(3.f, 0.5f + bank.rise * 0.9f), to = 0.79f + 0.30f * (0.420f * side.x * (float)way * h + 0.700f + 0.579f * side.z * (float)way * h) / std::sqrt(h * h + 1);
                    strip(way < 0 ? edge - 0.05f : edge, way < 0 ? edge : edge + 0.05f, mul(bank.line, to));
                }
                auto in = [&](V2 q) { const float c = (q.x + x - o.x) * side.x + (q.z + z - o.z) * side.z; return 0.026f + std::min(left > -0.5f ? c - left : 1.f, right < 0.5f ? right - c : 1.f); };
                std::vector<float> columns = {left, right};
                for (int h = -HD_NET / 2; h <= HD_NET / 2; h++) if (const float c = (float)h / HD_NET; c > left + 0.01f && c < right - 0.01f) columns.push_back(c);
                std::sort(columns.begin(), columns.end());
                for (int v = -13; v < 6; v++) for (size_t h = 1; h < columns.size(); h++) {
                    Poly q = {at(columns[h - 1], (float)v / HD_NET), at(columns[h], (float)v / HD_NET), at(columns[h], (v + 1.f) / HD_NET), at(columns[h - 1], (v + 1.f) / HD_NET)};
                    for (V2& e : q) e = {e.x * HD_NET, e.z * HD_NET};
                    net(p, q, [&](V2 e) { return water(s.mats[(size_t)r]) ? 0 : in(e); }, [&](V2 e) { return tone(e, in(e)); });
                }
            }
        }
        if (!k && s.deck[j][i]) deck();
        else if (!k && there.emblem) emblem(p, *there.emblem, *there.picture, stone, v, [&](V2 q) { return s.wall[j][i] ? 0.45f + 0.55f * light(q) : light(q); }); // in the shade it keeps some of its colour
    }
}

void lay_prop(const Prop& q, float reach) {
    const V2 m = q.kind == 'L' ? V2{q.at.x + std::cos(q.turn) * q.len / 2, q.at.z + std::sin(q.turn) * q.len / 2} : q.at;
    for (int z = std::max(0, (int)(m.z - reach)); z <= std::min(N - 1, (int)(m.z + reach)); z++)
        for (int x = std::max(0, (int)(m.x - reach)); x <= std::min(N - 1, (int)(m.x + reach)); x++) s_props_in[z][x].push_back((int)s_props.size());
    s_props.push_back(q);
}
bool on_ground(float x, float z, float r) { // room for something that big, clear of walls and pads
    if (x < r || z < r || x > N - r || z > N - r || from_pad({x, z}) < r) return false;
    const At a = wall_at(x, z);
    return !a.wall && !(a.f.by && a.low && -a.f.f < r + 0.08f) && !(a.t.by && !a.low && -a.t.f < r + 0.04f);
}
struct Site { V2 at; float weight, size; int of; u32 luck; }; // of: -1 none there
// Points about `step` apart, none in line with the others. of(x, z) tells what is there, room(x, z) how big it may get.
template <class F, class G, class C, class H> void pack(float step, int seed, F of, G room, C more, H put) { // more: cuts one further
    const int M = (int)(N / step);
    std::vector<Site> all((size_t)M * M);
    auto luck = [](u32 l, int k) { return (l >> (k * 7) & 127) / 127.f; };
    for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) {
        Site& a = all[(size_t)j * M + i];
        a.luck = dice(i * 3 + seed, j * 5 - seed);
        a.at = {(i + 0.25f + 0.5f * (j & 1) + 0.6f * (luck(a.luck, 0) - 0.5f)) * step, (j + 0.5f + 0.6f * (luck(a.luck, 1) - 0.5f)) * step};
        const float big = luck(a.luck, 2);
        a.size = big * big;
        a.weight = step * step * (1.0f * a.size - 0.3f);
        a.of = a.at.x < N && a.at.z < N ? of(a.at.x, a.at.z) : -1;
    }
    for (int j = 0; j < M; j++) for (int i = 0; i < M; i++) {
        const Site& a = all[(size_t)j * M + i];
        if (a.of < 0) continue;
        std::vector<std::pair<V2, float>> near;
        for (int n = std::max(0, j - 2); n <= std::min(M - 1, j + 2); n++) for (int m = std::max(0, i - 2); m <= std::min(M - 1, i + 2); m++) { const Site& b = all[(size_t)n * M + m]; if (&b != &a && b.of >= 0) near.push_back({b.at, b.weight}); }
        const float r = std::min(step * (0.74f + 0.30f * a.size), room(a.at.x, a.at.z));
        if (r < 0.06f) continue;
        for (int k = 0; k < 8; k++) { const V2 w = way(luck(a.luck, 3) + 0.785398f * k); near.push_back({{a.at.x + w.x * 2 * r, a.at.z + w.z * 2 * r}, a.weight}); } // nothing beside it: round by itself
        const Poly q = fitted(a.at, a.weight, near, step * 1.4f, 0.022f, std::min(0.08f, r * 0.4f), [&](Poly& q, float in) { more(q, in, a.at.x, a.at.z); });
        float area = 0;
        for (size_t k = 0; k < q.size(); k++) { const V2 b = q[k], c = q[(k + 1) % q.size()]; area += b.x * c.z - c.x * b.z; }
        if (area > 0.22f * step * step) put(a, q);
    }
}
void trim(Poly& q, float in, V2 at, const Off& o, float beyond) { // cuts off what goes further than that over a border
    if (!o.by || o.f + beyond > 0.6f) return;
    const float f = o.f + beyond - in;
    const V2 b = {at.x - o.n.x * f, at.z - o.n.z * f};
    cut_half(q, b, {b.x + o.n.z, b.z - o.n.x});
}
void lay_props() {
    s_props.clear();
    for (auto& row : s_props_in) for (auto& v : row) v.clear();
    auto luck = [](u32 l, int k) { return (l >> (k * 5) & 31) / 31.f; };
    auto raked = [](float x, float z) { // under the rows of a rake
        const int i = (int)x, j = (int)z;
        const char t = s.look[j][i].thing;
        if (t == 'Z' || t == 'z') return true;
        if (t != 'y') return false;
        for (int c = 0; c < 4; c++) if (s.turn[j][i][c] == 3) return std::hypot(x - i - (c & 1), z - j - (c >> 1)) < 0.94f;
        return false;
    };
    bool ivy = false, garden = false;
    for (auto& row : s.look) for (Look& l : row) { ivy |= l.thing == 'I'; garden |= l.thing == 'y'; }
    for (int r = 0; r < (int)s.mats.size(); r++) {
        const Material& c = s.mats[(size_t)r];
        if (is(c.kind, "GD")) pack(c.kind == 'D' ? 0.23f : garden ? 0.27f : 0.34f, r, [&](float x, float z) { return inside(r, x, z).f > 0.02f && on_ground(x, z, 0.03f) && !raked(x, z) ? r : -1; },
            [&](float x, float z) { return std::min(0.5f, inside(r, x, z).f + 0.12f); },
            [&](Poly& q, float in, float x, float z) {
                const At a = wall_at(x, z);
                if (a.low) trim(q, in, {x, z}, {-a.f.f, {-a.f.n.x, -a.f.n.z}, 0, a.f.by}, -0.06f); else trim(q, in, {x, z}, {-a.t.f, {-a.t.n.x, -a.t.n.z}, 0, a.t.by}, -0.02f);
            },
            [&](const Site& a, const Poly& q) {
                const Look& l = s.look[(size_t)a.at.z][(size_t)a.at.x];
                const Rgb body = is(l.kind, "GDc") ? mix(c.plain, richer(l.mean, 1.2f, 150), 0.7f) : c.plain; // grey and white gravel may be one material
                lay_prop({'o', false, q, a.at, 0, 0, 0.022f, 1, mix(body, glow_of(body), (c.kind == 'D' ? 0.05f : 0.15f) + 0.35f * luck(a.luck, 4))}, 0.5f);
            });
        if (c.kind != 'L') continue;
        if (ivy) for (int j = 0; j < 2 * N; j++) for (int i = 0; i < 2 * N; i++) {
            const V2 q = {i / 2.f + 0.25f, j / 2.f + 0.25f};
            bool any = false; // walls are painted later, over what goes below them
            for (int c = 0; c < 4; c++) { const V2 e = {q.x + (c & 1 ? 0.15f : -0.15f), q.z + (c >> 1 ? 0.15f : -0.15f)}; any |= on_ground(e.x, e.z, -0.05f) && inside(r, e.x, e.z).f > 0; }
            if (any && inside(r, q.x, q.z).f > (wall_at(q.x, q.z).wall ? -2 * REACH : 0.f)) lay_prop({'v', false, {}, q, dice(i, j) & 4 ? 1.f : -1.f, 0.5f, 0, 1, deep(c.plain, 0.86f)}, 0.35f);
        }
        auto drawn = [](float x, float z) { return s.look[std::clamp((int)z, 0, N - 1)][std::clamp((int)x, 0, N - 1)].kind == 'L'; }; // the game has leaves there
        struct Spot { V2 at; Off in; u32 luck; };
        std::vector<Spot> spots;
        const float step = ivy ? 0.42f : 0.27f;
        for (int j = 0; j * step < N; j++) for (int i = 0; i * step < N; i++) {
            const u32 l = dice(i * 7 + r, j * 3 + 11);
            const V2 q = {(i + 0.5f * (j & 1) + 0.5f * luck(l, 0)) * step, (j + 0.5f * luck(l, 1)) * step};
            if (q.x >= N || q.z >= N || !on_ground(q.x, q.z, 0.06f)) continue;
            const Off in = inside(r, q.x, q.z);
            if (in.f > (ivy ? 0.1f : 0.2f) && drawn(q.x, q.z)) spots.push_back({q, in, l});
        }
        for (const Line& b : s_lines[MATTER + r]) { // a row all along the border, which hides it
            const int n = std::max(1, (int)std::lround(b.len / (ivy ? 0.30f : 0.17f)));
            for (int k = 0; k < n; k++) {
                const float u = (k + 0.5f) / n;
                V2 q, in;
                if (b.arc) {
                    const V2 a = {b.a.x - b.c.x, b.a.z - b.c.z}, e = {b.b.x - b.c.x, b.b.z - b.c.z};
                    const float g = std::atan2(a.x * e.z - a.z * e.x, a.x * e.x + a.z * e.z) * u, w = b.in ? -1.f : 1.f;
                    const V2 v = {a.x * std::cos(g) - a.z * std::sin(g), a.x * std::sin(g) + a.z * std::cos(g)};
                    q = {b.c.x + v.x, b.c.z + v.z}; in = {w * v.x / b.r, w * v.z / b.r};
                } else { q = {b.a.x + (b.b.x - b.a.x) * u, b.a.z + (b.b.z - b.a.z) * u}; in = {-(b.b.z - b.a.z) / b.len, (b.b.x - b.a.x) / b.len}; }
                const u32 l = dice((int)std::lround(q.x * 64), (int)std::lround(q.z * 64));
                const float deep_in = (ivy ? 0.02f : 0.07f) + 0.07f * luck(l, 5);
                q = {q.x + in.x * deep_in, q.z + in.z * deep_in};
                if (q.x > 0 && q.z > 0 && q.x < N && q.z < N && inside(r, q.x, q.z).f > 0 && drawn(q.x + 0.1f * in.x, q.z + 0.1f * in.z)) spots.push_back({q, {0.01f + 0.1f * luck(l, 1), in, 0, &b, false}, l});
            }
        }
        std::stable_sort(spots.begin(), spots.end(), [](const Spot& a, const Spot& b) { return std::min(a.in.f, 0.9f) < std::min(b.in.f, 0.9f); }); // the outer ones lie below
        for (const Spot& a : spots) {
            const float len = (ivy ? 0.27f : 0.42f) + (ivy ? 0.07f : 0.18f) * luck(a.luck, 2), any = 6.2831853f * luck(a.luck, 3);
            const float turn = a.in.f < 0.6f && a.in.by ? std::atan2(-a.in.n.z, -a.in.n.x) + 1.2f * (luck(a.luck, 4) - 0.5f) : any;
            const V2 from = {a.at.x - std::cos(turn) * len * 0.5f, a.at.z - std::sin(turn) * len * 0.5f}, tip = {from.x + std::cos(turn) * len, from.z + std::sin(turn) * len};
            if (!on_ground(tip.x, tip.z, 0.01f)) continue;
            lay_prop({'L', false, {}, from, turn, len, len * (0.23f + 0.05f * luck(a.luck, 1)), 1, mix(c.plain, c.glow, 0.24f * luck(a.luck, 0))}, 0.4f);
        }
    }
    // walls of cobbles, big and small ones fitted together
    auto wall = [&](float x, float z) { const int i = (int)x, j = (int)z; const At a = wall_at(x, z); return s.wall[j][i] && a.wall && s.what[j][i].kind == 'C' && s_half[j][i][second_half(i, j, {x - i, z - j})] ? j * N + i : -1; };
    pack(0.32f, 77, wall, [](float, float) { return 0.5f; }, [](Poly& q, float in, float x, float z) { const At a = wall_at(x, z); trim(q, in, {x, z}, a.f, 0.10f); trim(q, in, {x, z}, a.t, -0.06f); }, [&](const Site& a, const Poly& q) {
        const int i = a.of % N, j = a.of / N;
        const Wall& w = s.what[j][i];
        const V2 in = {a.at.x - i, a.at.z - j};
        const Slope e = slope_of(i, j, second_half(i, j, in));
        const float gx = e.gx * w.rise, gz = e.gz * w.rise, light = 0.79f + 0.30f * (0.420f * gx + 0.700f + 0.579f * gz) / std::sqrt(gx * gx + 1 + gz * gz);
        lay_prop({'o', true, q, a.at, 0, 0, 0.022f, light * 1.08f, mix(mix(w.low, w.high, 0.55f + 0.45f * std::clamp(e.of(in), 0.f, 1.f)), w.glow, 0.25f * luck(a.luck, 4))}, 0.5f);
    });
    for (int z = 0; z < N; z++) for (int x = 0; x < N; x++) {
        const Look& l = s.look[z][x];
        if (l.thing == 'q') { // three boulders at the foot of a rock on a slant, of its colour, pushed out from it where its corner is round
            static const float AT[3][3] = {{.79f, .55f, .175f}, {.37f, .82f, .145f}, {.73f, .88f, .08f}};
            V2 v[4] = {};
            for (int c = 0; c < 4; c++) v[s.turn[z][x][c]] = {(float)(c & 1), (float)(c >> 1)};
            const Wall& w = s.what[z][x];
            for (int k = 0; k < 3; k++) for (float out = 0; out < 0.3f; out += 0.05f) {
                const u32 d = dice(x * 3 + k, z * 7 - k);
                const V2 q = {AT[k][0] + out, AT[k][1] + out};
                const V2 m = {x + v[0].x + (v[1].x - v[0].x) * q.x + (v[2].x - v[0].x) * q.z, z + v[0].z + (v[1].z - v[0].z) * q.x + (v[2].z - v[0].z) * q.z};
                if (!on_ground(m.x, m.z, AT[k][2] * 0.9f)) continue;
                lay_prop({'o', false, boulder(m, AT[k][2], 6.28f * luck(d, 3), d), m, 0, 0, 0.026f, 1, mix(w.low, w.high, 0.25f + 0.3f * luck(d, 4))}, AT[k][2] * 1.6f);
                break;
            }
        }
        if (s.wall[z][x]) continue;
        if (l.thing == '5') lay_prop({'H', false, {}, {x + 0.5f, z + 0.5f}, 0, 0, 0, 1, {}}, 2.2f);
        if (l.kind == 'f') { // three flowers, one smaller than the next
            static const V2 AT[3] = {{.29f, .28f}, {.72f, .43f}, {.37f, .74f}};
            V2 v[4] = {};
            for (int c = 0; c < 4; c++) v[s.turn[z][x][c]] = {(float)(c & 1), (float)(c >> 1)};
            const bool red = l.mean.r > l.mean.g;
            for (int k = 0; k < 3; k++) {
                const u32 d = dice(x * 3 + k, z * 7 - k);
                const V2 q = {AT[k].x + 0.08f * (luck(d, 0) - 0.5f), AT[k].z + 0.08f * (luck(d, 1) - 0.5f)};
                const V2 m = {x + v[0].x + (v[1].x - v[0].x) * q.x + (v[2].x - v[0].x) * q.z, z + v[0].z + (v[1].z - v[0].z) * q.x + (v[2].z - v[0].z) * q.z};
                const float size = 0.18f + 0.075f * ((k + dice(x, z)) % 3) / 2.f;
                if (on_ground(m.x, m.z, size)) lay_prop({'f', false, {}, m, 6.28f * luck(d, 2), size, red ? 1.f : 0.f, 1, red ? Rgb{238, 58, 26} : Rgb{92, 200, 104}, red ? Rgb{250, 206, 30} : l.heart}, size + 0.05f);
            }
        }
        // single stones where the game has some: a big one, a smaller one, small ones
        if (!is(l.kind, "GD")) continue;
        int kind = -1, in = 0;
        for (int c = 0; c < 4; c++) { const int k = s.part[z][x][c]; if (is(s.mats[(size_t)k].kind, "GD")) { kind = k; in++; } }
        if (kind < 0 || in == 4) continue;
        std::vector<Ball> lie;
        for (int k = 0; k < 16 && lie.size() < 5; k++) {
            const u32 d = dice(x * 5 + k, z * 3 - k);
            const float r = (lie.empty() ? 0.13f : lie.size() == 1 ? 0.095f : 0.06f) * (0.85f + 0.3f * luck(d, 0));
            const V2 q = {x + 0.05f + 0.9f * luck(d, 1), z + 0.05f + 0.9f * luck(d, 2)};
            const Off o = inside(kind, q.x, q.z);
            bool ok = o.f < -r - 0.05f && o.f > -0.75f && s.mats[(size_t)matter(q.x, q.z)].kind != 'W' && on_ground(q.x, q.z, r);
            for (const Ball& b : lie) ok &= std::hypot(b.at.x - q.x, b.at.z - q.z) > b.r + r + 0.06f;
            if (!ok) continue;
            lie.push_back({q, r, 0});
            lay_prop({'o', false, boulder(q, r, 6.28f * luck(d, 3), d), q, 0, 0, 0.026f, 1, mix(s.mats[(size_t)kind].plain, s.mats[(size_t)kind].glow, 0.15f + 0.4f * luck(d, 4))}, r * 1.6f);
        }
    }
}

void lay_glints() { // a few on water, straight, wherever one of eight ways leaves it clear of the shore
    for (auto& row : s_glints) for (auto& v : row) v.clear();
    auto clear = [](V2 a, V2 b, float wide) {
        for (int k = 0; k <= 6; k++) {
            const float x = a.x + (b.x - a.x) * k / 6, z = a.z + (b.z - a.z) * k / 6;
            if (x < 0.1f || z < 0.1f || x > N - 0.1f || z > N - 0.1f || from_pad({x, z}) < 0.2f) return false;
            const int r = matter(x, z);
            if (!water(s.mats[(size_t)r]) || in_liquid(r, x, z) < 0.07f + wide) return false;
        }
        return true;
    };
    auto put = [](const Glint& g) {
        const float w = g.wide + 0.02f;
        for (int j = (int)(std::min(g.a.z, g.b.z) - w); j <= std::min(N - 1, (int)(std::max(g.a.z, g.b.z) + w)); j++)
            for (int i = (int)(std::min(g.a.x, g.b.x) - w); i <= std::min(N - 1, (int)(std::max(g.a.x, g.b.x) + w)); i++) s_glints[j][i].push_back(g);
    };
    const float step = 0.85f;
    for (int j = 0; j * step < N; j++) for (int i = 0; i * step < N; i++) {
        const u32 l = dice(i + 211, j + 97);
        auto luck = [&](int k) { return (l >> (k * 4) & 15) / 15.f; };
        const V2 a = {(i + 0.15f + 0.7f * luck(0)) * step, (j + 0.15f + 0.7f * luck(1)) * step};
        const int x = std::min(N - 1, (int)a.x), z = std::min(N - 1, (int)a.z);
        if (s.wall[z][x] || !water(s.mats[(size_t)matter(a.x, a.z)])) continue;
        const float len = 0.40f + 0.45f * luck(2), wide = 0.042f + 0.04f * luck(3), phase = luck(4) + luck(5) / 16;
        for (int k = 0; k < 8; k++) {
            const float turn = 0.785398f * (float)((l >> 24) + (u32)k * 3) + 0.24f * (luck(3) - 0.5f), small = k < 4 ? 1.f : 0.7f;
            const V2 b = {a.x + len * small * std::cos(turn), a.z + len * small * std::sin(turn)};
            if (!clear(a, b, wide)) continue;
            const bool bent = (l >> 28) % 3 == 0;
            put({a, b, len * small, wide, bent ? 0.94f : 0.6f, phase, matter(a.x, a.z)});
            if (bent) { // two of them meet
                const float back = turn + 3.14159f - 0.95f;
                const V2 c = {b.x + 0.7f * len * small * std::cos(back), b.z + 0.7f * len * small * std::sin(back)};
                if (clear(b, c, wide)) put({b, c, 0.7f * len * small, wide * 0.9f, 0.06f, phase + 0.18f, matter(a.x, a.z)});
            }
            break;
        }
    }
}

void lay_things() {
    s_stars.clear();
    lay_glints();
    lay_props();
    s_logs.clear();
    for (int z = 2; z < N - 2; z++) for (int x = 2; x < N - 2; x++) {
        if (dice(x, z) % 100 >= 7 || s.look[z][x].kind != 'P' || s.mats[(size_t)s.part[z][x][0]].kind != 'P' || s.mats[(size_t)s.part[z][x][0]].candy == WATER) continue;
        const float a = x + 0.5f, b = z + 0.5f;
        bool free = off(PATCH, a, b).f < -0.7f && !off(FOOT, a, b).by && !off(TOP, a, b).by && from_pad({a, b}) > 1;
        for (int r = 1; r < (int)s.mats.size(); r++) free &= std::fabs(off(MATTER + r, a, b).f) > 0.7f;
        for (const V2& t : s_stars) free &= std::hypot(t.x - a, t.z - b) > 3.5f;
        if (free) s_stars.push_back({a, b});
    }
    for (const Line& l : s_lines[TOP]) {
        if (s.what[l.tile / N][l.tile % N].kind != 'Y') continue;
        const float inside = -0.12f, r = 0.215f;
        const int n = std::max(1, (int)std::lround(l.len * 2));
        for (int i = 0; i < n; i++) {
            const float u = (i + 0.5f) / n;
            V2 q, in;
            if (l.arc) {
                const float a0 = std::atan2(l.a.z - l.c.z, l.a.x - l.c.x);
                float turn = std::atan2(l.b.z - l.c.z, l.b.x - l.c.x) - a0;
                turn -= 6.2831853f * std::round(turn / 6.2831853f);
                const float a = a0 + turn * u, k = l.in ? -1.f : 1.f;
                q = {l.c.x + l.r * std::cos(a), l.c.z + l.r * std::sin(a)};
                in = {k * std::cos(a), k * std::sin(a)};
            } else { q = {l.a.x + (l.b.x - l.a.x) * u, l.a.z + (l.b.z - l.a.z) * u}; in = {-(l.b.z - l.a.z) / l.len, (l.b.x - l.a.x) / l.len}; }
            const V2 at = {q.x + in.x * inside, q.z + in.z * inside};
            bool free = true;
            for (const Ball& b : s_logs) free &= std::hypot(b.at.x - at.x, b.at.z - at.z) > 0.36f;
            if (free) s_logs.push_back({at, r, l.tile});
        }
    }
}

std::vector<std::array<HdPiece, 4>> s_pieces;

struct Shown { int px, py; u16 clut; u8 turn[4]; }; // the picture a square has: where it lies in video memory, its palette, and which corner is where
Shown shown_at(u32 tiles, int i) {
    static const u32 AT[4] = {8, 12, 0, 4}; // where each corner's place in the picture is
    const u32 t = tiles + (u32)i * 16;
    const u16 page = mem_read16(t + 6);
    Shown o{0, 0, mem_read16(t + 2), {}};
    int u0 = 255, v0 = 255;
    for (int c = 0; c < 4; c++) {
        const u16 uv = mem_read16(t + AT[c]);
        u0 = std::min(u0, uv & 255); v0 = std::min(v0, uv >> 8);
        o.turn[c] = (u8)(((uv & 63) > 31) + 2 * ((uv >> 8 & 63) > 31));
    }
    o.px = (page & 15) * 64 + (u0 >> 6) * 16; o.py = (page >> 4 & 1) * 256 + (v0 & 192);
    return o;
}

// A row of corner pictures along a straight bank (Four Fords and the 48th map have them) is that bank, not saw teeth.
void straighten(int x, int z) {
    Look& l = s.look[z][x];
    if (l.shape != 'a') return;
    const float h[4] = {s.h[z][x], s.h[z][x + 1], s.h[z + 1][x], s.h[z + 1][x + 1]};
    int up = 0;
    for (int side : {3, 12, 5, 10}) { // the two corners that are clearly above the others
        float top = 1e9f, foot = -1e9f;
        for (int c = 0; c < 4; c++) if (side >> c & 1) top = std::min(top, h[c]); else foot = std::max(foot, h[c]);
        if (top - foot > std::max(0.2f, (l.kind == 'M' ? 0.3f : 0.5f) * rise_of(x, z))) up = side;
    }
    if (!up) return;
    const int along = up == 3 || up == 12 ? 1 : 2;
    for (int k = 0; k < 4; k++) // but where its bank goes on over level ground, as a corner, it stays one too
        if (const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3); i >= 0 && j >= 0 && i < N && j < N && s.look[j][i].kind == l.kind && s.look[j][i].shape == 'c' && rise_of(i, j) < 0.05f) return;
    for (int c = 0; c < 4; c++) s.turn[z][x][c] = (u8)((up >> c & 1 ? 0 : 2) + (c & along ? 1 : 0));
    l.shape = '=';
    l.plain[1] = l.plain[0];
    l.corner[1] = l.corner[0];
}

// Water that climbs between two banks up to a corner (the same two maps have it) is a bank that goes in there.
void bank_up(int x, int z) {
    if (s.look[z][x].kind != 'W' || rise_of(x, z) < 0.2f) return;
    float low = 1e9f;
    int foot = 0, high = 0;
    for (int c = 0; c < 4; c++) if (const float h = s.h[z + (c >> 1)][x + (c & 1)]; h < low) { low = h; foot = c; }
    for (int c = 0; c < 4; c++) high += s.h[z + (c >> 1)][x + (c & 1)] > low + 0.2f;
    if (high != 3) return;
    for (int k = 0; k < 4; k++) {
        const int i = x + (k == 0) - (k == 1), j = z + (k == 2) - (k == 3);
        if (i < 0 || j < 0 || i >= N || j >= N || s.look[j][i].kind != 'M' || !is(s.look[j][i].shape, "a=")) continue;
        const Rgb water = s.look[z][x].corner[3];
        Look& l = s.look[z][x] = s.look[j][i];
        l.shape = 'c';
        for (int c = 0; c < 4; c++) { l.plain[c] = true; l.corner[c] = c < 3 ? s.look[j][i].corner[0] : water; s.turn[z][x][c] = (u8)(c ^ foot ^ 3); }
        return;
    }
}

// A button that has been stepped on, a lamp that lights: the game has given a square another picture or palette.
void look_again(u32 tiles, int i) {
    Look& l = s.look[i / N][i % N];
    if (s_neon || is(l.kind, "WA?")) return;
    const Shown o = shown_at(tiles, i);
    const Look& now = read_look(o.px, o.py, o.clut);
    const bool same = l.emblem && now.emblem && l.emblem->what == now.emblem->what; // another picture of the same lamp
    if (!same && (now.kind != l.kind || (!l.emblem && l.drawn < 0 && l.wide <= 0))) return; // what an explosion leaves
    const char kind = l.kind;
    l = now;
    l.kind = kind;
    std::memcpy(s.turn[i / N][i % N], o.turn, 4);
    straighten(i % N, i / N);
    for (HdPiece& q : s_pieces[(size_t)i]) q.stale = true;
}

void read_map(u32 tiles, u32 vertices) {
    for (int i = 0; i < C * C; i++) s.h[i / C][i % C] = -(s16)mem_read16(vertices + (u32)i * 8) / 512.f;
    std::map<std::pair<u32, u32>, Look> looks;
    s_pads.clear();
    for (int i = 0; i < N * N; i++) {
        const Shown o = shown_at(tiles, i);
        std::memcpy(s.turn[i / N][i % N], o.turn, 4);
        auto [it, fresh] = looks.try_emplace({(u32)o.py << 16 | (u32)o.px, o.clut});
        if (fresh) it->second = read_look(o.px, o.py, o.clut);
        s.look[i / N][i % N] = it->second;
        if (it->second.kind == 'A') s_pads.push_back(i);
    }
    for (int i = 0; i < N * N; i++) straighten(i % N, i / N);
    for (int i = 0; i < N * N; i++) bank_up(i % N, i / N);
}

void build(u32 tiles, u32 vertices) {
    const auto t0 = std::chrono::steady_clock::now();
    read_map(tiles, vertices);
    s_neon = hd_neon_read(tiles, vertices, N);
    hd_trees_anew();
    if (!s_neon) {
        lay_walls();
        lay_decks();
        lay_materials();
        lay_light();
        lay_patches();
        lay_borders();
        lay_things();
    }
    s_pieces.assign((size_t)N * N, {});
    std::atomic<int> next{0};
    auto work = [&] {
        for (int i; (i = next++) < N * N;) {
            const bool other = mem_read16(tiles + (u32)i * 16 + 10) & 2;
            for (int k = 0; k < 2; k++) { const int out = other ? (k ? 0 : 3) : (k ? 1 : 2); hd_land_paint(i, out); }
        }
    };
    std::vector<std::thread> team;
    for (u32 k = 1; k < std::clamp(std::thread::hardware_concurrency(), 1u, 16u); k++) team.emplace_back(work);
    work();
    for (std::thread& t : team) t.join();
    for (auto& square : s_pieces) for (HdPiece& q : square) { q.pts.shrink_to_fit(); q.shapes.shrink_to_fit(); }
    size_t points = 0, corners = 0;
    for (const auto& square : s_pieces) for (const HdPiece& q : square) { points += q.pts.size(); for (const HdShape& f : q.shapes) corners += (size_t)std::max(f.n - 2, 0) * 3; }
    if (g_hd_land_made) g_hd_land_made(points, corners);
    int unknown = 0;
    for (int i = 0; i < N * N; i++) unknown += s.look[i / N][i % N].kind == '?';
    plog("hd: ground of this map worked out: %d materials, %d + %d wall borders, %d squares with an unknown picture, %.0f ms\n", (int)s.mats.size(), (int)s_lines[FOOT].size(), (int)s_lines[TOP].size(), unknown,
         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
}

// what hd_land_ready() knew of the map last time
std::vector<s16> s_old;
std::vector<u32> s_shown, s_last;
std::vector<u64> s_pictures; // with the place in the page
int s_clock = -1; // the first square of a liquid the game gives its next picture: others go at another pace
// The loaded map's side (hd_on() lets only square maps through): another one than last time is another map
void size_now() {
    const int n = std::min((int)MAP_W, MAXN);
    if (n == N) return;
    N = n; C = N + 1;
    s_on = false;
    for (auto& row : s.look) for (Look& l : row) l = Look{}; // nothing of a larger map stays beyond this one's side
    std::memset(s.h, 0, sizeof s.h);
    s_old.clear(); s_shown.clear(); s_last.clear(); s_pictures.clear();
    s_clock = -1;
}
} // namespace

int hd_pad_part(u32 page, int u0, int v0, bool& lit) {
    const int px = (int)(page & 15) * 64 + (u0 & 192) / 4, py = (int)(page >> 4 & 1) * 256 + (v0 & 192);
    const u16* vr = gpu_vram();
    u64 h = 0xCBF29CE484222325ull;
    for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) h = (h ^ (vr[((py + v) & 511) * 1024 + ((px + u / 4) & 1023)] >> ((u & 3) * 4) & 15)) * 0x100000001B3ull;
    const PadCell* c = pad_cell(h);
    if (c) lit = c->lit;
    return c ? c->part : -1;
}
void (*g_hd_land_made)(size_t points, size_t corners);
bool hd_land_ready(u32 tiles, u32 vertices) {
    size_now();
    std::vector<s16>& old = s_old;
    std::vector<u32>& shown = s_shown, & last = s_last;
    std::vector<u64>& pictures = s_pictures;
    int& clock = s_clock;
    std::vector<s16> h((size_t)C * C);
    std::vector<u32> now((size_t)N * N);
    int moved = 0, changed = 0;
    for (int i = 0; i < C * C; i++) { h[(size_t)i] = (s16)mem_read16(vertices + (u32)i * 8); moved += old.empty() || h[(size_t)i] != old[(size_t)i]; }
    for (int i = 0; i < N * N; i++) { now[(size_t)i] = mem_read16(tiles + (u32)i * 16 + 2) | (u32)mem_read16(tiles + (u32)i * 16 + 6) << 16; changed += shown.empty() || now[(size_t)i] != shown[(size_t)i]; }
    auto picture = [&](int i) { return (u64)now[(size_t)i] << 32 | (u32)mem_read16(tiles + (u32)i * 16) << 16 | mem_read16(tiles + (u32)i * 16 + 12); };
    for (int i = 0; s_on && clock < 0 && i < N * N; i++) if (s.look[i / N][i % N].kind == 'W' && now[(size_t)i] != last[(size_t)i]) clock = i;
    hd_net_step(s_on && clock >= 0 && now[(size_t)clock] != last[(size_t)clock]);
    last = now;
    // explosions change some heights and pictures, water and pads change theirs all the time: a map is another one when most is
    if (s_on && moved < C * C / 5 && changed < N * N / 2) {
        for (int i = 0; i < N * N; i++) if (const u64 q = picture(i); q != pictures[(size_t)i]) { pictures[(size_t)i] = q; look_again(tiles, i); }
        hd_ground_burns(vertices, false);
        return true;
    }
    old = h; shown = now;
    pictures.resize((size_t)N * N);
    for (int i = 0; i < N * N; i++) pictures[(size_t)i] = picture(i);
    clock = -1;
    bool any = false;
    for (int i = 1; i < N * N; i++) any |= now[(size_t)i] != now[0];
    s_on = any; // not yet filled in
    if (any) { build(tiles, vertices); hd_ground_burns(vertices, true); }
    return any;
}
// Which of the game's worlds the map is of: every world has plain grounds of its own, and their colours are read from the
// palettes the map has loaded. The one most of the ground shows; none when that is less than a twentieth of it.
int hd_land_world(u32 tiles) {
    size_now();
    static const struct { int world; Rgb game; } OWN[] = {
        {HD_GREEN, {0, 168, 0}}, {HD_GREEN, {96, 216, 24}}, {HD_GREEN, {184, 232, 24}},                                // the park
        {HD_GREEN, {48, 216, 88}}, {HD_GREEN, {48, 184, 88}}, {HD_GREEN, {248, 224, 0}},                               // the farm
        {HD_WOODS, {120, 192, 24}}, {HD_WOODS, {120, 248, 0}}, {HD_WOODS, {48, 160, 0}},
        {HD_SNOW, {248, 248, 248}}, {HD_SNOW, {184, 248, 248}}, {HD_SNOW, {168, 208, 248}},
        {HD_DESERT, {248, 208, 16}}, {HD_DESERT, {168, 200, 40}}, {HD_DESERT, {120, 160, 40}},
        {HD_JUNGLE, {96, 184, 0}}, {HD_JUNGLE, {48, 168, 32}},
        {HD_TEMPLE, {96, 152, 40}}, {HD_TEMPLE, {120, 168, 24}},
        {HD_SPACE, {192, 168, 104}}, {HD_SPACE, {224, 192, 120}},
    };
    // the two virtual maps, squares of coloured light, are told by their blue: a world with no backdrop of ours
    auto virtual_ = [](u16 clut) {
        const u16* pal = gpu_vram() + (clut >> 6 & 511) * 1024 + (clut & 63) * 16;
        int n = 0;
        for (int i = 0; i < 16; i++) for (const u16 c : {0x2C40, 0x3481, 0x40E4, 0x4D68}) n += (pal[i] & 0x7FFF) == c;
        return n >= 3;
    };
    std::map<u64, std::array<u8, HD_WORLDS + 1>> pictures; // how many corners of each picture are of each world
    int votes[HD_WORLDS + 1] = {};
    for (int i = 0; i < N * N; i++) {
        const u32 t = tiles + (u32)i * 16;
        const u16 clut = mem_read16(t + 2), page = mem_read16(t + 6);
        int u0 = 255, v0 = 255;
        for (u32 c = 0; c < 4; c++) { const u16 uv = mem_read16(t + c * 4); u0 = std::min(u0, uv & 255); v0 = std::min(v0, uv >> 8); }
        const int px = (page & 15) * 64 + (u0 >> 6) * 16, py = (page >> 4 & 1) * 256 + (v0 & 192);
        auto [it, fresh] = pictures.try_emplace((u64)clut << 32 | (u32)py << 16 | (u32)px);
        if (fresh && virtual_(clut)) it->second[HD_VIRTUAL] = 4;
        else if (fresh) {
            const Look l = read_look(px, py, clut);
            for (int c = 0; c < 4; c++) for (const auto& o : OWN) if (l.plain[c] && apart(l.corner[c], o.game) < 12) it->second[(size_t)o.world]++;
        }
        for (int w = 0; w <= HD_WORLDS; w++) votes[w] += it->second[(size_t)w];
    }
    const int best = (int)(std::max_element(votes, votes + HD_WORLDS + 1) - votes);
    plog("hd backdrop: ground by world: green %d woods %d snow %d desert %d jungle %d temple %d space %d virtual %d of %d\n", votes[0], votes[1], votes[2], votes[3], votes[4], votes[5], votes[6], votes[7], N * N * 4);
    return votes[best] * 20 >= N * N * 4 ? best : -1;
}

bool hd_land_virtual() { return s_on && s_neon; }
bool hd_land_has(int tile) { return tile >= 0 && tile < N * N && s.look[tile / N][tile % N].kind != 'A' && !(s_neon && hd_neon_pad(tile % N, tile / N)); }
HdPiece* hd_land_piece(int tile, int out) { return s_on && (size_t)tile < s_pieces.size() ? &s_pieces[(size_t)tile][(size_t)out] : nullptr; }
void hd_land_paint(int tile, int out) {
    HdPiece& piece = s_pieces[(size_t)tile][(size_t)out];
    paint(tile % N, tile / N, out, piece);
    if (!s_neon) hd_env_tone(piece); // the virtual maps keep the game's colours
}
void hd_land_forget(int x, int z) { for (int j = std::max(0, z - 2); j <= std::min(N - 1, z + 2); j++) for (int i = std::max(0, x - 2); i <= std::min(N - 1, x + 2); i++) if (!s_pieces.empty()) for (HdPiece& q : s_pieces[(size_t)j * N + (size_t)i]) q.stale = true; }
