// hd_front.cpp - the game's menus as hd_menu.cpp draws them, over the game's picture.
//
// The front end (MNU, European disc) builds and sends a frame in 800C5B88 (its screen: 800D18B4), with a routine for a numbered
// picture (800CD06C; 800CD160 for one wider than a texture page), one for a line of text (800CD9AC) and one for OPTIONS'
// bars (800C9938). Their entries are hooked (recomp/region_pal.inc) and what they are asked for is kept, with the span of
// RAM the frame's primitives went to. When the list that holds them goes out and its picture is shown, that is the menu
// drawn over it. Whatever is not such a list - the loading pictures, the films, a battle - has none, so it stays as the
// game draws it. Everything here only reads the emulated memory.
// The same way a mission's words and GET READY (HD_BRIEFING: ROT 800CDA38 and its copy in MNU), the memory card's questions
// (HD_CARD: SYS 8003B1D8, a loop of its own with a list at every turn) and the park (HD_PARK: ROT 800C4AA8, over its 3D
// scene): there the game's texts, buttons and turning arrows are left out of the list by the packets their routines wrote
// (hud_source.cpp), and only when ours were ready as the list went out. The loading pictures (HD_LOADING) have no list:
// they begin and end with the game's routines (SYS 8003A6CC, 8003ABB8, 8003B070).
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
const u32 TEAM_NAME = ra(0x800CFA24u);      // TEAM EDIT: the name being written, up to 8 letters
const u32 MENU_CLOCK = ra(0x800CF3B8u);     // the menus' frames
const u32 LANGUAGE = ra(0x8004A9C4u);       // the choice of the language screen
const u32 TEXT_FN = ra(0x800CB4B8u), TEXT_SIZE = 0x89C;
const int TEAM_SELECT = 1, TEAM_EDIT = 6, CUSTOM_MAP = 35; // the picture cdrom.cpp makes for the name of a map of the players' own

u32 s_buffer;                  // the buffer it is built in, 0: none

typedef std::shared_ptr<const std::vector<u32>> Texels; // the painter's thread may still hold one that was read again
struct Art { u32 at[2] = {}, crc = 0; Texels px; }; // a picture's texels, decoded again when they change
std::map<int, Art> s_art;
struct Span { u32 lo, hi; };
struct Frame {
    HdMenu m;
    std::vector<Texels> px;
    u32 lo = 0, hi = 0;
    int age = 0;
    std::vector<size_t> blocks; // HD_PARK: where each text of the game's begins among m.texts (its lines keep together)
    std::vector<Span> texts;   // HD_PARK: the game's own of what is drawn here
    bool left_out = false;     // they were
};
Frame s_built;                 // being built
std::vector<Frame> s_waiting;  // built, their lists not sent yet
Frame s_sent, s_shown;         // of the list going out, of the picture shown
bool s_any_sent, s_on;
bool s_list;                   // a list, whose ever, went out since the last picture
bool s_queued;                 // the last of s_waiting is this frame's
bool s_park_ready;             // the park's words are drawn: the game's can be left out
int s_page, s_title = -1;      // HD_BRIEFING, HD_PARK or HD_CARD while its frame is built; the briefing's index
u32 s_text_lo, s_turn_lo, s_medal_lo; // a text, an arrow or a medal being written, 0: none
Frame s_load;                  // the loading picture
bool s_loading;
u64 s_load_since;
int s_load_over;               // the disc is done: 1, a list has gone out since: 2; the next frame shown ends it
u32 s_names;                   // the park's font for the names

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
            const u16 t = vram[((y + j) & 511) * 1024 + ((x + i) & 1023)];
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
                const u16 t = vram[((y + j) & 511) * 1024 + ((x + i / per) & 1023)];
                const u16 c = per == 1 ? t : vram[cy * 1024 + ((cx + (per == 4 ? (t >> (i & 3) * 4) & 15 : (t >> (i & 1) * 8) & 255)) & 1023)];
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

int hd_language() { return lang_now(); }

void hd_front_begin() {
    hd_word_place(HD_AT_NONE, 0);
    s_buffer = 0;
    s_queued = false;
    hd_menu_levels();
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
    s_queued = s_waiting.size() < 4;
    if (s_queued) s_waiting.push_back(std::move(s_built));
}

// With others the port adds lines of its own to the list just built, before it goes out (online_menu.cpp flow_draw), with the
// game's routines: they belong to the same screen.
void hd_front_more(bool on) {
    if (on && s_queued && !s_waiting.empty()) {
        s_built = std::move(s_waiting.back());
        s_waiting.pop_back();
        s_buffer = mem_read32(DRAW_BUF);
    } else if (!on && s_buffer) {
        s_buffer = 0;
        s_waiting.push_back(std::move(s_built));
    }
    s_queued = false;
}

void hd_front_piece(int n, int x, int y, int w, int h) { // a picture of the game's drawn without its routine
    if (s_buffer) s_built.m.pics.push_back({n, (float)x, (float)y, (float)w, (float)h});
}

static size_t s_ask_texts, s_ask_pics;
void hd_front_ask_begin() {
    s_ask_texts = s_built.m.texts.size();
    s_ask_pics = s_built.m.pics.size();
}

// what came since then is a question in this box; w 0: another player's, not shown here
void hd_front_ask_end(int x, int y, int w, int h) {
    if (!s_buffer) return;
    HdMenu& m = s_built.m;
    if (w <= 0) {
        m.texts.resize(std::min(m.texts.size(), s_ask_texts));
        m.pics.resize(std::min(m.pics.size(), s_ask_pics));
        return;
    }
    const float box[4] = {(float)x, (float)y, (float)w, (float)h};
    std::copy(box, box + 4, m.ask);
    m.ask_texts = s_ask_texts;
    m.ask_pics = s_ask_pics;
}

void hd_front_reset() { // the game starts again: what it was building or loading never comes
    s_buffer = 0;
    s_page = 0;
    s_queued = s_loading = s_any_sent = s_on = s_list = false;
    s_waiting.clear();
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
    else if (g > 0xB0 && r < 0x90 && b < 0x90) t.colour = 0xA6E86A; // READY
    else if (r < 0x50 && g < 0x50 && b < 0x50) t.colour = 0x9AA29C; // not to be had now
    auto advance = [&](u8 ch) { const int i = mem_read8(glyphs + ch); return i ? mem_read8(glyphs + 8u * (u32)i + 258) + gap : 0; };
    u32 s = c->r[7];
    if (s == TEAM_NAME && s_built.m.state == TEAM_EDIT) { // all of it, spaces too; the game marks the last letter (8) with a line that blinks
        t.typed = HD_NAME | (flags & 8 ? HD_NAME_CHOSEN | (mem_read32(MENU_CLOCK) & 16 ? HD_NAME_MARK : 0) : 0);
        t.x = (float)(s16)c->r[5];
        t.y = (float)(s16)c->r[6];
        t.w = 0;
        for (int i = 0; i < 12 && mem_read8(s + i); i++) t.s += (char)mem_read8(s + i);
        s_built.m.texts.push_back(t);
        return;
    }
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
            // online the game's text is English: the player's own language in its place, as gpu.cpp sets its letters
            std::string key;
            for (char q : t.s) if (q != ' ') key += q;
            if (const std::string* local = hd_text_translate(key)) {
                const float w = t.w * (float)local->size() / (float)t.s.size();
                if (t.align >= 0 && w > t.w) t.x -= t.align ? w - t.w : (w - t.w) / 2;
                t.w = std::max(t.w, w);
                t.s = *local;
            }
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

// ---------------------------------------------------------------- a mission's words, the park
namespace {

bool page_begin(int state) {
    hd_word_place(HD_AT_NONE, 0);
    s_page = 0;
    s_text_lo = s_turn_lo = s_medal_lo = 0;
    hd_menu_levels();
    s_buffer = 0;
    s_built = Frame();
    s_built.m.state = state;
    s_built.m.lang = lang_now();
    s_built.lo = prim_pos();
    s_page = state;
    return true;
}

void left_out(u32 lo, u32 hi) { if (s_page == HD_PARK && lo && hi > lo) s_built.texts.push_back({lo, hi}); }

} // namespace

void hd_page_title(u32 index) {
    hd_menu_levels();
    s_title = 1000 + (int)(index & 0xFFFF);
}

// a mission's words (a1) are about to be broken in lines of a2: a paragraph ends in "\r\n", and here always leaves an empty
// line; the lines are as long as the port's letters let them. Online the text stays the game's: it scrolls by its lines
void hd_page_wrap(CPU* c) {
    if (netplay_active() || !hd_menu_word(s_title, 0)) return;
    std::string t;
    for (u32 s = c->r[5]; mem_read8(s) && t.size() < 8192; s++) t += (char)mem_read8(s);
    auto blank = [&](size_t a) { while (a < t.size() && (t[a] == ' ' || t[a] == '\r')) a++; return a >= t.size() || t[a] == '\n'; };
    size_t start = 0, space = std::string::npos;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '\n') {
            if (i > start && t[i - 1] == '\r' && !blank(start) && !blank(i + 1)) t[i - 1] = '\n';
            start = i + 1, space = std::string::npos;
        } else if (t[i] == ' ') space = i;
        else if (t[i] > ' ' && space != std::string::npos && vec_text_width(t.substr(start, i + 1 - start), HD_BRIEFING_SIZE) > HD_BRIEFING_WIDE) {
            t[space] = '\n';
            start = space + 1, space = std::string::npos;
        }
    }
    for (size_t i = 0; i < t.size(); i++) mem_write8(c->r[5] + (u32)i, (u8)t[i]);
    c->r[6] = 0x7FFF;
}

void hd_page_briefing(CPU* c) { // its window: s16 x, y, w, h on the routine's stack
    if (!hd_menu_word(s_title, 0) || !page_begin(HD_BRIEFING)) { s_page = 0; return; }
    s_built.m.title = s_title;
    for (int i = 0; i < 4; i++) s_built.m.win[i] = (float)(s16)mem_read16(c->r[29] + 32 + 2 * (u32)i);
}

void hd_page_card() { page_begin(HD_CARD); }

void hd_page_park(u32 names) {
    page_begin(HD_PARK);
    s_names = names;
}

void hd_page_end() {
    if (!s_page) return;
    s_page = 0;
    s_built.hi = prim_pos();
    if (s_built.hi > s_built.lo && s_waiting.size() < 4) s_waiting.push_back(std::move(s_built));
}

// SYS 80042490: font, x, y, text; the clip's top and bottom, a shine, the colour. "\n" a new line; "_" and a letter: the rest
// of the line in the middle of the screen (C), round x (D) or ending at x (R), else a button
// the picture's number (HdMenuPic) of a pad's button in a text: a letter names it, a digit what it does (pad: the player's
// choice of buttons, a mask each; 4 is kept last)
static int button_of(u8 k, u32 pad) {
    if (k == 'S') return 252;
    u32 mask = k == 'x' ? 0x4000 : k == 't' ? 0x1000 : k == 'q' ? 0x8000 : k == 'o' ? 0x2000 : 0;
    if (k >= '0' && k <= '9' && pad) mask = mem_read16(mem_read32(pad + 24) + 2 * (k == '4' ? 11 : k - '0'));
    switch (mask) {
    case 0x4000: return 246;
    case 0x1000: return 249;
    case 0x8000: return 250;
    case 0x2000: return 251;
    case 0x0400: return 280;
    case 0x0800: return 281;
    case 0x0100: return 282;
    case 0x0200: return 283;
    }
    return -1;
}

void hd_text_read(CPU* c, std::vector<HdMenuText>& texts, std::vector<HdMenuPic>& pics, u32 white, const float* scroll_x, u32 pad) {
    const u32 font = c->r[4], glyphs = mem_read32(font), sp = c->r[29], rgb = mem_read32(sp + 28);
    const int x0 = (s16)c->r[5], top = (s16)mem_read16(sp + 16), bottom = (s16)mem_read16(sp + 20);
    auto glyph = [&](u8 ch) { return glyphs + 256 + 8u * mem_read8(glyphs + ch); };
    const u32 a = glyph('A');
    const int row = mem_read8(a + 3), under = (s8)mem_read8(a + 5), next = mem_read8(glyph(' ') + 4);
    HdMenuText t;
    t.h = (float)row;
    const int r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
    if (r > 0x70 && g > 0x70 && b > 0x70) t.colour = white;
    else if (std::max({r, g, b}) - std::min({r, g, b}) > 0x20) t.colour = (u32)std::min(r * 2, 255) << 16 | (u32)std::min(g * 2, 255) << 8 | (u32)std::min(b * 2, 255);
    else t.colour = 0x9AA29C;
    u32 s = c->r[7];
    float y = (float)(s16)c->r[6];
    for (int line = 0; line < 40 && mem_read8(s); line++) {
        int n = 0;
        while (n < 400 && mem_read8(s + n) && mem_read8(s + n) != '\n') n++;
        const bool seen = y + under + row > top && y + under < bottom;
        t.scroll = scroll_x && (float)x0 == *scroll_x;
        t.align = -1;
        t.y = y + under;
        t.s.clear();
        float pen = (float)x0;
        t.x = pen;
        auto put = [&] {
            while (!t.s.empty() && t.s.back() == ' ') { t.s.pop_back(); pen -= mem_read8(glyph(' ') + 2); }
            t.w = pen - t.x;
            if (!t.s.empty() && seen) texts.push_back(t);
            t.s.clear();
        };
        for (int i = 0; i < n; i++) {
            const u8 ch = mem_read8(s + i);
            if (ch == '_' && i + 1 < n) {
                put();
                const u8 k = mem_read8(s + ++i);
                if (k == 'C' || k == 'D' || k == 'R') {
                    int w = 0;
                    for (int j = i + 1; j < n; j++) {
                        const u8 q = mem_read8(s + j);
                        if (q == '_') { w += 16; j++; } else if (mem_read8(glyphs + q)) w += mem_read8(glyph(q) + 2);
                    }
                    pen = k == 'C' ? (640 - w) / 2.f : k == 'D' ? (float)(x0 - w / 2) : (float)(x0 - w);
                    t.align = k == 'R' ? 1 : 0;
                } else {
                    const int button = button_of(k, pad);
                    if (button >= 0 && seen) pics.push_back({button, pen, y, 24, 12});
                    pen += 26;
                }
                t.x = pen;
                continue;
            }
            if (ch < ' ' || !mem_read8(glyphs + ch)) continue;
            const int w = mem_read8(glyph(ch) + 2);
            if (t.s.empty() && ch == ' ') { pen += w; t.x = pen; continue; }
            t.s += (char)ch;
            pen += w;
        }
        put();
        s += (u32)n;
        if (!mem_read8(s)) break;
        s++;
        y += next;
    }
}

// a text of the memory card's questions. The answers begin at x 100, one under the other; the one in use is written twice,
// first with a shine, then two lines higher without
static void card_text(CPU* c) {
    const bool choice = (s16)c->r[5] == 100, shine = mem_read32(c->r[29] + 24) != 0;
    std::vector<HdMenuText>& all = s_built.m.texts;
    const size_t first = all.size();
    hd_text_read(c, all, s_built.m.pics, 0xFFFFFF, nullptr);
    if (!choice) return;
    if (!shine && first && all.size() > first && all[first - 1].selected && all[first - 1].s == all[first].s) { all.resize(first); return; }
    for (size_t i = first; i < all.size(); i++) all[i].choice = true, all[i].selected = shine;
}

void hd_page_text(CPU* c) {
    if (!s_page) return;
    if (s_page == HD_CARD) { card_text(c); return; }
    s_text_lo = prim_pos();
    s_built.blocks.push_back(s_built.m.texts.size());
    hd_text_read(c, s_built.m.texts, s_built.m.pics, s_page == HD_PARK && c->r[4] == s_names ? 0xFFD84A : 0xFFFFFF, s_page == HD_BRIEFING ? s_built.m.win : nullptr);
}

void hd_page_text_end(u32 pos) { // pos: where its last primitive ends
    hd_word_text_end(pos & RAM_MASK);
    if (s_page && s_text_lo) left_out(s_text_lo, pos & RAM_MASK);
    s_text_lo = 0;
}

// the briefing's own pictures, by number (records of 20 bytes: +10 w, +12 h): the turning tank, the arrows up and down,
// the same two while held, the button that goes on, the one that goes back
void hd_page_picture(CPU* c, u32 records) {
    static const int k[8] = {-1, -1, 278, 279, -1, -1, 246, 249};
    if (s_page != HD_BRIEFING || c->r[4] > 7 || k[c->r[4]] < 0) return;
    const u32 q = records + 20 * c->r[4];
    s_built.m.pics.push_back({k[c->r[4]], (float)(c->r[6] & 0xFFFF), (float)(c->r[7] & 0xFFFF), (float)mem_read16(q + 10), (float)mem_read16(q + 12)});
}

// ROT 800C65A0, a button of the park with its word: at sp+32 the button's s16 x and the foot of its picture (a3: the
// picture's record), its sprite not written yet; the word comes as a text
void hd_page_prompt(CPU* c) {
    if (s_page != HD_PARK) return;
    const u32 n = c->r[8];
    const float w = (float)mem_read16(c->r[7] + 8), h = (float)mem_read16(c->r[7] + 10);
    const int button = n == 2 ? 246 : n == 1 ? 249 : n == 8 ? 250 : n == 3 ? 251 : -1;
    if (button < 0) return;
    s_built.m.pics.push_back({button, (float)(s16)mem_read16(c->r[29] + 32), (float)(s16)mem_read16(c->r[29] + 34) - h, w, h});
    const u32 lo = prim_pos();
    left_out(lo, lo + 24);
}

// ENG 8008EF48, a picture: its middle x, y (half of a2 above, a2 wide to each side), a3 the sprite, its colour on the stack:
// 9 to 15 what a mission's numbers count, 16 to 23 the medals, 33 to 41 the lessons of the training, 25 to 32 the frame round
// the chosen one, in pieces, before that
void hd_page_medal(CPU* c) {
    static float frame[2]; // the frame's middle
    s_medal_lo = 0;
    const u32 n = c->r[7] & 0xFFFF;
    if (s_page != HD_PARK || n < 9 || n == 12 || n > 41 || n == 24) return;
    s_medal_lo = prim_pos();
    const float size = (float)(s32)c->r[6], x = (float)(s16)c->r[4], y = (float)(s16)c->r[5];
    if (n == 25) frame[0] = x + 48, frame[1] = y + 20;
    if (n >= 25 && n < 33) return;
    int pic = (int)n + 284;
    float to = x;
    if (n >= 33) pic = (int)n - 33 + ((mem_read32(c->r[29] + 20) & 255) < 0x60 ? 330 : 320), to += 8; // the three rows of them in the middle of the screen
    else if (n < 16) pic = (n == 9 ? 2 : (int)n - 10) + (frame[0] == x && frame[1] == y ? 350 : 340);
    s_built.m.pics.push_back({pic, to - size, y - size / 2, 2 * size, size});
}
void hd_page_medal_end() {
    if (s_medal_lo) left_out(s_medal_lo, prim_pos());
    s_medal_lo = 0;
}

// ROT 800C7FE8, a turning arrow with L1 or R1 beside it, swinging: it begins, its places are known, it is written
void hd_page_turn(CPU* c, int part) {
    if (s_page != HD_PARK) return;
    if (part == 0) { s_turn_lo = prim_pos(); return; }
    if (part == 2) { left_out(s_turn_lo, prim_pos()); s_turn_lo = 0; return; }
    const u32 way = c->r[19];
    if (way != 8 && way != 16) { s_turn_lo = 0; return; } // up and down: the game's
    const float y = (float)(s16)c->r[18] + 5, x = (float)((s16)c->r[16] & ~1), at = (float)((s16)c->r[20] & ~1);
    s_built.m.pics.push_back({way == 8 ? 254 : 255, x - 8, y - 8, 16, 16});
    s_built.m.pics.push_back({way == 8 ? 280 : 281, at, y - 8, 32, 16});
}

// ---------------------------------------------------------------- the loading pictures
namespace { void ask(const Frame& f, int ww, int wh); }
extern u64 g_dbg_frames;

// LOADING (map -1) or a battle's: painted from here on, before the disc has given the game's own
void hd_load_begin(int map, bool mission) {
    s_loading = false;
    hd_menu_levels();
    s_load = Frame();
    HdMenu& m = s_load.m;
    m.state = HD_LOADING;
    m.title = 1100;
    m.lang = lang_now();
    if (mission) { // its tasks; the lessons have none
        m.task = map < 32 ? map : -1;
        m.title = map < 32 ? 1000 + map : 1102;
    } else if (map >= 0) {
        const int cover = cd_map_cover((u32)map, m.name);
        if (const char* t = cover < 0 ? nullptr : hd_menu_word(15 + cover, m.lang)) m.name = t;
        if (m.name.empty() && pack_on()) return; // a picture its author drew: the game shows it
    }
    m.bars.push_back({160, 230, 320, 10, 0});
    s_loading = true;
    s_load_over = 0;
    s_load_since = g_dbg_frames;
    if (m.task >= 0) plog("mission %d: loading\n", m.task);
    ask(s_load, 0, 0);
}

void hd_load_bar(int target) { if (s_loading) s_load.m.bars[0].value = std::clamp(target / 224.f, 0.f, 1.f); }

// the disc is done; the game's picture stays until it shows the next frame. A mission's tasks stay until a button is
// pressed: the load may have taken a second. The game waits where it is, frame by frame in its own VSync
void hd_load_end(CPU* c, u32 vsync) {
    if (!s_loading) return;
    HdMenu& m = s_load.m;
    if (m.task >= 0 && !netplay_active()) {
        m.bars.clear();
        m.pics.push_back({246, 0, 0, 0, 0});
        platform_loading_reset(); // at normal pace
        plog("mission %d: loaded, waiting for Continue\n", m.task);
        for (bool held = true;;) { // a button held since before counts once let go
            const u16 now = (g_pads[0].buttons | g_pads[1].buttons) & (PAD_CROSS | PAD_START);
            if (now && !held) break;
            held = now != 0;
            s_load_since = g_dbg_frames;
            const CPU saved = *c;
            c->r[4] = 0;
            c->r[31] = 0;
            rt_call(c, vsync);
            *c = saved;
        }
        plog("mission %d: Continue pressed\n", m.task);
    }
    s_load_over = 1;
}

// ---------------------------------------------------------------- the lists (hud_source.cpp)
bool hd_front_packet(u32 addr) {
    if (s_load_over == 1) s_load_over = 2;
    for (size_t i = 0; i < s_waiting.size(); i++)
        if (addr >= s_waiting[i].lo && addr < s_waiting[i].hi) {
            s_sent = std::move(s_waiting[i]);
            s_any_sent = true;
            s_sent.left_out = s_sent.m.state == HD_PARK && s_park_ready;
            s_waiting.erase(s_waiting.begin(), s_waiting.begin() + (long)i + 1);
            break;
        }
    if (s_any_sent && s_sent.left_out)
        for (const Span& q : s_sent.texts) if (addr >= q.lo && addr < q.hi) return true;
    return false;
}

void hd_front_list_end() {
    s_list = true;
    while (!s_waiting.empty() && ++s_waiting.front().age > 3) s_waiting.erase(s_waiting.begin());
}

void hd_front_frame() {
    if (s_loading && s_load_over == 2) {
        s_loading = false;
        if (s_load.m.task >= 0) plog("mission %d: its first frame is drawn\n", s_load.m.task);
    }
    // while the memory card is read or written (SAVING...) the game sends nothing more: its words stay until it does
    const bool stays = s_on && !s_list && s_shown.m.state == HD_CARD;
    s_on = s_any_sent || stays;
    if (s_any_sent) std::swap(s_shown, s_sent);
    s_any_sent = s_list = false;
}

// ---------------------------------------------------------------- over the picture
// the button as the port shows it now: the player's key, a pad's of the Xbox kind (icon_atlas.h), or the PlayStation's
void hd_front_button(HdMenuPic& q) {
    static const int icon[8] = {ICON_CROSS, ICON_CROSS, ICON_CROSS, ICON_TRIANGLE, ICON_SQUARE, ICON_CIRCLE, ICON_START, ICON_SELECT};
    const int id = q.n >= 280 ? (int)ICON_L1 + q.n - 280 : icon[q.n - 246]; // 280: L1 R1 L2 R2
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

namespace {

// the park: where gpu.cpp puts the game's 2D over a wide picture (w2_flush), by the third of the screen its middle is in;
// what is wide keeps its share of the picture
void beside(HdMenu& m, const std::vector<size_t>& blocks, int ww, int wh) {
    const float u = std::min(wh / 1080.f, ww / 1440.f), wide = ww / (1440 * u), more = 320 * (wide - 1); // in the game's pixels
    if (more < 1) return;
    auto at = [&](float x, float w) {
        const float mid = x + w / 2;
        if (!g_settings.widescreen_2d || w >= 384) return (mid - 320) * (wide - 1);
        return mid < 640 / 3.f ? -more : mid > 640 * 2 / 3.f ? more : 0.f;
    };
    for (HdMenuPic& q : m.pics) q.x += at(q.x, q.w);
    for (size_t b = 0; b < blocks.size(); b++) {
        const size_t end = b + 1 < blocks.size() ? blocks[b + 1] : m.texts.size();
        float x0 = 1e9f, x1 = -1e9f;
        for (size_t i = blocks[b]; i < end; i++) x0 = std::min(x0, m.texts[i].x), x1 = std::max(x1, m.texts[i].x + m.texts[i].w);
        for (size_t i = blocks[b]; i < end; i++) m.texts[i].x += at(x0, x1 - x0);
    }
}

void lift(HdMenu& m) { // the park's row of buttons ends at the picture's last line: ours has larger letters
    for (HdMenuPic& q : m.pics) if (q.n >= 246 && q.n < 254) q.y -= 7;
    for (HdMenuText& t : m.texts) if (t.y > 236) t.y -= 7;
}

std::string page_of(const HdMenu& m, int w, int h) { // the same screen, whatever moves on it
    return std::to_string(w) + "x" + std::to_string(h) + "/" + std::to_string(m.state) + "/" + std::to_string(m.title) + "/" + std::to_string(m.lang) + "/" + m.name;
}

// TEAM EDIT's name on the keyboard (team_name.cpp): the keys that type it in the place of the pad's buttons, and what typing
// is called in that of CONFIRM, the game's word for one more letter
void typing_keys(HdMenu& m) {
    static const char* const type[3] = {"TYPE", "SCRIVI", "ESCRIBE"};
    if (g_input_device != DEV_KEYBOARD) return;
    if (std::none_of(m.texts.begin(), m.texts.end(), [](const HdMenuText& t) { return t.typed & HD_NAME_CHOSEN; })) return;
    float at = -1;
    for (HdMenuPic& q : m.pics) {
        if (q.n == 246) { q.key = "A - Z"; at = q.y + q.h; }
        else if (q.n == 249) q.key = "ESC";
        else if (q.n == 250) q.key = "BKSP";
        else if (q.n == 251) q.key = "SPACE";
        else if (q.n == 252) q.key = "ENTER";
    }
    for (HdMenuText& t : m.texts) if (!t.typed && std::fabs(t.y - at) < 4) t.s = type[m.lang >= 0 && m.lang < 3 ? m.lang : 0];
}

std::string key_of(const HdMenu& m, int w, int h) {
    std::string k;
    auto put = [&](const auto& v) { k.append((const char*)&v, sizeof v); };
    auto text = [&](const std::string& s) { k += s; k += '\0'; };
    put(w); put(h); put(m.state); put(m.lang); put(m.sel); put(m.title); put(m.task); put(m.win); put(m.ask); text(m.name);
    for (const HdMenuPic& q : m.pics) { put(q.n); put(q.x); put(q.y); put(q.crc); put(q.px); text(q.key); text(q.name); }
    for (const HdMenuText& t : m.texts) { text(t.s); put(t.x); put(t.y); put(t.w); put(t.selected); put(t.colour); put(t.align); put(t.typed); }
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
    std::shared_ptr<const VecPic> ground[2]; // the menus' own, black
    Frame job;
    std::string job_key, done_key, done_page;
    bool done_park = false;
    VecPic out;
};
Painter& painter() {
    static Painter* const p = new Painter; // never freed: its thread runs until the program ends
    return *p;
}

std::string s_asked; // what was asked for last

void ask(const Frame& f, int ww, int wh) { // 0: the size of the last time
    Painter& t = painter();
    std::unique_lock<std::mutex> g(t.mx);
    if (!ww) { ww = t.ground_w; wh = t.ground_h; }
    if (!ww || !t.started) return;
    HdMenu m = f.m;
    for (HdMenuPic& q : m.pics) if ((q.n >= 246 && q.n < 254) || q.n == 280 || q.n == 281) hd_front_button(q);
    if (m.state == TEAM_EDIT) typing_keys(m);
    if (m.state == HD_PARK) { beside(m, f.blocks, ww, wh); lift(m); }
    std::string k = key_of(m, ww, wh);
    if (k == s_asked) return;
    s_asked.swap(k);
    t.job = f;
    t.job.m = std::move(m);
    t.job_key = s_asked;
    t.w = ww;
    t.h = wh;
    t.due = true;
    t.cv.notify_one();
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
            std::shared_ptr<const VecPic> both[2];
            for (int dark = 0; dark < 2; dark++) {
                auto g = std::make_shared<VecPic>();
                HdMenu bare; // no panel
                bare.state = dark ? 0 : 1; // HOME, TEAM_SELECT
                hd_menu(*g, w, h, bare);
                both[dark] = g;
            }
            lock.lock();
            for (int dark = 0; dark < 2; dark++) t.ground[dark] = both[dark];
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
        timing_add(TIME_MENU, plat_ticks() - t0);
        if (told) plog("hd menu: screen %d drawn in %.1f ms at %d x %d (%zu pictures, %zu texts)\n", f.m.state,
                       (double)(plat_ticks() - t0) * 1000 / (double)plat_tick_hz(), w, h, f.m.pics.size(), f.m.texts.size());
        lock.lock();
        std::swap(t.out, p);
        t.done_key = key;
        t.done_page = page_of(f.m, w, h);
        t.done_park = f.m.state == HD_PARK;
        t.done = true;
    }
}

} // namespace

const FpsOverlay* hd_front_overlay(int ww, int wh) {
    static FpsOverlay o;
    static VecPic p;
    static bool ready, park; // p is of the menus shown without a break until now; of the park
    static std::shared_ptr<const VecPic> bare; // the ground on show
    static long long since = 0;
    static const bool told = getenv("TB_HD_LOG") != nullptr;
    Painter& t = painter();
    if (ww > 0 && wh > 0) {
        std::lock_guard<std::mutex> g(t.mx);
        if (t.ground_w != ww || t.ground_h != wh) {
            t.ground_w = ww;
            t.ground_h = wh;
            t.ground_due = true;
            if (!t.started) { t.started = true; std::thread(paint).detach(); }
            t.cv.notify_one();
        }
    }
    if (s_loading && g_dbg_frames - s_load_since > 3000) s_loading = false;
    s_park_ready = false;
    if ((!s_on && !s_loading) || ww <= 0 || wh <= 0) {
        if (ready || !s_asked.empty()) { ready = false; s_asked.clear(); bare.reset(); }
        return nullptr;
    }
    const Frame& f = s_loading ? s_load : s_shown;
    if (park != (f.m.state == HD_PARK)) { park = !park; ready = false; bare.reset(); }
    double vw = ww, vh = wh;
    if (park) picture_size(ww, wh, 240, vw, vh); // its words belong to the picture, bars round it or not
    const int pw = (int)std::lround(vw), ph = (int)std::lround(vh);
    ask(f, pw, ph);
    std::unique_lock<std::mutex> g(t.mx);
    // one of a moment ago too, while the next is painted: also the first of a screen where something moves at every frame
    // (the loading bar), or none would ever be in time
    if (t.done && (t.done_key == s_asked || (ready && t.done_park == park) || t.done_page == page_of(f.m, pw, ph))) {
        std::swap(p, t.out);
        t.done = false;
        ready = true;
        o.version++;
    }
    if (park) { // over the game's scene: nothing until it is painted, and only where the game's texts were left out
        s_park_ready = ready;
        if (!ready || !f.left_out) return nullptr;
        o.rgba = p.px.data();
        o.w = p.w;
        o.h = p.h;
        o.x = (ww - pw) / 2;
        o.y = (wh - ph) / 2;
        return &o;
    }
    const VecPic* show = &p;
    if (!ready || p.w != ww || p.h != wh) {
        // the first picture of all may be a menu (skip_intro), or the window changed size: one short wait
        const std::shared_ptr<const VecPic>& its = t.ground[hd_menu_dark(f.m)];
        const auto here = [&] { return its && its->w == ww && its->h == wh; };
        if (!here()) {
            const long long t0 = plat_ticks();
            t.cv_ground.wait_for(g, std::chrono::milliseconds(150), here);
            if (told) plog("hd menu: waited %.1f ms for the ground\n", (double)(plat_ticks() - t0) * 1000 / (double)plat_tick_hz());
        }
        if (!its || its->w != ww || its->h != wh) {
            if (told) plog("hd menu: no ground yet, the game's own picture\n");
            return nullptr;
        }
        if (bare != its) { bare = its; o.version++; since = plat_ticks(); }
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
