// gpu_hw.h - the hardware renderer's part that knows no graphics API (the rest: gpu_sdlgpu.cpp): the
// vertex and constant layouts of gpu.hlsl, batching of PS1 primitives, the CPU copy of VRAM, dirty tiles and the
// HD letter atlas's layout. A backend supplies the render targets and the drawing.
#pragma once
#include "game/console/psx.h"
#include "ai_upscale.h"
#include "game/hd/models/hd_card.h"
#include "game/hd/ground/hd_world.h"
#include "texpack.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

const int HW_SHARP = 0x100; // renderer-only primitive flag: never texture-filtered

struct HwVertex {
    float x, y;
    u32 color;
    float u, v;
    u32 a0, a1;
    u32 box; // texels the primitive uses: u0 | v0 << 8 | u1 << 16 | v1 << 24 (filters stay inside)
    u32 xc;  // xBR cache: the primitive's cell in the atlas, x | y << 14 (flag 128)
    float w = 1.f; // perspective (PGXP): the vertex shader multiplies the position by it
};
static_assert(sizeof(HwVertex) == 40, "the vertex layout of gpu_sdlgpu.cpp");

struct DrawCB {
    s32 pass_mode;
    float src_factor;
    s32 scale;
    s32 true_color;
    float rect[4];
    float fill[4];
    s32 filter;
    s32 samples;
    s32 copy_off[2];
};

struct HwRect { int x0, y0, x1, y1; }; // render target pixels, x1 / y1 exclusive

void write_png(const std::string& path, const u8* rgba, int w, int h, int pitch); // platform_common.cpp

static inline u32 rgb555_to_rgba(u16 p) {
    u32 r = p & 31, g = (p >> 5) & 31, b = (p >> 10) & 31;
    auto e = [](u32 c) { return (c * 255 + 15) / 31; };
    return e(r) | (e(g) << 8) | (e(b) << 16) | ((p & 0x8000) ? 0xFF000000u : 0);
}
static inline u16 rgba_to_555(u32 c) {
    auto q = [](u32 v) { return (v * 31 + 127) / 255; };
    return (u16)(q(c & 0xFF) | (q((c >> 8) & 0xFF) << 5) | (q((c >> 16) & 0xFF) << 10) | ((c >> 24) > 127 ? 0x8000 : 0));
}

// The vertices that wait to be drawn: what the renderers use of a vector, but the room resize(n) adds is left as it is, for
// the caller to write all of it (filling it first was a quarter of an in-between picture's time with the HD ground).
struct HwBatch {
    HwVertex* p = nullptr;
    size_t n = 0, room = 0;
    HwBatch() = default;
    HwBatch(const HwBatch&) = delete;
    HwBatch& operator=(const HwBatch&) = delete;
    ~HwBatch() { free(p); }
    void need(size_t m) {
        if (m <= room) return;
        room = std::max({m, room * 2, (size_t)4096});
        p = (HwVertex*)realloc(p, room * sizeof(HwVertex));
        if (!p) fatal("no memory for %zu vertices", room);
    }
    size_t size() const { return n; }
    bool empty() const { return !n; }
    HwVertex* data() { return p; }
    HwVertex& operator[](size_t i) { return p[i]; }
    void clear() { n = 0; }
    void push_back(const HwVertex& v) { const HwVertex o = v; need(n + 1); p[n++] = o; }
    void resize(size_t m) { need(m); n = m; }
    void resize(size_t m, const HwVertex& v) { const HwVertex o = v; need(m); if (m > n) std::fill(p + n, p + m, o); n = m; }
};

struct HwRenderer : Renderer {
    u16* shadow;
    int S = 1;
    int MS = 1;                    // samples per pixel of the render target (MSAA / SSAA)
    int want_ms = 1;               // what the setting asked for when it was made (the GPU may give fewer)
    int want_s = 1;                // the same for S (may be smaller: video memory)
    // HD letters (hd_text.cpp): reconstructions packed in rows of equal height, uploaded when first drawn. The
    // atlas is GLYPH_ATLAS wide and starts GLYPH_FIRST high (the game's menus fill about a quarter of the
    // square); it doubles in height, letters kept where they are, before a new row comes within GLYPH_EDGE of
    // its bottom, so the mip levels a letter is drawn from see the same empty texels below it as in the square
    static const int GLYPH_ATLAS = 4096, GLYPH_FIRST = 1024, GLYPH_EDGE = 64;
    static_assert(HD_TEXT_K == 12 && HD_TEXT_PAD == 1, "gpu.hlsl's HD_K and HD_PAD");
    static const int GLYPH_SRC_W = 64, GLYPH_SRC_H = 32;
    static_assert(HD_TEXT_MAX_W + 2 * HD_TEXT_PAD + 4 <= GLYPH_SRC_W && HD_TEXT_MAX_H + 2 * HD_TEXT_PAD + 4 <= GLYPH_SRC_H,
                  "hd_text_source's grid fits glyph_src");
    bool glyph_ok = false;                       // the backend made the atlas
    std::vector<u32> glyph_cell;                 // per glyph id: x | y << 16, ~0u = not in the atlas
    struct Shelf { int y, h, x; };
    std::vector<Shelf> glyph_shelves;
    int glyph_top = 0;
    int glyph_h = 0;                             // the atlas's height now (the backend sets it)
    int glyph_most = GLYPH_ATLAS;                // the most it may grow to (less once glyph_grow failed)
    bool glyph_mips = false;                     // top level changed since the mip chain was made
    int copy_off[2] = {0, 0};      // for the next constants (ps_copy / ps_copy_ms)
    HwBatch batch;
    int batch_kind = -1;          // 0 opaque, 1 blended, 2 two-pass
    int batch_mode = 0;
    float batch_over = 0, next_over = 0; // > 0: a see-through batch of the port's own, so much of it covers what is there (hd_model);
                                         // < 0: what is there times its colour, for an opacity of each corner's own (mode BLEND_TIMES)
    HdDeep batch_deep = DEEP_OFF;       // GpuDrawState's
    int batch_thing = 0;
    int things = 0;                     // the last number given to a thing here (hd_as_one)
    struct Run { size_t from; int kind, mode; float over; HwRect scissor; HdDeep deep; int thing; }; // a renderer that draws several in one pass (joins()): the
    std::vector<Run> runs; // batch's parts before the current one, which starts at run_from
    size_t run_from = 0;
    virtual bool joins() const { return false; }
    static constexpr int BLEND_TIMES = 4; // batch_mode after the PlayStation's four
    float blend_source() const { static const float f[5] = {0.5f, 1.0f, 1.0f, 0.25f, 1.0f}; return batch_over > 0 ? batch_over : f[batch_mode]; }
    float blend_target() const { return batch_over > 0 ? 1 - batch_over : batch_mode == 0 ? 0.5f : 1.0f; }
    bool batch_rep = false;       // the batch's primitives show texture pictures (texpack.h): drawn through their cells
    HwRect batch_scissor = {};
    bool dirty[16][32] = {};       // 32x32 tiles needing a copy to the sampling texture
    bool any_dirty = false;
    std::vector<u32> frame24;
    // frame interpolation: in-between frames are drawn into a target covering only the displayed buffer; the
    // viewport is shifted so primitives keep their VRAM coordinates
    bool redirect = false;          // drawing an in-between frame
    int tox = 0, toy = 0;           // that target's origin in render-target pixels

    explicit HwRenderer(u16* v) : shadow(v) {}

    // ------------------------------------------------------------ the backend
    virtual void create_targets(int scale, int samples) = 0; // sets S, MS, want_s, want_ms
    virtual void sync_copy() = 0;                    // dirty tiles of the render target into the copy textures read from
    virtual void glyph_clear() = 0;                  // the atlas emptied
    virtual bool glyph_grow(int h) = 0;              // the atlas made h high, its top level kept; sets glyph_h
    virtual void glyph_draw(const HdGlyph& g, int x, int y, int w, int h) = 0; // letter g reconstructed into a cell
    virtual void upload_pixels(int x, int y, int w, int h, const u32* rgba) = 0; // native pixels into the render target
    virtual void fill_rect(int x, int y, int w, int h, const float* col) = 0;
    virtual void copy_rect(int sx, int sy, int dx, int dy, int w, int h) = 0; // within the render target, no wrapping
    virtual void veil_save(int x, int y, int w, int h) = 0; // the target drawn into, there, into the copy textures read from
    virtual void veil_mix(int x, int y, int w, int h) = 0;  // half of it over what is there now
    virtual void download(int x, int y, int w, int h) = 0; // the render target, downsampled, into shadow
    virtual void show_vram(const DisplayInfo& d) = 0;      // present() of a 15-bit display
    virtual bool xc_create(int side) { (void)side; return false; } // the xBR cache's atlas (0: released); false = none
    virtual void xc_upload(int x, int y, int w, int h, const u32* rgba) = 0; // pixels into that atlas (an AI picture)

    // the resolution or the sample count changed since the targets were made
    bool targets_stale() const {
        return want_s != render_scale() || want_ms != aa_samples(settings_aa(g_settings));
    }

    DrawCB make_cb(int pass, float factor, const float* rect = nullptr, const float* fillc = nullptr) const {
        DrawCB c = {};
        c.pass_mode = pass;
        c.src_factor = factor;
        c.scale = S;
        c.true_color = settings_true_color(g_settings) ? 1 : 0;
        // 1 bilinear, 2 xBR (ai too: its pictures are shown through the xBR cache's cells)
        c.filter = settings_tex_filter(g_settings) == TEX_AI || batch_rep ? (int)TEX_XBR : std::clamp(settings_tex_filter(g_settings), 0, (int)TEX_XBR);
        c.samples = MS;
        c.copy_off[0] = copy_off[0];
        c.copy_off[1] = copy_off[1];
        if (rect) memcpy(c.rect, rect, sizeof c.rect);
        if (fillc) memcpy(c.fill, fillc, sizeof c.fill);
        return c;
    }

    // ------------------------------------------------------------ dirty tracking
    void mark_dirty(int x0, int y0, int x1, int y1) {
        x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(1023, x1); y1 = std::min(511, y1);
        if (x0 > x1 || y0 > y1) return;
        for (int ty = y0 >> 5; ty <= (y1 >> 5); ty++)
            for (int tx = x0 >> 5; tx <= (x1 >> 5); tx++) dirty[ty][tx] = true;
        any_dirty = true;
        if (xc_side) { // the xBR cache's cells drawn from here are out of date
            xc_serial++;
            for (int ry = y0 >> 3; ry <= (y1 >> 3); ry++)
                for (int tx = x0 >> 5; tx <= (x1 >> 5); tx++) xc_written[ry][tx] = xc_serial;
        }
    }
    bool region_dirty(int x0, int y0, int w, int h) {
        if (!any_dirty) return false;
        for (int ty = y0 >> 5; ty <= ((y0 + h - 1) >> 5); ty++)
            for (int tx = x0 >> 5; tx <= ((x0 + w - 1) >> 5); tx++)
                if (dirty[ty & 15][tx & 31]) return true;
        return false;
    }

    // ------------------------------------------------------------ HD letter atlas
    void glyph_reset() {
        glyph_clear();
        glyph_cell.assign(glyph_cell.size(), ~0u);
        glyph_shelves.clear();
        glyph_top = 0;
        glyph_mips = true;
    }

    bool glyph_alloc(int w, int h, int& x, int& y) {
        const int gap = 8; // between cells, so a letter's coarse mip levels stay clear of the next
        for (Shelf& s : glyph_shelves)
            if (s.h == h && s.x + w <= GLYPH_ATLAS) { x = s.x; y = s.y; s.x += w + gap; return true; }
        if (w > GLYPH_ATLAS) return false;
        while (glyph_h < glyph_most && glyph_top + h + GLYPH_EDGE > glyph_h) { // grow it first
            flush(); // the letters batched so far, from the atlas as it was
            if (!glyph_grow(std::min(glyph_h * 2, glyph_most))) glyph_most = glyph_h;
        }
        if (glyph_top + h + (glyph_h < GLYPH_ATLAS ? GLYPH_EDGE : 0) > glyph_h) return false;
        glyph_shelves.push_back({glyph_top, h, w + gap});
        x = 0;
        y = glyph_top;
        glyph_top += h + gap;
        return true;
    }

    // a letter's cell in the atlas (its reconstruction is uploaded the first time) and its rim / letter
    // palette entries (+ a gradient letter's fill: first entry, entries after it, bit 16); false = the game's sprite
    bool glyph_place(int id, u32& cell, u32& lohi) {
        const HdGlyph* g = hd_text_glyph(id);
        if (!g || !glyph_ok) return false;
        if ((size_t)id >= glyph_cell.size()) glyph_cell.resize(id + 1, ~0u);
        if (glyph_cell[id] == ~0u) {
            const int gw = g->vw ? g->vw : g->w, gh = g->vw ? g->vh : g->h; // the port's font: the glyph's own sprite
            const int w = (gw + 2 * HD_TEXT_PAD) * HD_TEXT_K, h = (gh + 2 * HD_TEXT_PAD) * HD_TEXT_K;
            int x, y;
            if (!glyph_alloc(w, h, x, y)) { // full: start over (primitives already batched read the old cells)
                flush();
                glyph_reset();
                if (!glyph_alloc(w, h, x, y)) return false;
            }
            glyph_draw(*g, x, y, w, h);
            glyph_cell[id] = (u32)x | (u32)y << 16;
            glyph_mips = true;
            if (g_settings.log_level >= 2) plog("hd text: letter %d (%dx%d texels) at %d,%d\n", id, g->w, g->h, x, y);
        }
        cell = glyph_cell[id];
        lohi = g->lo | g->hi << 4 | (g->fill ? (u32)g->f0 << 8 | (u32)(g->f1 - g->f0) << 12 | 1u << 16 : 0u);
        return true;
    }

    // ------------------------------------------------------------ xBR cache
    // xBR (texture_filtering = xbr) redraws pixel art per pixel, every frame. The cache draws a primitive's texels
    // (texture page, CLUT, texture window and the box of texels it uses: the inputs of ps_main's xBR) once at the
    // internal resolution into a cell of an atlas, and ps_main samples that cell instead. A cell stays valid while
    // nothing writes to its texels or its CLUT (write serials per 32x8 VRAM pixels, bumped by mark_dirty, which
    // every draw, upload, fill and copy goes through); texels that keep changing are drawn per pixel instead of
    // into a cell every frame. Size: xbr_cache_mb; when full, cells unused for two frames are taken over. A texture
    // pack could later fill cells from its own pictures, found by a hash of the same texels, instead of drawing.
    struct XcKey {
        u32 page, win, box; // texpage's page and depth bits | clut << 16, texture window, box
        bool operator==(const XcKey& o) const { return page == o.page && win == o.win && box == o.box; }
    };
    struct XcHash {
        size_t operator()(const XcKey& k) const {
            const u64 h = (k.page * 0x9E3779B97F4A7C15ull) ^ (k.win * 0xC2B2AE3D27D4EB4Full) ^ (k.box * 0x165667B19E3779F9ull);
            return (size_t)(h ^ (h >> 31));
        }
    };
    struct XcEntry {
        XcKey key;
        u32 cell;    // x | y << 14 in the atlas
        u32 serial;  // xc_serial when it was drawn
        u32 seen;    // the newest write to its texels seen so far
        u32 checked; // xc_serial when last found valid
        int used;    // xc_frame of the last primitive that used it
        int changed; // xc_frame its texels were last seen written to
        int since;   // xc_frame the cell was last drawn (15-bit: its texels last taken)
        int ai;      // texture_filtering = ai: AI_* below
        u64 ai_hash; // its picture's (ai_up::hash)
        const texpack::Image* rep; // a texture picture for its texels (texpack.h), shown in the cell; nullptr none
        u32 rbox;    // the square of texels that picture covers
        bool rep_up; // the picture is in the cell
    };
    struct XcBucket { std::vector<int> cells; size_t hand = 0; int full = -1; }; // cells of one size; full: frame none was free
    struct XcShelf { int y, h, x; };
    std::unordered_map<XcKey, int, XcHash> xc_map;
    std::vector<XcEntry> xc_entries;
    std::unordered_map<u32, XcBucket> xc_buckets; // per cell size: width | height << 16 (powers of two, 16 and up)
    std::vector<XcShelf> xc_shelves;
    int xc_top = 0;
    u32 xc_written[64][32] = {}; // per 32x8 VRAM pixels: xc_serial of the last write
    u32 xc_serial = 1;
    u32 xc_pre = 1;              // xc_serial before the current primitive's own write (prepare)
    int xc_frame = 0;
    int xc_side = 0;             // the atlas: side in pixels, 0 = none
    int xc_scale = 0;            // the internal resolution its cells were drawn at
    int xc_mb = -1;              // the setting it was made for
    long long xc_budget = 0;     // pixels it may still draw this frame
    int xc_starved = -1;         // last frame a primitive found no cell
    int xc_cleared = 0;          // frame it was last emptied
    std::vector<HwVertex> xc_bakes; // cells to draw at the next flush, before the batch that uses them
    struct { long long hit, miss, baked, px, reused; } xc_n = {};

    static int xc_pow2(int n) { int p = 16; while (p < n) p <<= 1; return p; }

    void xc_clear() {
        tp_none.clear();
        tp_asked.clear();
        xc_map.clear();
        xc_entries.clear();
        xc_buckets.clear();
        xc_shelves.clear();
        xc_bakes.clear();
        xc_top = 0;
        xc_cleared = xc_frame;
    }

    // the atlas for xbr_cache_mb = mb at the current internal resolution (made, kept, remade or released), emptied
    void xc_setup(int mb) {
        int side = 0;
        if (mb >= 4) {
            side = 1024;
            while (side < 16384 && 4.0 * (2 * side) * (2 * side) <= mb * 1048576.0) side *= 2;
        }
        // texture_filtering = ai: the default 4096 at least (a screen of pictures up to 256x256 texels at 8x)
        if (side && settings_tex_filter(g_settings) == TEX_AI) side = std::max(side, 4096);
        flush(); // primitives batched with cells of the old atlas
        xc_clear();
        if (side != xc_side) {
            xc_side = xc_create(side) ? side : 0;
            if (side) plog(xc_side ? "xbr cache: %dx%d atlas, %d MB\n" : "xbr cache: no %dx%d atlas (%d MB), xBR runs per pixel\n",
                           side, side, side / 1024 * (side / 1024) * 4);
        }
        xc_mb = mb;
        xc_scale = S;
        xc_budget = 512LL * 512 * S * S;
    }

    bool xc_ready() { // the atlas is as the settings want it; false: there is none
        if (xc_mb != g_settings.xbr_cache_mb || xc_scale != S) xc_setup(g_settings.xbr_cache_mb);
        return xc_side != 0;
    }

    bool xc_shelf(int w, int h, int& x, int& y) {
        for (XcShelf& s : xc_shelves)
            if (s.h == h && s.x + w <= xc_side) { x = s.x; y = s.y; s.x += w; return true; }
        if (xc_top + h > xc_side) return false;
        xc_shelves.push_back({xc_top, h, w});
        x = 0;
        y = xc_top;
        xc_top += h;
        return true;
    }

    // the newest write to what a cell is drawn from: its box of texels in the page (any of the page's when a
    // texture window bends the coordinates) and its CLUT row (15-bit: one texel per VRAM pixel, no CLUT)
    u32 xc_source(const XcKey& k) const {
        const u32 tp = k.page & 0xFFFF, clut = k.page >> 16;
        const int depth = (tp >> 7) & 3, tpx = (tp & 15) * 64, tpy = ((tp >> 4) & 1) * 256, sh = depth == 0 ? 2 : depth == 1 ? 1 : 0;
        int u0 = k.box & 255, v0 = (k.box >> 8) & 255, u1 = (k.box >> 16) & 255, v1 = k.box >> 24;
        if (k.win & 0x3FF) { u0 = v0 = 0; u1 = v1 = 255; }
        u32 m = 0;
        for (int ry = (tpy + v0) >> 3; ry <= ((tpy + v1) >> 3); ry++)
            for (int tx = (tpx + (u0 >> sh)) >> 5; tx <= ((tpx + (u1 >> sh)) >> 5); tx++) m = std::max(m, xc_written[ry][tx & 31]);
        if (depth >= 2) return m;
        const int cx = (clut & 63) * 16, cy = (clut >> 6) & 511;
        for (int tx = cx >> 5; tx <= ((cx + (depth == 0 ? 15 : 255)) >> 5); tx++) m = std::max(m, xc_written[cy >> 3][tx & 31]);
        return m;
    }

    // a cell of pw x ph pixels for k: a new one, else one of the same size unused in the last two frames; -1 = none
    int xc_place(const XcKey& k, int pw, int ph) {
        const u32 size = (u32)xc_pow2(pw) | (u32)xc_pow2(ph) << 16;
        XcBucket& b = xc_buckets[size];
        int x, y, idx = -1;
        if (xc_shelf((int)(size & 0xFFFF), (int)(size >> 16), x, y)) {
            idx = (int)xc_entries.size();
            xc_entries.push_back({});
            xc_entries[idx].cell = (u32)x | (u32)y << 14;
            b.cells.push_back(idx);
        } else if (b.full != xc_frame) {
            for (size_t n = 0; n < b.cells.size() && idx < 0; n++) { // clock: the oldest come round first
                const int c = b.cells[b.hand];
                b.hand = (b.hand + 1) % b.cells.size();
                if (xc_entries[c].used < xc_frame - 1) idx = c;
            }
            if (idx < 0) b.full = xc_frame;
            else { xc_map.erase(xc_entries[idx].key); xc_n.reused++; }
        }
        if (idx < 0) { xc_starved = xc_frame; return -1; }
        XcEntry& e = xc_entries[idx];
        e.key = k;
        e.serial = e.checked = 0;
        e.seen = xc_source(k);
        e.changed = -1000;
        e.rep = nullptr;
        e.rep_up = false;
        xc_map[k] = idx;
        return idx;
    }

    // xBR runs on this primitive (ps_main's mode 2): textured, 4 / 8-bit, not a replaced button prompt. With
    // texture_filtering = ai also 15-bit rectangles (pictures): their cells only ever show an AI picture
    bool xc_wanted(int flags, const GpuDrawState& st, bool rect) const {
        const int f = settings_tex_filter(g_settings);
        if (!(flags & PF_TEXTURED) || (st.icon >= 0 && st.icon_w && st.icon_h)) return false;
        if (texpack::active() && !(st.tex_mask_x | st.tex_mask_y)) return true;   // texture pictures: any depth
        if (f != TEX_XBR && f != TEX_AI) return false;
        return ((st.texpage >> 7) & 3) < 2 || (f == TEX_AI && rect);
    }

    // the cell for this primitive's texels (drawn at the next flush when new or out of date); false: xBR runs per
    // pixel (cache off, too big, no room, texels that keep changing, this frame's drawing spent). rect: a rectangle
    // (sprite); texture_filtering = ai redraws every cell's texels (xc_ai), rectangles and polygons; 15-bit ones (only
    // rectangles) get a cell only once their AI picture is in
    bool xc_cell(const GpuDrawState& st, u32 box, u32& cell, bool rect) {
        xc_rep = false;
        if (!xc_ready()) return false;
        const bool filt = settings_tex_filter(g_settings) == TEX_XBR || settings_tex_filter(g_settings) == TEX_AI;
        const int pw = ((int)((box >> 16) & 255) - (int)(box & 255) + 1) * S, ph = ((int)(box >> 24) - (int)((box >> 8) & 255) + 1) * S;
        // too big: over a quarter of the atlas side; a rectangle texture_filtering = ai redraws (a picture, at most
        // 256x256 texels) up to the whole side, so it still gets its cell (and its AI picture) at scales 6-8
        const bool ai = settings_tex_filter(g_settings) == TEX_AI;
        const int most = ai && rect ? xc_side : xc_side / 4;
        if (pw <= 0 || ph <= 0 || pw > most || ph > most) { xc_n.miss++; return false; }
        const u32 win = st.tex_mask_x | (st.tex_mask_y << 5) | (st.tex_off_x << 10) | (st.tex_off_y << 15);
        const XcKey k = {((u32)st.texpage & 0x19F) | (u32)st.clut << 16, win, box};
        const bool deep = ((st.texpage >> 7) & 3) >= 2; // 15-bit: never drawn by xBR
        const long long px = deep ? 0 : (long long)pw * ph; // what drawing the cell costs
        int idx;
        auto it = xc_map.find(k);
        if (it != xc_map.end()) {
            idx = it->second;
            XcEntry& e = xc_entries[idx];
            e.used = xc_frame;
            bool valid = e.checked == xc_serial; // nothing written since
            if (!valid) {
                const u32 m = xc_source(k);
                if (m <= e.serial) { e.checked = xc_serial; valid = true; }
                else if (m != e.seen) { e.seen = m; e.changed = xc_frame; }
            }
            if (valid) {
                xc_n.hit++;
                xc_rep = e.rep != nullptr;
                if (e.rep) { if (!e.rep_up) tp_upload(e, box, pw, ph); cell = e.cell; return true; }
                if (!filt) return false;   // here for its picture only, and it has none
                if (ai) xc_ai(e, st, box);
                if (deep && e.ai != AI_SHOWN) return false;
                cell = e.cell;
                return true;
            }
            // written to: drawn again once it has held still for two frames
            if (xc_frame - e.changed < 2 || px > xc_budget) { xc_n.miss++; return false; }
        } else {
            // without xBR / ai the cache is there for texture pictures only: none, no cell (asked again when its
            // texels change)
            if (!filt) {
                auto no = tp_none.find(k);
                if (no != tp_none.end() && xc_source(k) <= no->second) return false;
            }
            u32 rb = 0;
            const texpack::Image* pic = texpack::active() ? tp_find(st, box, rb) : nullptr;
            if (!filt && !pic) { tp_none[k] = xc_pre; return false; }
            if (px > xc_budget || (idx = xc_place(k, pw, ph)) < 0) { xc_n.miss++; return false; }
            xc_entries[idx].rep = pic;
            xc_entries[idx].rbox = rb;
            xc_entries[idx].rep_up = false;
            tp_found = true;
        }
        XcEntry& e = xc_entries[idx];
        // drawn from copy as it was before this primitive's own write (a primitive drawing onto its own texels
        // makes the cell out of date at once, as it should)
        e.serial = e.checked = xc_pre;
        e.used = xc_frame;
        e.since = xc_frame;
        e.ai = AI_NEW;
        if (!tp_found) { // texels written to since: their picture again
            e.rep = texpack::active() ? tp_find(st, box, e.rbox) : nullptr;
            e.rep_up = false;
        }
        tp_found = false;
        xc_rep = e.rep != nullptr;
        if (e.rep) {
            tp_upload(e, box, pw, ph);
            cell = e.cell;
            return true;
        }
        if (!filt) return false;
        if (!deep) {
            xc_budget -= px;
            xc_n.baked++;
            xc_n.px += px;
            // the cell: pw x ph atlas pixels showing texels u0..u1 x v0..v1 (pixel centres at texel + (i + 0.5) / S)
            const float x0 = (float)(e.cell & 0x3FFF), y0 = (float)(e.cell >> 14);
            const float u0 = (float)(box & 255), v0 = (float)((box >> 8) & 255);
            const float u1 = (float)((box >> 16) & 255) + 1.0f, v1 = (float)(box >> 24) + 1.0f;
            HwVertex q[4];
            for (int c = 0; c < 4; c++) {
                q[c] = HwVertex{};
                q[c].x = x0 + ((c & 1) ? (float)pw : 0.0f);
                q[c].y = y0 + ((c & 2) ? (float)ph : 0.0f);
                q[c].color = 0xFFFFFFFFu;
                q[c].u = (c & 1) ? u1 : u0;
                q[c].v = (c & 2) ? v1 : v0;
                q[c].a0 = k.page;
                q[c].a1 = win | (1u << 20);
                q[c].box = box;
            }
            xc_bakes.insert(xc_bakes.end(), {q[0], q[1], q[2], q[1], q[3], q[2]});
        }
        if (ai) xc_ai(e, st, box);
        if (deep && e.ai != AI_SHOWN) return false;
        cell = e.cell;
        return true;
    }

    // ------------------------------------------------------------ texture pictures (texpack.h)
    // A primitive's texels are found by the hash of a square: the 64 x 64 texels of its page that hold its box, or
    // the box when it crosses one (then a picture covers that box alone). Without xBR / ai the cache gets cells for
    // primitives that have a picture only; tp_none remembers the keys that have none (until their texels change).
    std::unordered_map<XcKey, u32, XcHash> tp_none;
    bool xc_rep = false;    // the last xc_cell's cell holds a texture picture
    bool tp_found = false;  // xc_cell: the new entry's picture is looked up already
    u32 tp_gen = 0;         // texpack::generation() the cells were made with

    static u32 tp_region(u32 box) {
        const u32 u0 = box & 255, v0 = (box >> 8) & 255, u1 = (box >> 16) & 255, v1 = box >> 24;
        if ((u0 >> 6) != (u1 >> 6) || (v0 >> 6) != (v1 >> 6)) return box;
        const u32 ru = u0 & ~63u, rv = v0 & ~63u;
        return ru | rv << 8 | (ru + 63) << 16 | (rv + 63) << 24;
    }

    // the picture for the box's square (rbox), nullptr none; with TB_TEXTURE_DUMP the square is written out
    const texpack::Image* tp_find(const GpuDrawState& st, u32 box, u32& rbox) {
        rbox = tp_region(box);
        if (!ai_texels(st, rbox)) return nullptr;
        const int w = (int)((rbox >> 16) & 255) - (int)(rbox & 255) + 1, h = (int)(rbox >> 24) - (int)((rbox >> 8) & 255) + 1;
        const int P = ai_up::PAD, W = w + 2 * P;
        const u64 hash = ai_up::hash(ai_px.data(), W, h + 2 * P);
        if (const texpack::Image* img = texpack::find(hash)) return img;
        std::vector<u32> t((size_t)w * h);
        for (int y = 0; y < h; y++) memcpy(&t[(size_t)y * w], &ai_px[(size_t)(y + P) * W + P], (size_t)w * 4);
        texpack::dump(hash, t.data(), w, h);
        return nullptr;
    }

    // The HD look draws a square of the ground with its picture if it has one, and with shapes of its own if not. So it asks for every
    // square in sight, and the answer is kept until something is written to those texels
    struct Asked { u32 serial; bool has; };
    std::unordered_map<XcKey, Asked, XcHash> tp_asked;
    bool has_texture_picture(u16 page, u16 palette, const int (&box)[4]) override {
        if (!texpack::active() || !xc_ready()) return false; // pictures are shown through the cache's cells
        const XcKey key = {(u32)(page & 0x19F) | (u32)palette << 16, 0, (u32)(box[0] | box[1] << 8 | box[2] << 16) | (u32)box[3] << 24};
        const auto known = tp_asked.find(key);
        if (known != tp_asked.end() && xc_source(key) <= known->second.serial) return known->second.has;
        GpuDrawState texels = {};
        texels.texpage = page;
        texels.clut = palette;
        u32 square;
        const bool has = tp_find(texels, key.box, square) != nullptr;
        tp_asked[key] = {xc_serial, has};
        return has;
    }

    // the cell (pw x ph atlas pixels for the box's texels) from e's picture, which covers e.rbox: bilinear,
    // premultiplied as the atlas holds it
    void tp_upload(XcEntry& e, u32 box, int pw, int ph) {
        const texpack::Image& im = *e.rep;
        const float ru = (float)(e.rbox & 255), rv = (float)((e.rbox >> 8) & 255);
        const float rw = (float)(((e.rbox >> 16) & 255) - (e.rbox & 255) + 1), rh = (float)((e.rbox >> 24) - ((e.rbox >> 8) & 255) + 1);
        const float sx = im.w / rw, sy = im.h / rh;   // picture pixels per texel
        const float u0 = (float)(box & 255) - ru, v0 = (float)((box >> 8) & 255) - rv;
        std::vector<u32> px((size_t)pw * ph);
        auto at = [&](int x, int y) { return im.rgba[(size_t)std::clamp(y, 0, im.h - 1) * im.w + std::clamp(x, 0, im.w - 1)]; };
        for (int y = 0; y < ph; y++)
            for (int x = 0; x < pw; x++) {
                const float fx = (u0 + (x + 0.5f) / S) * sx - 0.5f, fy = (v0 + (y + 0.5f) / S) * sy - 0.5f;
                const int ix = (int)std::floor(fx), iy = (int)std::floor(fy);
                const float ax = fx - ix, ay = fy - iy;
                float c[4] = {0, 0, 0, 0};
                for (int k = 0; k < 4; k++) {
                    const u32 p = at(ix + (k & 1), iy + (k >> 1));
                    const float wgt = ((k & 1) ? ax : 1 - ax) * ((k >> 1) ? ay : 1 - ay), a = (p >> 24) / 255.0f * wgt;
                    c[0] += (p & 255) * a; c[1] += ((p >> 8) & 255) * a; c[2] += ((p >> 16) & 255) * a; c[3] += a;
                }
                const u32 a = (u32)std::lround(std::min(1.0f, c[3]) * 255.0f);
                // a picture's alpha is either way: the game's texels are opaque or not, never between
                px[(size_t)y * pw + x] = a < 128 ? 0u : (u32)std::lround(std::min(255.0f, c[0] / c[3])) |
                                                       (u32)std::lround(std::min(255.0f, c[1] / c[3])) << 8 |
                                                       (u32)std::lround(std::min(255.0f, c[2] / c[3])) << 16 | 0xFF000000u;
            }
        flush(); // what was batched before comes first
        xc_upload((int)(e.cell & 0x3FFF), (int)(e.cell >> 14), pw, ph, px.data());
        e.rep_up = true;
    }

    // ------------------------------------------------------------ texture_filtering = ai (ai_upscale.cpp)
    // A rectangle's texels, read from the CPU copy of VRAM (shadow), go to the background thread once they have held
    // still for AI_STABLE frames; when the picture comes back it is uploaded into the primitive's cell, over the xBR
    // drawing. Pictures are found again by a hash of their texels (other places in VRAM, the cache emptied). Not
    // redrawn: texels the GPU drew (shadow does not have them: ai_gpu), texture windows, pictures over 256x256 texels.
    // A picture is padded with its own edge repeated: a polygon's texels wrapped around brought the far edge's colour
    // into the near edge (ground tiles are cut along their diagonal, cliff on one side, grass on the other).
    enum { AI_NEW, AI_HASHED, AI_ASKED, AI_SHOWN, AI_NO };
    // why a picture is not redrawn (log_level 2): S < 2, texture window, too big, texels / CLUT drawn by the GPU,
    // all transparent, no picture (the AI failed or it came back in another size)
    enum { NO_SCALE, NO_WINDOW, NO_BIG, NO_GPU, NO_CLUT, NO_EMPTY, NO_FAILED, NO_COUNT };
    long long ai_no[NO_COUNT] = {};
    int ai_why = NO_EMPTY; // set by ai_texels when it returns false
    static const int AI_STABLE = 10;
    u8 ai_gpu[64][32] = {};  // per 32x8 VRAM pixels: drawn by the GPU since the CPU last wrote all of it
    std::vector<u32> ai_px;  // a picture's texels; an AI picture at S
    bool ai_on = false;      // texture_filtering was ai last frame

    // x0..x1 x y0..y1 (inclusive) drawn by the GPU, or written by the CPU (only whole blocks count as written)
    void ai_mark(int x0, int y0, int x1, int y1, bool gpu) {
        x0 = std::max(0, x0); y0 = std::max(0, y0); x1 = std::min(1023, x1); y1 = std::min(511, y1);
        for (int ry = y0 >> 3; ry <= (y1 >> 3) && x0 <= x1; ry++)
            for (int tx = x0 >> 5; tx <= (x1 >> 5); tx++)
                if (gpu) ai_gpu[ry][tx] = 1;
                else if (x0 <= tx * 32 && x1 >= tx * 32 + 31 && y0 <= ry * 8 && y1 >= ry * 8 + 7) ai_gpu[ry][tx] = 0;
    }
    bool ai_drawn(int x0, int y0, int x1, int y1) const { // x may run past 1023 (wraps)
        for (int ry = std::max(0, y0) >> 3; ry <= (std::min(511, y1) >> 3); ry++)
            for (int tx = x0 >> 5; tx <= (x1 >> 5); tx++)
                if (ai_gpu[ry][tx & 31]) return true;
        return false;
    }

    // the box's texels with ai_up::PAD around (its edge repeated) into ai_px, straight RGBA (0 = transparent);
    // false: not redrawn
    bool ai_texels(const GpuDrawState& st, u32 box) {
        const int u0 = box & 255, v0 = (box >> 8) & 255, w = (int)((box >> 16) & 255) - u0 + 1, h = (int)(box >> 24) - v0 + 1;
        const int depth = std::min(2, (st.texpage >> 7) & 3), sh = depth == 0 ? 2 : depth == 1 ? 1 : 0;
        const int tpx = (st.texpage & 15) * 64, tpy = ((st.texpage >> 4) & 1) * 256;
        const int cx = (st.clut & 63) * 16, cy = (st.clut >> 6) & 511;
        const int P = ai_up::PAD, W = w + 2 * P, H = h + 2 * P;
        if (st.tex_mask_x | st.tex_mask_y) { ai_why = NO_WINDOW; return false; }
        if (w * h > ai_up::MAX_TEXELS) { ai_why = NO_BIG; return false; }
        const bool gpu = ai_drawn(tpx + (u0 >> sh), tpy + v0, tpx + ((u0 + w - 1) >> sh), tpy + v0 + h - 1);
        if (gpu) { ai_why = NO_GPU; return false; }
        if (depth < 2 && ai_drawn(cx, cy, cx + (depth == 0 ? 15 : 255), cy)) { ai_why = NO_CLUT; return false; }
        ai_px.resize((size_t)W * H);
        bool any = false;
        for (int y = 0; y < H; y++) {
            const u16* row = shadow + ((tpy + v0 + std::clamp(y - P, 0, h - 1)) & 511) * 1024;
            for (int x = 0; x < W; x++) {
                const int u = u0 + std::clamp(x - P, 0, w - 1);
                u16 p;
                if (depth == 0) p = shadow[cy * 1024 + ((cx + ((row[(tpx + (u >> 2)) & 1023] >> ((u & 3) * 4)) & 15)) & 1023)];
                else if (depth == 1) p = shadow[cy * 1024 + ((cx + ((row[(tpx + (u >> 1)) & 1023] >> ((u & 1) * 8)) & 255)) & 1023)];
                else p = row[(tpx + u) & 1023];
                ai_px[(size_t)y * W + x] = texpack::rgba_of_texel(p);
                any |= p != 0;
            }
        }
        ai_why = NO_EMPTY;
        return any;
    }

    // e's picture: its hash taken, asked for once still, uploaded when done
    void xc_ai(XcEntry& e, const GpuDrawState& st, u32 box) {
        if (e.ai == AI_SHOWN || e.ai == AI_NO) return;
        const int w = (int)((box >> 16) & 255) - (int)(box & 255) + 1, h = (int)(box >> 24) - (int)((box >> 8) & 255) + 1;
        const int W = w + 2 * ai_up::PAD, H = h + 2 * ai_up::PAD;
        bool have = false; // ai_px holds its texels
        if (e.ai == AI_NEW) {
            if (S < 2) { e.ai = AI_NO; ai_no[NO_SCALE]++; return; }
            if (!ai_texels(st, box)) { e.ai = AI_NO; ai_no[ai_why]++; return; }
            e.ai_hash = ai_up::hash(ai_px.data(), W, H);
            e.ai = AI_HASHED;
            have = true;
        }
        const ai_up::Result* r = nullptr;
        const int f = ai_up::find(e.ai_hash, r, S);
        if (f < 0) { e.ai = AI_NO; ai_no[NO_FAILED]++; return; }
        if (f == 0 && xc_frame - e.since >= AI_STABLE) { // not asked for yet (or dropped meanwhile)
            if (!have && !ai_texels(st, box)) { e.ai = AI_NO; ai_no[ai_why]++; return; }
            std::vector<u32> px;
            px.swap(ai_px);
            r = ai_up::ask(e.ai_hash, std::move(px), W, H, S);
            e.ai = AI_ASKED;
        }
        if (!r) return;
        if (r->w != w * 4 || r->h != h * 4) { e.ai = AI_NO; ai_no[NO_FAILED]++; return; }
        const u32* px = ai_up::pixels(*r, S, ai_px); // already at S unless the resolution changed since
        flush(); // what was batched before, and the cell's own xBR drawing, come first
        xc_upload((int)(e.cell & 0x3FFF), (int)(e.cell >> 14), w * S, h * S, px);
        e.ai = AI_SHOWN;
    }

    // once per frame: the drawing budget, numbers in the log (log_level 2), emptied when a primitive found no room
    // (cells of earlier scenes in sizes this one does not use), at most every 10 s; released when xBR is off
    void xc_next_frame() {
        const bool ai = settings_tex_filter(g_settings) == TEX_AI;
        if (ai != ai_on) { // cells of the other mode (15-bit pictures, AI pictures) go
            if (xc_side) xc_setup(xc_mb); // also its size (ai: 4096 at least)
            if (!ai) ai_up::release();
            ai_on = ai;
        }
        if (ai) ai_up::next_frame(g_settings.log_level);
        if (xc_side && settings_tex_filter(g_settings) != TEX_XBR && !ai && !texpack::active()) xc_setup(0);
        xc_frame++;
        xc_budget = 512LL * 512 * S * S;
        if (tp_gen != texpack::generation()) { // other pictures (a custom level picked or left): cells drawn again
            tp_gen = texpack::generation();
            if (xc_side) { flush(); xc_clear(); }
        }
        if (tp_none.size() > 65536) tp_none.clear();
        if (tp_asked.size() > 65536) tp_asked.clear();
        if (!xc_side) return;
        if (xc_starved == xc_frame - 1 && xc_frame - xc_cleared > 600) {
            flush();
            xc_clear();
        }
        if (g_settings.log_level >= 2 && xc_frame % 600 == 0) {
            plog("xbr cache: %zu cells, %d%% of the atlas; last 600 frames: %lld from cells, %lld per pixel, %lld cells drawn "
                 "(%.1f Mpx), %lld taken over\n", xc_entries.size(), xc_top * 100 / xc_side, xc_n.hit, xc_n.miss, xc_n.baked,
                 xc_n.px / 1e6, xc_n.reused);
            if (ai_on)
                plog("ai: last 600 frames not redrawn: %lld scale, %lld texture window, %lld too big, %lld texels"
                     " drawn by the GPU, %lld CLUT drawn by the GPU, %lld transparent, %lld failed\n", ai_no[NO_SCALE],
                     ai_no[NO_WINDOW], ai_no[NO_BIG], ai_no[NO_GPU], ai_no[NO_CLUT], ai_no[NO_EMPTY], ai_no[NO_FAILED]);
            xc_n = {};
            std::fill(std::begin(ai_no), std::end(ai_no), 0);
        }
    }

    // ------------------------------------------------------------ batching
    void prepare(int flags, const GpuDrawState& st, int kind, int x0, int y0, int x1, int y1) {
        if (targets_stale() && !redirect) rescale();
        // textures read from areas we rendered to need a fresh copy
        if (flags & PF_TEXTURED) {
            int depth = (st.texpage >> 7) & 3;
            int tpx = (st.texpage & 0xF) * 64, tpy = ((st.texpage >> 4) & 1) * 256;
            int tw = depth == 0 ? 64 : depth == 1 ? 128 : 256;
            bool need = region_dirty(tpx, tpy, std::min(tw, 1024 - tpx), 256);
            if (!need && depth < 2) {
                int cx = (st.clut & 0x3F) * 16, cy = (st.clut >> 6) & 0x1FF;
                need = region_dirty(cx, cy, std::min(depth == 0 ? 16 : 256, 1024 - cx), 1);
            }
            if (need) { flush(); sync_copy(); }
        }
        int mode = next_over > 0 ? 1 : next_over < 0 ? BLEND_TIMES : (st.texpage >> 5) & 3;
        HwRect sc = {st.clip_x1 * S - tox, st.clip_y1 * S - toy, (st.clip_x2 + 1) * S - tox, (st.clip_y2 + 1) * S - toy};
        if (kind != batch_kind || (kind != 0 && (mode != batch_mode || next_over != batch_over)) || memcmp(&sc, &batch_scissor, sizeof sc) != 0 ||
            st.hd_deep != batch_deep || st.hd_thing != batch_thing || batch.size() > 600000) {
            if (!joins() || batch.size() > 600000) flush();
            else if (batch.size() > run_from) { runs.push_back({run_from, batch_kind, batch_mode, batch_over, batch_scissor, batch_deep, batch_thing}); run_from = batch.size(); }
            batch_kind = kind;
            batch_mode = mode;
            batch_over = next_over;
            batch_scissor = sc;
            batch_deep = st.hd_deep;
            batch_thing = st.hd_thing;
        }
        xc_pre = xc_serial; // the xBR cache: this primitive's texels as they were before its own write
        if (!redirect) { // in-between frames never change VRAM
            const int cx0 = std::max<int>(x0, st.clip_x1), cy0 = std::max<int>(y0, st.clip_y1);
            const int cx1 = std::min<int>(x1, st.clip_x2), cy1 = std::min<int>(y1, st.clip_y2);
            mark_dirty(cx0, cy0, cx1, cy1);
            ai_mark(cx0, cy0, cx1, cy1, true);
        }
    }

    static int kind_of(int flags) {
        if (!(flags & PF_SEMI)) return 0;
        return (flags & PF_TEXTURED) ? 2 : 1;
    }

    HwVertex hv(float x, float y, u8 r, u8 g, u8 b, float u, float v, int flags, const GpuDrawState& st, u32 box = 0) {
        HwVertex o;
        o.x = x;
        o.y = y;
        o.color = r | (g << 8) | (b << 16) | 0xFF000000u;
        o.u = u;
        o.v = v;
        o.box = box;
        o.xc = 0;
        o.a0 = (u32)st.texpage | ((u32)st.clut << 16);
        u32 win = st.tex_mask_x | (st.tex_mask_y << 5) | (st.tex_off_x << 10) | (st.tex_off_y << 15);
        u32 f = ((flags & PF_TEXTURED) ? 1 : 0) | ((flags & PF_RAW) ? 2 : 0) | (st.dither ? 4 : 0) | (st.set_mask ? 8 : 0) |
                ((flags & HW_SHARP) ? 32 : 0);
        o.a1 = win | (f << 20);
        if (st.icon >= 0 && (flags & PF_TEXTURED) && st.icon_w && st.icon_h) { // button prompt drawn from the glyph atlas (icons.cpp)
            o.a0 = (u32)st.icon | ((u32)(st.icon_w | (st.icon_h << 8)) << 16);
            o.a1 = win | ((f | 16) << 20);
            o.u -= st.icon_u;
            o.v -= st.icon_v;
        }
        return o;
    }

    static VertexF vf(const Vertex& v) { return VertexF{(float)v.x + v.px, (float)v.y + v.py, v.r, v.g, v.b, v.u, v.v, v.pw}; }

    // widescreen 2D (gpu.cpp): a HUD primitive's x, narrowed about its anchor, on whole pixels of the render target
    float w2x(const GpuDrawState& st, float x) const { return std::round((st.w2c + (x - st.w2c) * st.w2k) * S) / S; }
    float w2y(const GpuDrawState& st, float y) const { return std::round((st.w2cy + (y - st.w2cy) * st.w2ky) * S) / S; }
    static bool w2on(const GpuDrawState& st) { return st.w2k != 1.f || st.w2ky != 1.f; }

    // ------------------------------------------------------------ the HD trial (hd_world.h)
    bool hd() const override { return true; }

    // a convex polygon of plain colours, as a fan
    void hd_fan(const HwVertex* p, int n) {
        if (n < 3) return;
        const size_t from = batch.size();
        batch.resize(from + (size_t)(n - 2) * 3);
        HwVertex* t = batch.data() + from;
        for (int k = 2; k < n; k++) { *t++ = p[0]; *t++ = p[k - 1]; *t++ = p[k]; }
    }

    // a triangle of the ground, drawn as the shapes painted for its square: they lie in its plane, so their points are
    // its corners' mix, in perspective when the corners have it. No texture: sharp at any size
    void hd_square(const VertexF* v, const GpuDrawState& st) override {
        const int c[3] = {v[0].u, v[1].u, v[2].u};
        const float* burnt[3]; // by corner; null where nothing on the map is
        for (int k = 0; k < 3; k++) burnt[k] = hd_ground_burnt(st.hd_tile, c[k]);
        hd_piece(v, st, hd_ground_piece(st.hd_tile, c[0], c[1], c[2]), c, burnt, (size_t)st.hd_tile * 4 + (size_t)(6 - c[0] - c[1] - c[2]));
    }
    // c: which corners of its square the triangle has; left: what is left there of the colours, null: all; which: as HdCard::put()
    void hd_piece(const VertexF* v, const GpuDrawState& st, const HdPiece& piece, const int (&c)[3], const float* const (&left)[3], size_t which) {
        const float x0 = std::min(v[0].x, std::min(v[1].x, v[2].x)), x1 = std::max(v[0].x, std::max(v[1].x, v[2].x));
        const float y0 = std::min(v[0].y, std::min(v[1].y, v[2].y)), y1 = std::max(v[0].y, std::max(v[1].y, v[2].y));
        const bool is_ahead = std::min(v[0].w, std::min(v[1].w, v[2].w)) > 0; // else a corner is behind the camera, and its x and y are no place on the screen
        if (is_ahead) prepare(0, st, 0, (int)std::floor(x0), (int)std::floor(y0), (int)std::ceil(x1), (int)std::ceil(y1));
        else prepare(0, st, 0, st.clip_x1, st.clip_y1, st.clip_x2, st.clip_y2);
        if (is_ahead && (x1 < (float)st.clip_x1 || y1 < (float)st.clip_y1 || x0 > (float)st.clip_x2 + 1 || y0 > (float)st.clip_y2 + 1)) return; // out of this view
        const float ax = (float)(c[0] & 1), az = (float)(c[0] >> 1), bx = (c[1] & 1) - ax, bz = (c[1] >> 1) - az;
        const float cx = (c[2] & 1) - ax, cz = (c[2] >> 1) - az, det = bx * cz - bz * cx;
        if (det == 0) return;
        GpuDrawState s = st;
        s.dither = false;
        const float over = 1 / det; // of a square's corners: 1 or -1
        bool changed = false;
        for (const float* l : left) changed = changed || (l && (l[0] != 1 || l[1] != 1 || l[2] != 1));
        hd_net_points(piece);
        if (!piece.fan) return;
        if (card_holds(piece, which)) {
            HdCard::Tri t = {};
            t.corners = (u32)(c[0] | c[1] << 2 | c[2] << 4 | (changed ? 64 : 0));
            t.attr = hv(0, 0, 0, 0, 0, 0, 0, 0, s).a1;
            for (int k = 0; k < 3; k++) {
                t.at[k] = {v[k].x, v[k].y, v[k].w};
                for (int i = 0; i < 3; i++) t.burnt[k][i] = left[k] ? left[k][i] : 1;
            }
            card.tris.push_back(t);
            HdCard::Draw& d = card_among(HdCard::GROUND);
            d.first = (u32)card.tris.size() - 1;
            d.what = piece.card;
            d.whole = st.hd_tile < HD_PICTURE;
            d.net = piece.nets.empty() && card.draws.size() > 1 && (&d)[-1].how == HdCard::GROUND ? (&d)[-1].net : st.hd_net; // nothing of it moves: as before it
            return;
        }
        if (!hd_jobs.empty() && hd_jobs_net != st.hd_net) hd_wait(); // one net of light for all that wait
        // a liquid's points as they are now are kept with the piece: the in-between pictures of a frame draw the same
        bool light = false;
        if (!piece.nets.empty()) {
            if (piece.lit_at != st.hd_net) { piece.lit_at = st.hd_net; piece.lighting = light = true; }
            else if (piece.lighting) hd_wait(); // another triangle of what waits is working them out
        }
        hd_jobs_net = st.hd_net;
        HdJob& j = hd_jobs.emplace_back();
        j.light = light;
        j.at = batch.size();
        j.piece = &piece;
        for (int k = 0; k < 3; k++) { j.x[k] = v[k].x; j.y[k] = v[k].y; j.w[k] = v[k].w; }
        j.ax = ax; j.az = az; j.bx = bx; j.bz = bz; j.cx = cx; j.cz = cz; j.over = over;
        j.like = hv(0, 0, 0, 0, 0, 0, 0, 0, s); // its corners differ in place and colour only
        j.scorched = changed;
        if (changed) for (int k = 0; k < 3; k++) for (int i = 0; i < 3; i++) j.burnt[k][i] = left[k] ? left[k][i] : 1;
        batch.resize(j.at + piece.fan);
    }

    // The ground in the card's memory (hd_card.h). A renderer that can makes the buffers and draws card.draws among the batch.
    HdCard card;
    u64 solid_bytes = 0; // what the models with a picture of their own take of its memory
    virtual bool card_make(bool ahead) { return false; } // one more page; ahead: not in a battle, so there is time
    virtual bool card_models() { return false; } // room for card.models
    virtual bool card_body(int pic) { return false; } // that body is there, put there now if need be
    virtual bool card_solid(const HdSolid& s) { return false; } // that solid is there as it is now, put there now if need be

    HdCard::Draw& card_among(HdCard::How how) { // one more thing to draw, after what is in the batch now
        HdCard::Draw d = {};
        d.how = how;
        d.before = batch.size();
        d.deep = batch_deep; d.thing = batch_thing;
        d.x0 = batch_scissor.x0; d.y0 = batch_scissor.y0; d.x1 = batch_scissor.x1; d.y1 = batch_scissor.y1;
        card.draws.push_back(d);
        return card.draws.back();
    }

    bool card_grow(bool ahead = false) {
        if (!card.may_grow()) return false;
        if (card.count() >= HdCard::FEWEST_PAGES && (card.count() + 1) * HdCard::PAGE_BYTES + solid_bytes > hd_memory()) return false;
        if (card_make(ahead)) {
            card.add_page();
            if (const size_t n = card.count(); !(n & (n - 1))) plog("hd: %.1f MB on the graphics card for the ground\n", (double)n * HdCard::PAGE_BYTES / 1048576);
            return true;
        }
        plog("hd: no more memory on the graphics card for the ground\n");
        card.full = true;
        return false;
    }
    void hd_ahead(size_t points, size_t corners) override { // a page takes 5 ms on some drivers: not in the middle of the battle
        const size_t need = std::max(points * 9 / 8 / HdCard::POINTS, corners * 9 / 8 / (HdCard::POINTS * 3)) + 1;
        if (HdCard::on()) while (card.count() < std::min<size_t>(need, 16) && card_grow(true)) {}
    }
    void card_page() { // somewhere to put a piece
        if (card.next_page() || (card_grow() && card.next_page())) return;
        if (card.empty()) return; // not even one
        const u32 page = card.oldest();
        if (card.page_in_batch(page)) flush();
        card.begin_again(page);
    }

    bool card_holds(const HdPiece& piece, size_t which) { // on the card, put there now if need be
        if (!HdCard::on() || (card.full && card.empty())) return false;
        if (card.tris.size() >= HdCard::TRIS) flush();
        if (!card.holds(piece)) {
            if (card.in_batch(piece, which)) flush();
            if (!card.fits(piece, which)) card_page();
            if (card.empty()) return false;
            card.put(piece, which);
        }
        card.drawn(which);
        return true;
    }

    // The shapes of a square's triangle are worked out later, several triangles at a time on as many threads (hd_wait): on a
    // picture with much ground that is most of the work, and each one only fills its own part of the batch. What it reads
    // is kept until then: the piece as painted (hd_ground.cpp waits before it paints one anew) and one net of light.
    struct HdJob {
        size_t at; // where in the batch its corners go: piece->fan of them
        const HdPiece* piece;
        float x[3], y[3], w[3], ax, az, bx, bz, cx, cz, over;
        HwVertex like;
        bool scorched, light; // light: it works out the piece's points on a liquid (piece->lit), which later ones read
        float burnt[3][3];
    };
    std::vector<HdJob> hd_jobs;
    float hd_jobs_net = 0;

    void hd_job(const HdJob& j, const float* net) {
        const HdPiece& piece = *j.piece;
        const HdPoint* pts = piece.pts.data();
        if (!piece.nets.empty()) { // a liquid: its points as they are now
            if (j.light) {
                piece.lit.resize(piece.pts.size());
                hd_net_light(piece, hd_jobs_net, net, piece.lit.data());
            }
            pts = piece.lit.data();
        }
        static thread_local std::vector<HwVertex> p; // the shape's points, kept to not ask for memory at every job
        p.clear();
        HwVertex* t = batch.data() + j.at;
        for (const HdShape& sh : piece.shapes) {
            const int n = sh.n;
            if (p.size() < (size_t)n) p.resize((size_t)n, j.like);
            for (int k = 0; k < n; k++) {
                const HdPoint& q = pts[(size_t)sh.first + k];
                const float dx = q.x - j.ax, dz = q.z - j.az, b1 = (dx * j.cz - dz * j.cx) * j.over, b2 = (j.bx * dz - j.bz * dx) * j.over;
                const float w0 = (1 - b1 - b2) * j.w[0], w1 = b1 * j.w[1], w2 = b2 * j.w[2], w = w0 + w1 + w2;
                p[k].x = (w0 * j.x[0] + w1 * j.x[1] + w2 * j.x[2]) / w;
                p[k].y = (w0 * j.y[0] + w1 * j.y[1] + w2 * j.y[2]) / w;
                p[k].color = q.r | (q.g << 8) | (q.b << 16) | 0xFF000000u;
                if (j.scorched) {
                    const auto left = [&](int i, u8 to) { return (u32)std::clamp(to * ((1 - b1 - b2) * j.burnt[0][i] + b1 * j.burnt[1][i] + b2 * j.burnt[2][i]) + 0.5f, 0.f, 255.f); };
                    p[k].color = left(0, q.r) | (left(1, q.g) << 8) | (left(2, q.b) << 16) | 0xFF000000u;
                }
                p[k].w = w;
            }
            for (int k = 2; k < n; k++) { *t++ = p[0]; *t++ = p[k - 1]; *t++ = p[k]; } // a fan
        }
    }

    // TB_HD_THREADS=n (test aid): n threads beside the game's; 0: none
    struct HdTeam {
        std::mutex mx;
        std::condition_variable cv, cv_done;
        std::function<void(size_t)> each;
        std::atomic<size_t> next{0};
        size_t n = 0, threads = 0, round = 0;
        int working = 0;
        static const size_t STEP = 16;
        HdTeam() {
            const char* e = getenv("TB_HD_THREADS");
            threads = e ? (size_t)std::clamp(atoi(e), 0, 16) : (size_t)std::clamp((int)std::thread::hardware_concurrency() - 2, 0, 4);
            for (size_t k = 0; k < threads; k++) std::thread([this] { loop(); }).detach(); // they run until the program ends
        }
        void work() { for (size_t i; (i = next.fetch_add(STEP)) < n;) for (size_t k = i; k < std::min(n, i + STEP); k++) each(k); }
        void loop() {
            size_t seen = 0;
            std::unique_lock<std::mutex> lock(mx);
            for (;;) {
                cv.wait(lock, [&] { return round != seen; });
                seen = round;
                lock.unlock();
                work();
                lock.lock();
                if (--working == 0) cv_done.notify_one();
            }
        }
        void run(size_t count, std::function<void(size_t)> f) { // f(0 .. count - 1), each once, in any order
            if (!threads || count < 2 * STEP) { for (size_t k = 0; k < count; k++) f(k); return; }
            std::unique_lock<std::mutex> lock(mx);
            each = std::move(f);
            n = count;
            next = 0;
            working = (int)threads;
            round++;
            lock.unlock();
            cv.notify_all();
            work();
            lock.lock();
            cv_done.wait(lock, [&] { return working == 0; });
        }
    };

    void hd_wait() override {
        if (hd_jobs.empty()) return;
        static HdTeam* const team = new HdTeam; // never freed: its threads run until the program ends
        bool light = false;
        for (const HdJob& j : hd_jobs) light = light || j.light;
        const float* net = light ? hd_net_table(hd_jobs_net) : nullptr;
        team->run(hd_jobs.size(), [&](size_t k) { hd_job(hd_jobs[k], net); });
        for (const HdJob& j : hd_jobs) if (j.light) j.piece->lighting = false;
        hd_jobs.clear();
    }

    // n vertices of card.models, for the state prepare() was last given, all moved by dx, dy; card_room() before that: false,
    // they go into the batch
    bool card_room(size_t n) {
        if (!HdCard::on() || n > HdCard::MODELS || !card_models()) return false;
        if (card.models.size() + n > HdCard::MODELS) flush();
        return true;
    }
    HdVertex* card_take(size_t n, float dx, float dy, const GpuDrawState& st) {
        const HdCard::Draw::Moved moved = {dx, dy, hv(0, 0, 0, 0, 0, 0, 0, 0, st).a1, 0};
        const size_t first = card.models.size();
        card.models.resize(first + n);
        const HwRect& c = batch_scissor;
        HdCard::Draw* l = card.draws.empty() ? nullptr : &card.draws.back();
        if (l && l->how == HdCard::MODEL && l->before == batch.size() && l->x0 == c.x0 && l->y0 == c.y0 && l->x1 == c.x1 && l->y1 == c.y1 && l->kind == batch_kind && l->deep == batch_deep && l->thing == batch_thing &&
            (!l->kind || (l->mode == batch_mode && l->over == batch_over)) && !memcmp(&l->moved, &moved, sizeof moved)) l->n += (u32)n; // more of what came just before
        else {
            HdCard::Draw& d = card_among(HdCard::MODEL);
            d.first = (u32)first; d.n = (u32)n;
            d.kind = batch_kind; d.mode = batch_mode; d.over = batch_over;
            d.moved = moved;
        }
        return card.models.data() + first;
    }

    // a face with a picture of the port's own (hd_model.cpp), in the game's light
    void hd_picture(const VertexF* v, const GpuDrawState& st) {
        if (st.hd_under >= 0) {
            VertexF g[3] = {v[0], v[1], v[2]};
            GpuDrawState s = st;
            s.hd_tile = st.hd_under;
            for (VertexF& q : g) q.u = q.r;
            hd_square(g, s);
        }
        int uv[3][2] = {{v[0].u, v[0].v}, {v[1].u, v[1].v}, {v[2].u, v[2].v}};
        if (!((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[1][1] - uv[0][1]) * (uv[2][0] - uv[0][0]))) { // a point or a line of the picture: made a little wider
            const int a = uv[1][0] == uv[0][0] && uv[1][1] == uv[0][1] ? 2 : 1, b = 3 - a;
            if (uv[a][0] == uv[0][0] && uv[a][1] == uv[0][1]) uv[a][0]++;
            uv[b][uv[a][0] == uv[0][0] ? 0 : 1]++;
        }
        if (!((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[1][1] - uv[0][1]) * (uv[2][0] - uv[0][0]))) return;
        const HdPiece& piece = hd_picture_piece(st.hd_tile - HD_PICTURE, uv);
        float light[3][3];
        const float* left[3];
        for (int k = 0; k < 3; k++) { std::fill(light[k], light[k] + 3, v[k].g / 240.f); left[k] = light[k]; }
        hd_piece(v, st, piece, {0, 1, 2}, left, piece.which);
    }

    void hd_model(const HdVertex* v, int n, float dx, float dy, const GpuDrawState& st, bool semi, float over) override {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int k = 0; k < n; k++) { x0 = std::min(x0, v[k].x); x1 = std::max(x1, v[k].x); y0 = std::min(y0, v[k].y); y1 = std::max(y1, v[k].y); }
        if (x1 < x0 || x1 - x0 > 2048 || y1 - y0 > 2048) return;
        const bool stream = card_room((size_t)n);
        next_over = over;
        prepare(semi || over != 0 ? PF_SEMI : 0, st, semi || over != 0 ? 1 : 0, (int)std::floor(x0 + dx), (int)std::floor(y0 + dy), (int)std::ceil(x1 + dx), (int)std::ceil(y1 + dy));
        next_over = 0;
        GpuDrawState s = st;
        s.dither = false;
        if (stream) {
            memcpy(card_take((size_t)n, dx, dy, s), v, (size_t)n * sizeof *v);
            return;
        }
        const size_t from = batch.size();
        batch.resize(from + (size_t)n, hv(0, 0, 0, 0, 0, 0, 0, 0, s)); // they differ in place and colour only
        for (int k = 0; k < n; k++) {
            HwVertex& o = batch[from + (size_t)k];
            o.x = v[k].x + dx; o.y = v[k].y + dy; o.w = v[k].w;
            o.color = v[k].r | (v[k].g << 8) | (v[k].b << 16) | 0xFF000000u;
        }
    }

    struct SolidDrawn { u32 batch, made; };
    std::unordered_map<u32, SolidDrawn> solids_drawn; // by HdSolid::id: the last batch that draws it, and as what
    u32 seen_batch = 0;                       // in card.bodies, from seen_at on: how the thing now drawn is seen
    size_t seen_at = 0;

    // A run of a thing whose corners lie on the card (hd_kept.h), for the state prepare() is given here. false: not this one
    bool hd_card_run(const HdShown& o, const HdShown::Run& r, const int (&box)[4], float dx, float dy, const GpuDrawState& st) {
        if (!HdCard::on() || (!r.fixed && r.n > HdCard::ORDER)) return false;
        SolidDrawn& last = solids_drawn[r.solid->id];
        if (last.batch == card.now() && (last.made != r.solid->made || !r.solid->changed.empty())) flush(); // what is waiting is to be drawn as it was
        if (!card_solid(*r.solid)) return false;
        if (!r.fixed && card.order.size() + r.n > HdCard::ORDER) flush();
        prepare(0, st, 0, box[0], box[1], box[2], box[3]);
        GpuDrawState s = st;
        s.dither = false;
        if (seen_batch != card.now()) {
            seen_batch = card.now();
            seen_at = card.bodies.size();
            const u32 how = hv(0, 0, 0, 0, 0, 0, 0, 0, s).a1;
            for (const HdBodySeen& q : o.seen) {
                card.bodies.push_back(q);
                card.bodies.back().screen[0] += dx; card.bodies.back().screen[1] += dy;
                card.bodies.back().how[0] = how;
            }
        }
        last = {card.now(), r.solid->made};
        HdCard::Draw& d = card_among(HdCard::SOLID);
        d.pic = r.solid->id;
        d.body = (u32)seen_at + r.seen;
        d.first = r.fixed ? r.first : (u32)card.order.size();
        d.n = r.n;
        d.fixed = r.fixed;
        d.picture = r.fixed && (r.solid->points[r.solid->order[r.first]].slot & 7) == SOLID_PICTURE;
        if (!r.fixed) card.order.insert(card.order.end(), o.order.begin() + r.first, o.order.begin() + r.first + r.n);
        return true;
    }

    // A solid with a picture of its own: the card alone draws it, however near or large it is
    void hd_textured_run(const HdShown& o, const HdShown::Run& r, float dx, float dy, const GpuDrawState& st) {
        int box[4] = {st.clip_x1, st.clip_y1, st.clip_x2, st.clip_y2};
        float seen[4];
        if (hd_solid_box(*r.solid, o.seen[r.seen], seen)) {
            box[0] = (int)std::floor(std::max(seen[0] + dx, (float)box[0]));
            box[1] = (int)std::floor(std::max(seen[1] + dy, (float)box[1]));
            box[2] = (int)std::ceil(std::min(seen[2] + dx, (float)box[2]));
            box[3] = (int)std::ceil(std::min(seen[3] + dy, (float)box[3]));
            if (box[0] > box[2] || box[1] > box[3]) return;
        }
        if (!hd_card_run(o, r, box, dx, dy, st)) return;
        const HdCard::Draw::Own faces = r.solid->painted ? HdCard::Draw::OWN_PAINT : r.solid->one_sided ? HdCard::Draw::OWN_NEAR_FACES : HdCard::Draw::OWN_FACES;
        card.draws.back().own = r.first < r.solid->outline ? HdCard::Draw::OWN_OUTLINE : faces;
    }

    void hd_shown_run(const HdShown& o, const HdShown::Run& r, float dx, float dy, const GpuDrawState& st) {
        static std::vector<HdVertex> v;
        if (!r.solid) { hd_model(o.v.data() + r.first, (int)r.n, dx, dy, st, false, 0); return; }
        if (r.solid->picture) { hd_textured_run(o, r, dx, dy, st); return; }
        float f[4];
        if (hd_solid_box(*r.solid, o.seen[r.seen], f) && f[2] - f[0] <= 2048 && f[3] - f[1] <= 2048) { // as hd_model() does
            const int box[4] = {(int)std::floor(f[0] + dx), (int)std::floor(f[1] + dy), (int)std::ceil(f[2] + dx), (int)std::ceil(f[3] + dy)};
            if (hd_card_run(o, r, box, dx, dy, st)) return;
        }
        v.clear();
        hd_solid_run(o, r, v);
        hd_model(v.data(), (int)v.size(), dx, dy, st, false, 0);
    }
    GpuDrawState hd_as_one(const GpuDrawState& st) { // what is drawn with it is one thing of its own, when nothing says whose it is
        GpuDrawState s = st;
        if (s.hd_deep && !s.hd_thing) s.hd_thing = -++things;
        return s;
    }
    void hd_shown(const HdShown& o, float dx, float dy, const GpuDrawState& state) override {
        const GpuDrawState st = hd_as_one(state);
        seen_batch = 0;
        for (const HdShown::Run& r : o.runs) hd_shown_run(o, r, dx, dy, st);
    }

    bool hd_buddy(const HdBuddy& b, float dx, float dy, const GpuDrawState& state) override {
        const GpuDrawState st = hd_as_one(state);
        static HdShown o;
        HdBody body;
        const int pic = hd_buddy_pic(b);
        const bool card_has = hd_buddy_draw(b, o, HdCard::on() && pic >= 0 && card_body(pic) ? &body : nullptr);
        seen_batch = 0;
        for (size_t k = 0; k <= o.runs.size(); k++) {
            if (card_has && k == body.at) {
                prepare(0, st, 0, (int)std::floor(body.x0 + dx), (int)std::floor(body.y0 + dy), (int)std::ceil(body.x1 + dx), (int)std::ceil(body.y1 + dy));
                GpuDrawState s = st;
                s.dither = false;
                body.seen.screen[0] += dx; body.seen.screen[1] += dy;
                body.seen.how[0] = hv(0, 0, 0, 0, 0, 0, 0, 0, s).a1;
                HdCard::Draw& d = card_among(HdCard::BODY);
                d.pic = (u32)pic;
                d.body = (u32)card.bodies.size();
                card.bodies.push_back(body.seen);
            }
            if (k < o.runs.size()) hd_shown_run(o, o.runs[k], dx, dy, st);
        }
        return card_has || !o.empty();
    }

    // the backdrop (hd_back.cpp), all of it on the card or, worked out here, through hd_back()
    void hd_back_shown(const HdShown& o, float dx, float dy, const GpuDrawState& st) override {
        const int box[4] = {st.clip_x1, st.clip_y1, st.clip_x2, st.clip_y2};
        static std::vector<HdVertex> v;
        static std::vector<HdBackVertex> q;
        seen_batch = 0;
        for (const HdShown::Run& r : o.runs) {
            if (hd_card_run(o, r, box, dx, dy, st)) continue;
            v.clear(); q.clear();
            hd_solid_run(o, r, v);
            for (size_t k = 0; k < v.size(); k++) {
                const HdBodyPoint& p = r.solid->points[r.solid->order[r.first + k]];
                const bool pic = (p.slot & 7) == SOLID_PICTURE;
                q.push_back({v[k].x, v[k].y, v[k].w, (float)p.out[0] / 32767, (float)p.out[1] / 32767, {v[k].r, v[k].g, v[k].b}, (s8)(pic ? p.rgb[0] : -1)});
                if (pic) std::fill(q.back().rgb, q.back().rgb + 3, (u8)255);
            }
            hd_back(q.data(), (int)q.size(), dx, dy, st);
        }
    }

    // the backdrop: plain colours, or the picture hd_back_picture() was given, drawn through the shader's way for button
    // prompts (10 x 2 cells) with the picture in their atlas's place
    bool batch_back = false;
    void hd_back(const HdBackVertex* v, int n, float dx, float dy, const GpuDrawState& st) override { hd_back(v, n, dx, dy, st, false); }
    void hd_back(const HdBackVertex* v, int n, float dx, float dy, const GpuDrawState& st, bool shaded) { // shaded: in the game's light
        GpuDrawState s = st;
        s.dither = false;
        prepare(0, st, 0, st.clip_x1, st.clip_y1, st.clip_x2, st.clip_y2);
        if (v->cell >= 0) flush();
        s.icon_w = s.icon_h = 1;
        for (int k = 0; k < n; k++) {
            s.icon = v[k].cell;
            HwVertex o = hv(v[k].x + dx, v[k].y + dy, v[k].rgb[0], v[k].rgb[1], v[k].rgb[2], v[k].u, v[k].v, v[k].cell >= 0 ? PF_TEXTURED | (shaded ? 0 : PF_RAW) : 0, s);
            o.w = v[k].w;
            batch.push_back(o);
        }
        if (v->cell < 0) return;
        batch_back = true;
        flush();
        batch_back = false;
    }

    // the strip under a virtual map's rim: the game's triangle with the port's picture, 64 x 60 of its texels from (128, 64).
    // The picture is read in cells, so the triangle is cut where they meet
    void hd_strip(const VertexF* v, const GpuDrawState& st) {
        struct P { float u, v, b[3]; };
        std::vector<P> tri(3);
        float u0 = 1e9f, u1 = -1e9f;
        for (int k = 0; k < 3; k++) {
            auto end = [](int t) { return (float)(t + ((t & 15) == 15 ? 1 : 0)); }; // the game stops at a square's last texel: up to the next one's first
            tri[(size_t)k] = {(end(v[k].u) - 128) * (10 / 64.f), (v[k].v == 123 ? 60.f : v[k].v - 64.f) * (2 / 60.f), {k == 0 ? 1.f : 0.f, k == 1 ? 1.f : 0.f, k == 2 ? 1.f : 0.f}};
            u0 = std::min(u0, tri[(size_t)k].u);
            u1 = std::max(u1, tri[(size_t)k].u);
        }
        auto cut = [](const std::vector<P>& in, bool down, float at, float side) { // what is on that side of a line of the picture
            std::vector<P> o;
            for (size_t i = 0; i < in.size(); i++) {
                const P& a = in[i], & b = in[(i + 1) % in.size()];
                const float da = ((down ? a.v : a.u) - at) * side, db = ((down ? b.v : b.u) - at) * side;
                if (da >= 0) o.push_back(a);
                if ((da > 0 && db < 0) || (da < 0 && db > 0)) {
                    const float t = da / (da - db);
                    o.push_back({a.u + (b.u - a.u) * t, a.v + (b.v - a.v) * t, {a.b[0] + (b.b[0] - a.b[0]) * t, a.b[1] + (b.b[1] - a.b[1]) * t, a.b[2] + (b.b[2] - a.b[2]) * t}});
                }
            }
            return o;
        };
        std::vector<HdBackVertex> out;
        for (int c = (int)std::floor(u0); c < u1; c++) {
            const std::vector<P> column = cut(cut(tri, false, (float)c, 1), false, (float)c + 1, -1);
            for (int r = 0; r < 2; r++) {
                const std::vector<P> p = cut(column, true, 1, r ? 1.f : -1.f);
                auto put = [&](const P& q) {
                    const float w0 = q.b[0] * v[0].w, w1 = q.b[1] * v[1].w, w2 = q.b[2] * v[2].w, w = w0 + w1 + w2;
                    out.push_back({(w0 * v[0].x + w1 * v[1].x + w2 * v[2].x) / w, (w0 * v[0].y + w1 * v[1].y + w2 * v[2].y) / w, w, q.u - (float)c, std::max(q.v - (float)r, 0.f),
                                   {v[0].r, v[0].g, v[0].b}, (s8)((c % 10 + 10) % 10 + r * 10)});
                };
                for (size_t k = 2; k < p.size(); k++) { put(p[0]); put(p[k - 1]); put(p[k]); }
            }
        }
        if (!out.empty()) hd_back(out.data(), (int)out.size(), 0, 0, st, true);
    }

    void hd_veil(bool begin, const GpuDrawState& st) override {
        const int x0 = std::max<int>(st.clip_x1, tox / S), y0 = std::max<int>(st.clip_y1, toy / S), w = std::min<int>(st.clip_x2, 1023) + 1 - x0, h = std::min<int>(st.clip_y2, 511) + 1 - y0;
        if (w <= 0 || h <= 0) return;
        flush();
        if (!begin) { veil_mix(x0, y0, w, h); return; }
        veil_save(x0, y0, w, h);
        if (!redirect) return;
        for (int ty = y0 >> 5; ty <= (y0 + h - 1) >> 5; ty++) for (int tx = x0 >> 5; tx <= (x0 + w - 1) >> 5; tx++) dirty[ty][tx] = true; // the copy is not of the game's picture there now
        any_dirty = true;
    }

    // a face grown by an ellipse ix, iy (an octagon): the hull of the octagons around its corners
    void hd_ink(const VertexF* v, int n, float ix, float iy, const GpuDrawState& state) override {
        const u32 INK = 0x0E0D0D; // nearly black, as blue, green, red
        GpuDrawState st = state;
        float w = v[0].w; // as near as the nearest of its corners
        for (int k = 1; k < n; k++) w = std::min(w, v[k].w);
        if (st.hd_deep) st.hd_deep = w == 1 ? DEEP_OFF : DEEP_SEEN;
        if (!st.hd_deep) w = 1;
        struct P { float x, y; } p[32], h[66];
        int m = 0;
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        for (int k = 0; k < n; k++)
            for (int a = 0; a < 8; a++) {
                static const float C[8] = {1, 0.7071f, 0, -0.7071f, -1, -0.7071f, 0, 0.7071f};
                p[m] = {v[k].x + C[a] * ix, v[k].y + C[(a + 6) & 7] * iy};
                x0 = std::min(x0, p[m].x); x1 = std::max(x1, p[m].x);
                y0 = std::min(y0, p[m].y); y1 = std::max(y1, p[m].y);
                m++;
            }
        std::sort(p, p + m, [](const P& a, const P& b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
        auto left = [](const P& o, const P& a, const P& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x) > 0; };
        int t = 0;
        for (int k = 0; k < m; k++) { while (t >= 2 && !left(h[t - 2], h[t - 1], p[k])) t--; h[t++] = p[k]; }
        for (int k = m - 2, lo = t + 1; k >= 0; k--) { while (t >= lo && !left(h[t - 2], h[t - 1], p[k])) t--; h[t++] = p[k]; }
        t--; // the first point again
        prepare(0, st, 0, (int)std::floor(x0), (int)std::floor(y0), (int)std::ceil(x1), (int)std::ceil(y1));
        GpuDrawState s = st;
        s.dither = false;
        HwVertex q[66];
        for (int k = 0; k < t; k++) q[k] = hv(h[k].x, h[k].y, (u8)INK, (u8)(INK >> 8), (u8)(INK >> 16), 0, 0, 0, s), q[k].w = w;
        hd_fan(q, t);
    }

    // positions are floats: in-between frames place primitives between pixels
    void tri_f(const VertexF* v, int flags, const GpuDrawState& st) {
        if (st.hd_tile == HD_STRIP) { hd_strip(v, st); return; }
        if (st.hd_tile >= HD_PICTURE) { hd_picture(v, st); return; }
        VertexF m[3];
        if (w2on(st)) {
            for (int k = 0; k < 3; k++) { m[k] = v[k]; m[k].x = w2x(st, v[k].x); m[k].y = w2y(st, v[k].y); }
            v = m;
        }
        float fx0 = std::min(v[0].x, std::min(v[1].x, v[2].x)), fx1 = std::max(v[0].x, std::max(v[1].x, v[2].x));
        float fy0 = std::min(v[0].y, std::min(v[1].y, v[2].y)), fy1 = std::max(v[0].y, std::max(v[1].y, v[2].y));
        prepare(flags, st, kind_of(flags), (int)std::floor(fx0), (int)std::floor(fy0), (int)std::ceil(fx1), (int)std::ceil(fy1));
        const u32 box = (u32)std::min(v[0].u, std::min(v[1].u, v[2].u)) | (u32)std::min(v[0].v, std::min(v[1].v, v[2].v)) << 8 |
                        (u32)std::max(v[0].u, std::max(v[1].u, v[2].u)) << 16 | (u32)std::max(v[0].v, std::max(v[1].v, v[2].v)) << 24;
        u32 xc = 0;
        const bool cached = xc_wanted(flags, st, false) && xc_cell(st, box, xc, false);
        if ((cached && xc_rep) != batch_rep) { flush(); batch_rep = cached && xc_rep; }
        for (int k = 0; k < 3; k++) {
            HwVertex o = hv(v[k].x, v[k].y, v[k].r, v[k].g, v[k].b, v[k].u, v[k].v, flags, st, box);
            o.w = v[k].w;
            if (cached) { o.xc = xc; o.a1 |= 128u << 20; }
            batch.push_back(o);
        }
    }

    void triangle(const Vertex* v, int flags, const GpuDrawState& st) override {
        VertexF f[3] = {vf(v[0]), vf(v[1]), vf(v[2])};
        tri_f(f, flags, st);
    }

    void rect_f(float x, float y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 u0, u8 v0, int flags, const GpuDrawState& st, bool fx, bool fy) {
        // edges (narrower for the HUD in widescreen, smaller with hud_scale, never under a pixel)
        float xl = x, xr = x + w, yt = y, yb = y + h;
        if (w2on(st)) {
            xl = w2x(st, x); xr = std::max(w2x(st, x + w), xl + 1.0f / S);
            yt = w2y(st, y); yb = std::max(w2y(st, y + h), yt + 1.0f / S);
        }
        prepare(flags, st, kind_of(flags), (int)std::floor(xl), (int)std::floor(yt), (int)std::ceil(xr) - 1, (int)std::ceil(yb) - 1);
        // texture filtering smears small sprites (the game's letters are 8x8 texels): those stay sharp, while
        // larger 2D art, like the main menu's 192x80 pictures, is smoothed with the 3D textures
        if (w < 32 || h < 32) flags |= HW_SHARP;
        float ul = fx ? u0 + 1.0f : (float)u0, ur = fx ? u0 + 1.0f - w : (float)(u0 + w);
        float vt = fy ? v0 + 1.0f : (float)v0, vb2 = fy ? v0 + 1.0f - h : (float)(v0 + h);
        // the texels it covers, flipped or not (u wraps within the page like the GPU's)
        const u32 bu0 = (u32)(int)std::min(ul, ur) & 255, bv0 = (u32)(int)std::min(vt, vb2) & 255;
        const u32 bu1 = std::min<u32>(255, bu0 + (u32)std::max(w, 1) - 1), bv1 = std::min<u32>(255, bv0 + (u32)std::max(h, 1) - 1);
        const u32 box = bu0 | bv0 << 8 | bu1 << 16 | bv1 << 24;
        u32 cell = 0, lohi = 0;
        const bool hd = st.glyph >= 0 && st.icon < 0 && (flags & PF_TEXTURED) && !fx && !fy && glyph_place(st.glyph, cell, lohi);
        u32 xc = 0;
        const bool cached = !hd && xc_wanted(flags, st, true) && xc_cell(st, box, xc, true);
        if ((cached && xc_rep) != batch_rep) { flush(); batch_rep = cached && xc_rep; }
        auto vert = [&](float px, float py, float u, float v) {
            HwVertex o = hv(px, py, r, g, b, u, v, flags, st, box);
            if (hd) { // HD letter: its atlas cell, rim / letter palette entries, uv from the sprite's corner
                o.box = cell;
                o.a1 = lohi | (o.a1 & 0xFFF00000u) | (64u << 20);
                o.u -= u0;
                o.v -= v0;
            } else if (cached) {
                o.xc = xc;
                o.a1 |= 128u << 20;
            }
            return o;
        };
        HwVertex a = vert(xl, yt, ul, vt);
        HwVertex bq = vert(xr, yt, ur, vt);
        HwVertex c = vert(xl, yb, ul, vb2);
        HwVertex d = vert(xr, yb, ur, vb2);
        batch.push_back(a); batch.push_back(bq); batch.push_back(c);
        batch.push_back(bq); batch.push_back(d); batch.push_back(c);
    }

    void rect(s32 x, s32 y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 u0, u8 v0, int flags, const GpuDrawState& st, bool fx, bool fy) override {
        rect_f((float)x, (float)y, w, h, r, g, b, u0, v0, flags, st, fx, fy);
    }

    void line(const Vertex& a, const Vertex& b, int flags, const GpuDrawState& st) override { line_f(vf(a), vf(b), flags, st); }

    void line_f(const VertexF& a, const VertexF& b, int flags, const GpuDrawState& st) {
        if (w2on(st)) { // widescreen 2D: the ends move, the line stays a pixel wide
            VertexF ma = a, mb = b;
            ma.x = w2x(st, a.x); ma.y = w2y(st, a.y);
            mb.x = w2x(st, b.x); mb.y = w2y(st, b.y);
            GpuDrawState s2 = st;
            s2.w2k = s2.w2ky = 1.f;
            line_f(ma, mb, flags, s2);
            return;
        }
        prepare(flags, st, kind_of(flags), (int)std::floor(std::min(a.x, b.x)), (int)std::floor(std::min(a.y, b.y)),
                (int)std::ceil(std::max(a.x, b.x)), (int)std::ceil(std::max(a.y, b.y)));
        // expand the line into a quad one native pixel wide
        float dx = b.x - a.x, dy = b.y - a.y;
        float ax = a.x + 0.5f, ay = a.y + 0.5f, bx = b.x + 0.5f, by = b.y + 0.5f;
        float len = std::sqrt(dx * dx + dy * dy);
        float nx = 0, ny = 0;
        if (len > 0) { dx /= len; dy /= len; nx = -dy * 0.5f; ny = dx * 0.5f; }
        else { nx = 0.5f; dx = 0.5f; dy = 0; }
        ax -= dx * 0.5f; ay -= dy * 0.5f; bx += dx * 0.5f; by += dy * 0.5f;
        HwVertex p0 = hv(ax + nx, ay + ny, a.r, a.g, a.b, 0, 0, flags, st);
        HwVertex p1 = hv(ax - nx, ay - ny, a.r, a.g, a.b, 0, 0, flags, st);
        HwVertex p2 = hv(bx + nx, by + ny, b.r, b.g, b.b, 0, 0, flags, st);
        HwVertex p3 = hv(bx - nx, by - ny, b.r, b.g, b.b, 0, 0, flags, st);
        batch.push_back(p0); batch.push_back(p1); batch.push_back(p2);
        batch.push_back(p1); batch.push_back(p3); batch.push_back(p2);
    }

    // ------------------------------------------------------------ vram operations
    // split a possibly wrapping VRAM rectangle into up to four pieces
    template <typename F> static void split(int x, int y, int w, int h, F fn) {
        int w0 = std::min(w, 1024 - x), h0 = std::min(h, 512 - y);
        fn(x, y, w0, h0);
        if (w0 < w) fn(0, y, w - w0, h0);
        if (h0 < h) fn(x, 0, w0, h - h0);
        if (w0 < w && h0 < h) fn(0, 0, w - w0, h - h0);
    }

    void upload_rect(int x, int y, int w, int h) {
        std::vector<u32> tmp((size_t)w * h);
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) tmp[yy * w + xx] = rgb555_to_rgba(shadow[(y + yy) * 1024 + x + xx]);
        upload_pixels(x, y, w, h, tmp.data());
    }

    static void fill_color(u32 c, float* col) {
        col[0] = (c & 0xFF) / 255.0f;
        col[1] = ((c >> 8) & 0xFF) / 255.0f;
        col[2] = ((c >> 16) & 0xFF) / 255.0f;
        col[3] = 0;
        if (!settings_true_color(g_settings)) for (int k = 0; k < 3; k++) col[k] = std::floor(col[k] * 255.0f / 8.0f) / 31.0f;
    }

    void fill(int x, int y, int w, int h, u32 c) override {
        flush();
        if (w <= 0 || h <= 0) return;
        gpu_vram_touch(x, y, w, h);
        u16 p = (u16)(((c & 0xFF) >> 3) | (((c >> 11) & 0x1F) << 5) | (((c >> 19) & 0x1F) << 10));
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) shadow[((y + yy) & 511) * 1024 + ((x + xx) & 1023)] = p;
        split(x, y, w, h, [&](int a, int b, int cw, int ch) { ai_mark(a, b, a + cw - 1, b + ch - 1, false); });
        float col[4];
        fill_color(c, col);
        split(x, y, w, h, [&](int a, int b, int cw, int ch) { fill_rect(a, b, cw, ch, col); });
    }

    void vram_write(int x, int y, int w, int h, const u16* data, const GpuDrawState& st) override {
        flush();
        gpu_vram_touch(x, y, w, h);
        u16 m = st.set_mask ? 0x8000 : 0;
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) {
                u16& d = shadow[((y + yy) & 511) * 1024 + ((x + xx) & 1023)];
                if (st.check_mask && (d & 0x8000)) continue;
                d = data[yy * w + xx] | m;
            }
        if (!st.check_mask) split(x, y, w, h, [&](int a, int b, int cw, int ch) { ai_mark(a, b, a + cw - 1, b + ch - 1, false); });
        split(x, y, w, h, [&](int a, int b, int cw, int ch) { upload_rect(a, b, cw, ch); });
    }

    void vram_copy(int sx, int sy, int dx, int dy, int w, int h, const GpuDrawState& st) override {
        // a copy onto itself without the mask bit changes no pixel (the game does a 2x1 one twice a frame): no flush,
        // and no resolve of the whole multisampled target
        if (sx == dx && sy == dy && !st.set_mask) return;
        flush();
        gpu_vram_touch(dx, dy, w, h);
        // keep the CPU copy coherent
        std::vector<u16> tmp((size_t)w * h);
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) tmp[yy * w + xx] = shadow[((sy + yy) & 511) * 1024 + ((sx + xx) & 1023)];
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) {
                u16& d = shadow[((dy + yy) & 511) * 1024 + ((dx + xx) & 1023)];
                if (st.check_mask && (d & 0x8000)) continue;
                d = tmp[yy * w + xx] | (st.set_mask ? 0x8000 : 0);
            }
        bool gpu = false; // what the GPU drew moves with the copy
        split(sx, sy, w, h, [&](int a, int b, int cw, int ch) { gpu |= ai_drawn(a, b, a + cw - 1, b + ch - 1); });
        if (gpu || !st.check_mask) split(dx, dy, w, h, [&](int a, int b, int cw, int ch) { ai_mark(a, b, a + cw - 1, b + ch - 1, gpu); });
        sync_copy();
        bool wraps = sx + w > 1024 || sy + h > 512 || dx + w > 1024 || dy + h > 512;
        if (wraps) {
            split(dx, dy, w, h, [&](int a, int b, int cw, int ch) { upload_rect(a, b, cw, ch); });
            return;
        }
        copy_rect(sx, sy, dx, dy, w, h);
    }

    void vram_read(int x, int y, int w, int h) override {
        flush();
        gpu_vram_touch(x, y, w, h); // the copy is brought up to date with what was drawn
        split(x, y, w, h, [&](int a, int b, int cw, int ch) { download(a, b, cw, ch); });
    }

    void rescale() {
        flush();
        gpu_vram_touch(0, 0, 1024, 512);
        download(0, 0, 1024, 512);
        create_targets(render_scale(), aa_samples(settings_aa(g_settings)));
        memset(dirty, 0, sizeof dirty);
        any_dirty = false;
        upload_rect(0, 0, 1024, 512);
    }

    // ------------------------------------------------------------ in-between frames (interp.cpp)
    bool interp_supported() const override { return true; }
    bool wide2d() const override { return true; }
    void interp_tri(const VertexF* v, int flags, const GpuDrawState& st) override { tri_f(v, flags, st); }
    void interp_rect(float x, float y, s32 w, s32 h, u8 r, u8 g, u8 b, u8 u0, u8 v0, int flags, const GpuDrawState& st, bool fx, bool fy) override {
        rect_f(x, y, w, h, r, g, b, u0, v0, flags, st, fx, fy);
    }
    void interp_line(const VertexF& a, const VertexF& b, int flags, const GpuDrawState& st) override { line_f(a, b, flags, st); }

    void interp_fill(int x, int y, int w, int h, u32 c) override { // like fill(), without touching VRAM
        flush();
        if (w <= 0 || h <= 0) return;
        float col[4];
        fill_color(c, col);
        split(x, y, w, h, [&](int a, int b, int cw, int ch) { fill_rect(a, b, cw, ch, col); });
        batch_kind = -1;
    }

    // ------------------------------------------------------------ the picture on screen
    // once per shown vblank, before present() or interp_present(): in-between frames (frame_rate above the
    // game's own) take present()'s place, and the xBR cache / AI pictures still need their frame count and budget
    void next_frame() override {
        flush();
        if (targets_stale()) rescale();
        xc_next_frame();
    }

    void present(const DisplayInfo& d) override {
        flush();
        if (targets_stale()) rescale();
        static int dump_at = getenv("TB_VRAM_DUMP") ? atoi(getenv("TB_VRAM_DUMP")) : -1, presents = 0;
        if (++presents == dump_at) { // debugging aid: CPU copy and downsampled GPU copy of VRAM
            std::string dir = getenv("TB_SHOT_DIR") ? getenv("TB_SHOT_DIR") : g_base_dir;
            std::vector<u32> px(1024 * 512);
            for (int i = 0; i < 1024 * 512; i++) px[i] = rgb555_to_rgba(shadow[i]) | 0xFF000000u;
            write_png(dir + PATH_SEP "vram_cpu.png", (const u8*)px.data(), 1024, 512, 4096);
            download(0, 0, 1024, 512);
            for (int i = 0; i < 1024 * 512; i++) px[i] = rgb555_to_rgba(shadow[i]) | 0xFF000000u;
            write_png(dir + PATH_SEP "vram_gpu.png", (const u8*)px.data(), 1024, 512, 4096);
        }
        if (d.depth24) {
            // 24-bit (FMV) frames come from CPU uploads, so the CPU copy is exact
            frame24.resize((size_t)d.w * d.h);
            const u8* bytes = (const u8*)shadow;
            for (int y = 0; y < d.h; y++) {
                int row = ((d.y + y) & 511) * 2048;
                for (int x = 0; x < d.w; x++) {
                    int o = d.x * 2 + x * 3;
                    frame24[y * d.w + x] = bytes[row + (o & 2047)] | (bytes[row + ((o + 1) & 2047)] << 8) | (bytes[row + ((o + 2) & 2047)] << 16) | 0xFF000000u;
                }
            }
            platform_present_movie(frame24.data(), d.w, d.h, d.w, d.enabled);
            return;
        }
        show_vram(d);
    }
};
