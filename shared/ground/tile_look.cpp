// tile_look.cpp - see tile_look.h
#include "tile_look.h"
#include "known_tiles.h"
#include "pad_look.h"
#include <cstring>
#include <iterator>

namespace ground {
namespace {

using Palette = std::array<Rgb, 16>;

const TileKind KINDS[] = {
#include "tile_kinds.inc"
};
// what lies on it: P newspapers, M m mud, F prints, O o holes, U leaves on a pool, W splinters, S s stones, B b bones; Z z y a raked
// garden: two sets of arcs, straight rows, one set of arcs; I ivy, J with berries; 1-5 the temple's sun, 5 its face
const TileKind THINGS[] = {
#include "tile_things.inc"
};
// how rock and earth lie in their pictures: = a side with its top at the picture's; a, b a corner that stands out, high at the
// picture's corner 0 or 1; c, d one that goes in, low at its corner 3 or 2
const TileKind ROCKS[] = {
#include "tile_rocks.inc"
};
const Emblem EMBLEMS[] = {
#include "tile_emblems.inc"
};

constexpr uint64_t FNV_START = 0xCBF29CE484222325ull, FNV_TIMES = 0x100000001B3ull;

template <size_t K> char kind_of(const TileKind (&kinds)[K], uint64_t hash, char none) {
    const TileKind* e = std::end(kinds);
    const TileKind* p = std::lower_bound(kinds, e, hash, [](const TileKind& c, uint64_t h) { return c.hash < h; });
    return p != e && p->hash == hash ? p->kind : none;
}
bool is(char k, const char* of) { return k && std::strchr(of, k); }

// A plate or a lamp: how far its middle reaches, and its colours from the edge inwards
void read_plate(const TileDots& t, const Palette& pal, TileLook& l) {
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

// The lines painted on a road or a pitch, as exact shapes: rows and columns that are line from side to side, then every
// piece left over as a straight line or as an arc of a circle, whichever fits it.
std::vector<Mark> read_marks(const TileDots& t, const Palette& pal) {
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

// The strongest colour in the middle of the picture's first flower
Rgb heart_of(const TileDots& t, const Palette& pal) {
    Rgb heart = {};
    float most = -1;
    for (int v = 15; v < 22; v++) for (int u = 15; u < 22; u++) {
        const Rgb& c = pal[t[v][u]];
        const float d = std::max(c.r, c.b) - std::min({c.r, c.g, c.b}) - (c.g > std::max(c.r, c.b) ? 200.f : 0.f);
        if (d > most) { most = d; heart = c; }
    }
    return heart;
}

// The colour there is most of at each corner of the picture, and whether nearly all is that
void read_corners(const TileDots& t, const Palette& pal, TileLook& l) {
    for (int c = 0; c < 4; c++) {
        int n[16] = {}, best = 0, near = 0;
        for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) n[t[c & 2 ? 63 - v : v][c & 1 ? 63 - u : u]]++;
        for (int i = 1; i < 16; i++) if (n[i] > n[best]) best = i;
        for (int i = 0; i < 16; i++) if (apart(pal[i], pal[best]) < 40) near += n[i];
        l.plain[c] = near >= 50;
        l.corner[c] = pal[best];
    }
}

// The colours of the shapes that the picture is drawn from: their own, or the picture's at a place that the shape names
void read_shapes(const TileDots& t, const Palette& pal, TileLook& l) {
    constexpr uint32_t FROM_PICTURE = 1u << 24;
    for (size_t i = 0; i < l.colours.size(); i++) {
        const uint32_t colour = TILE_SHAPES[(size_t)l.drawn + i].colour;
        const auto part = [&](int bits) { return colour >> bits & 255; };
        l.colours[i] = colour >= FROM_PICTURE ? richer(pal[t[part(0) & 63][part(8) & 63]], 1.1f, 0) : Rgb{(float)part(16), (float)part(8), (float)part(0)};
    }
}

// The dark and the light half of the wood in it: what is neither of the grounds beside it, and warm
void read_wood(const TileDots& t, const Palette& pal, TileLook& l) {
    std::vector<int> all;
    const auto of_ground = [&](int i, int c) { return l.plain[c] && apart(pal[i], l.corner[c]) < 60; };
    for (auto& row : t) for (uint8_t i : row) if (!of_ground(i, 0) && !of_ground(i, 2) && pal[i].b < pal[i].r) all.push_back(i);
    std::sort(all.begin(), all.end(), [&](int a, int b) { return pal[a].r + pal[a].g + pal[a].b < pal[b].r + pal[b].g + pal[b].b; });
    const size_t half = all.size() / 2;
    for (size_t i = 0; i < all.size(); i++) {
        Rgb& to = i < half ? l.dark : l.light;
        const Rgb& c = pal[all[i]];
        const float k = 1.f / std::max<size_t>(1, i < half ? half : all.size() - half);
        to.r += c.r * k; to.g += c.g * k; to.b += c.b * k;
    }
}

// The mean of what is not the ground at its corners, or of all of it where that is next to nothing. -> how many dots it is of
int read_mean(const TileDots& t, const Palette& pal, TileLook& l) {
    const auto hole = [&](const Rgb& c) { return l.opens && c.r + c.g + c.b < 116; };
    double r = 0, g = 0, b = 0;
    int count = 0;
    for (int pass = 0; pass < 2 && count < 64; pass++) {
        r = g = b = 0; count = 0;
        for (auto& row : t) for (uint8_t i : row) {
            bool ground = false;
            for (int c = 0; c < 4; c++) ground |= l.plain[c] && apart(pal[i], l.corner[c]) < 40;
            if (l.emblem && l.emblem->what == E_SKULL && std::max(pal[i].r, pal[i].g) > pal[i].b + 40) continue; // the stone, not its gold
            if (!pass && (hole(pal[i]) || (ground && !is(l.kind, "Qm")))) continue; // paving: with its border
            r += pal[i].r; g += pal[i].g; b += pal[i].b; count++;
        }
    }
    l.mean = {(float)(r / count), (float)(g / count), (float)(b / count)};
    return count;
}

// The rock alone, below the fringe over it; its hue from its lighter half, as all rock is brown in the cracks
Rgb mean_of_rock(const TileDots& t, const Palette& pal, char shape) {
    std::vector<int> all;
    for (int v = 0; v < 64; v++) for (int u = 0; u < 64; u++) {
        const int i = is(shape, "bd") ? 63 - u : u, down = shape == '=' ? v : is(shape, "ab") ? i + v : i + v - 63;
        if (down > 26 && down < 62) all.push_back(t[v][u]);
    }
    auto sum = [&](int i) { return pal[i].r + pal[i].g + pal[i].b; };
    std::sort(all.begin(), all.end(), [&](int a, int b) { return sum(a) < sum(b); });
    Rgb whole = {}, light = {};
    for (size_t i = 0; i < all.size(); i++) {
        const Rgb& c = pal[all[i]];
        whole = {whole.r + c.r, whole.g + c.g, whole.b + c.b};
        if (i >= all.size() / 2) light = {light.r + c.r, light.g + c.g, light.b + c.b};
    }
    const float dark = std::max({whole.r, whole.g, whole.b}), bright = 2 * std::max({light.r, light.g, light.b, 0.5f});
    return mul(light, (dark + bright) / bright / (float)all.size());
}

// Rock with a fringe of another colour over it: when enough of it is pink, it is that
void find_pink_rock(const TileDots& t, const Palette& pal, int count, TileLook& l) {
    Rgb pink = {};
    int n = 0;
    for (auto& row : t) for (uint8_t i : row) if (const Rgb& c = pal[i]; c.r > c.g + 30 && c.b > c.g * 0.8f && c.b > 40) { pink.r += c.r; pink.g += c.g; pink.b += c.b; n++; }
    if (n * 5 > count && pink.b > pink.g * 0.98f && pink.r > pink.g * 1.7f && l.mean.b < l.mean.g * 0.9f) l.mean = mul(pink, 1.f / n);
}

// Metal: the grey of its lighter parts, and the band apart from it
void read_metal(const TileDots& t, const Palette& pal, TileLook& l) {
    Rgb grey = {}, band = {};
    int n = 0, k = 0;
    for (auto& row : t) for (uint8_t i : row) {
        const Rgb& c = pal[i];
        const float high = std::max({c.r, c.g, c.b}), low = std::min({c.r, c.g, c.b});
        if (high - low < 0.3f * high) { if (high > 110 && high < 240) { grey.r += c.r; grey.g += c.g; grey.b += c.b; n++; } }
        else if (high > 150 && high - low > 0.75f * high) { band.r += c.r; band.g += c.g; band.b += c.b; k++; }
    }
    if (n > 300) l.mean = mul(grey, 1.f / n);
    l.banded = n > 300 && k > 250;
    if (l.banded) l.band = mul(band, 1.f / k);
}

bool runs_across(const TileDots& t, const Palette& pal) {
    double across = 0, down = 0;                       // how much it changes from dot to dot
    for (int v = 0; v < 63; v++) for (int u = 0; u < 63; u++) { across += apart(pal[t[v][u]], pal[t[v][u + 1]]); down += apart(pal[t[v][u]], pal[t[v + 1][u]]); }
    return across < down;
}

} // namespace

const TileShape TILE_SHAPES[] = {
#include "tile_shapes.inc"
};
const TileShape* const TILE_SHAPES_END = std::end(TILE_SHAPES);

bool painted(Rgb c) { return std::min({c.r, c.g, c.b}) > 225 || std::max({c.r, c.g, c.b}) < 50; }

uint64_t hash_of(const TileDots& dots) {
    uint64_t hash = FNV_START;
    for (const auto& row : dots)
        for (const uint8_t dot : row) hash = (hash ^ dot) * FNV_TIMES;
    return hash;
}

Palette palette_of(const Tile& tile) {
    Palette rgb;
    for (size_t i = 0; i < rgb.size(); i++) {
        const uint16_t c = tile.colours[i];
        rgb[i] = {(c & 31) * 8.f, (c >> 5 & 31) * 8.f, (c >> 10 & 31) * 8.f};
    }
    return rgb;
}

uint64_t hash_of(const std::array<uint16_t, 16>& colours) {
    uint64_t hash = FNV_START;
    constexpr uint16_t COLOUR = 0x7FFF;        // the highest bit says how it is mixed with what is behind it
    for (const uint16_t c : colours) hash = (hash ^ (c & COLOUR)) * FNV_TIMES;
    return hash;
}

std::vector<Rgb*> colours_of_drawing(TileLook& look) {
    std::vector<Rgb*> all;
    if (look.kind == 'f') all.push_back(&look.heart);
    if (look.drawn >= 0) {
        all = {&look.dark, &look.light};
        for (Rgb& c : look.colours) all.push_back(&c);
    }
    if (look.wide > 0) {
        all.push_back(&look.rim);
        for (Rgb& c : look.ring) all.push_back(&c);
    }
    if (look.banded) all.push_back(&look.band);
    if (look.emblem) for (Rgb* c : colours_used(*look.emblem, look.emblem_colours)) all.push_back(c);
    return all;
}

TileLook recognised(uint64_t picture, uint64_t colours) {
    TileLook l;
    l.hash = picture;
    l.palette = colours;
    l.kind = is_pad(picture) ? 'A' : kind_of(KINDS, picture, '?');
    l.thing = kind_of(THINGS, picture, ' ');
    l.shape = kind_of(ROCKS, picture, ' ');
    if (is(l.thing, "12345")) l.kind = 'd';
    for (const Emblem& e : EMBLEMS) if (e.hash == picture) l.emblem = &e;
    if (l.emblem && l.kind == '?') l.kind = l.emblem->kind;

    const TileShape* const drawn = std::find_if(TILE_SHAPES, TILE_SHAPES_END, [&](const TileShape& s) { return s.hash == picture; });
    if (drawn == TILE_SHAPES_END) return l;
    l.drawn = (int)(drawn - TILE_SHAPES);
    for (const TileShape* q = drawn; q != TILE_SHAPES_END && q->hash == picture; q++) {
        l.opens |= q->what == 'h';
        l.colours.push_back({});
    }
    return l;
}

TileLook look_of(const Tile& tile) {
    const KnownTile* const known = known_tile(hash_of(tile.dots), hash_of(tile.colours));
    return known ? look_of(*known) : measured_look_of(tile);
}

TileLook measured_look_of(const Tile& tile) {
    const TileDots& t = tile.dots;
    const Palette pal = palette_of(tile);
    TileLook l = recognised(hash_of(t), hash_of(tile.colours));
    if (l.emblem) l.emblem_colours = emblem_colours(*l.emblem, tile);

    if (l.kind == 'f') l.heart = heart_of(t, pal);
    read_corners(t, pal, l);
    if (l.drawn >= 0) {
        read_shapes(t, pal, l);
        read_wood(t, pal, l);
    }
    if (l.opens) for (int c = 0; c < 4; c++) l.plain[c] &= l.corner[c].r + l.corner[c].g + l.corner[c].b >= 116; // the mouth is no ground
    if (is(l.kind, "lr")) {
        for (int c = 0; c < 4; c++) l.plain[c] &= !painted(l.corner[c]);
        l.marks = read_marks(t, pal);
    }
    if (l.kind == 'm') read_plate(t, pal, l);

    const int count = read_mean(t, pal, l);
    l.whole = l.mean;
    if (l.shape != ' ') l.mean = mean_of_rock(t, pal, l.shape);
    if (is(l.kind, "RT")) find_pink_rock(t, pal, count, l);
    if (l.kind == 'X') l.mean = pal[t[3][3]];          // a house: its plaster
    if (l.kind == 'N') read_metal(t, pal, l);
    l.along = runs_across(t, pal);
    if (l.kind == '?' && l.plain[0] && l.plain[1] && l.plain[2] && l.plain[3] && count < 64) l.kind = 'P';
    return l;
}

} // namespace ground
