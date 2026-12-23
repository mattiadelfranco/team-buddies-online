// hd_front.cpp - trial of the HD look (TB_HD): the game's menus as hd_menu.cpp draws them, over the game's picture.
//
// The front end (MNU, European disc) builds and sends a frame in 800C5B88 (its screen: 800D18B4), with a routine for a numbered
// picture (800CD06C; 800CD160 for one wider than a texture page), one for a line of text (800CD9AC) and one for OPTIONS'
// bars (800C9938). Their entries are hooked (recomp/region_pal.inc) and what they are asked for is kept, with the span of
// RAM the frame's primitives went to. When the list that holds them goes out and its picture is shown, that is the menu
// drawn over it. Whatever is not such a list - the loading pictures, the films, the memory card's questions, a battle -
// has none, so it stays as the game draws it. Everything here only reads the emulated memory.
#include "hd_front.h"
#include "hud_hd.h"
#include "icon_atlas.h"
#include "platform_common.h"
#include "rec.h"
#include "region.h"
#include "tbmap.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace {

const u32 DRAW_BUF = ra(0x80042F50u);       // hud_source.cpp's
const u32 STATE = ra(0x800CF3C0u), PICTURES = ra(0x800CDBC0u), FONT_SMALL = ra(0x800CF3A8u);
const u32 TS_SEATS = ra(0x800CF320u);       // TEAM SELECT: 24 bytes each, first its s16 x, y (online_menu.cpp)
const u32 TS_CURSOR = ra(0x800CF380u);      // the seat in use
const u32 LANGUAGE = ra(0x8004A9C4u);       // the choice of the language screen
const u32 TEXT_FN = ra(0x800CB4B8u), TEXT_SIZE = 0x89C;
const int TEAM_SELECT = 1, CUSTOM_MAP = 35; // the picture cdrom.cpp makes for the name of a map of the players' own

u32 s_buffer;                  // the buffer it is built in, 0: none

typedef std::shared_ptr<const std::vector<u32>> Texels; // the painter's thread may still hold one that was read again
struct Art { u32 at[2] = {}, crc = 0; Texels px; }; // a picture's texels, decoded again when they change
std::map<int, Art> s_art;
struct Frame { HdMenu m; std::vector<Texels> px; u32 lo = 0, hi = 0; int age = 0; };
Frame s_built;                 // being built
std::vector<Frame> s_waiting;  // built, their lists not sent yet
Frame s_sent, s_shown;         // of the list going out, of the picture shown
bool s_any_sent, s_on;

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

// the game's own texels of picture n, for one hd_menu may have no drawing of
void texels(HdMenuPic& q) {
    const u32 r = PICTURES + 20u * (u32)q.n;
    const u16 clut = mem_read16(r), page = mem_read16(r + 2), mode = mem_read16(r + 4);
    const int u = mem_read16(r + 6), v = mem_read16(r + 8), w = (int)q.w, h = (int)q.h, per = mode == 0 ? 4 : mode == 1 ? 2 : 1;
    if (w <= 0 || h <= 0 || w > 256 || h > 256) return;
    const u16* vram = gpu_vram();
    const int x = (page & 15) * 64 + u / per, y = (page >> 4 & 1) * 256 + v, cx = (clut & 63) * 16, cy = clut >> 6 & 511;
    std::vector<u8> b;
    b.reserve((size_t)(w / per * h * 2));
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w / per; i++) {
            const u16 t = vram[(y + j & 511) * 1024 + (x + i & 1023)];
            b.push_back((u8)t);
            b.push_back((u8)(t >> 8));
        }
    q.crc = tbmap::crc32(b.data(), b.size());
    Art& a = s_art[q.n];
    const u32 at[2] = {(u32)clut << 16 | page, (u32)(u | v << 16)};
    if (!a.px || a.crc != q.crc || memcmp(a.at, at, sizeof at)) {
        a.crc = q.crc;
        memcpy(a.at, at, sizeof at);
        auto px = std::make_shared<std::vector<u32>>((size_t)w * h, 0u);
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                const u16 t = vram[(y + j & 511) * 1024 + (x + i / per & 1023)];
                const u16 c = per == 1 ? t : vram[cy * 1024 + (cx + (per == 4 ? t >> (i & 3) * 4 & 15 : t >> (i & 1) * 8 & 255) & 1023)];
                if (c) (*px)[(size_t)j * w + i] = 0xFF000000u | (u32)(c >> 10 & 31) * 255 / 31 << 16 | (u32)(c >> 5 & 31) * 255 / 31 << 8 | (u32)(c & 31) * 255 / 31;
            }
        a.px = px;
    }
    s_built.px.push_back(a.px);
    q.px = a.px->data();
    q.pw = w;
    q.ph = h;
}

bool in_text(u32 from) { return from >= TEXT_FN && from < TEXT_FN + TEXT_SIZE; }

void add_picture(int n, float x, float y, bool centred) {
    if (n < 0 || n > 277) return;
    HdMenuPic q{n, x, y, (float)mem_read16(PICTURES + 20u * (u32)n + 10), (float)mem_read16(PICTURES + 20u * (u32)n + 12)};
    if (centred) { q.x -= q.w / 2; q.y -= q.h / 2; }
    for (const HdMenuPic& o : s_built.m.pics) if (o.n == n && o.x == q.x && o.y == q.y) return;
    if (n == CUSTOM_MAP && q.w > 100) { q.n = 15; q.name = cd_custom_map_name(); }
    if (n >= 57 && n < 238) q.toy = n - 57;
    if (q.toy >= 0 || (n >= 39 && n < 43) || (n >= 44 && n < 47) || n == 277) texels(q);
    s_built.m.pics.push_back(q);
}

int lang_now() {
    const int shown = hd_text_language(); // online the game runs in English, the player's own is only shown
    const u32 l = shown > 0 ? (u32)shown : mem_read32(LANGUAGE);
    return l < 3 ? (int)l : 0;
}

} // namespace

void hd_front_begin() {
    s_buffer = 0;
    // with others the port adds its own lines and questions to the game's list (online_menu.cpp flow_draw): not covered
    if (!hud_hd_on() || netplay_active() || !online_flow_idle()) return;
    s_built = Frame();
    s_built.m.state = (int)mem_read32(STATE);
    s_built.m.lang = lang_now();
    s_built.lo = prim_pos();
    s_buffer = mem_read32(DRAW_BUF);
}

void hd_front_end() {
    if (!s_buffer) return;
    const bool same = s_buffer == mem_read32(DRAW_BUF); // else a loop of the game's own (memory card) drew frames meanwhile
    s_buffer = 0;
    s_built.hi = prim_pos();
    if (!same || s_built.hi <= s_built.lo || (s_built.m.pics.empty() && s_built.m.texts.empty())) return;
    HdMenu& m = s_built.m;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f; // the gold frame's pieces
    for (const HdMenuPic& q : m.pics)
        if (q.n >= 258 && q.n < 266) { x0 = std::min(x0, q.x); y0 = std::min(y0, q.y); x1 = std::max(x1, q.x + q.w); y1 = std::max(y1, q.y + q.h); }
    if (x1 > x0) { m.sel[0] = x0 + 16; m.sel[1] = y0 + 8; m.sel[2] = x1 - x0 - 32; m.sel[3] = y1 - y0 - 16; }
    m.pics.erase(std::remove_if(m.pics.begin(), m.pics.end(), [](const HdMenuPic& q) { return q.n >= 258 && q.n < 266; }), m.pics.end());
    if (m.state == TEAM_SELECT) {
        const u32 i = mem_read16(TS_CURSOR);
        if (i < 4) {
            const float x = (s16)mem_read16(TS_SEATS + 24 * i), y = (s16)mem_read16(TS_SEATS + 24 * i + 2);
            for (const HdMenuPic& q : m.pics)
                if (q.n >= 47 && q.n < 56 && q.x == x && q.y == y) { m.sel[0] = x; m.sel[1] = y; m.sel[2] = q.w; m.sel[3] = q.h; }
        }
    }
    if (s_waiting.size() < 4) s_waiting.push_back(std::move(s_built));
}

void hd_front_picture(CPU* c) {
    if (s_buffer) add_picture((int)c->r[4], (float)(c->r[6] & 0xFFFF), (float)(c->r[7] & 0xFFFF), mem_read32(c->r[29] + 28) != 0);
}

void hd_front_wide(CPU* c) {
    if (s_buffer) add_picture((int)c->r[4], (float)(c->r[6] & 0xFFFF), (float)(c->r[7] & 0xFFFF), false);
}

void hd_front_bar(CPU* c) { // 125 wide; 2048 is full
    if (s_buffer) s_built.m.bars.push_back({(float)(c->r[4] & 0xFFFF), (float)(c->r[5] & 0xFFFF), 125, 16, (float)(c->r[6] & 0xFFFF) / 2048});
}

// a line as the game's routine sets it: its letters' advances from the font's table, flags 1 in the middle of the
// screen, 2 round x, 4 ending at x; "\n" a new line, "_" and a letter a button (or nothing)
void hd_front_text(CPU* c) {
    if (!s_buffer || in_text(c->r[31])) return; // the copies of a chosen line
    const u32 font = c->r[4], glyphs = mem_read32(font), flags = mem_read32(c->r[29] + 16), rgb = mem_read32(c->r[29] + 20);
    const int gap = font == mem_read32(FONT_SMALL) ? 1 : 2;
    const int row = mem_read8(glyphs + 8u * mem_read8(glyphs + 'A') + 259);
    const int r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
    HdMenuText t;
    t.selected = flags >> 4 & 1;
    t.align = flags & 3 ? 0 : flags & 4 ? 1 : -1;
    t.h = (float)row;
    if (r > 0x50 && g > 0x50 && b < 0x40) t.colour = 0xFFD84A;
    else if (r < 0x50 && g < 0x50 && b < 0x50) t.colour = 0x9AA29C; // not to be had now
    auto advance = [&](u8 ch) { const int i = mem_read8(glyphs + ch); return i ? mem_read8(glyphs + 8u * (u32)i + 258) + gap : 0; };
    u32 s = c->r[7];
    float left = 0;
    for (int line = 0; line < 12; line++) {
        int w = 0, n = 0;
        while (n < 200 && mem_read8(s + n) && mem_read8(s + n) != '\n') { w += advance(mem_read8(s + n)); n++; }
        const float x = (float)(s16)c->r[5];
        if (line == 0 || flags & 4) left = flags & 1 ? (640 - w) / 2.f : flags & 2 ? x - w / 2 : flags & 4 ? x - w : x;
        float pen = left;
        t.y = (float)(s16)c->r[6] + line * (row + 2);
        t.x = pen;
        t.s.clear();
        auto put = [&] {
            while (!t.s.empty() && t.s.back() == ' ') t.s.pop_back();
            t.w = pen - t.x - gap;
            if (!t.s.empty()) s_built.m.texts.push_back(t);
            t.s.clear();
        };
        for (int i = 0; i < n; i++) {
            const u8 ch = mem_read8(s + i);
            if (ch == '_' && i + 1 < n) { put(); i++; t.x = pen; continue; }
            if (ch < ' ') continue; // the disc's lines end in "\r"
            if (t.s.empty() && ch == ' ') { pen += advance(ch); t.x = pen; continue; }
            t.s += (char)ch;
            pen += advance(ch);
        }
        put();
        s += n;
        if (mem_read8(s) != '\n') break;
        s++;
    }
}

// ---------------------------------------------------------------- the lists (hud_source.cpp)
void hd_front_packet(u32 addr) {
    for (size_t i = 0; i < s_waiting.size(); i++)
        if (addr >= s_waiting[i].lo && addr < s_waiting[i].hi) {
            s_sent = std::move(s_waiting[i]);
            s_any_sent = true;
            s_waiting.erase(s_waiting.begin(), s_waiting.begin() + (long)i + 1);
            return;
        }
}

void hd_front_list_end() {
    while (!s_waiting.empty() && ++s_waiting.front().age > 3) s_waiting.erase(s_waiting.begin());
}

void hd_front_frame() {
    s_on = s_any_sent;
    if (s_on) std::swap(s_shown, s_sent);
    s_any_sent = false;
}

// ---------------------------------------------------------------- over the picture
namespace {

// the button as the port shows it now: the player's key, a pad's of the Xbox kind (icon_atlas.h), or the PlayStation's
void button(HdMenuPic& q) {
    static const int icon[8] = {ICON_CROSS, ICON_CROSS, ICON_CROSS, ICON_TRIANGLE, ICON_SQUARE, ICON_CIRCLE, ICON_START, ICON_SELECT};
    const int id = icon[q.n - 246];
    float size;
    if (g_input_device == DEV_KEYBOARD) {
        if (const char* t = icon_key_cap(id, ICON_CELL, size)) q.key = t;
        return;
    }
    const int slot = icon_slot(g_input_device, (IconId)id);
    int w, h;
    const u32* atlas = icon_atlas_pixels(w, h);
    if (slot < 0 || !atlas) return;
    static std::map<int, std::vector<u32>> cells;
    std::vector<u32>& c = cells[slot];
    if (c.empty()) {
        c.resize((size_t)ICON_CELL * ICON_CELL);
        const u32* from = atlas + (size_t)(slot / ICON_COUNT) * ICON_CELL * w + (slot % ICON_COUNT) * ICON_CELL;
        for (int y = 0; y < ICON_CELL; y++)
            for (int x = 0; x < ICON_CELL; x++) {
                const u32 p = from[(size_t)y * w + x];
                c[(size_t)y * ICON_CELL + x] = (p & 0xFF00FF00u) | (p >> 16 & 255) | (p & 255) << 16;
            }
    }
    q.px = c.data();
    q.pw = q.ph = ICON_CELL;
}

std::string key_of(const HdMenu& m, int w, int h) {
    std::string k;
    auto put = [&](const auto& v) { k.append((const char*)&v, sizeof v); };
    auto text = [&](const std::string& s) { k += s; k += '\0'; };
    put(w); put(h); put(m.state); put(m.lang); put(m.sel);
    for (const HdMenuPic& q : m.pics) { put(q.n); put(q.x); put(q.y); put(q.crc); put(q.px); text(q.key); text(q.name); }
    for (const HdMenuText& t : m.texts) { text(t.s); put(t.x); put(t.y); put(t.w); put(t.selected); put(t.colour); put(t.align); }
    for (const HdMenuBar& b : m.bars) { put(b.x); put(b.y); put(b.value); }
    return k;
}

} // namespace

namespace {

// A screen's first drawing takes longer than a frame may: a thread of its own paints, the last asked for. Until it is
// done the picture before stays, or the bare ground, painted ahead for the window's size, when there is none.
struct Painter {
    std::mutex mx;
    std::condition_variable cv, cv_ground;
    bool started = false, due = false, done = false;
    int w = 0, h = 0, ground_w = 0, ground_h = 0; // the ground's: asked for
    bool ground_due = false;
    std::shared_ptr<const VecPic> ground;
    Frame job;
    std::string job_key, done_key;
    VecPic out;
};
Painter& painter() {
    static Painter* const p = new Painter; // never freed: its thread runs until the program ends
    return *p;
}

void paint() {
    Painter& t = painter();
    static const bool told = getenv("TB_HD_LOG") != nullptr;
    VecPic p;
    std::unique_lock<std::mutex> lock(t.mx);
    for (;;) {
        t.cv.wait(lock, [&] { return t.due || t.ground_due; });
        if (t.ground_due) {
            t.ground_due = false;
            const int w = t.ground_w, h = t.ground_h;
            lock.unlock();
            auto g = std::make_shared<VecPic>();
            HdMenu bare; // HOME's: no panel
            bare.state = 0;
            hd_menu(*g, w, h, bare);
            lock.lock();
            t.ground = g;
            t.cv_ground.notify_all();
            continue;
        }
        t.due = false;
        const Frame f = std::move(t.job);
        const std::string key = t.job_key;
        const int w = t.w, h = t.h;
        lock.unlock();
        const long long t0 = plat_ticks();
        hd_menu(p, w, h, f.m);
        if (told) plog("hd menu: screen %d drawn in %.1f ms at %d x %d (%zu pictures, %zu texts)\n", f.m.state,
                       (double)(plat_ticks() - t0) * 1000 / (double)plat_tick_hz(), w, h, f.m.pics.size(), f.m.texts.size());
        lock.lock();
        std::swap(t.out, p);
        t.done_key = key;
        t.done = true;
    }
}

} // namespace

const FpsOverlay* hd_front_overlay(int ww, int wh) {
    static FpsOverlay o;
    static VecPic p;
    static std::string asked;
    static bool ready; // p is of the menus shown without a break until now
    static std::shared_ptr<const VecPic> bare; // the ground on show
    static long long since = 0;
    static const bool told = getenv("TB_HD_LOG") != nullptr;
    Painter& t = painter();
    if (hud_hd_on() && ww > 0 && wh > 0) {
        std::lock_guard<std::mutex> g(t.mx);
        if (t.ground_w != ww || t.ground_h != wh) {
            t.ground_w = ww;
            t.ground_h = wh;
            t.ground_due = true;
            if (!t.started) { t.started = true; std::thread(paint).detach(); }
            t.cv.notify_one();
        }
    }
    if (!s_on || !hud_hd_on() || ww <= 0 || wh <= 0) {
        if (ready || !asked.empty()) { ready = false; asked.clear(); bare.reset(); }
        return nullptr;
    }
    HdMenu m = s_shown.m;
    for (HdMenuPic& q : m.pics) if (q.n >= 246 && q.n < 254) button(q);
    std::string k = key_of(m, ww, wh);
    std::unique_lock<std::mutex> g(t.mx);
    if (k != asked) {
        asked.swap(k);
        t.job = s_shown;
        t.job.m = std::move(m);
        t.job_key = asked;
        t.w = ww;
        t.h = wh;
        t.done = false;
        t.due = true;
        t.cv.notify_one();
    }
    if (t.done && (t.done_key == asked || ready)) { // one of a moment ago too, while the next is painted
        std::swap(p, t.out);
        t.done = false;
        ready = true;
        o.version++;
    }
    const VecPic* show = &p;
    if (!ready || p.w != ww || p.h != wh) {
        // the first picture of all may be a menu (skip_intro), or the window changed size: one short wait
        const auto here = [&] { return t.ground && t.ground->w == ww && t.ground->h == wh; };
        if (!here()) {
            const long long t0 = plat_ticks();
            t.cv_ground.wait_for(g, std::chrono::milliseconds(150), here);
            if (told) plog("hd menu: waited %.1f ms for the ground\n", (double)(plat_ticks() - t0) * 1000 / (double)plat_tick_hz());
        }
        if (!t.ground || t.ground->w != ww || t.ground->h != wh) {
            if (told) plog("hd menu: no ground yet, the game's own picture\n");
            return nullptr;
        }
        if (bare != t.ground) { bare = t.ground; o.version++; since = plat_ticks(); }
        show = bare.get();
    } else if (bare) {
        if (told) plog("hd menu: ground alone for %.1f ms\n", (double)(plat_ticks() - since) * 1000 / (double)plat_tick_hz());
        bare.reset();
        o.version++;
    }
    o.rgba = show->px.data();
    o.w = show->w;
    o.h = show->h;
    o.x = o.y = 0;
    return &o;
}
