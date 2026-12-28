// gpu.cpp - GPU command processor (GP0/GP1), VRAM transfers and display state.
// Drawing is delegated to a Renderer (software reference or SDL GPU with upscaling).
#include "psx.h"
#include "game/hd/scene/scene_drawing.h"
#include "game/online/snapshot.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/tests/hd_left.h"
#include "game/hd/models/hd_scene.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <array>
#include <unordered_map>

static u16* s_vram;           // CPU-visible copy of VRAM (1024x512, 15-bit)
Renderer* g_renderer;

static GpuDrawState st;
static u32 s_e1;              // last GP0(E1) value
static s16 s_offx, s_offy;
static bool s_tex_disable_allowed;

// display
static u32 s_disp_x, s_disp_y, s_hrange = 0xC60260, s_vrange = 0x3FC10, s_dmode;
u32 g_cycles_per_line = 2152, g_lines_per_frame = 263;   // NTSC until the game says otherwise (GP1(08h))

// GP1(08h), and 0 at a reset: the display mode, and with its bit 3 the video timing (PAL 50 Hz / NTSC 60 Hz).
// The timing is part of what the game computes (cycles a frame), so a reset puts it back to NTSC like the
// rest of the GPU: online every machine then switches to PAL at the same frame, when the game asks.
static void set_display_mode(u32 mode) {
    s_dmode = mode;
    const bool pal = (s_dmode & 0x08) != 0;
    const u32 cpl = pal ? 2168 : 2152, lpf = pal ? 314 : 263;
    if (cpl != g_cycles_per_line || lpf != g_lines_per_frame) {
        g_cycles_per_line = cpl;
        g_lines_per_frame = lpf;
        plog("gpu: %s video mode, %u lines a frame (%.2f Hz)\n", pal ? "PAL" : "NTSC", lpf, (double)CPU_HZ / (double)cycles_per_frame());
    }
}
static bool s_disp_off = true;
static u64 s_flips; // frames the game has shown (display start moved)
u64 gpu_flips() { return s_flips; }
static void w2_vblank(); // widescreen 2D (below)
static void text_flush(); // a line of letters held (below)
static void w2_flip();
static void w2_flush(bool world = false);
static u32 s_dma_dir;
static bool s_irq;
static u32 s_field;

// command assembly
static u32 s_cmd[64];
static u32 s_cmd_at[64]; // where in RAM each word came from, 0 not known
u32 g_gpu_word_at;
static int s_cmd_len, s_cmd_need;
static bool s_polyline;

// CPU -> VRAM transfer
static bool s_upload;
static int s_up_x, s_up_y, s_up_w, s_up_h, s_up_n, s_up_total;
static std::vector<u16> s_up_buf;
// VRAM -> CPU transfer
static bool s_download;
static int s_dn_x, s_dn_y, s_dn_w, s_dn_h, s_dn_i, s_dn_total;
static u32 s_gpuread;

// VRAM as the game's commands alone make it: uploads, fills and copies, nothing drawn. s_vram is not the same on
// every machine of an online session: the renderer puts what it drew (at its own scale) into it, and online each
// machine leaves out the other players' views. A game read of VRAM that differs makes the games diverge (Bomb-Ball:
// debris takes its colours from 16 VRAM pixels), so in a session the game reads from here.
static u16* s_vram_shared;
static bool s_dn_shared;      // the read under way comes from s_vram_shared

static u16& shared_px(int x, int y) { return s_vram_shared[(y & 511) * 1024 + (x & 1023)]; }

static void shared_fill(int x, int y, int w, int h, u32 c) { // as the renderers fill: no mask bits
    const u16 p = (u16)(((c & 0xFF) >> 3) | (((c >> 11) & 0x1F) << 5) | (((c >> 19) & 0x1F) << 10));
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) shared_px(x + xx, y + yy) = p;
}

static void shared_write(int x, int y, int w, int h, const u16* data) {
    const u16 m = st.set_mask ? 0x8000 : 0;
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) {
            u16& d = shared_px(x + xx, y + yy);
            if (!(st.check_mask && (d & 0x8000))) d = data[yy * w + xx] | m;
        }
}

static void shared_copy(int sx, int sy, int dx, int dy, int w, int h) {
    std::vector<u16> tmp((size_t)w * h);
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) tmp[(size_t)yy * w + xx] = shared_px(sx + xx, sy + yy);
    shared_write(dx, dy, w, h, tmp.data());
}

u16* gpu_vram() { return s_vram; }

// by 64 x 64 words
static u32 s_touch[8][16], s_touch_now = 1;
void gpu_vram_touch(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    s_touch_now++;
    const bool all = x < 0 || y < 0 || x + w > 1024 || y + h > 512; // one that wraps round
    for (int j = all ? 0 : y >> 6; j <= (all ? 7 : (y + h - 1) >> 6); j++)
        for (int i = all ? 0 : x >> 6; i <= (all ? 15 : (x + w - 1) >> 6); i++) s_touch[j][i] = s_touch_now;
}
u32 gpu_vram_now() { return s_touch_now; }
u32 gpu_vram_changed(int x, int y, int w, int h) {
    u32 at = 0;
    for (int j = y >> 6; j <= (y + h - 1) >> 6; j++)
        for (int i = x >> 6; i <= (x + w - 1) >> 6; i++) at = std::max(at, s_touch[j & 7][i & 15]);
    return at;
}
const u16* gpu_vram_shared() { return s_vram_shared; }

void gpu_init() {
    s_vram = new u16[1024 * 512];
    s_vram_shared = new u16[1024 * 512];
    gpu_power_on();
}

// everything as at power-on (GP1(00) below keeps VRAM and the rest): the soft reset that starts an online
// session; the renderer's own copy of VRAM is cleared too
void gpu_power_on() {
    memset(s_vram, 0, 1024 * 512 * 2);
    memset(s_vram_shared, 0, 1024 * 512 * 2);
    s_dn_shared = false;
    icons_vram_changed(); // the HD text / icon lookups keyed on the old VRAM are stale now
    hd_text_vram_changed();
    gpu_reset();
    s_tex_disable_allowed = false;
    s_field = 0;
    memset(s_cmd, 0, sizeof s_cmd);
    s_cmd_need = 0;
    s_polyline = false;
    s_up_x = s_up_y = s_up_w = s_up_h = s_up_n = s_up_total = 0;
    s_up_buf.clear();
    s_dn_x = s_dn_y = s_dn_w = s_dn_h = s_dn_i = s_dn_total = 0;
    s_gpuread = 0;
    if (g_renderer) {
        g_renderer->vram_write(0, 0, 1024, 512, s_vram, st);
        g_renderer->flush();
    }
}

// The hardware renderer in the software one's place as the game runs (launcher_link.cpp "hd": the HD graphics need it), on
// the game's thread between two frames: it starts from the VRAM the software one drew into. false: this machine has none
bool gpu_go_hardware() {
    if (g_settings.renderer == 1) return true;
    if (g_settings.no_hardware) return false;
    g_settings.renderer = 1;
    Renderer* r = renderer_create_hardware(s_vram);
    if (!r) {
        g_settings.renderer = 0;
        g_settings.no_hardware = true;
        return false;
    }
    delete g_renderer;
    g_renderer = r;
    interp_reset();
    plog("gpu: from the software renderer to the hardware one\n");
    return true;
}

void gpu_reset() {
    st = GpuDrawState{}; // not memset: icon must stay -1, or untextured primitives get drawn as glyphs
    st.clip_x2 = 1023; st.clip_y2 = 511;
    s_e1 = 0;
    s_offx = s_offy = 0;
    s_disp_x = s_disp_y = 0;
    s_hrange = 0xC60260; s_vrange = 0x3FC10;
    set_display_mode(0);   // NTSC timing again: every machine of an online session must count the same cycles a frame
    s_disp_off = true;
    s_dma_dir = 0;
    s_irq = false;
    s_cmd_len = 0;
    s_upload = s_download = false;
}

static u32 gpustat() {
    u32 v = s_e1 & 0x7FF;
    if (st.set_mask) v |= 1u << 11;
    if (st.check_mask) v |= 1u << 12;
    v |= 1u << 13;                         // interlace field (always "odd" when not interlaced)
    if (s_e1 & 0x800) v |= 1u << 15;
    v |= ((s_dmode >> 6) & 1) << 16;
    v |= (s_dmode & 3) << 17;
    v |= ((s_dmode >> 2) & 1) << 19;
    v |= ((s_dmode >> 3) & 1) << 20;
    v |= ((s_dmode >> 4) & 1) << 21;
    v |= ((s_dmode >> 5) & 1) << 22;
    if (s_disp_off) v |= 1u << 23;
    if (s_irq) v |= 1u << 24;
    v |= 1u << 26;                         // ready for command
    if (s_download) v |= 1u << 27;         // ready to send VRAM
    v |= 1u << 28;                         // ready for DMA block
    v |= s_dma_dir << 29;
    switch (s_dma_dir) {
    case 1: case 2: v |= 1u << 25; break;
    case 3: if (s_download) v |= 1u << 25; break;
    }
    // even/odd line: toggles per scanline (or per field when interlaced)
    u64 line = (cpu_now() / g_cycles_per_line) % g_lines_per_frame;
    bool interlaced = (s_dmode & 0x24) == 0x24;
    if (interlaced) { if (s_field) v |= 1u << 31; v &= ~(1u << 13); if (s_field) v |= 1u << 13; }
    else if (line & 1) v |= 1u << 31;
    if (line >= 240) v &= ~(1u << 31);
    return v;
}

DisplayInfo gpu_display() {
    static const int hres[4] = {256, 320, 512, 640};
    DisplayInfo d;
    d.x = (int)s_disp_x;
    d.y = (int)s_disp_y;
    d.w = (s_dmode & 0x40) ? 368 : hres[s_dmode & 3];
    int y1 = (int)(s_vrange & 0x3FF), y2 = (int)((s_vrange >> 10) & 0x3FF);
    int h = y2 - y1;
    if (h <= 0 || h > 256) h = 240;
    d.interlaced = (s_dmode & 0x24) == 0x24;
    d.h = d.interlaced ? h * 2 : h;
    d.depth24 = (s_dmode & 0x10) != 0;
    d.enabled = !s_disp_off;
    return d;
}

void gpu_vblank() {
    w2_vblank();
    s_field ^= 1;
    if (g_renderer) {
        static bool held = false;
        // an online session starting: the game runs ahead, the window keeps its picture (so does the restart after
        // a session, up to the main menu; a fast load: most frames)
        // a frame run to catch up with the input referee: not shown either (a PC too slow to draw every
        // frame shows fewer pictures and stays with the others)
        if (netplay_warping() || netplay_rushing() || platform_restart_hidden() || platform_loading_hold() || launcher_background()) {
            g_renderer->flush();
            platform_hold_frame();
            held = true;
        } else {
            if (held) interp_reset(); // nothing of the frames nobody saw is blended in
            held = false;
            DisplayInfo d = gpu_display();
            g_renderer->next_frame(); // xBR cache / AI upkeep, however the picture is shown
            if (!interp_present(d)) g_renderer->present(d); // frame_rate 60: an in-between frame instead
        }
    }
    extern u64 g_dbg_frames;
    icons_frame_start(g_dbg_frames + 1);
}

// ---------------------------------------------------------------- command helpers
static inline s32 sx11(u32 v) { return ((s32)(v << 21)) >> 21; }

static void set_texpage(u32 v) {
    // polygon texpage attribute (bits 0-8 and 11) or full E1 word
    s_e1 = (s_e1 & ~0x9FFu) | (v & 0x9FF);
    st.texpage = (u16)(s_e1 & 0x3FFF);
}


// ---------------------------------------------------------------- widescreen 2D (presentation only)
// The widescreen hack squeezes the 3D world's projected X (gte.cpp) and the picture is stretched to 16:9, so what the
// game draws in 2D came out a third too wide. Frames without 3D (menus, loading screens, movies) are shown at 4:3 in
// the middle of the picture (gpu_frame_flat, picture_size). In 3D frames the hardware renderer narrows the HUD by the
// same factor (GpuDrawState::w2k about w2c). A polygon or line is the 3D world's when two or more of its vertices are
// screen positions RTPS / RTPT produced, carried into its packet (Vertex::gte, PGXP by address; one alone is a mark
// the game put around a projected point); the rest, and every rectangle, is 2D. 2D primitives drawn one after another that touch (a string, an icon
// with its number) form a group. Groups are held until it is
// known what they are: when the 3D world goes on drawing in the same area they belong to it (shadows, sprites) and
// are narrowed about their own middle; otherwise (the frame ends, anything else is drawn) they are the HUD and keep
// their distance to the left or right edge of the drawing area when their middle is in that third, else to its
// middle. Primitives as wide as most of the area (fades, tints) and drawing areas that are not the screen or half of
// it (pictures drawn into VRAM for later use) stay as they are. Nothing emulated reads any of this; offline, a
// read-back of the frame would see the 2D where it is drawn.
struct W2Prim { u8 kind, n; bool fx, fy; int flags; Vertex v[4]; s32 w, h; u32 col; GpuDrawState ds; };
struct W2Group { size_t first; int x0, y0, x1, y1, mark; }; // its first primitive in s_w2, bounds (VRAM pixels, inclusive), g_hud_mark
enum { W2_POLY, W2_RECT, W2_LINE };
static std::vector<W2Prim> s_w2;           // 2D primitives of a 3D frame not drawn yet, in order
static std::vector<W2Group> s_w2g;         // their groups
static int s_w2_flat_run, s_w2_vbl;        // frames in a row without 3D; vblanks since the last frame
static bool s_w2_flat;                     // the frame shown has no 3D

static bool w2_frame3d() { return g_gte_mark_n[0] + g_gte_mark_n[1] >= 64; } // 3D for this frame or the last one

// a frame shown (or 4 vblanks without one: screens drawn in place): whether it had 3D, and the older marks make room
static void w2_flip() {
    s_w2_vbl = 0;
    g_gte_frame++; // PGXP: what RTPS / RTPT left before the last frame is stale
    hud_modern_frame();
    if (!g_wide2d) return;
    s_w2_flat_run = w2_frame3d() ? 0 : s_w2_flat_run + 1;
    s_w2_flat = s_w2_flat_run >= 2; // two in a row: one odd frame does not switch
    g_gte_mark_cur ^= 1;
    g_gte_mark_n[g_gte_mark_cur] = 0;
}

// the widescreen hack's squeeze of x (1: off; the pass then only makes the HUD smaller, hud_scale)
static bool w2_hack() { return g_gpu_widescreen_hack && g_gpu_widescreen_q16 < 65536; }
static float w2_narrow() { return w2_hack() ? g_gpu_widescreen_q16 / 65536.f : 1.f; }

bool gpu_frame_flat() { return g_wide2d && s_w2_flat && w2_hack(); }

static void w2_emit(const W2Prim& p) {
    const GpuDrawState& ds = p.ds;
    if (p.kind == W2_RECT) {
        const Vertex& a = p.v[0];
        if (g_interp_on) interp_rec_rect(a.x, a.y, p.w, p.h, p.col, a.u, a.v, p.flags, ds, p.fx, p.fy);
        g_renderer->rect(a.x, a.y, p.w, p.h, (u8)p.col, (u8)(p.col >> 8), (u8)(p.col >> 16), a.u, a.v, p.flags, ds, p.fx, p.fy);
        return;
    }
    if (p.kind == W2_LINE) {
        if (g_interp_on) interp_rec_line(p.v[0], p.v[1], p.flags, ds);
        g_renderer->line(p.v[0], p.v[1], p.flags, ds);
        return;
    }
    auto big = [](const Vertex& a, const Vertex& b, const Vertex& c) {
        s32 minx = std::min(a.x, std::min(b.x, c.x)), maxx = std::max(a.x, std::max(b.x, c.x));
        s32 miny = std::min(a.y, std::min(b.y, c.y)), maxy = std::max(a.y, std::max(b.y, c.y));
        return (maxx - minx) >= 1024 || (maxy - miny) >= 512;
    };
    if (g_interp_on) interp_rec_poly(p.v, p.n, p.flags, ds);
    if (!big(p.v[0], p.v[1], p.v[2])) g_renderer->triangle(p.v, p.flags, ds);
    if (p.n == 4) {
        Vertex t[3] = {p.v[1], p.v[2], p.v[3]};
        if (!big(t[0], t[1], t[2])) g_renderer->triangle(t, p.flags, ds);
    }
}

// Per corner or edge of the drawing area, the pivots that put the largest group the game still draws there itself at the
// port's HUD's margin from the edges; the other groups there move with it.
struct W2Corner { float px, py, cx, cy; int area; };
static std::vector<W2Corner> s_w2_corners;

static void w2_anchor(const W2Group& gr, float left, float w, float top, float h, float& pivot, float& pivoty) {
    const float mid = (gr.x0 + gr.x1 + 1) * 0.5f, midy = (gr.y0 + gr.y1 + 1) * 0.5f;
    pivot = mid - left < w / 3 ? left : mid - left > w * 2 / 3 ? left + w : left + w / 2;
    pivoty = midy - top < h / 3 ? top : midy - top > h * 2 / 3 ? top + h : top + h / 2;
}

// In a battle the HUD sits at the edges: every piece of it reaches into the outer fifth of the drawing area (radar,
// pod, health and ammo, timer, the radar's marks). A group that does not is something the game draws over the battle
// after the world: the READY / GO!! banner, dirt, sparks and glows. It is narrowed about its own middle, and hud_scale
// and the HUD's margins do not move it. The markers at a unit's place (the target ring) are not guessed: hud_source.cpp
// knows them (W2Group::mark).
static bool w2_marker(const W2Group& gr, float left, float w, float top, float h) {
    if (!hud_battle()) return false;
    return gr.x0 >= left + w / 5 && gr.x1 + 1 <= left + w * 4 / 5 && gr.y0 >= top + h / 5 && gr.y1 + 1 <= top + h * 4 / 5;
}

static void w2_corners(float left, float w, float top, float h, float kx, float ky) {
    s_w2_corners.clear();
    float mx, my;
    if (!hud_battle() || !hud_modern_margin((int)w, (int)h, mx, my)) return;
    for (const W2Group& gr : s_w2g) {
        if ((gr.x1 - gr.x0 + 1) * 5 >= w * 3) continue; // wide: drawn as it is
        if (gr.mark || w2_marker(gr, left, w, top, h)) continue; // over a unit: not the HUD
        float px, py;
        w2_anchor(gr, left, w, top, h, px, py);
        const int area = (gr.x1 - gr.x0 + 1) * (gr.y1 - gr.y0 + 1);
        float cx = px, cy = py;
        if (kx < 0.999f && px == left) cx = (left + mx - gr.x0 * kx) / (1 - kx);
        if (kx < 0.999f && px == left + w) cx = (left + w - mx - (gr.x1 + 1) * kx) / (1 - kx);
        if (ky < 0.999f && py == top) cy = (top + my - gr.y0 * ky) / (1 - ky);
        if (ky < 0.999f && py == top + h) cy = (top + h - my - (gr.y1 + 1) * ky) / (1 - ky);
        W2Corner* c = nullptr;
        for (W2Corner& e : s_w2_corners) if (e.px == px && e.py == py) c = &e;
        if (!c) { s_w2_corners.push_back({px, py, cx, cy, area}); continue; }
        if (area > c->area) { c->cx = cx; c->cy = cy; c->area = area; }
    }
}

static void w2_corner_pivots(float px, float py, float kx, float ky, float& cx, float& cy) {
    for (const W2Corner& e : s_w2_corners)
        if (e.px == px && e.py == py) { if (kx < 0.999f) cx = e.cx; if (ky < 0.999f) cy = e.cy; return; }
}

// draws what is held: in the world (narrowed about each group's middle) or the HUD (anchored to an edge or the middle)
static void w2_flush(bool in_world) {
    if (s_w2.empty()) return;
    // hud_scale: the battle HUD only (menus over a 3D scene, like the park map's frame, keep their shape)
    const float k = w2_narrow(), hs = hud_battle() ? std::clamp(g_settings.hud_scale, 50, 100) / 100.f : 1.f;
    const GpuDrawState& a = s_w2[0].ds; // one drawing area for all of them
    const float left = a.clip_x1, w = (float)(a.clip_x2 - a.clip_x1 + 1);
    const float top = a.clip_y1, h = (float)(a.clip_y2 - a.clip_y1 + 1);
    if (!in_world) w2_corners(left, w, top, h, k * hs, hs);
    for (size_t g = 0; g < s_w2g.size(); g++) {
        const W2Group& gr = s_w2g[g];
        const size_t end = g + 1 < s_w2g.size() ? s_w2g[g + 1].first : s_w2.size();
        const bool world = in_world || gr.mark || w2_marker(gr, left, w, top, h); // the world's: drawn on in it, or over it
        const float mid = (gr.x0 + gr.x1 + 1) * 0.5f, midy = (gr.y0 + gr.y1 + 1) * 0.5f;
        const float pivot = world ? mid : mid - left < w / 3 ? left : mid - left > w * 2 / 3 ? left + w : left + w / 2;
        // hud_scale: the HUD smaller, towards the top or bottom edge it is near (or the middle)
        const float pivoty = midy - top < h / 3 ? top : midy - top > h * 2 / 3 ? top + h : top + h / 2;
        const bool wide = (gr.x1 - gr.x0 + 1) * 5 >= w * 3; // pieces of a background or a bar across: as they are
        if (gpu_tracing())
            plog("  w2 %s %d: %d,%d-%d,%d anchor %.0f,%.0f\n", wide ? "wide" : world ? "world" : "hud", (int)(end - gr.first), gr.x0,
                 gr.y0, gr.x1, gr.y1, pivot, pivoty);
        // a piece the game draws itself in a corner or at an edge keeps the port's HUD's margin
        // there (w2_corners: every group of that corner moved alike)
        const float kx = k * hs;
        float cx = pivot, cy = pivoty;
        if (!world && !wide) w2_corner_pivots(pivot, pivoty, kx, hs, cx, cy);
        for (size_t i = gr.first; i < end; i++) {
            W2Prim& p = s_w2[i];
            if (!wide) {
                p.ds.w2k = world ? k : kx;
                p.ds.w2c = world ? pivot : cx;
                p.ds.w2m = gr.mark != 0;
                if (!world) {
                    p.ds.w2ky = hs;
                    p.ds.w2cy = cy;
                }
            }
            w2_emit(p);
        }
    }
    s_w2.clear();
    s_w2g.clear();
}

// a primitive ready to draw: now, or held with the 2D group it belongs to
static void w2_submit(const W2Prim& p) {
    s32 x0 = p.v[0].x, y0 = p.v[0].y, x1 = x0, y1 = y0;
    if (p.kind == W2_RECT) {
        x1 = x0 + p.w - 1;
        y1 = y0 + p.h - 1;
    } else {
        for (int k = 1; k < p.n; k++) {
            x0 = std::min(x0, p.v[k].x); x1 = std::max(x1, p.v[k].x);
            y0 = std::min(y0, p.v[k].y); y1 = std::max(y1, p.v[k].y);
        }
    }
    const GpuDrawState& ds = p.ds;
    const int aw = ds.clip_x2 - ds.clip_x1 + 1, ah = ds.clip_y2 - ds.clip_y1 + 1;
    bool live = g_wide2d && g_renderer->wide2d() && w2_frame3d() && ah >= 64;
    if (live) {
        const int dw = gpu_display().w; // the screen or half of it (split screen)
        live = std::abs(aw - dw) <= 16 || std::abs(aw * 2 - dw) <= 16;
    }
    int marked = 0; // the 3D world's own primitive: two or more vertices from RTPS / RTPT
    if (live && p.kind != W2_RECT && !g_gpu_flat2d)
        for (int k = 0; k < p.n && marked < 2; k++) marked += p.v[k].gte;
    const bool world = marked >= 2 && !g_hud_mark; // a marker's corners may land on marks: it keeps its own middle
    const bool same = !s_w2.empty() && ds.clip_x1 == s_w2[0].ds.clip_x1 && ds.clip_x2 == s_w2[0].ds.clip_x2 &&
                      ds.clip_y1 == s_w2[0].ds.clip_y1 && ds.clip_y2 == s_w2[0].ds.clip_y2;
    if (!live || world || (x1 - x0 + 1) * 5 >= aw * 3) {
        w2_flush(world && same); // the world drawing on in the same area: what was held is in it
        w2_emit(p);
        return;
    }
    if (!s_w2.empty() && (!same || s_w2.size() >= 1024)) w2_flush(false); // another area (split screen): the HUD
    if (!s_w2g.empty()) {
        W2Group& g = s_w2g.back();
        const int gap = std::max(4, aw / 40);
        // letters of one line stay together over the space between two words (CRATE HOG! at the end of a battle)
        const W2Prim& l = s_w2.back();
        const bool line = p.kind == W2_RECT && l.kind == W2_RECT && (p.flags & PF_TEXTURED) && p.flags == l.flags && p.h == l.h &&
                          p.v[0].y == l.v[0].y && ds.texpage == l.ds.texpage && ds.clut == l.ds.clut;
        const int gapx = line ? std::max(gap, 2 * p.h) : gap;
        if (g.mark == g_hud_mark && s_w2.size() - g.first < 256 && x0 <= g.x1 + gapx && x1 >= g.x0 - gapx && y0 <= g.y1 + gap && y1 >= g.y0 - gap) {
            g.x0 = std::min(g.x0, x0); g.y0 = std::min(g.y0, y0);
            g.x1 = std::max(g.x1, x1); g.y1 = std::max(g.y1, y1);
            s_w2.push_back(p);
            return;
        }
    }
    s_w2g.push_back(W2Group{s_w2.size(), x0, y0, x1, y1, g_hud_mark});
    s_w2.push_back(p);
}

// every vblank: draw what is left, follow the settings, count vblanks without a new frame
static void w2_vblank() {
    text_flush();
    w2_flush();
    const bool on = g_settings.widescreen_2d;
    if (on != g_wide2d) {
        g_wide2d = on;
        g_gte_mark_n[0] = g_gte_mark_n[1] = 0;
        s_w2_flat_run = 0;
        s_w2_flat = false;
    }
    g_pgxp = settings_pgxp(g_settings);
    if (++s_w2_vbl >= 4) w2_flip();
}

// PGXP: vertices at a screen position RTPS / RTPT gave lately take their sub-pixel place; with all of them found the
// polygon also gets perspective. One found alone is not trusted (a 2D corner that happens to sit on a 3D vertex).
// at: the RAM address each corner's position came from (0 not known), xy: that word. A corner whose word was carried
// there from RTPS / RTPT is the 3D world's (Vertex::gte) and, with fine, takes its fine place; with all of them known
// the polygon also gets perspective. One alone is not moved: the game put the other corners around it with sums of
// whole pixels (a mark over a unit).
static void pgxp_apply(Vertex* v, int n, const u32* at, const u32* xy, bool fine) {
    const PgxpFine* e[4] = {};
    int found = 0;
    for (int k = 0; k < n; k++) if (at[k] && (e[k] = pgxp_at(at[k], xy[k]))) { v[k].gte = true; found++; }
    if (!fine || found < 2) return;
    for (int k = 0; k < n; k++) {
        if (!e[k]) continue;
        v[k].px = e[k]->dx;
        v[k].py = e[k]->dy;
        if (found == n) v[k].pw = e[k]->w;
    }
}

// ---------------------------------------------------------------- the port's font: lines set again
// Letters drawn in the port's font (hd_text.cpp: HdGlyph::vw) are held while they come one after another on one line (in either
// direction), then set
// with the font's own advances, to a quarter of a texel, the game's word gaps as one space of the font. A line around the middle
// of the drawing area stays centred there, any other keeps its left edge; all of it on the line's most common baseline.
struct TextLetter { W2Prim p; const HdGlyph* g; };
static std::vector<TextLetter> s_line;

static void text_flush() {
    if (s_line.empty()) return;
    // the game writes some lines right to left: in reading order (they are one batch, nothing between them)
    std::stable_sort(s_line.begin(), s_line.end(), [](const TextLetter& a, const TextLetter& b) { return a.p.v[0].x < b.p.v[0].x; });
    const HdGlyph& g0 = *s_line[0].g;
    const float space = hd_text_space(g0), closer = g0.vem * g0.vsq * 0.05f; // closer: what a line too long loses a letter
    // words: letters closer than a few pixels to the one before
    std::vector<int> word_of(s_line.size());
    int words = 0;
    float pen = 0;
    for (size_t i = 0; i < s_line.size(); i++) {
        if (i > 0) {
            const W2Prim& a = s_line[i - 1].p;
            const W2Prim& b = s_line[i].p;
            if (b.v[0].x - (a.v[0].x + a.w) > 3 * g0.vsq) words++;
        }
        word_of[i] = words;
    }
    const int x0 = s_line.front().p.v[0].x, x1 = s_line.back().p.v[0].x + s_line.back().p.w;
    const GpuDrawState ds = s_line[0].p.ds; // a copy: a longer translation makes the line grow
    const int cx = (ds.clip_x1 + ds.clip_x2 + 1) / 2, aw = ds.clip_x2 - ds.clip_x1 + 1;
    const bool centred = std::abs((x0 + x1) / 2 - cx) * 25 <= aw && (x1 - x0) * 2 < aw; // a label, a title: not a paragraph
    // the baseline: the most common bottom of the game's letters
    std::vector<int> bottoms;
    for (const TextLetter& t : s_line) bottoms.push_back(t.p.v[0].y + t.p.h);
    std::sort(bottoms.begin(), bottoms.end());
    int base = bottoms[0], best = 0;
    for (size_t i = 0, j; i < bottoms.size(); i = j) {
        for (j = i; j < bottoms.size() && bottoms[j] == bottoms[i]; j++) {}
        if ((int)(j - i) > best) { best = (int)(j - i); base = bottoms[i]; }
    }
    // the shown language (hd_text.cpp): a line of the game's English text set in the player's language instead, at the
    // same place, in letters like the game's first one
    bool translated = false;
    {
        std::string letters;
        for (const TextLetter& t : s_line) letters += t.g->code ? (char)t.g->code : '\1';
        if (const std::string* local = hd_text_translate(letters)) {
            std::vector<int> ids;
            bool ok = true;
            for (char c : *local)
                if (c != ' ') ok &= (ids.push_back(hd_text_like(s_line[0].p.ds.glyph, (u8)c, 0)), ids.back() >= 0);
            if (ok && !ids.empty()) {
                translated = true;
                const W2Prim first = s_line[0].p;
                s_line.clear();
                word_of.clear();
                words = 0;
                size_t k = 0;
                for (size_t i = 0; i < local->size(); i++) {
                    if ((*local)[i] == ' ') { if (!word_of.empty() && (i + 1 < local->size() && (*local)[i + 1] != ' ')) words++; continue; }
                    W2Prim p = first;
                    p.ds.glyph = (s16)ids[k++];
                    s_line.push_back({p, nullptr});
                    word_of.push_back(words);
                }
            }
            for (TextLetter& t : s_line) t.g = hd_text_glyph(t.p.ds.glyph); // new letters may have moved the list
        }
    }
    float total = words * space;
    for (size_t i = 0; i < s_line.size(); i++) total += s_line[i].g->vadv;
    float start = centred ? (x0 + x1) * 0.5f - total / 2 : (float)x0;
    // a translation longer than the room the game's drawing area leaves it: letters a little closer, and if that
    // is still too long the area widened for this line, so the whole word shows (the game's box is only where it
    // draws, nothing else is cut by it)
    float squeeze = 0;
    const float lo = (float)ds.clip_x1, hi = (float)(ds.clip_x2 + 1);
    auto fits = [&] { return start >= lo && start + total <= hi; };
    if (translated && !fits() && s_line.size() > 1) {
        squeeze = closer;
        total -= squeeze * (s_line.size() - 1);
        start = centred ? (x0 + x1) * 0.5f - total / 2 : (float)x0;
    }
    // a left-set translation longer than the English line: centred on where the English was, and its right end no
    // further than a few pixels past the English one (the game may draw something right after it, HOME's tiles)
    if (translated && !centred && total > x1 - x0) {
        if (!squeeze && s_line.size() > 1) { squeeze = closer; total -= squeeze * (s_line.size() - 1); }
        start = (x0 + x1) * 0.5f - total / 2;
        start = std::min(start, x1 + 4.f - total);
        start = std::max(start, lo);
    }
    const bool widen = translated && !fits();
    for (size_t i = 0; i < s_line.size(); i++) {
        if (i > 0 && word_of[i] != word_of[i - 1]) pen += space;
        W2Prim p = s_line[i].p;
        const HdGlyph& g = *s_line[i].g;
        if (widen) {
            p.ds.clip_x1 = (s16)std::min<int>(p.ds.clip_x1, (int)std::floor(start));
            p.ds.clip_x2 = (s16)std::max<int>(p.ds.clip_x2, (int)std::ceil(start + total));
        }
        const int q = (int)std::lround((start + pen) * 4); // the pen, quarters of a texel
        const float adv = g.vadv;
        p.v[0].x = (q >> 2) - g.vleft;
        p.v[0].y = base - 1 - g.vbase; // the game's letters end a texel of rim below their baseline
        p.w = g.vw;
        p.h = g.vh;
        p.ds.glyph = (s16)hd_text_like(p.ds.glyph, g.code, q & 3); // may move the list g is in
        for (TextLetter& t : s_line) t.g = hd_text_glyph(t.p.ds.glyph);
        pen += adv - squeeze;
        w2_submit(p);
    }
    s_line.clear();
}

// a sprite of a letter the port's font draws: held for its line (true), or anything else: the line before goes out first
static bool text_take(const W2Prim& p) {
    const HdGlyph* g = p.kind == W2_RECT && p.ds.glyph >= 0 ? hd_text_glyph(p.ds.glyph) : nullptr;
    if (!g || !g->vw) { text_flush(); return false; }
    if (!s_line.empty()) {
        const W2Prim& a = s_line.back().p;
        const HdGlyph& ga = *s_line.back().g;
        const bool same = ga.font == g->font && ga.vsq == g->vsq &&
                          std::abs((2 * a.v[0].y + a.h) - (2 * p.v[0].y + p.h)) <= std::max(a.h, p.h) && // overlapping rows
                          std::max(p.v[0].x - (a.v[0].x + a.w), a.v[0].x - (p.v[0].x + p.w)) < 3 * a.h && a.ds.clip_x1 == p.ds.clip_x1 &&
                          a.ds.clip_y1 == p.ds.clip_y1 && a.flags == p.flags && a.col == p.col;
        if (!same) text_flush();
    }
    s_line.push_back({p, g});
    return true;
}

// The HD look's depth (Renderer::hd_view): the view being drawn has it from its backdrop to the end of its list
static bool s_deep, s_veil; // s_veil: between gpu_hd_veil()'s two calls: what is seen through hides nothing
enum { DEEP_LOOSE = 2, DEEP_STRIP = 4, DEEP_MODEL = 0x10000 }; // hd_thing: faces of nothing known; the bushes below the rim; + a model's number
static GpuDrawState hd_deep(const GpuDrawState& s, HdDeep how, int thing) {
    GpuDrawState ds = s;
    ds.hd_deep = !s_deep ? DEEP_OFF : s_veil && how == DEEP_SOLID ? DEEP_SEEN : how;
    ds.hd_thing = s_deep ? thing : 0;
    return ds;
}
void gpu_hd_list() { s_deep = false; }

// Before the first packet of a see-through model and after its last (hd_src_veil)
void gpu_hd_veil(bool begin) {
    s_veil = begin;
    if (g_gpu_skip_draw || !g_renderer->hd()) return;
    text_flush();
    w2_flush(true);
    g_renderer->hd_veil(begin, st);
    if (g_interp_on) interp_rec_veil(begin, st);
}

// The HD trial's effects that are drawn before or after a packet (hd_effect.cpp)
static void hd_effect_parts(const std::vector<HdEffectPart>& parts, const HdVertex* v, const HdVertex* was, int thing) {
    if (parts.empty()) return;
    w2_flush(true);
    GpuDrawState ds = hd_deep(st, DEEP_SEEN, thing);
    for (const HdEffectPart& p : parts) {
        ds.texpage = (u16)((st.texpage & ~0x60) | (p.how == 1 ? 1 : 2) << 5);
        const bool semi = p.how == 1 || p.how == 2;
        const float over = p.how == 3 ? p.a : p.how == 4 ? -1.f : 0;
        if (p.solid >= 0) {
            g_renderer->hd_shown(hd_fx_solid(p.solid), (float)s_offx, (float)s_offy, ds);
            if (g_interp_on) interp_rec_shown(hd_fx_solid(p.solid), (float)s_offx, (float)s_offy, ds);
            continue;
        }
        g_renderer->hd_model(v + p.from, p.n, (float)s_offx, (float)s_offy, ds, semi, over);
        if (g_interp_on) interp_rec_model({v + p.from, v + p.from + p.n}, (float)s_offx, (float)s_offy, ds, semi, over, p.ground ? was + p.from : nullptr);
    }
}
void gpu_hd_fx(u32 addr, bool before) {
    if (g_gpu_skip_draw || !g_renderer->hd()) return;
    const HdVertex *v, *was;
    const std::vector<HdEffectPart>& parts = hd_fx_draw(addr, before, v, was);
    hd_effect_parts(parts, v, was, DEEP_ON_GROUND);
}

// The HD trial (hd_world.h): before the first face of a model, ink behind all of it: every face it has in this list grown
// by the ink's width. The model covers the inside, so the ink shows around it only; what the game draws later, being
// nearer, covers the ink as it covers the model.
// `crown`: once more behind a tree's crown alone, over the trunk
static struct { float x0, y0, x1, y1; } s_crown; // the tree crown being drawn, on the screen
static void hd_buddy(int which, int view, const GpuDrawState& st) { // a part of a buddy, with the line around it
    const HdBuddy* b = hd_model_shown(which, hd_ink() * gpu_display().h / 240.f, view);
    if (!b || !g_renderer->hd_buddy(*b, (float)s_offx, (float)s_offy, st)) return;
    if (g_interp_on) interp_rec_buddy(*b, s_offx, s_offy, st);
}

// Apples, lemons and blue flowers. The game has them in the picture of a tree's crown, five in each tile of 64 x 64 (six
// flowers): a ball or a flower of the port's own at each of these places, where the crown's faces of this list have it. They bend with the crown and go with it.
struct Fruit { // on the screen: lines
    float x, y, r;
    u32 on, after;    // the face it is on; it is drawn after that packet, the last of its crown's faces under it
    bool there, gone; // its face is drawn; a face of another tree has covered it since
    float w;          // how far away
    float m[4];       // lines for a texel on its face: x along u and v, y along u and v
    int which;        // of the places in the picture
};
struct FlowerAt { float at[2], petal[3][2]; }; // texels: the yellow middle, the blue petals
static const FlowerAt FLOWERS[6] = {
    {{15.5f, 16.3f}, {{10, 13}, {19.5f, 13}, {14.3f, 21.5f}}}, {{46, 17.3f}, {{42, 14}, {50.5f, 14}, {45, 22}}},
    {{20, 33}, {{14, 32.7f}, {23, 27.7f}, {22, 38.3f}}}, {{42, 35.3f}, {{36.3f, 34.8f}, {45, 30}, {44, 40.5f}}},
    {{15.3f, 51.6f}, {{16, 46}, {10.5f, 55}, {19.7f, 55}}}, {{50.4f, 53.4f}, {{51, 47.8f}, {46.3f, 56.7f}, {55.5f, 56.7f}}}};
struct Fruits { std::vector<Fruit> all; struct Face { float x0, y0, x1, y1; u32 addr; }; std::vector<Face> faces; };
static std::unordered_map<int, Fruits> s_fruits; // by tree: the faces of two trees that touch come mixed

static void fruit_face(std::vector<Fruit>& o, u32 addr, const VertexF* f, const u32* uv, int n, float narrow, bool flowers) {
    static const float AT[5][2] = {{13.4f, 17.6f}, {44.2f, 30.6f}, {21.3f, 35.6f}, {51.2f, 48.4f}, {13.4f, 50.5f}};
    int u0 = 255, v0 = 255;
    for (int k = 0; k < n; k++) { u0 = std::min<int>(u0, uv[k] & 255); v0 = std::min<int>(v0, uv[k] >> 8 & 255); }
    for (int t = 0; t + 2 < n; t++) {
        float u[3], v[3], x[3], y[3];
        for (int k = 0; k < 3; k++) {
            u[k] = (float)((int)(uv[t + k] & 255) - (u0 & 192)); v[k] = (float)((int)(uv[t + k] >> 8 & 255) - (v0 & 192));
            x[k] = f[t + k].x / narrow; y[k] = f[t + k].y;
        }
        const float bu = u[1] - u[0], bv = v[1] - v[0], cu = u[2] - u[0], cv = v[2] - v[0], det = bu * cv - bv * cu;
        if (std::fabs(det) < 40) continue; // the plain top, painted with one row
        // lines for a texel, the way the picture is seen least from the side
        const float xu = ((x[1] - x[0]) * cv - (x[2] - x[0]) * bv) / det, xv = ((x[2] - x[0]) * bu - (x[1] - x[0]) * cu) / det;
        const float yu = ((y[1] - y[0]) * cv - (y[2] - y[0]) * bv) / det, yv = ((y[2] - y[0]) * bu - (y[1] - y[0]) * cu) / det;
        const float e = xu * xu + xv * xv + yu * yu + yv * yv, d = xu * yv - xv * yu, size = std::sqrt((e + std::sqrt(std::max(0.f, e * e - 4 * d * d))) / 2);
        for (int i = 0; i < (flowers ? 6 : 5); i++) {
            const float* a = flowers ? FLOWERS[i].at : AT[i];
            const float b1 = ((a[0] - u[0]) * cv - (a[1] - v[0]) * cu) / det, b2 = (bu * (a[1] - v[0]) - bv * (a[0] - u[0])) / det, b0 = 1 - b1 - b2;
            if (b0 < 0 || b1 < 0 || b2 < 0 || (t && b0 == 0)) continue;
            const float px = b0 * x[0] + b1 * x[1] + b2 * x[2], py = b0 * y[0] + b1 * y[1] + b2 * y[2];
            if (std::any_of(o.begin(), o.end(), [&](const Fruit& q) { return q.which == i && std::fabs(q.x - px) + std::fabs(q.y - py) < 0.5f; })) continue; // on the edge of two faces
            o.push_back({px, py, std::sqrt(std::sqrt(std::fabs(d)) * size), addr, addr, false, false, 1 / (b0 / f[t].w + b1 / f[t + 1].w + b2 / f[t + 2].w), {xu, xv, yu, yv}, i});
        }
    }
}

static void fruit_place(Fruits& f) { // all of a tree's of one size, and when each is drawn: what comes later and is nearer covers it
    if (f.all.empty()) return;
    std::vector<float> size;
    for (const Fruit& a : f.all) size.push_back(a.r);
    std::nth_element(size.begin(), size.begin() + (std::ptrdiff_t)size.size() / 2, size.end());
    for (Fruit& a : f.all) {
        a.r = size[size.size() / 2] * 7.2f;
        const float k = a.r * 1.2f;
        for (const Fruits::Face& c : f.faces) if (c.x0 < a.x + k && c.x1 > a.x - k && c.y0 < a.y + k && c.y1 > a.y - k) a.after = c.addr;
    }
    std::sort(f.all.begin(), f.all.end(), [](const Fruit& a, const Fruit& b) { return a.y < b.y; });
}

// Three round petals and a yellow middle, flat on the crown: they lean as its face does
static void flower_shape(const Fruit& f, float line, float narrow, std::vector<HdVertex>& v) {
    static const float R = 3.8f, HEART = 3.1f, IN = 0.92f, PI = std::acos(-1.f);
    const FlowerAt& w = FLOWERS[f.which];
    auto disc = [&](const float (&c)[2], float r, bool ink, const float (&dark)[3], const float (&pale)[3]) { // eight-sided, in two plain halves
        float p[8][2], mid[2];
        auto put = [&](float u, float t, float (&o)[2]) { o[0] = f.x + f.m[0] * (u - w.at[0]) + f.m[1] * (t - w.at[1]); o[1] = f.y + f.m[2] * (u - w.at[0]) + f.m[3] * (t - w.at[1]); };
        put(c[0], c[1], mid);
        for (int k = 0; k < 8; k++) {
            const float a = PI / 4 * (k + 0.5f);
            put(c[0] + r * std::cos(a), c[1] + r * std::sin(a), p[k]);
            if (!ink) continue;
            const float x = p[k][0] - mid[0], y = p[k][1] - mid[1], l = std::max(0.01f, std::hypot(x, y)); // wider by the line on the screen, however it leans
            p[k][0] += x / l * line; p[k][1] += y / l * line;
        }
        for (int k = 0; k < 8; k++) {
            const float x = (p[k][0] + p[(k + 1) & 7][0]) / 2 - mid[0], y = (p[k][1] + p[(k + 1) & 7][1]) / 2 - mid[1];
            const float (&q)[3] = x + 2 * y < 0 ? pale : dark;
            for (const float (*a)[2] : {&mid, &p[k], &p[(k + 1) & 7]}) v.push_back({(*a)[0] * narrow - s_offx, (*a)[1] - s_offy, f.w, (u8)q[0], (u8)q[1], (u8)q[2]});
        }
    };
    static const float INK[3] = {13, 13, 14}, BLUE[3] = {58, 124, 220}, SKY[3] = {92, 176, 250}, AMBER[3] = {246, 164, 0}, SUN[3] = {252, 220, 24};
    float petal[3][2]; // a little closer in than in the picture: the line around them takes room
    for (int k = 0; k < 3; k++) for (int i = 0; i < 2; i++) petal[k][i] = w.at[i] + (w.petal[k][i] - w.at[i]) * IN;
    for (const auto& p : petal) disc(p, R, true, INK, INK);
    for (const auto& p : petal) disc(p, R, false, BLUE, SKY);
    disc(w.at, HEART, true, INK, INK);
    disc(w.at, HEART, false, AMBER, SUN);
}

static void hd_scenery_tone(u8& r, u8& g, u8& b) { if (hd_env_toned() && !hd_ground_virtual()) hd_env_tone(r, g, b, 0.5f); }
static void fruit_draw(const GpuDrawState& st, const std::vector<Fruit>& all, u32 after, int kind, float narrow) { // an eight-sided ball in plain colours, a black line around it
    static const float COLOUR[2][3] = {{222, 62, 32}, {247, 220, 0}}, RING[4][2] = {{0.38f, -0.92f}, {0.92f, -0.4f}, {0.92f, 0.4f}, {0.38f, 0.92f}}; // radius, height
    const float tilt = 0.72f, up = 0.69f, pi = std::acos(-1.f); // seen from above, as the game's camera does
    const float R = all[0].r, line = std::max(R * 0.16f, hd_ink() * gpu_display().h / 240.f * 0.8f);
    const float close = 1 - 3 * R / gpu_display().h; // times how far away its face is: it stands out of it
    std::vector<HdVertex> v;
    for (const Fruit& f : all) {
        if (f.after != after || f.gone) continue;
        if (kind == ON_CROWN_FLOWERS) { flower_shape(f, line * 0.8f, narrow, v); continue; }
        auto tri = [&](const float (&p)[3][2], float light, bool ink) {
            const float* c = COLOUR[kind - 1];
            for (const auto& q : p)
                v.push_back({(f.x + q[0]) * narrow - s_offx, f.y + q[1] - s_offy, f.w * close, (u8)(ink ? 13 : c[0] * light), (u8)(ink ? 13 : c[1] * light), (u8)(ink ? 14 : c[2] * light)});
        };
        for (int k = 0; k < 16; k++) { // round enough at this size, whatever the ball's outline
            const float a = pi / 8 * k, b = pi / 8 * (k + 1), l = R * 0.97f + line, p[3][2] = {{0, 0}, {l * std::cos(a), l * std::sin(a)}, {l * std::cos(b), l * std::sin(b)}};
            tri(p, 1, true);
        }
        auto at = [&](int ring, int k, float (&o)[2]) {
            const float a = pi / 4 * (k + 0.5f), r = RING[ring][0] * R, h = RING[ring][1] * R;
            o[0] = r * std::cos(a); o[1] = -(h * tilt) + r * std::sin(a) * up;
        };
        auto face = [&](const float (&a)[2], const float (&b)[2], const float (&c)[2], const float (&d)[2], float light) {
            const float p[3][2] = {{a[0], a[1]}, {b[0], b[1]}, {c[0], c[1]}}, q[3][2] = {{c[0], c[1]}, {b[0], b[1]}, {d[0], d[1]}};
            tri(p, light, false); tri(q, light, false);
        };
        for (int ring = 0; ring < 3; ring++) for (int k = 0; k < 8; k++) {
            float a[2], b[2], c[2], d[2];
            at(ring, k, a); at(ring, k + 1, b); at(ring + 1, k, c); at(ring + 1, k + 1, d);
            if ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) <= 0) continue; // from behind
            const float w = pi / 4 * (k + 1), slope = ring == 0 ? -0.6f : ring == 1 ? 0.f : 0.6f;
            face(a, b, c, d, std::clamp(0.8f + 0.2f * (-0.75f * std::cos(w)) + 0.22f * slope, 0.55f, 1.f));
        }
        float a[8][2];
        for (int k = 0; k < 8; k++) at(3, k, a[k]);
        for (int k = 2; k < 8; k++) { const float p[3][2] = {{a[0][0], a[0][1]}, {a[k - 1][0], a[k - 1][1]}, {a[k][0], a[k][1]}}; tri(p, 1, false); }
    }
    if (v.empty()) return;
    for (HdVertex& q : v) hd_scenery_tone(q.r, q.g, q.b);
    w2_flush(true);
    g_renderer->hd_model(v.data(), (int)v.size(), (float)s_offx, (float)s_offy, st, false);
    if (g_interp_on) interp_rec_model(v, (float)s_offx, (float)s_offy, st, false);
}

static float hd_narrow() { const DisplayInfo d = gpu_display(); return w2_narrow() * d.w * 3 / (d.h * 4.f); } // points of the picture for a line, sideways

// the lower part of a Japanese tree: leaves and flowers with nothing between them, which a line around the face would fill
template <class W> static bool hd_hangs(W word, u32 i, int n, u32 per) {
    int box[4] = {255, 255, 0, 0};
    for (int k = 0; k < n; k++) {
        const int u = (int)(word(i + 2 + (u32)k * per) & 255), t = (int)(word(i + 2 + (u32)k * per) >> 8 & 255);
        box[0] = std::min(box[0], u); box[1] = std::min(box[1], t); box[2] = std::max(box[2], u); box[3] = std::max(box[3], t);
    }
    return hd_picture_open(hd_picture_of(word(i + 2 + per) >> 16, word(i + 2) >> 16, box[0], box[1], box[2], box[3], false), box[3]);
}

static void hd_ink_model(int obj, const GpuDrawState& state, bool crown = false, float thick = 1) {
    const GpuDrawState ds = hd_deep(state, DEEP_SEEN, DEEP_MODEL + obj);
    if (!crown && !hd_src_ink_due(obj)) return;
    const bool due = !crown || hd_src_ink_due(-obj); // a crown's faces may come between another's
    static int last;
    if (crown && !due && last == obj) return;
    if (crown) { last = obj; s_crown = {1e9f, 1e9f, -1e9f, -1e9f}; }
    const int on = crown && due ? hd_src_fruit(obj) : ON_CROWN_NOTHING;
    const bool fruits = on && on != ON_CROWN_CAP;
    if (fruits) s_fruits[obj] = {};
    const DisplayInfo d = gpu_display();
    const float iy = thick * hd_ink() * d.h / 240.f, ix = iy * w2_narrow() * d.w * 3 / (d.h * 4.f); // round on the screen
    if (iy <= 0 && !crown) return;
    if (due) w2_flush(true);
    const bool plant = hd_src_plant(obj) || hd_src_park_now();
    for (u32 addr : hd_src_model(obj)) {
        if (hd_src_packet(addr).model >= 0 || hd_src_hidden(addr)) continue; // drawn as a shape of the port's own, with its own line
        const u32 cnt = mem_read32(0x80000000u | addr) >> 24;
        auto word = [&](u32 k) { return mem_read32(0x80000000u | (addr + 4 + k * 4)); };
        for (u32 i = 0; i < cnt;) {
            const u32 cmd = word(i) >> 24;
            if (cmd == 0 || cmd >= 0xE1) { i++; continue; }
            if ((cmd & 0xE0) != 0x20) break;
            const int n = cmd & 8 ? 4 : 3;
            const u32 per = 1 + ((cmd >> 4) & 1) + ((cmd >> 2) & 1), len = 1 + n * per - ((cmd >> 4) & 1);
            if (i + len > cnt) break;
            bool wanted = !(cmd & 2) || hd_src_packet(addr).veil; // see-through faces (glass, glows) get none
            if (crown && wanted) wanted = hd_src_packet(addr).look == LOOK_CROWN;
            if (wanted) {
                Vertex v[4] = {};
                u32 at[4], xys[4];
                for (int k = 0; k < n; k++) {
                    const u32 xy = word(i + 1 + (u32)k * per);
                    at[k] = addr + 4 + (i + 1 + (u32)k * per) * 4; xys[k] = xy;
                    v[k].x = sx11(xy) + s_offx;
                    v[k].y = sx11(xy >> 16) + s_offy;
                }
                pgxp_apply(v, n, at, xys, g_pgxp);
                s32 x0 = v[0].x, x1 = x0, y0 = v[0].y, y1 = y0;
                VertexF f[4];
                for (int k = 0; k < n; k++) {
                    x0 = std::min(x0, v[k].x); x1 = std::max(x1, v[k].x);
                    y0 = std::min(y0, v[k].y); y1 = std::max(y1, v[k].y);
                    f[k] = VertexF{v[k].x + v[k].px, v[k].y + v[k].py, 0, 0, 0, 0, 0, v[k].pw};
                }
                if (x1 - x0 >= 1024 || y1 - y0 >= 512) { i += len; continue; }
                if (crown) for (int k = 0; k < n; k++) {
                    s_crown.x0 = std::min(s_crown.x0, f[k].x); s_crown.x1 = std::max(s_crown.x1, f[k].x);
                    s_crown.y0 = std::min(s_crown.y0, f[k].y); s_crown.y1 = std::max(s_crown.y1, f[k].y);
                }
                if (fruits && (cmd & 4)) {
                    u32 uv[4];
                    for (int k = 0; k < n; k++) uv[k] = word(i + 2 + (u32)k * per);
                    const float q = hd_narrow();
                    Fruits& all = s_fruits[obj];
                    fruit_face(all.all, addr, f, uv, n, q, on == ON_CROWN_FLOWERS);
                    all.faces.push_back({f[0].x / q, f[0].y, f[0].x / q, f[0].y, addr});
                    Fruits::Face& c = all.faces.back();
                    for (int k = 1; k < n; k++) {
                        c.x0 = std::min(c.x0, f[k].x / q); c.x1 = std::max(c.x1, f[k].x / q);
                        c.y0 = std::min(c.y0, f[k].y); c.y1 = std::max(c.y1, f[k].y);
                    }
                }
                if (due && iy > 0 && !(plant && (cmd & 4) && hd_hangs(word, i, n, per))) g_renderer->hd_ink(f, n, ix, iy, ds, crown ? 0x144006 : 0x0E0D0D);
            }
            i += len;
        }
    }
    if (fruits) fruit_place(s_fruits[obj]);
}

static void hd_backdrop(const HdView& seen, const GpuDrawState& state) {
    hd_back_draw(seen, (float)s_offx, (float)s_offy, state);
    hd_scene_draw(seen, (float)s_offx, (float)s_offy, state);
    if (g_interp_on) interp_rec_back(seen, (float)s_offx, (float)s_offy, state);
}

static void hd_ground_stretch(const HdView& seen, HdStretch stretch) {
    if (stretch.from == stretch.until) return;
    GpuDrawState state = hd_deep(st, DEEP_SOLID, DEEP_GROUND);
    state.hd_net = hd_net_at();
    const auto seen_at = [&](const HdWorldPlace& place) { return hd_seen_by(seen, place); };
    hd_squares_draw(*seen.ground, stretch, seen_at, (float)s_offx, (float)s_offy, state);
    if (g_interp_on) interp_rec_squares(stretch, (float)s_offx, (float)s_offy, state);
}

// The marks on a square come right after it: the squares after it, which are nearer, cover them as they cover the ground
static void hd_ground_of_view(const HdView& seen) {
    const std::vector<HdSquare>& squares = seen.ground->all;
    HdStretch stretch = {0, 0};
    while (stretch.until < squares.size()) {
        const int number = squares[stretch.until++].number;
        if (!hd_fx_lies_on(seen.number, number)) continue;
        hd_ground_stretch(seen, stretch);
        const HdVertex *v, *was;
        const std::vector<HdEffectPart>& marks = hd_fx_on_square(seen.number, number, v, was);
        hd_effect_parts(marks, v, was, DEEP_GROUND);
        stretch.from = stretch.until;
    }
    hd_ground_stretch(seen, stretch);
}

void gpu_hd_backdrop(const HdView& seen) {
    if (!g_renderer->hd()) return;
    text_flush();
    w2_flush(true);
    s_deep = g_renderer->hd_view();
    hd_backdrop(seen, st);
}

void gpu_hd_ground(const HdView& seen) {
    if (!g_renderer->hd() || !seen.ground) return;
    text_flush();
    w2_flush(true);
    hd_model_camera(seen);
    hd_ground_of_view(seen);
    if (seen.things) seen.things->show_on_ground(seen.before ? &*seen.before : nullptr, (float)s_offx, (float)s_offy, st);
    if (!seen.backdrop || seen.own) return;
    HdView strip = seen;
    strip.strip = true;
    hd_backdrop(strip, hd_deep(st, DEEP_SOLID, DEEP_STRIP));
}

void gpu_hd_things(const HdView& seen) {
    if (!g_renderer->hd() || !seen.things) return;
    text_flush();
    w2_flush(true);
    seen.things->show((float)s_offx, (float)s_offy, st);
}

static void hd_model_out(const GpuDrawState& st, const std::vector<HdVertex>& v, bool semi = false) {
    if (v.empty()) return;
    g_renderer->hd_model(v.data(), (int)v.size(), (float)s_offx, (float)s_offy, st, semi);
    if (g_interp_on) interp_rec_model(v, (float)s_offx, (float)s_offy, st, semi);
}

static void hd_shape(int which, int view, const GpuDrawState& ds, HdPacket::Turn turn = HdPacket::WHOLE, int cut = -1) { // a weapon or a part of a buddy
    const int buddy = hd_model_group(which); // with what it holds: the order they come in is worked out (hd_model_order)
    const GpuDrawState st = hd_deep(ds, DEEP_SOLID, buddy ? DEEP_BUDDY + buddy : 0);
    if (hd_model_arm(which) == HdArm::NO) hd_buddy(which, view, st);
    else {
        const HdShown& s = hd_model_draw(which, hd_ink() * gpu_display().h / 240.f, view, turn, cut);
        if (s.empty()) return;
        g_renderer->hd_shown(s, (float)s_offx, (float)s_offy, st);
        if (g_interp_on) interp_rec_shown(s, (float)s_offx, (float)s_offy, st);
    }
}

// what is hit is drawn all white for a moment: with a palette of white only
static bool hd_white(u16 clut) {
    const u16* c = gpu_vram() + (clut >> 6 & 511) * 1024 + (clut & 63) * 16;
    for (int k = 1; k < 16; k += 2) if ((c[k] & 0x6318) != 0x6318) return false;
    return true;
}

// What the game's picture has on a face the port paints plain: the paler petals at the top of a park tree's crown, the snow
// that runs down a rock's sides. In plain shapes, by where they are in the picture.
enum HdTrim { TRIM_NONE, TRIM_CAP, TRIM_PETAL, TRIM_SNOW };
static HdTrim hd_trim_of(int look, int obj, const Vertex* v, int n, const int (&box)[4]) {
    const int high = box[3] - box[1];
    if (look == LOOK_SNOW_ROCK) return n == 4 && high > 24 && v[1].v < v[0].v && v[3].v < v[2].v ? TRIM_SNOW : TRIM_NONE;
    if (look != LOOK_CROWN || hd_src_fruit(obj) != ON_CROWN_CAP) return TRIM_NONE;
    if (n == 3) return high < 8 ? TRIM_CAP : TRIM_NONE;
    return high > 16 && v[1].v < v[0].v && v[3].v < v[2].v && std::abs(v[0].u - v[2].u) > std::abs(v[1].u - v[3].u) + 4 ? TRIM_PETAL : TRIM_NONE; // narrower above: not the crown's underside
}
// A plant in the game's own picture: less light on its face and an even grey over it make the tone, by the middle colour of
// the picture there. False: not this face.
static bool hd_plant_tone(Vertex* v, int n, const int (&box)[4], bool raw, u8 (&grey)[4]) {
    const int deep = st.texpage >> 7 & 3;
    if (!hd_env_toned() || hd_ground_virtual() || deep > 1 || st.tex_mask_x || st.tex_mask_y || hd_white(st.clut)) return false;
    const u16* vram = gpu_vram();
    const int cx = (st.clut & 63) * 16, cy = st.clut >> 6 & 511, px = (st.texpage & 15) * 64, py = (st.texpage >> 4 & 1) * 256;
    static std::unordered_map<u64, std::array<float, 3>> s_middle;
    u64 key = 1469598103934665603u;
    auto mix = [&](u32 x) { key = (key ^ x) * 1099511628211u; };
    mix(st.texpage); mix(st.clut); for (int b : box) mix((u32)b);
    for (int k = 0; k < (deep ? 256 : 16); k++) mix(vram[cy * 1024 + ((cx + k) & 1023)]);
    if (s_middle.size() > 8192) s_middle.clear();
    auto found = s_middle.find(key);
    if (found == s_middle.end()) {
        float sum[3] = {0, 0, 0};
        int count = 0;
        for (int y = box[1]; y <= box[3]; y++) for (int x = box[0]; x <= box[2]; x++) {
            const u16 word = vram[(py + y) * 1024 + ((px + (deep ? x / 2 : x / 4)) & 1023)];
            const u16 c = vram[cy * 1024 + ((cx + (deep ? word >> (x & 1) * 8 & 255 : word >> (x & 3) * 4 & 15)) & 1023)];
            if (!c) continue; // see-through
            for (int k = 0; k < 3; k++) sum[k] += (float)(c >> k * 5 & 31) * 255 / 31;
            count++;
        }
        const float some = (float)std::max(1, count);
        found = s_middle.emplace(key, std::array<float, 3>{sum[0] / some, sum[1] / some, sum[2] / some}).first;
    }
    for (int k = 0; k < n; k++) {
        u8* light[3] = {&v[k].r, &v[k].g, &v[k].b};
        float lit[3], keep, add;
        for (int i = 0; i < 3; i++) { if (raw) *light[i] = 128; lit[i] = std::min(255.f, found->second[i] * *light[i] / 128); }
        hd_env_tone_of(lit, 0.5f, keep, add);
        for (u8* l : light) *l = (u8)(*l * keep + 0.5f);
        grey[k] = (u8)(add + 0.5f);
    }
    return true;
}
static void hd_plant_grey(const GpuDrawState& st, const Vertex* v, int n, const u8 (&grey)[4]) { // added over the face
    std::vector<HdVertex> out;
    for (int f = 0; f + 2 < n; f++) for (int k = f; k < f + 3; k++) out.push_back({v[k].x + v[k].px - s_offx, v[k].y + v[k].py - s_offy, v[k].pw, grey[k], grey[k], grey[k]});
    GpuDrawState ds = st;
    ds.texpage = (u16)((ds.texpage & ~0x60) | 0x20); // the PlayStation's blend that adds
    w2_flush(true);
    g_renderer->hd_model(out.data(), (int)out.size(), (float)s_offx, (float)s_offy, ds, true);
    if (g_interp_on) interp_rec_model(out, (float)s_offx, (float)s_offy, ds, true);
}
static void hd_crown_at(float x, float y, bool pale, u8 (&rgb)[3]) { // smooth, by where on the crown
    static const float PALE[3] = {150, 240, 96};
    hd_crown((x - s_crown.x0) / std::max(1.f, s_crown.x1 - s_crown.x0), (y - s_crown.y0) / std::max(1.f, s_crown.y1 - s_crown.y0), rgb);
    for (int k = 0; k < 3 && pale; k++) rgb[k] = (u8)(rgb[k] + (PALE[k] - rgb[k]) * 0.34f);
    hd_scenery_tone(rgb[0], rgb[1], rgb[2]);
}
static void hd_trim(const GpuDrawState& st, HdTrim what, const Vertex* v, const u8 (&snow)[3]) { // corners 1 and 3 above, 0 and 2 below them
    static const float SNOW[][2] = {{0, .08f}, {.1f, .24f}, {.2f, .34f}, {.32f, .32f}, {.42f, .2f}, {.52f, .18f}, {.62f, .3f}, {.72f, .44f}, {.82f, .42f}, {.92f, .22f}, {1, .08f}},
                       EDGE[][2] = {{0, .36f}, {.2f, .22f}, {.8f, .22f}, {1, .36f}},
                       PETAL[][2] = {{.2f, .2f}, {.16f, .42f}, {.18f, .6f}, {.27f, .79f}, {.4f, .93f}, {.5f, .97f}, {.6f, .93f}, {.73f, .79f}, {.82f, .6f}, {.84f, .42f}, {.8f, .2f}};
    std::vector<HdVertex> out;
    auto put = [&](float s, float t) {
        float c[4][2];
        for (int k = 0; k < 4; k++) { c[k][0] = v[k].x + v[k].px; c[k][1] = v[k].y + v[k].py; }
        float p[2];
        for (int k = 0; k < 2; k++) p[k] = (c[1][k] * (1 - s) + c[3][k] * s) * (1 - t) + (c[0][k] * (1 - s) + c[2][k] * s) * t;
        u8 rgb[3] = {snow[0], snow[1], snow[2]};
        if (what == TRIM_PETAL) hd_crown_at(p[0], p[1], true, rgb);
        const float far = ((1 - s) / v[1].pw + s / v[3].pw) * (1 - t) + ((1 - s) / v[0].pw + s / v[2].pw) * t; // 1 / its distance: that is even over a face
        out.push_back({p[0] - s_offx, p[1] - s_offy, 1 / far, rgb[0], rgb[1], rgb[2]});
    };
    auto hang = [&](const float (*e)[2], int n) { // from the upper edge down to this line
        for (int k = 0; k + 1 < n; k++) {
            put(e[k][0], 0); put(e[k + 1][0], 0); put(e[k][0], e[k][1]);
            put(e[k + 1][0], 0); put(e[k + 1][0], e[k + 1][1]); put(e[k][0], e[k][1]);
        }
    };
    if (what == TRIM_SNOW) hang(SNOW, 11);
    else {
        hang(EDGE, 4);
        for (int k = 0; k < 11; k++) { put(.5f, .5f); put(PETAL[k][0], PETAL[k][1]); put(PETAL[(k + 1) % 11][0], PETAL[(k + 1) % 11][1]); }
    }
    w2_flush(true);
    hd_model_out(st, out);
}

// TB_HD_LEFT (hd_left.cpp): what goes to the renderer now is a packet of the game's, with the HD look on
static bool hd_left_listens() { return hd_left_on() && g_gpu_packet && hd_on() && g_renderer->hd(); }
// A polygon does
static void hd_left_note(const Vertex* v, int n, bool textured, bool see_through, bool anew) {
    HdLeftPacket packet = {g_gpu_packet, textured, see_through, false, {255, 255, 0, 0}};
    for (int k = 0; k < n; k++) {
        packet.in_world = packet.in_world || (v[k].pw > 0 && v[k].pw != 1);
        packet.box[0] = std::min<int>(packet.box[0], v[k].u);
        packet.box[1] = std::min<int>(packet.box[1], v[k].v);
        packet.box[2] = std::max<int>(packet.box[2], v[k].u);
        packet.box[3] = std::max<int>(packet.box[3], v[k].v);
    }
    hd_left_polygon(hd_src_packet(g_gpu_packet), packet, st, anew);
}

static void draw_polygon() {
    text_flush();
    u32 cmd = s_cmd[0] >> 24;
    bool gouraud = cmd & 0x10, quad = cmd & 0x08, tex = cmd & 0x04, semi = cmd & 0x02, raw = cmd & 0x01;
    int n = quad ? 4 : 3;
    Vertex v[4] = {};
    int i = 1;
    u32 col0 = s_cmd[0] & 0xFFFFFF;
    u32 uvw[4] = {0, 0, 0, 0};
    u32 xy_at[4] = {}, xy_w[4] = {};
    for (int k = 0; k < n; k++) {
        if (k > 0 && gouraud) col0 = s_cmd[i++] & 0xFFFFFF;
        xy_at[k] = s_cmd_at[i]; xy_w[k] = s_cmd[i];
        u32 xy = s_cmd[i++];
        v[k].x = sx11(xy) + s_offx;
        v[k].y = sx11(xy >> 16) + s_offy;
        v[k].r = (u8)col0; v[k].g = (u8)(col0 >> 8); v[k].b = (u8)(col0 >> 16);
        v[k].u = v[k].v = 0;
        if (tex) { uvw[k] = s_cmd[i++]; v[k].u = (u8)uvw[k]; v[k].v = (u8)(uvw[k] >> 8); }
        if (!gouraud) col0 = s_cmd[0] & 0xFFFFFF;
    }
    if (tex) {
        st.clut = (u16)(uvw[0] >> 16);
        set_texpage(uvw[1] >> 16);
    }
    if (g_gpu_skip_draw) return; // online: another player's view (the state above is still set, as the game expects)
    if (g_hud_src) return; // a piece of the battle HUD the port draws itself (hud_source.cpp)
    pgxp_apply(v, n, xy_at, xy_w, g_pgxp && !g_gpu_flat2d);
    s16 hd_tile = -1, hd_obj = 0, hd_under = -1;
    int hd_plain = LOOK_NONE;
    u32 hd_line = 0x0E0D0D;
    bool hd_burnt = false;
    int hd_thing = DEEP_LOOSE;
    HdTrim trim = TRIM_NONE;
    bool plant = false;
    u8 grey[4] = {};
    u8 snow[3] = {0, 0, 0};
    if (g_gpu_packet && hd_on() && g_renderer->hd()) {
        const HdPacket h = hd_src_packet(g_gpu_packet);
        if (h.fx) return; // an effect the port draws (gpu_hd_fx)
        if (h.tile >= 0) hd_thing = DEEP_ON_GROUND;
        else if (h.obj) hd_thing = DEEP_MODEL + h.obj;
        if (h.veil) semi = false; // between gpu_hd_veil()'s two calls
        if (h.strip && tex) hd_tile = HD_STRIP;
        const int hd_view = 1 + (s_offy & 1023) * 1024 + (s_offx & 1023);
        int box[4] = {255, 255, 0, 0}; // of the picture
        for (int k = 0; k < n; k++) { box[0] = std::min<int>(box[0], v[k].u); box[1] = std::min<int>(box[1], v[k].v); box[2] = std::max<int>(box[2], v[k].u); box[3] = std::max<int>(box[3], v[k].v); }
        if (h.tile < 0 && !h.obj && tex && semi && quad && (st.texpage >> 5 & 3) == 1 && st.clut == 0x413E && box[1] == 32 && box[3] <= 64 && box[2] <= 32 &&
            hd_model_glow((v[0].x + v[1].x + v[2].x + v[3].x) / 4.f - s_offx, (v[0].y + v[1].y + v[2].y + v[3].y) / 4.f - s_offy, (float)std::abs(v[3].y - v[0].y))) return;
        if (h.tile < 0 && !h.obj && tex && semi && quad && (st.texpage >> 5 & 3) == 2 && st.clut == 0x413E && box[1] == 32 && box[3] <= 64 && box[2] <= 32) {
            HdVertex q[4];
            for (int k = 0; k < 4; k++) q[k] = {v[k].x + v[k].px - s_offx, v[k].y + v[k].py - s_offy, v[k].pw > 0 ? v[k].pw : 1.f, 0, 0, 0};
            const bool deep = s_deep;
            if (deep && q[0].w == 1) s_deep = hd_model_shade_far(q); // else as without a depth buffer
            const std::vector<HdVertex>& m = hd_model_shade(q);
            w2_flush(true);
            hd_model_out(hd_deep(st, DEEP_SEEN, DEEP_ON_GROUND), m, true);
            if (!s_deep) for (const HdTurn& t : hd_model_over(q, hd_view)) {
                if (deep && hd_model_group(t.which)) continue; // a buddy's parts come all at once then (draw_ops): one alone would cover the rest
                if (!hd_src_veiled(t.which)) hd_shape(t.which, hd_view, st, t.turn, t.cut);
            }
            s_deep = deep;
            return;
        }
        if (h.tile < 0 && !h.obj && tex && !semi && quad && (st.texpage & 0x1F) == 0x0B && box[2] - box[0] == 31 && box[3] - box[1] == 31) { // a falling leaf
            const int p = hd_picture_of(st.texpage, st.clut, box[0], box[1], box[2], box[3], false);
            if (p >= 0) {
                hd_tile = (s16)(HD_PICTURE + p);
                for (int k = 0; k < n; k++) { v[k].u &= 63; v[k].v &= 63; v[k].g = 240; }
            }
        } else if (h.tile >= 0) {
            float gx, gz, light[2] = {0, 0}; // the light along the picture's sides: from two corners on one side
            hd_ground_glow(gx, gz);
            for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) {
                const int ca = k_hd_corners[h.order][a], cb = k_hd_corners[h.order][b], du = v[b].u - v[a].u, dv = v[b].v - v[a].v;
                const float l = ((cb & 1) - (ca & 1)) * gx + ((cb >> 1) - (ca >> 1)) * gz;
                if (du > 0 && !dv) light[0] = l;
                if (dv > 0 && !du) light[1] = l;
            }
            const int p = tex ? hd_picture_of(st.texpage, st.clut, box[0], box[1], box[2], box[3], true, light[0], light[1]) : -1;
            if (p >= 0) {
                hd_tile = (s16)(HD_PICTURE + p);
                hd_under = (s16)h.tile;
                for (int k = 0; k < n; k++) { v[k].u &= 63; v[k].v &= 63; v[k].g = 240; v[k].r = k_hd_corners[h.order][k]; }
            }
            double at[4][3];
            bool all = true;
            for (int k = 0; k < n; k++) all = all && hd_src_place(h, k, at[k]);
            for (int k = 0; k < n && all; k++) all = std::hypot(at[k][0] - (v[k].x - s_offx), at[k][1] - (v[k].y - s_offy)) < 3; // else not this square any more
            for (int k = 0; k < n && all; k++) {
                v[k].px = (float)(at[k][0] - (v[k].x - s_offx));
                v[k].py = (float)(at[k][1] - (v[k].y - s_offy));
                v[k].pw = (float)at[k][2];
            }
        } else if (h.obj && !semi) {
            hd_obj = (s16)h.obj;
            if (h.model >= 0) {
                if (h.turn) {
                    w2_flush(true);
                    const std::vector<HdTurn>& own = hd_src_turns(g_gpu_packet);
                    if (own.empty()) hd_shape(h.model, hd_view, st, h.turn);
                    for (const HdTurn& t : own) hd_shape(t.which, hd_view, st, t.turn, t.cut);
                }
                return;
            }
            if (h.ink == h.obj) hd_ink_model(h.obj, st);
            else hd_ink_model(h.ink, st, false, 1.4f); // a vehicle's part
            if (tex && (hd_src_plant(h.obj) || hd_src_park_now()) && hd_picture_open(hd_picture_of(st.texpage, st.clut, box[0], box[1], box[2], box[3], false), box[3])) hd_line = 0; // as hd_hangs()
            const HdPaint paint = hd_src_paint(h.obj);
            int p = h.look || !tex ? -1 : hd_picture_of(st.texpage, st.clut, box[0], box[1], box[2], box[3], false, 0, 0, paint);
            if (p < 0 && !h.look && tex) for (int side = 0; side < 2; side++) { // up to the next picture's first texel: this one's last
                int &from = box[side], &to = box[side + 2];
                if ((to & 63) || to - from > 64 || to == from) continue;
                for (int k = 0; k < n; k++) { u8& c = side ? v[k].v : v[k].u; if (c == to) c--; }
                to--;
                p = hd_picture_of(st.texpage, st.clut, box[0], box[1], box[2], box[3], false, 0, 0, paint);
            }
            if (p >= 0 && box[1] == box[3] && box[2] - box[0] > 8 && hd_picture_widens(p)) { // one row of it all across: two texels high, not into the next figure
                const int to = (box[1] & 31) == 31 ? -1 : 1;
                if (n == 3) {
                    int k = 0;
                    for (int i = 1; i < 3; i++) if (std::abs(v[(i + 1) % 3].u - v[(i + 2) % 3].u) > std::abs(v[(k + 1) % 3].u - v[(k + 2) % 3].u)) k = i;
                    v[k].v = (u8)(v[k].v + to);
                } else for (int k : {3, std::abs(v[0].u - v[1].u) < std::abs(v[0].u - v[2].u) ? 1 : 2}) v[k].v = (u8)(v[k].v + to);
                p = hd_picture_of(st.texpage, st.clut, box[0], box[1] + std::min(to, 0), box[2], box[3] + std::max(to, 0), false);
            }
            if (p >= 0 && box[0] == box[2] && box[3] - box[1] > 8 && (n == 3 ? hd_picture_plain(p) : hd_picture_widens(p))) { // one column of the picture all across (a gable's beams, a roof's boards): two texels wide, for shapes
                const int to = (box[0] & 31) == 31 ? -1 : 1;
                if (n == 3) {
                    int k = 0; // the corner that makes the most of it
                    for (int i = 1; i < 3; i++) if (std::abs(v[(i + 1) % 3].v - v[(i + 2) % 3].v) > std::abs(v[(k + 1) % 3].v - v[(k + 2) % 3].v)) k = i;
                    v[k].u = (u8)(v[k].u + to);
                } else for (int k : {3, std::abs(v[0].v - v[1].v) < std::abs(v[0].v - v[2].v) ? 1 : 2}) v[k].u = (u8)(v[k].u + to);
                p = hd_picture_of(st.texpage, st.clut, box[0] + std::min(to, 0), box[1], box[2] + std::max(to, 0), box[3], false);
            }
            if (p >= 0) {
                hd_tile = (s16)(HD_PICTURE + p);
                HdVertex q[3];
                for (int k = 0; k < 3; k++) q[k] = {v[k].x + v[k].px - s_offx, v[k].y + v[k].py - s_offy, v[k].pw, 0, 0, 0};
                const float l = hd_picture_light(q, v[0].g);
                float each[4] = {l, l, l, l};
                if (hd_src_park_now()) for (int k = 0; k < n; k++) each[k] = hd_picture_light(q, v[k].g); // the light is the game's there, corner by corner
                int across[4], down[4];
                for (int k = 0; k < n; k++) { across[k] = v[k].u & 63; down[k] = v[k].v & 63; }
                hd_picture_across(p, n, across, down);
                for (int k = 0; k < n; k++) { v[k].u = hd_picture_half(p) ? (v[k].u & 127) / 2 : across[k]; v[k].v = hd_picture_half(p) ? (v[k].v & 127) / 2 : v[k].v & 63; v[k].g = (u8)std::min(255.f, 240 * each[k] + 0.5f); } // 240: as painted
                if (!hd_picture_plain(p) && hd_picture_scenery(p)) for (int t = 0; t < n - 2; t++) { // corners in one line of the picture: one of them a texel aside, or nothing is drawn there
                    int k = n == 4 ? 3 * t : 0, a = 1, b = 2; // the corner the other half does not share; of a triangle, the one across from the longest side
                    auto far = [&](int i, int j) { return std::abs(v[i].u - v[j].u) + std::abs(v[i].v - v[j].v); };
                    if (n == 3) for (int i = 1; i < 3; i++) if (far((i + 1) % 3, (i + 2) % 3) > far(a, b)) { k = i; a = (i + 1) % 3; b = (i + 2) % 3; }
                    const int du = v[b].u - v[a].u, dv = v[b].v - v[a].v;
                    if (du * (v[k].v - v[a].v) != dv * (v[k].u - v[a].u)) continue;
                    u8& c = std::abs(dv) >= std::abs(du) ? v[k].u : v[k].v;
                    c = (u8)(c ? c - 1 : 1);
                }
                if (hd_picture_plain(p)) for (int k = 0; k < n; k++) { v[k].u = k & 1 ? 63 : 0; v[k].v = k & 2 ? 63 : 0; }
            }
            const bool own = !h.look && p < 0 && (!tex || hd_src_plant(h.obj)); // a plant in the game's own picture or colours
            if (own && !tex) { // no picture (cacti, pots, a hovercraft's skirt): one colour for the face
                int sum[3] = {0, 0, 0};
                for (int k = 0; k < n; k++) { sum[0] += v[k].r; sum[1] += v[k].g; sum[2] += v[k].b; }
                u8 rgb[3] = {(u8)(sum[0] / n), (u8)(sum[1] / n), (u8)(sum[2] / n)};
                if (hd_src_plant(h.obj)) hd_scenery_tone(rgb[0], rgb[1], rgb[2]);
                for (int k = 0; k < n; k++) { v[k].r = rgb[0]; v[k].g = rgb[1]; v[k].b = rgb[2]; }
            }
            if (own && tex && hd_plant_tone(v, n, box, raw, grey)) { raw = false; plant = true; }
            if (h.look && !tex) { // a brown rock has no picture: its own colour, one for the face
                int sum[3] = {0, 0, 0};
                for (int k = 0; k < n; k++) { sum[0] += v[k].r; sum[1] += v[k].g; sum[2] += v[k].b; }
                for (int k = 0; k < n; k++) { v[k].r = (u8)(sum[0] / n); v[k].g = (u8)(sum[1] / n); v[k].b = (u8)(sum[2] / n); hd_scenery_tone(v[k].r, v[k].g, v[k].b); }
                hd_plain = h.look;
            }
            if (h.look && tex && !hd_white(st.clut)) {
                u8 rgb[3];
                int light = 0;
                for (int k = 0; k < n; k++) light += v[k].r + v[k].g + v[k].b;
                hd_plain = h.look;
                hd_plain_face(h.look, box[2] - box[0] <= 24 && box[3] - box[1] <= 8, light / (3 * n), rgb, h.obj);
                hd_scenery_tone(rgb[0], rgb[1], rgb[2]);
                if (hd_plain == LOOK_CROWN) hd_ink_model(h.obj, st, true);
                trim = hd_trim_of(h.look, h.obj, v, n, box);
                if (trim == TRIM_SNOW) { hd_plain_face(h.look, true, light / (3 * n), snow); hd_scenery_tone(snow[0], snow[1], snow[2]); }
                for (int k = 0; k < n; k++) { v[k].r = rgb[0]; v[k].g = rgb[1]; v[k].b = rgb[2]; }
                hd_burnt = h.look == LOOK_STUMP && box[3] - box[1] > 8; // a side: black above, where the tree burnt down
                if (hd_burnt) for (int k = 0; k < n; k++) if (v[k].v < (box[1] + box[3]) / 2) { v[k].r = (u8)(8 + rgb[0] / 5); v[k].g = (u8)(8 + rgb[1] / 5); v[k].b = (u8)(8 + rgb[2] / 5); }
                if (hd_plain == LOOK_CROWN) for (int k = 0; k < n; k++) { // smooth, by where on the crown
                    hd_crown_at(v[k].x + v[k].px, v[k].y + v[k].py, trim == TRIM_CAP, rgb);
                    v[k].r = rgb[0]; v[k].g = rgb[1]; v[k].b = rgb[2];
                }
            }
        }
    }
    int flags = (tex ? PF_TEXTURED : 0) | (semi ? PF_SEMI : 0) | (raw && tex ? PF_RAW : 0) | (gouraud ? PF_GOURAUD : 0);
    if (tex && (s_e1 & 0x800) && s_tex_disable_allowed) flags &= ~PF_TEXTURED;
    if (hd_plain) flags = (flags & ~(PF_TEXTURED | PF_RAW | PF_GOURAUD)) | (hd_plain == LOOK_CROWN || hd_burnt ? PF_GOURAUD : 0);
    bool deep = !g_hud_mark; // where it is in the world is known
    for (int k = 0; k < n; k++) deep = deep && v[k].pw > 0 && v[k].pw != 1;
    const GpuDrawState seen = deep ? hd_deep(st, semi ? DEEP_SEEN : DEEP_SOLID, hd_thing) : st;
    GpuDrawState ds = seen;
    ds.hd_tile = hd_tile;
    if (hd_tile >= 0) ds.hd_net = hd_net_at();
    ds.hd_under = hd_under;
    ds.hd_obj = hd_obj;
    ds.hd_line = hd_plain == LOOK_CROWN && hd_line ? 0x144006 : hd_line;
    ds.dither = (s_e1 & 0x200) && ((flags & PF_GOURAUD) || ((flags & PF_TEXTURED) && !(flags & PF_RAW)));
    if (tex) {
        int u0 = 255, v0 = 255, u1 = 0, v1 = 0, x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20);
        for (int k = 0; k < n; k++) {
            u0 = std::min<int>(u0, v[k].u); u1 = std::max<int>(u1, v[k].u); v0 = std::min<int>(v0, v[k].v); v1 = std::max<int>(v1, v[k].v);
            x0 = std::min(x0, v[k].x); x1 = std::max(x1, v[k].x); y0 = std::min(y0, v[k].y); y1 = std::max(y1, v[k].y);
        }
        icons_trace(quad ? "quad" : "tri", x0, y0, x1 - x0, y1 - y0, u0, v0, u1 + 1, v1 + 1, flags, ds);
        if (quad) { icons_apply(ds, u0, v0, u1 - u0, v1 - v0); if (ds.icon < 0) icons_apply(ds, u0, v0, u1 - u0 + 1, v1 - v0 + 1); }
    }
    if (hd_left_listens()) hd_left_note(v, n, tex, semi, hd_tile >= 0 || (hd_plain != LOOK_NONE && tex) || ds.icon >= 0);
    w2_submit(W2Prim{W2_POLY, (u8)n, false, false, flags, {v[0], v[1], v[2], v[3]}, 0, 0, 0, ds});
    if (trim == TRIM_PETAL || trim == TRIM_SNOW) hd_trim(seen, trim, v, snow);
    if (plant) hd_plant_grey(seen, v, n, grey);
    if (hd_plain == LOOK_CROWN && !s_fruits.empty()) {
        for (auto& t : s_fruits) for (Fruit& a : t.second.all) {
            if (t.first == hd_obj) { a.there = a.there || a.on == g_gpu_packet; continue; }
            if (!a.there || a.gone) continue;
            const float q = hd_narrow(), x = a.x * q;
            for (int k = 0; k + 2 < n && !a.gone; k++) {
                float side[3];
                for (int e = 0; e < 3; e++) {
                    const Vertex& i = v[k + e], & j = v[k + (e + 1) % 3];
                    side[e] = (j.x + j.px - i.x - i.px) * (a.y - i.y - i.py) - (j.y + j.py - i.y - i.py) * (x - i.x - i.px);
                }
                a.gone = (side[0] >= 0 && side[1] >= 0 && side[2] >= 0) || (side[0] <= 0 && side[1] <= 0 && side[2] <= 0);
            }
        }
        auto f = s_fruits.find(hd_obj);
        if (f != s_fruits.end() && !f->second.all.empty()) fruit_draw(hd_deep(st, DEEP_SOLID, DEEP_MODEL + hd_obj), f->second.all, g_gpu_packet, hd_src_fruit(hd_obj), hd_narrow());
    }
}

void gpu_hd_model(const std::vector<HdVertex>& v) {
    if (v.empty()) return;
    text_flush();
    w2_flush(true);
    const GpuDrawState seen = hd_deep(st, DEEP_SEEN, DEEP_LOOSE);
    g_renderer->hd_model(v.data(), (int)v.size(), (float)s_offx, (float)s_offy, seen);
    if (g_interp_on) interp_rec_model(v, (float)s_offx, (float)s_offy, seen);
}

static void draw_rect() {
    u32 cmd = s_cmd[0] >> 24;
    bool tex = cmd & 0x04, semi = cmd & 0x02, raw = cmd & 0x01;
    int size = (cmd >> 3) & 3;
    int i = 1;
    u32 xy = s_cmd[i++];
    s32 x = sx11(xy) + s_offx, y = sx11(xy >> 16) + s_offy;
    u8 u = 0, vv = 0;
    if (tex) { u32 uv = s_cmd[i++]; u = (u8)uv; vv = (u8)(uv >> 8); st.clut = (u16)(uv >> 16); }
    if (g_gpu_skip_draw || g_hud_src) return;
    if (g_gpu_packet && hd_on() && g_renderer->hd() && hd_src_packet(g_gpu_packet).fx) return; // of a mark the port draws (gpu_hd_fx)
    s32 w, h;
    switch (size) {
    case 0: { u32 wh = s_cmd[i++]; w = wh & 0x3FF; h = (wh >> 16) & 0x1FF; break; }
    case 1: w = h = 1; break;
    case 2: w = h = 8; break;
    default: w = h = 16; break;
    }
    if (w == 0 || h == 0) return;
    u32 col = s_cmd[0] & 0xFFFFFF;
    int flags = (tex ? PF_TEXTURED : 0) | (semi ? PF_SEMI : 0) | (raw && tex ? PF_RAW : 0);
    GpuDrawState ds = st;
    ds.dither = false;
    if (tex && !(s_e1 & 0x3000)) {
        icons_apply(ds, u, vv, w, h);   // button prompts follow the input device
        hd_text_apply(ds, u, vv, w, h); // letters drawn from their HD reconstruction
    }
    if (!tex && gpu_tracing()) plog("  rect color %06X\n", col);
    icons_trace("rect", x, y, w, h, u, vv, u + w, vv + h, flags, ds);
    if (hd_left_listens()) hd_left_other({g_gpu_packet, tex, semi, false, {u, vv, std::min(u + w - 1, 255), std::min(vv + h - 1, 255)}}, st, ds.icon >= 0 || ds.glyph >= 0);
    const W2Prim p{W2_RECT, 1, ((s_e1 >> 12) & 1) != 0, ((s_e1 >> 13) & 1) != 0, flags, {Vertex{x, y, 0, 0, 0, u, vv}}, w, h, col, ds};
    if (!text_take(p)) w2_submit(p);
}

static void draw_line_seg(u32 c0, u32 xy0, u32 c1, u32 xy1, bool semi, bool gouraud, u32 at0, u32 at1) {
    text_flush();
    if (g_gpu_skip_draw || g_hud_src) return;
    if (g_gpu_packet && hd_on() && g_renderer->hd() && hd_src_packet(g_gpu_packet).fx) return; // of a shot the port draws (gpu_hd_fx)
    Vertex a, b;
    a.x = sx11(xy0) + s_offx; a.y = sx11(xy0 >> 16) + s_offy;
    b.x = sx11(xy1) + s_offx; b.y = sx11(xy1 >> 16) + s_offy;
    a.r = (u8)c0; a.g = (u8)(c0 >> 8); a.b = (u8)(c0 >> 16);
    if (!gouraud) c1 = c0;
    b.r = (u8)c1; b.g = (u8)(c1 >> 8); b.b = (u8)(c1 >> 16);
    a.u = a.v = b.u = b.v = 0;
    a.gte = at0 && pgxp_at(at0, xy0); b.gte = at1 && pgxp_at(at1, xy1);
    if (std::abs(a.x - b.x) >= 1024 || std::abs(a.y - b.y) >= 512) return;
    if (hd_left_listens()) hd_left_other({g_gpu_packet, false, semi, a.gte && b.gte, {}}, st, false);
    GpuDrawState ds = st;
    ds.dither = (s_e1 & 0x200) && gouraud;
    int flags = (semi ? PF_SEMI : 0) | (gouraud ? PF_GOURAUD : 0);
    w2_submit(W2Prim{W2_LINE, 2, false, false, flags, {a, b}, 0, 0, 0, ds});
}

static int cmd_length(u32 w) {
    u32 c = w >> 24;
    if (c >= 0x20 && c < 0x40) {
        bool g = c & 0x10, q = c & 0x08, t = c & 0x04;
        int n = q ? 4 : 3;
        return 1 + n * (1 + (t ? 1 : 0)) + (g ? n - 1 : 0);
    }
    if (c >= 0x40 && c < 0x60) {
        if (c & 0x08) return -1; // polyline, variable
        return (c & 0x10) ? 4 : 3;
    }
    if (c >= 0x60 && c < 0x80) {
        int len = 2;
        if (c & 0x04) len++;
        if (((c >> 3) & 3) == 0) len++;
        return len;
    }
    if (c == 0x02) return 3;
    if (c >= 0x80 && c < 0xA0) return 4;
    if (c >= 0xA0 && c < 0xE0) return 3;
    return 1;
}

static void exec_command() {
    u32 w = s_cmd[0];
    u32 c = w >> 24;
    if (c > 0x01 && (c < 0x20 || c >= 0x80) && (c < 0xE1 || c > 0xE6)) { text_flush(); w2_flush(); } // fills, copies, transfers: the HUD first
    if (c >= 0x20 && c < 0x40) { draw_polygon(); return; }
    if (c >= 0x60 && c < 0x80) { draw_rect(); return; }
    if (c >= 0x40 && c < 0x60) {
        bool g = c & 0x10, semi = c & 0x02;
        if (g) draw_line_seg(s_cmd[0], s_cmd[1], s_cmd[2], s_cmd[3], semi, true, s_cmd_at[1], s_cmd_at[3]);
        else draw_line_seg(s_cmd[0], s_cmd[1], s_cmd[0], s_cmd[2], semi, false, s_cmd_at[1], s_cmd_at[2]);
        return;
    }
    switch (c) {
    case 0x00: case 0x01: break;
    case 0x02: {
        u32 xy = s_cmd[1], wh = s_cmd[2];
        int x = xy & 0x3F0, y = (xy >> 16) & 0x1FF;
        int fw = ((wh & 0x3FF) + 0xF) & ~0xF, fh = (wh >> 16) & 0x1FF;
        shared_fill(x, y, fw, fh, w & 0xFFFFFF); // also for another player's view: the same on every machine
        if (g_gpu_skip_draw) break;
        if (gpu_tracing()) plog("  fill %d,%d %dx%d c=%06X\n", x, y, fw, fh, w & 0xFFFFFF);
        if (g_interp_on) interp_rec_fill(x, y, fw, fh, w & 0xFFFFFF);
        g_renderer->fill(x, y, fw, fh, w & 0xFFFFFF);
        break;
    }
    case 0x1F: s_irq = true; irq_raise(IRQ_GPU); break;
    case 0xE1: s_e1 = w & 0x3FFF; st.texpage = (u16)s_e1; break;
    case 0xE2: st.tex_mask_x = w & 0x1F; st.tex_mask_y = (w >> 5) & 0x1F; st.tex_off_x = (w >> 10) & 0x1F; st.tex_off_y = (w >> 15) & 0x1F; break;
    case 0xE3: st.clip_x1 = w & 0x3FF; st.clip_y1 = (w >> 10) & 0x1FF; break;
    case 0xE4: st.clip_x2 = w & 0x3FF; st.clip_y2 = (w >> 10) & 0x1FF; break;
    case 0xE5: s_offx = (s16)sx11(w); s_offy = (s16)sx11(w >> 11); break;
    case 0xE6:
        st.set_mask = w & 1; st.check_mask = (w >> 1) & 1;
        if (gpu_tracing()) plog("  e6 %X\n", w & 3);
        break;
    default:
        if (c >= 0x80 && c < 0xA0) {
            u32 s = s_cmd[1], d = s_cmd[2], wh = s_cmd[3];
            int cw = ((wh & 0x3FF) - 1) & 0x3FF, ch = (((wh >> 16) & 0x1FF) - 1) & 0x1FF;
            if (gpu_tracing()) plog("  copy %d,%d -> %d,%d %dx%d\n", s & 0x3FF, (s >> 16) & 0x1FF, d & 0x3FF, (d >> 16) & 0x1FF, cw + 1, ch + 1);
            shared_copy(s & 0x3FF, (s >> 16) & 0x1FF, d & 0x3FF, (d >> 16) & 0x1FF, cw + 1, ch + 1);
            g_renderer->vram_copy(s & 0x3FF, (s >> 16) & 0x1FF, d & 0x3FF, (d >> 16) & 0x1FF, cw + 1, ch + 1, st);
            icons_vram_changed();
            hd_text_vram_changed();
        } else if (c >= 0xA0 && c < 0xC0) {
            u32 xy = s_cmd[1], wh = s_cmd[2];
            s_up_x = xy & 0x3FF; s_up_y = (xy >> 16) & 0x1FF;
            s_up_w = (((wh & 0x3FF) - 1) & 0x3FF) + 1;
            s_up_h = ((((wh >> 16) & 0x1FF) - 1) & 0x1FF) + 1;
            s_up_total = s_up_w * s_up_h;
            s_up_n = 0;
            s_up_buf.resize(s_up_total + 1);
            s_upload = true;
        } else if (c >= 0xC0 && c < 0xE0) {
            u32 xy = s_cmd[1], wh = s_cmd[2];
            s_dn_x = xy & 0x3FF; s_dn_y = (xy >> 16) & 0x1FF;
            s_dn_w = (((wh & 0x3FF) - 1) & 0x3FF) + 1;
            s_dn_h = ((((wh >> 16) & 0x1FF) - 1) & 0x1FF) + 1;
            s_dn_total = s_dn_w * s_dn_h;
            s_dn_i = 0;
            if (gpu_tracing()) plog("  read %d,%d %dx%d\n", s_dn_x, s_dn_y, s_dn_w, s_dn_h);
            s_dn_shared = netplay_active();
            if (!s_dn_shared) g_renderer->vram_read(s_dn_x, s_dn_y, s_dn_w, s_dn_h);
            s_download = true;
        }
        break;
    }
}

static void finish_upload() {
    s_upload = false;
    if (gpu_tracing()) plog("  write %d,%d %dx%d\n", s_up_x, s_up_y, s_up_w, s_up_h);
    shared_write(s_up_x, s_up_y, s_up_w, s_up_h, s_up_buf.data());
    // what the renderer draws may differ (cdrom.cpp: Four Fords' loading picture); the shared VRAM has the game's
    g_renderer->vram_write(s_up_x, s_up_y, s_up_w, s_up_h, s_up_buf.data(), st);
    icons_vram_changed();
    hd_text_vram_changed();
}

// A rectangle of VRAM written from outside the GP0 stream (cdrom.cpp: the Four Fords label): what a finished upload
// does, without touching a command or an upload the game has under way
void gpu_vram_write(int x, int y, int w, int h, const u16* data) {
    w2_flush();
    shared_write(x, y, w, h, data);
    g_renderer->vram_write(x, y, w, h, data, st);
    icons_vram_changed();
    hd_text_vram_changed();
}

void gpu_gp0(u32 w) {
    if (s_upload) {
        for (int k = 0; k < 2 && s_up_n < s_up_total; k++) s_up_buf[s_up_n++] = (u16)(w >> (16 * k));
        if (s_up_n >= s_up_total) finish_upload();
        return;
    }
    const u32 w_at = g_gpu_word_at;
    if (w_at) g_gpu_word_at += 4;
    if (s_cmd_len < 64) s_cmd_at[s_cmd_len] = w_at;
    if (s_cmd_len == 0) {
        s_cmd[0] = w;
        s_cmd_len = 1;
        s_cmd_need = cmd_length(w);
        s_polyline = s_cmd_need < 0;
        if (!s_polyline && s_cmd_need == 1) { exec_command(); s_cmd_len = 0; }
        return;
    }
    if (s_polyline) {
        u32 c = s_cmd[0] >> 24;
        bool g = c & 0x10;
        // terminator is accepted where a new vertex starts (after the first segment)
        int per = g ? 2 : 1;
        bool at_vertex = s_cmd_len >= (g ? 4 : 3) && ((s_cmd_len - 1) % per) == 0;
        if (at_vertex && (w & 0xF000F000) == 0x50005000) { s_cmd_len = 0; return; }
        s_cmd[s_cmd_len++] = w;
        // draw the newest segment when it is complete
        if (g) {
            if (s_cmd_len >= 4 && (s_cmd_len % 2) == 0) {
                int n = s_cmd_len;
                draw_line_seg(s_cmd[n - 4], s_cmd[n - 3], s_cmd[n - 2], s_cmd[n - 1], c & 0x02, true, 0, 0);
                if (s_cmd_len >= 62) { s_cmd[0] = (s_cmd[n - 2] & 0xFFFFFF) | (s_cmd[0] & 0xFF000000); s_cmd[1] = s_cmd[n - 1]; s_cmd_len = 2; }
            }
        } else {
            if (s_cmd_len >= 3) {
                int n = s_cmd_len;
                draw_line_seg(s_cmd[0], s_cmd[n - 2], s_cmd[0], s_cmd[n - 1], c & 0x02, false, 0, 0);
                if (s_cmd_len >= 62) { s_cmd[1] = s_cmd[n - 1]; s_cmd_len = 2; }
            }
        }
        return;
    }
    s_cmd[s_cmd_len++] = w;
    if (s_cmd_len >= s_cmd_need) {
        exec_command();
        s_cmd_len = 0;
    }
}

void gpu_gp1(u32 v) {
    w2_flush();
    u32 c = (v >> 24) & 0x3F;
    switch (c) {
    case 0x00: gpu_reset(); break;
    case 0x01: s_cmd_len = 0; s_upload = false; break;
    case 0x02: s_irq = false; break;
    case 0x03: s_disp_off = v & 1; break;
    case 0x04: s_dma_dir = v & 3; break;
    case 0x05: {
        u32 ox = s_disp_x, oy = s_disp_y;
        s_disp_x = v & 0x3FE; s_disp_y = (v >> 10) & 0x1FF;
        if (s_disp_x != ox || s_disp_y != oy) { // a finished frame is shown
            interp_flip(gpu_display());
            fps_game_frame();
            s_flips++;
            w2_flip();
        }
        if (gpu_tracing()) {
            plog("  display %d,%d\n", s_disp_x, s_disp_y);
            static int stacks = 0; // the first few flips: who presents (finds the game's main loop)
            if (stacks++ < 2) { void platform_log_stack_here(); platform_log_stack_here(); }
        }
        break;
    }
    case 0x06: s_hrange = v & 0xFFFFFF; break;
    case 0x07: s_vrange = v & 0xFFFFF; break;
    case 0x08: set_display_mode(v & 0x7F); break;
    case 0x09: s_tex_disable_allowed = v & 1; break;
    case 0x10: case 0x11: case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x17:
    case 0x18: case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F:
        switch (v & 7) {
        case 2: s_gpuread = st.tex_mask_x | (st.tex_mask_y << 5) | (st.tex_off_x << 10) | (st.tex_off_y << 15); break;
        case 3: s_gpuread = st.clip_x1 | (st.clip_y1 << 10); break;
        case 4: s_gpuread = st.clip_x2 | (st.clip_y2 << 10); break;
        case 5: s_gpuread = ((u32)s_offx & 0x7FF) | (((u32)s_offy & 0x7FF) << 11); break;
        case 7: s_gpuread = 2; break;
        }
        break;
    default: break;
    }
}

u32 gpu_read_data() {
    if (!s_download) return s_gpuread;
    const u16* src = s_dn_shared ? s_vram_shared : s_vram;
    u32 v = 0;
    for (int k = 0; k < 2; k++) {
        if (s_dn_i < s_dn_total) {
            int x = (s_dn_x + s_dn_i % s_dn_w) & 1023, y = (s_dn_y + s_dn_i / s_dn_w) & 511;
            v |= (u32)src[y * 1024 + x] << (16 * k);
            s_dn_i++;
        }
    }
    if (s_dn_i >= s_dn_total) s_download = false;
    s_gpuread = v;
    return v;
}

void gpu_dma_write(const u32* words, int n) {
    for (int i = 0; i < n; i++) {
        if (s_upload) {
            // fast path for large uploads
            while (i < n && s_up_n + 2 <= s_up_total) {
                s_up_buf[s_up_n++] = (u16)words[i];
                s_up_buf[s_up_n++] = (u16)(words[i] >> 16);
                i++;
            }
            if (i >= n) { if (s_up_n >= s_up_total) finish_upload(); break; }
        }
        gpu_gp0(words[i]);
    }
}

u32 gpu_read(u32 off) {
    if (off == 0) return gpu_read_data();
    return gpustat();
}

void gpu_write(u32 off, u32 v) {
    if (off == 0) gpu_gp0(v);
    else gpu_gp1(v);
}

// snapshot.h: the picture memory and what the game last told the graphics chip. Saving first asks the renderer for
// the picture memory as it is now (a hardware renderer keeps it on the video card); loading gives it all back to the
// renderer, and drops the frames kept for the in-between pictures, which are of another moment.
void gpu_snap(Snap& s) {
    s.section("GPU ");
    const int VRAM_WIDTH = 1024, VRAM_HEIGHT = 512;
    if (!s.loading) {
        g_renderer->flush();
        g_renderer->vram_read(0, 0, VRAM_WIDTH, VRAM_HEIGHT);
    }
    s.raw(s_vram, (size_t)VRAM_WIDTH * VRAM_HEIGHT * sizeof(u16));
    s.value(st);
    s.value(s_e1);
    s.value(s_offx);
    s.value(s_offy);
    s.value(s_tex_disable_allowed);
    s.value(s_disp_x);
    s.value(s_disp_y);
    s.value(s_hrange);
    s.value(s_vrange);
    s.value(s_dmode);
    s.value(g_cycles_per_line);
    s.value(g_lines_per_frame);
    s.value(s_disp_off);
    s.value(s_flips);
    s.value(s_dma_dir);
    s.value(s_irq);
    s.value(s_field);
    s.value(s_cmd);
    s.value(s_cmd_at);
    s.value(s_cmd_len);
    s.value(s_cmd_need);
    s.value(s_polyline);
    s.value(s_upload);
    s.value(s_up_x);
    s.value(s_up_y);
    s.value(s_up_w);
    s.value(s_up_h);
    s.value(s_up_n);
    s.value(s_up_total);
    s.list(s_up_buf);
    s.value(s_download);
    s.value(s_dn_x);
    s.value(s_dn_y);
    s.value(s_dn_w);
    s.value(s_dn_h);
    s.value(s_dn_i);
    s.value(s_dn_total);
    s.value(s_gpuread);
    if (s.loading && s.ok) {
        GpuDrawState plain{};   // no mask bit set or checked: the words go in as they are
        plain.clip_x2 = VRAM_WIDTH - 1;
        plain.clip_y2 = VRAM_HEIGHT - 1;
        g_renderer->vram_write(0, 0, VRAM_WIDTH, VRAM_HEIGHT, s_vram, plain);
        gpu_vram_touch(0, 0, VRAM_WIDTH, VRAM_HEIGHT);
        interp_reset();
    }
}
