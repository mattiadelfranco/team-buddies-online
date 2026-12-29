// hd_text.cpp - the game's letters drawn in the port's font (Lilita One; hardware renderer), a letter the font lacks
// from a smooth high-resolution reconstruction of the game's.
//
// The game writes with three fonts, 8, 12 and 16 texels high: 4bpp sprites anti-aliased against black through
// a palette (white letter, grey edge texels). Upscaled, they show blocks (nearest), blur (bilinear) or
// jagged stairs (xBR, which expects hard-edged pixel art). Each letter sprite is recognised by a hash of its
// palette indices (glyph_hashes.inc, written by tools/glyph_hashes.py), so where the
// font sits in VRAM and which palette draws it don't matter. The renderer then draws the sprite from a
// reconstruction at HD_TEXT_K times the resolution, made on the GPU when the letter is first drawn (ps_glyph in
// gpu.hlsl): the palette's brightness gives every texel's coverage, Catmull-Rom interpolation turns it into
// a smooth field, half coverage is the letter's edge and the field's foot just outside it a dark rim of even
// width. Same shapes and colours as the original, with hard, smooth edges at any internal resolution.
// Gradient letters (font E, the park map's titles): an outline drawn like the others around a fill whose colour
// runs through palette entries 1..7 with the row; the fill gets its own edge and a smooth position field.
#include "game/console/psx.h"
#include "game/data/disc_texts.h"
#include "game_text.h"
#include "vector_art.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <unordered_map>

struct KnownGlyph { u64 hash; u8 w, h, style, code, font; }; // style: see HdGlyph; + 4 = a gradient font (entries 1..7 the fill);
                                                       // code: the character (0: not known); font: 0-6 A B C D E H I
static const KnownGlyph k_glyphs[] = {
#include "glyph_hashes.inc"
};

static void mix(u64& x, u32 b) { x = (x ^ b) * 1099511628211ull; }

// letters seen so far, with the palette they were first drawn with (a letter in a different palette is a
// letter of its own); ids index s_glyphs
static std::deque<HdGlyph> s_glyphs; // a deque: gpu.cpp's line of letters keeps their addresses while new ones come
static std::unordered_map<u64, int> s_by_key;
static const size_t MAX_GLYPHS = 4096; // a few hundred in practice; beyond this the game's sprites are kept

// cache: same sprite rectangle and no VRAM change since -> same answer
struct Key {
    u16 texpage, clut;
    u8 u0, v0, w, h;
    bool operator==(const Key& o) const { return memcmp(this, &o, sizeof *this) == 0; }
};
struct KeyHash { size_t operator()(const Key& k) const { u64 v; memcpy(&v, &k, 8); return std::hash<u64>()(v); } };
static std::unordered_map<Key, int, KeyHash> s_cache;
static u32 s_vram_gen = 0, s_cache_gen = ~0u;

void hd_text_vram_changed() { s_vram_gen++; }

const HdGlyph* hd_text_glyph(int id) { return id >= 0 && id < (int)s_glyphs.size() ? &s_glyphs[id] : nullptr; }

static int lum(u16 c) { return (c & 31) + ((c >> 5) & 31) + ((c >> 10) & 31); }

// every opaque colour the letter uses (but a gradient letter's fill) lies (within a step of 5-bit rounding) on the
// line from the rim colour to the letter colour, so drawing it with those two blended by coverage keeps its look;
// a letter whose shades run through other colours keeps the game's sprite
static bool two_tone(const HdGlyph& g) {
    auto rgb = [](u16 c, int* o) { o[0] = c & 31; o[1] = (c >> 5) & 31; o[2] = (c >> 10) & 31; };
    int a[3], b[3], d[3], p[3];
    rgb(g.pal[g.lo], a);
    rgb(g.pal[g.hi], b);
    for (int k = 0; k < 3; k++) d[k] = b[k] - a[k];
    const int dd = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    for (u8 k : g.idx) {
        if (!g.pal[k] || (g.fill && k >= g.f0 && k <= g.f1)) continue;
        rgb(g.pal[k], p);
        const float t = dd ? std::clamp(((p[0] - a[0]) * d[0] + (p[1] - a[1]) * d[1] + (p[2] - a[2]) * d[2]) / (float)dd, 0.0f, 1.0f) : 0.0f;
        float e = 0;
        for (int c = 0; c < 3; c++) { const float q = p[c] - (a[c] + t * d[c]); e += q * q; }
        if (e > 3.0f) return false;
    }
    return true;
}

// the letter's sprite in the port's font: its capitals as tall as the game's font's; false: no such letter
static const float CAP = 0.71f, RIM = 0.08f; // the capitals' height and the rim's width, ems
static bool metrics(HdGlyph& g) {
    static const float k_cap[7] = {6.75f, 6.75f, 6.75f, 6.75f, 11.25f, 13.5f, 6.75f}; // texels, per font (A B C D E H I)
    g.vw = 0;
    g.vem = k_cap[std::min<int>(g.font, 6)] / CAP;
    const float adv = g.code ? vec_text_width(std::string(1, (char)g.code), g.vem) : 0;
    if (adv <= 0) return false;
    g.vadv = adv * g.vsq;
    g.vleft = (u8)std::ceil(g.vem * (RIM + 0.04f) * g.vsq);
    g.vbase = (u8)std::ceil(g.vem * (0.98f + RIM));
    g.vw = (u8)std::min(255.f, std::ceil(g.vadv + 2 * g.vleft + 0.75f));
    g.vh = (u8)(g.vbase + std::ceil(g.vem * (0.24f + RIM)));
    return true;
}

static int find(u16 texpage, u16 clut, int u0, int v0, int w, int h) {
    static std::unordered_map<u64, const KnownGlyph*> known;
    static bool size_ok[HD_TEXT_MAX_W + 1][HD_TEXT_MAX_H + 1];
    if (known.empty())
        for (const KnownGlyph& k : k_glyphs) { known[k.hash] = &k; size_ok[k.w][k.h] = true; }
    if (w > HD_TEXT_MAX_W || h > HD_TEXT_MAX_H || !size_ok[w][h]) return -1; // cheap reject: most sprites and every polygon
    const u16* vram = gpu_vram();
    const int tx = (texpage & 0xF) * 64, ty = ((texpage >> 4) & 1) * 256;
    HdGlyph g = {};
    g.w = (u8)w;
    g.h = (u8)h;
    g.idx.resize(w * h);
    u64 x = 1469598103934665603ull;
    mix(x, w);
    mix(x, h);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const int u = (u0 + i) & 255;
            const u16 t = vram[((ty + v0 + j) & 511) * 1024 + ((tx + u / 4) & 1023)];
            const u8 k = (t >> ((u & 3) * 4)) & 0xF;
            g.idx[j * w + i] = k;
            mix(x, k);
        }
    const auto kn = known.find(x);
    if (kn == known.end()) return -1;
    g.style = kn->second->style & 3;
    g.code = kn->second->code;
    g.font = kn->second->font;
    const bool grad = (kn->second->style & 4) != 0;
    const int cx = (clut & 0x3F) * 16, cy = (clut >> 6) & 0x1FF;
    u64 key = x;
    for (int k = 0; k < 16; k++) {
        g.pal[k] = vram[cy * 1024 + ((cx + k) & 1023)];
        mix(key, g.pal[k]);
    }
    // the glyph's metrics in the port's font (the same letter in a 640-wide mode is a letter of its own)
    const DisplayInfo d = gpu_display();
    g.vsq = d.w > 0 && d.h > 0 && d.w * 240 >= 480 * std::max(d.h, 200) ? 2 : 1;
    if (metrics(g)) mix(key, 0x10000u + g.vsq);
    auto it = s_by_key.find(key);
    if (it != s_by_key.end()) return it->second;
    // rim and letter colours: the darkest and brightest opaque entries the letter uses (a gradient letter's
    // fill, entries 1..7, aside: f0..f1)
    int lo = -1, hi = -1, f0 = 16, f1 = -1;
    for (u8 k : g.idx) {
        if (!g.pal[k]) continue; // 0x0000 is see-through
        if (grad && k >= 1 && k <= 7) { f0 = std::min<int>(f0, k); f1 = std::max<int>(f1, k); continue; }
        if (lo < 0 || lum(g.pal[k]) < lum(g.pal[lo])) lo = k;
        if (hi < 0 || lum(g.pal[k]) > lum(g.pal[hi])) hi = k;
    }
    if (lo < 0 || s_glyphs.size() >= MAX_GLYPHS) return -1;
    g.lo = (u8)lo;
    g.hi = (u8)hi;
    if (f1 >= 0) {
        g.fill = 1;
        g.f0 = (u8)f0;
        g.f1 = (u8)f1;
    }
    if (!g.vw && !two_tone(g)) return s_by_key[key] = -1; // the port's font takes only its two colours
    s_glyphs.push_back(std::move(g));
    s_by_key[key] = (int)s_glyphs.size() - 1;
    return (int)s_glyphs.size() - 1;
}

void hd_text_apply(GpuDrawState& ds, int u0, int v0, int w, int h) {
    ds.glyph = -1;
    if (!g_renderer->hd() || ds.icon >= 0 || w <= 0 || h <= 0) return;
    if (((ds.texpage >> 7) & 3) != 0 || ds.tex_mask_x || ds.tex_mask_y) return; // 4bpp, no texture window
    if (s_cache_gen != s_vram_gen) { s_cache.clear(); s_cache_gen = s_vram_gen; }
    if (s_cache.size() > 8192) s_cache.clear();
    const Key k = {ds.texpage, ds.clut, (u8)u0, (u8)v0, (u8)std::min(w, 255), (u8)std::min(h, 255)};
    auto it = s_cache.find(k);
    const int id = it != s_cache.end() ? it->second : (s_cache[k] = find(ds.texpage, ds.clut, u0, v0, w, h));
    ds.glyph = (s16)id;
}

// ---------------------------------------------------------------- reconstruction source
// The renderer redraws each letter at HD_TEXT_K times its size on the GPU (ps_glyph in gpu.hlsl) from these
// per-texel values: opacity, coverage (the brightness between the rim and the letter colour; 1 in a fill), fill
// (a gradient letter's inside) and the fill's position from entry f0 (0) to f1 (255), carried out from the
// nearest fill texel over the whole grid so its interpolation never pulls towards the outline.
// The letter's texels sit HD_TEXT_PAD texels in from the padded grid, which has two more zero texels on every
// side so the interpolation never reads outside it.
void hd_text_source(const HdGlyph& g, u8* rgba, int pitch, int& fw, int& fh) {
    const int P = HD_TEXT_PAD;
    fw = g.w + 2 * P + 4;
    fh = g.h + 2 * P + 4;
    for (int j = 0; j < fh; j++) memset(rgba + j * pitch * 4, 0, fw * 4);
    const int l0 = lum(g.pal[g.lo]), l1 = lum(g.pal[g.hi]);
    for (int j = 0; j < g.h; j++)
        for (int i = 0; i < g.w; i++) {
            const u16 col = g.pal[g.idx[j * g.w + i]];
            if (!col) continue; // 0x0000 is see-through
            const u8 k = g.idx[j * g.w + i];
            u8* t = rgba + ((j + P + 2) * pitch + i + P + 2) * 4;
            t[0] = 255;
            if (g.fill && k >= g.f0 && k <= g.f1) {
                t[1] = t[2] = 255;
                continue;
            }
            t[1] = l1 > l0 ? (u8)std::clamp((lum(col) - l0) * 255 / (l1 - l0), 0, 255) : 255;
        }
    if (!g.fill) return;
    // the fill's position: at a fill texel its entry, elsewhere the nearest fill texel's
    struct Pt { int x, y; u8 pos; };
    std::vector<Pt> fill;
    for (int j = 0; j < g.h; j++)
        for (int i = 0; i < g.w; i++) {
            const u8 k = g.idx[j * g.w + i];
            if (g.pal[k] && k >= g.f0 && k <= g.f1)
                fill.push_back({i + P + 2, j + P + 2, (u8)(g.f1 > g.f0 ? (k - g.f0) * 255 / (g.f1 - g.f0) : 0)});
        }
    for (int j = 0; j < fh; j++)
        for (int i = 0; i < fw; i++) {
            int best = 1 << 30;
            u8 pos = 0;
            for (const Pt& q : fill) {
                const int d = (q.x - i) * (q.x - i) + (q.y - j) * (q.y - j);
                if (d < best) { best = d; pos = q.pos; }
            }
            rgba[(j * pitch + i) * 4 + 3] = pos;
        }
}
// ---------------------------------------------------------------- the port's font
// The letter drawn in Lilita One (vector_art.cpp) instead, in a sprite of its own size (HdGlyph::vw x vh; gpu.cpp sets each
// line of letters again with the font's advances, text_flush): its cell in the glyph atlas, (vw + 2 * HD_TEXT_PAD) x
// (vh + 2 * HD_TEXT_PAD) texels at HD_TEXT_K pixels each, filled on the CPU as ps_glyph would: coverage 1 the letter,
// 0 its rim in the game's rim colour, opacity, fill (a gradient letter's inside: the letter) and the fill's position
// (top to bottom of the capitals).
namespace {
struct Shape { std::vector<u8> in, all; int w, h; }; // the letter, and it with its rim (0-255), HD_TEXT_K pixels a texel's height
}
// the shape of g's letter with its pen vleft / vsq texels in: the same for every colour, place and width of a texel
static const Shape& shape_of(const HdGlyph& g) {
    static std::unordered_map<u32, Shape> kept;
    Shape& s = kept[(u32)(g.vem * 64) << 12 | (u32)g.vsq << 8 | g.code];
    if (!s.in.empty()) return s;
    const float K = (float)HD_TEXT_K, rim = g.vem * RIM * K;
    const int W = s.w = g.vw * HD_TEXT_K / g.vsq, H = s.h = g.vh * HD_TEXT_K, R = (int)rim + 1;
    static VecPic pic;
    pic.size(W, H);
    vec_letter(pic, (char)g.code, {(g.vleft + g.vadv / 2) * K / g.vsq, g.vbase * K, g.vem * K}, 0xFFFFFF);
    // the rim: how far a pixel is from the letter, from each row's nearest pixel of it
    std::vector<int> near((size_t)W * H);
    s.in.resize(near.size());
    s.all.assign(near.size(), 0);
    for (int y = 0; y < H; y++) {
        int* n = &near[(size_t)y * W];
        for (int x = 0; x < W; x++) {
            const u8 a = s.in[(size_t)y * W + x] = (u8)(pic.px[(size_t)y * W + x] >> 24);
            n[x] = a > 127 ? 0 : x ? n[x - 1] + 1 : 9999;
        }
        for (int x = W - 2; x >= 0; x--) n[x] = std::min(n[x], n[x + 1] + 1);
    }
    std::vector<int> d(W);
    for (int y = 0; y < H; y++) {
        std::fill(d.begin(), d.end(), 1 << 30);
        for (int j = std::max(0, y - R); j <= std::min(H - 1, y + R); j++) {
            const int* n = &near[(size_t)j * W];
            const int v = (y - j) * (y - j);
            for (int x = 0; x < W; x++) d[x] = std::min(d[x], std::min(n[x], 9999) * std::min(n[x], 9999) + v);
        }
        for (int x = 0; x < W; x++) s.all[(size_t)y * W + x] = (u8)(255 * std::clamp(rim + 0.5f - std::sqrt((float)d[x]), 0.f, 1.f));
    }
    return s;
}

bool hd_text_letter(const HdGlyph& g, u32* rgba, int cw, int ch) {
    if (!g.vw) return false;
    memset(rgba, 0, (size_t)cw * ch * 4);
    const Shape& s = shape_of(g);
    const int o = HD_TEXT_PAD * HD_TEXT_K, right = g.vphase * HD_TEXT_K / 4;
    const float cap = g.vem * CAP;
    for (int y = 0; y < s.h && y < ch - 2 * o; y++)
        for (int x = right; x < cw - 2 * o; x++) {
            const int sx = (x - right) / g.vsq;
            if (sx >= s.w) break;
            const size_t i = (size_t)y * s.w + sx;
            if (!s.all[i]) continue;
            u8* t = (u8*)&rgba[(size_t)(y + o) * cw + x + o];
            t[0] = s.in[i];
            t[1] = s.all[i];
            t[2] = g.fill ? s.in[i] : 0;
            t[3] = (u8)std::clamp((int)(((float)y / HD_TEXT_K - (g.vbase - cap)) * 255 / cap), 0, 255);
        }
    return true;
}

int hd_text_like(int from, u8 code, int phase) {
    static std::unordered_map<u32, int> made;
    if (from < 0 || from >= (int)s_glyphs.size() || !s_glyphs[from].vw) return -1;
    if (s_glyphs[from].code == code && s_glyphs[from].vphase == phase) return from;
    const u32 key = (u32)from << 10 | (u32)code << 2 | (u32)phase;
    if (auto it = made.find(key); it != made.end()) return it->second;
    HdGlyph g = s_glyphs[from];
    g.code = code;
    g.vphase = (u8)phase;
    if (!metrics(g) || s_glyphs.size() >= MAX_GLYPHS) return made[key] = -1;
    s_glyphs.push_back(std::move(g));
    return made[key] = (int)s_glyphs.size() - 1;
}

float hd_text_space(const HdGlyph& g) { return vec_text_width(" ", g.vem) * g.vsq; }

// ---------------------------------------------------------------- the shown language
// Online every machine runs the European disc in English (rt_language), so the match is computed alike everywhere; the
// player's own language is only shown: a line of letters the game draws (gpu.cpp text_flush) that is a line of the
// game's English text is drawn in that language's line. Nothing the peers compute or send changes: no PROTO bump.
// The two texts come from the disc (cd_text_lines), line for line; an entry's pieces (its lines, "\n", and the parts
// around a button picture, "_" and a letter) go piece by piece when both languages have as many; a piece with a number
// or a name in it ("%d", "%s") keeps what the game wrote there.
int hd_text_language() {
    static const char* test = getenv("TB_LANG_SHOWN"); // test harness: the language shown while the game runs English
    if (test) return atoi(test);
    return netplay_active() && g_settings.language > 0 ? g_settings.language : 0;
}

namespace {
struct LangPattern { std::string pre, post, local; }; // letters before and after the "%" piece; the local piece
struct LangTable {
    int lang = -1;
    std::unordered_map<std::string, std::string> line; // English letters (no spaces) -> the local piece
    std::vector<LangPattern> patterns;
};

std::vector<std::string> pieces(const std::string& s) {
    std::vector<std::string> out(1);
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { out.emplace_back(); i++; }
        else if (s[i] == '_' && i + 1 < s.size()) { out.emplace_back(); i++; } // a button's picture
        else out.back() += s[i];
    }
    for (std::string& p : out) {
        while (!p.empty() && p.front() == ' ') p.erase(p.begin());
        while (!p.empty() && p.back() == ' ') p.pop_back();
    }
    return out;
}

std::string letters_of(const std::string& s) {
    std::string k;
    for (char c : s) if (c != ' ') k += c;
    return k;
}

// the "%" piece of a line: where it starts and its length ("%d", "%2d", "%s"), or false
bool format_at(const std::string& s, size_t& at, size_t& len) {
    at = s.find('%');
    if (at == std::string::npos) return false;
    size_t e = at + 1;
    while (e < s.size() && isdigit((unsigned char)s[e])) e++;
    if (e >= s.size() || !isalpha((unsigned char)s[e])) return false;
    len = e + 1 - at;
    return true;
}

const LangTable& lang_table(int lang) {
    static LangTable t;
    if (t.lang == lang) return t;
    t = LangTable();
    t.lang = lang;
    const std::vector<std::string> en = disc_texts::lines(0), lo = disc_texts::lines(lang);
    if (en.empty() || lo.size() != en.size()) return t;
    for (size_t i = 0; i < en.size(); i++) {
        const auto a = pieces(en[i]), b = pieces(lo[i]);
        if (a.size() != b.size()) continue;
        for (size_t k = 0; k < a.size(); k++) {
            if (a[k].empty() || a[k] == b[k]) continue;
            size_t at, len, bat, blen;
            if (format_at(a[k], at, len)) {
                if (format_at(b[k], bat, blen))
                    t.patterns.push_back({letters_of(a[k].substr(0, at)), letters_of(a[k].substr(at + len)), b[k]});
                continue;
            }
            t.line.emplace(letters_of(a[k]), b[k]); // the first entry with these letters wins
        }
    }
    plog("text: language %d shown over English: %zu lines, %zu with a number or a name\n", lang, t.line.size(), t.patterns.size());
    return t;
}
} // namespace

const std::string* hd_text_translate(const std::string& letters) {
    const int lang = hd_text_language();
    if (lang <= 0 || letters.empty()) return nullptr;
    const LangTable& t = lang_table(lang);
    if (auto it = t.line.find(letters); it != t.line.end()) return &it->second;
    static std::string made;
    for (const LangPattern& p : t.patterns)
        if (letters.size() > p.pre.size() + p.post.size() && letters.compare(0, p.pre.size(), p.pre) == 0 &&
            letters.compare(letters.size() - p.post.size(), p.post.size(), p.post) == 0) {
            size_t at, len;
            if (!format_at(p.local, at, len)) continue;
            made = p.local;
            made.replace(at, len, letters.substr(p.pre.size(), letters.size() - p.pre.size() - p.post.size()));
            return &made;
        }
    return nullptr;
}
