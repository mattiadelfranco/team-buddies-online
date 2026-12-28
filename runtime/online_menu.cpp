// online_menu.cpp - the menus of the port over the game's: the main menu's boxes, the waiting room, and the screens of a
// session and of the launcher's battles.
//
// Playing with others starts in the launcher (Online, Offline Battle), so the main menu (HOME, f_MNU_800C38B4 in the MNU
// overlay) offers SINGLE, OPTIONS and CONTROL. The game's fourth box, MULTI, is still the way into a battle: a session
// and the launcher's battles go through it unseen (flow_pre, quick_pre).
// The waiting room (the players, their ping, the host's START) takes over HOME while it is open: from the launcher,
// where the game runs unseen, F9 or the command line. Right before the frame's list goes to the GPU (DrawOTag of the
// flip: rt_call with ra 0x8001C204) the ordering table is emptied, filled with the room (the game's own functions where
// it has them: text, button icons, sounds) and linked again. HOME keeps running under it, inert.
// When everyone is in, every machine restarts the game into the session. Then all run the menu in lockstep on the shared
// pad state: everything written to emulated memory here follows from emulated memory only, so the machines stay
// identical. In the session's BATTLE SELECT and TEAM SELECT a player can leave the party, and player 1 can close it, from
// a dialog (flow_party); whoever leaves restarts offline, and HOME says why.
// Emulated time does not move while the port calls the game's functions.
#include "psx.h"
#include "battle_setup.h"
#include "game_records.h"
#include "region.h"
#include "hd_front.h"
#include "platform_common.h"
#include "settings.h"
#include "tbmap.h"
#include "units.h"
#include "weapon_set.h"
#include "../server/tbmatch_proto.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- the game
const u32 HOME_FN = ra(0x800C38B4u), HOME_SIG0 = 0x27BDFFB0, HOME_SIG1 = 0xAFBF004C; // MNU is loaded
const u32 MNU_STATE = ra(0x800CF3C0u);  // the menu's screen, 0 = HOME
const u32 HOME_SEL = ra(0x800CD334u);   // u16 selected box
const u32 HOME_POS = ra(0x800C1E18u);   // u16 x, y per box (only HOME reads it)
const u32 PAD_EDGE = ra(0x8004A904u);   // buttons that went down this frame (high half)
const u32 SPRITES = ra(0x800CDBC0u);    // 20 bytes per sprite: u16 clut, tpage, -, u, v, w, h
const u32 FONT8 = ra(0x800CF3A8u), FONT12 = ra(0x800CF3B0u); // -> {glyph table, u16 tpage, u16 clut}
const u32 STRINGS = ra(0x80046B14u);    // -> the game's text, by byte offset
const u32 DRAW_BUF = ra(0x80042F50u);   // -> frame buffer record: +0 next free primitive, +4 count, +56 draw env packet
const u32 PRIM_BASE = ra(0x80042F54u), PRIM_SIZE = ra(0x80046B50u); // the two primitive buffers: first one, size of each
const u32 OT = ra(0x8004B420u), OT_LEN = 2048; // ordering table: head (oldest), tail (newest) per depth; depth 0 last
const u32 FN_SPRITE = ra(0x800CAB78u);  // (sprite, depth, x, y; rgb, 0, 0, centred)
const u32 FN_TEXT = ra(0x800CB4B8u);    // (font, x, y, text; flags 2 centred, 8 cursor, 16 selected; rgb)
const u32 FN_SOUND = ra(0x800CB1E0u);   // (n)
const u32 MNU_TICKS = ra(0x800CF3B8u);  // u32 the menus count up every frame (the signal's step)
const u32 RA_DRAWOTAG = ra(0x8001C204u);
// the flip's callers on the stack at DrawOTag: f_SYS_8003BDBC, f_SYS_8003BEFC, then the menu's main loop
const u32 RA_FLIP1 = ra(0x8003BE60u), RA_FLIP2 = ra(0x8003BF94u), RA_LOOP_A = ra(0x800C3884u), RA_LOOP_B = ra(0x800C3894u);

const u32 B_TRIANGLE = 0x10000000, B_CROSS = 0x40000000;
enum { SND_BACK = 1, SND_SELECT = 2 };
const int SPR_CROSS = 246, SPR_TRIANGLE = 249;
const int SPR_TEAM_BLUE = 266, SPR_TEAM_ORANGE = 270; // team portraits (TEAM SELECT), 56 x 36, 8-bit
const u32 STR_SELECT = 612, STR_BACK = 616;
constexpr u32 rgb(int r, int g, int b) { return (u32)b << 16 | (u32)g << 8 | (u32)r; }
const u32 WHITE = 0x808080;        // unshaded
const u32 F_CENTRED = 2, F_SELECTED = 16;

// the boxes: SINGLE on top, OPTIONS and CONTROL below (the game's own corners: 112/368 x 24/128); MULTI is not drawn and
// not reached (region_*.inc: HOME)
const u16 LAYOUT[8] = {240, 24, 368, 24, 112, 128, 368, 128};
const int SEL_SINGLE = 0, SEL_MULTI = 1;

// ---------------------------------------------------------------- emulated memory
u32 r32(u32 a) { u32 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~3u)), 4); return v; }
u16 r16(u32 a) { u16 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~1u)), 2); return v; }
u8 r8(u32 a) { return g_ram[a & RAM_MASK]; }
void w32(u32 a, u32 v) { memcpy(g_ram + (a & (RAM_MASK & ~3u)), &v, 4); }
void w16(u32 a, u16 v) { memcpy(g_ram + (a & (RAM_MASK & ~1u)), &v, 2); }
void w8(u32 a, u8 v) { g_ram[a & RAM_MASK] = v; }
bool ram_ptr(u32 a) { return (a >> 24) == 0x80 || (a >> 24) == 0x00; }
u32 xy(int x, int y) { return (u32)(u16)y << 16 | (u16)x; }

// ---------------------------------------------------------------- primitives
// The port's own primitives, in drawing order. In the ordering table the newest at a depth is drawn first: flush()
// adds them last to first, after the game's functions added theirs, so they are drawn below those. The box goes to
// depth 0 like HOME's boxes; the screen to the deepest, under the game's text wherever that puts it.
struct Prims {
    u32 rec = 0, end = 0;
    bool ok = false;
    std::vector<std::pair<u32, u32>> list; // packet, words after the tag

    bool begin() {
        rec = r32(DRAW_BUF);
        if (!ram_ptr(rec)) return false;
        const u32 base = r32(PRIM_BASE) & RAM_MASK, size = r32(PRIM_SIZE), next = r32(rec) & RAM_MASK;
        if (size == 0 || size > 0x40000 || next < base) return false;
        end = next < base + size ? base + size : next < base + 2 * size ? base + 2 * size : 0;
        return ok = end != 0 && end <= RAM_BYTES;
    }
    u32 alloc(u32 words) { // from the game's primitive buffer, like its own (0 = full)
        const u32 bytes = 4 * (words + 1), next = r32(rec);
        if (!ok || (next & RAM_MASK) + bytes > end) { ok = false; return 0; }
        w32(rec, next + bytes);
        w32(rec + 4, r32(rec + 4) + 1);
        list.push_back({next, words});
        return next;
    }
    void tile(int x, int y, int w, int h, u32 rgb) {
        const u32 a = alloc(3);
        if (!a) return;
        w32(a + 4, 0x60000000 | rgb);
        w32(a + 8, xy(x, y));
        w32(a + 12, xy(w, h));
    }
    void sprite(u16 tpage, u16 clut, int u, int v, int w, int h, int x, int y, u32 shade = WHITE) { // as f_MNU_800CAB78
        const u32 a = alloc(5);
        if (!a) return;
        w32(a + 4, 0xE1000200 | tpage);
        w32(a + 8, 0x64000000 | shade);
        w32(a + 12, xy(x, y));
        w32(a + 16, (u32)clut << 16 | (v & 255) << 8 | (u & 255));
        w32(a + 20, xy(w, h));
    }
    // texture rectangle (u, v, tw, th) on (x, y, w, h), shaded by rgb (0x808080 = as it is); add: added to what is
    // under it (the texels marked semi-transparent, as the fonts' are)
    void quad(u16 tpage, u16 clut, int u, int v, int tw, int th, int x, int y, int w, int h, u32 rgb, bool add = false) {
        const u32 a = alloc(9);
        if (!a) return;
        const int u1 = std::min(u + tw, 255), v1 = std::min(v + th, 255);
        if (add) tpage = (u16)((tpage & ~0x60) | 0x20);
        w32(a + 4, (add ? 0x2E000000u : 0x2C000000u) | rgb);
        w32(a + 8, xy(x, y));
        w32(a + 12, (u32)clut << 16 | (v & 255) << 8 | (u & 255));
        w32(a + 16, xy(x + w, y));
        w32(a + 20, (u32)tpage << 16 | (v & 255) << 8 | (u1 & 255));
        w32(a + 24, xy(x, y + h));
        w32(a + 28, (v1 & 255) << 8 | (u & 255));
        w32(a + 32, xy(x + w, y + h));
        w32(a + 36, (v1 & 255) << 8 | (u1 & 255));
    }
    // untextured, its corners' colours blended across (top left, top right, bottom left, bottom right)
    void shaded(int x, int y, int w, int h, u32 tl, u32 tr, u32 bl, u32 br) {
        const u32 a = alloc(8);
        if (!a) return;
        w32(a + 4, 0x38000000 | tl);
        w32(a + 8, xy(x, y));
        w32(a + 12, tr);
        w32(a + 16, xy(x + w, y));
        w32(a + 20, bl);
        w32(a + 24, xy(x, y + h));
        w32(a + 28, br);
        w32(a + 32, xy(x + w, y + h));
    }
    void flush(u32 depth) { // under what the game put at the same depth, over the deeper ones
        const u32 head = OT + 8 * depth, tail_at = head + 4;
        for (auto it = list.rbegin(); it != list.rend(); ++it) {
            const u32 tail = r32(tail_at);
            if (!tail) { w32(head, it->first); w32(it->first, it->second << 24); }
            else w32(it->first, it->second << 24 | (tail & 0xFFFFFF));
            w32(tail_at, it->first);
        }
        list.clear();
    }
    void flush_over(u32 depth) { // over all the game put at this depth
        const u32 head = OT + 8 * depth;
        if (!r32(head + 4)) { flush(depth); return; }
        for (auto& it : list) {
            const u32 last = r32(head), after = r32(last) & 0xFFFFFF; // the list goes on behind it, as it did
            w32(last, (r32(last) & 0xFF000000) | (it.first & 0xFFFFFF));
            w32(it.first, it.second << 24 | after);
            w32(head, it.first);
        }
        list.clear();
    }
};

void ot_clear() { for (u32 d = 0; d < OT_LEN; d++) w32(OT + 8 * d + 4, 0); } // as f_SYS_80042DB4

// Link the ordering table behind the draw env packet again, as f_SYS_80042DE4 did before the flip.
bool relink(u32 env) {
    u32 p = env & RAM_MASK, term = 0;
    for (int i = 0; i < 65536 && !term; i++) {
        const u32 n = r32(p) & 0xFFFFFF;
        if ((n & 0xFFFFFF) == 0xFFFFFF) term = n;
        else p = n;
    }
    if (!term) return false; // not a list that ends
    u32 cur = env;
    for (int d = OT_LEN - 1; d >= 0; d--) {
        const u32 tail = r32(OT + 8 * d + 4);
        if (!tail) continue;
        w32(cur, (r32(cur) & 0xFF000000) | (tail & 0xFFFFFF));
        cur = r32(OT + 8 * d);
    }
    w32(cur, (r32(cur) & 0xFF000000) | term);
    return true;
}

// ---------------------------------------------------------------- the game's functions
// Called with the CPU state of the DrawOTag call put aside: a scratch stack below it (text, positions), no events
// while they run, and afterwards registers and emulated time as they were.
struct Game {
    CPU* c;
    CPU saved;
    u64 cycles, next;
    u32 sp, scratch, scratch_end;
    bool ok = true;

    explicit Game(CPU* cpu) : c(cpu), saved(*cpu), cycles(g_cycles), next(g_next_event) {
        g_next_event = ~0ull;
        sp = (saved.r[29] - 2048) & ~7u;
        scratch = sp + 64;
        scratch_end = sp + 2048 - 64;
    }
    ~Game() {
        const u64 ev = g_next_event; // whatever the calls scheduled
        *c = saved;
        g_cycles = cycles;
        g_next_event = std::min(next, ev);
    }
    u32 put(const char* s) {
        const u32 n = (u32)strlen(s) + 1, a = scratch;
        if (scratch + n > scratch_end) { ok = false; return 0; }
        for (u32 i = 0; i < n; i++) g_ram[(a + i) & RAM_MASK] = (u8)s[i];
        scratch = (scratch + n + 3) & ~3u;
        return a;
    }
    void call(u32 fn, u32 a0, u32 a1, u32 a2, u32 a3, u32 s16 = 0, u32 s20 = 0, u32 s24 = 0, u32 s28 = 0) {
        RecFn f = ok ? rec_lookup(fn) : nullptr;
        if (!f) { ok = false; return; }
        c->r[29] = sp;
        c->r[4] = a0; c->r[5] = a1; c->r[6] = a2; c->r[7] = a3;
        w32(sp + 16, s16); w32(sp + 20, s20); w32(sp + 24, s24); w32(sp + 28, s28);
        c->r[31] = RA_DRAWOTAG;
        c->escape = 0;
        f(c);
        if (c->escape) { log_once("onlmenu_escape", "online menu: %08X left through its caller\n", fn); c->escape = 0; ok = false; }
    }
    void text(u32 font, int x, int y, u32 str, u32 flags, u32 rgb = WHITE) {
        if (str) call(FN_TEXT, r32(font), (u32)x, (u32)y, str, flags, rgb);
    }
    void text(u32 font, int x, int y, const char* s, u32 flags, u32 rgb = WHITE) { text(font, x, y, put(s), flags, rgb); }
    u32 game_text(u32 off) { const u32 t = r32(STRINGS); return ram_ptr(t) ? r32(t + off) : 0; }
    void sprite(int n, int x, int y) { call(FN_SPRITE, (u32)n, 0, (u32)x, (u32)y, WHITE); }
    void sound(int n) { call(FN_SOUND, (u32)n, 0, 0, 0); }
};

// ---------------------------------------------------------------- art
struct Sprite { u16 clut, tpage; int u, v, w, h; };
Sprite sprite(int n) {
    const u32 a = SPRITES + 20 * n;
    return {r16(a), r16(a + 2), r16(a + 6), r16(a + 8), r16(a + 10), r16(a + 12)};
}
struct Font { u32 table = 0; u16 tpage = 0, clut = 0; };
Font font(u32 slot) {
    Font f;
    const u32 d = r32(slot);
    if (!ram_ptr(d) || !ram_ptr(r32(d))) return f;
    f.table = r32(d);
    f.tpage = r16(d + 4);
    f.clut = r16(d + 6);
    return f;
}
struct Glyph { int u, v, w, h; };
Glyph glyph(const Font& f, char ch) {
    const u32 g = f.table + 256 + 8 * r8(f.table + (u8)ch);
    return {r8(g), r8(g + 1), r8(g + 2), r8(g + 3)};
}
int text_width(const Font& f, const std::string& s, int gap) { // as the text function measures (f_MNU_800CB4B8)
    int w = 0;
    for (char ch : s) if (r8(f.table + (u8)ch)) w += glyph(f, ch).w + gap;
    return w;
}

bool portrait(const Sprite& s) { return s.w == 56 && s.h == 36 && ((s.tpage >> 7) & 3) == 1; }

// The signal: dots along an arc (offsets from its middle, evenly spaced as seen on a 4:3 screen), running from the
// left face to the right one a step a frame, blue turning white at the top and orange at the end, dimmer where they
// leave and arrive. Fixed tables: the same on every machine.
const signed char ARC_ICON[13][2] = {{-5, 0}, {-5, -1}, {-5, -2}, {-4, -3}, {-3, -3}, {-2, -4}, {0, -4}, {2, -4},
                                     {3, -3}, {4, -3}, {5, -2}, {5, -1}, {5, 0}};
const int DOT_BLUE[3] = {64, 168, 248}, DOT_PEAK[3] = {240, 240, 240}, DOT_ORANGE[3] = {248, 144, 32};

void link_dots(Prims& p, const signed char (*arc)[2], int n, int step, int cx, int cy, int dw, int dh) {
    const int phase = (int)(r32(MNU_TICKS) % (u32)step), mid = n / 2;
    for (int k = phase; k < n; k += step) {
        const bool edge = k < 2 || k > n - 3;
        int c[3];
        for (int i = 0; i < 3; i++) {
            c[i] = k <= mid ? DOT_BLUE[i] + (DOT_PEAK[i] - DOT_BLUE[i]) * k / mid
                            : DOT_PEAK[i] + (DOT_ORANGE[i] - DOT_PEAK[i]) * (k - mid) / (n - 1 - mid);
            if (edge) c[i] /= 2;
        }
        p.tile(cx + arc[k][0] - dw / 2, cy + arc[k][1] - dh / 2, dw, dh, rgb(c[0], c[1], c[2]));
    }
}

// the screen's icon at the top left, 64 x 32 like the other screens': a blue to orange ground, the two teams' faces
// with the signal between them, a white rim, its name
void draw_icon(Prims& p, Game& g) {
    p.shaded(25, 17, 62, 30, rgb(32, 80, 192), rgb(224, 112, 24), rgb(16, 40, 112), rgb(136, 64, 8));
    p.tile(24, 16, 64, 1, 0xF0F0F0);
    p.tile(24, 47, 64, 1, 0xF0F0F0);
    p.tile(24, 17, 1, 30, 0xF0F0F0);
    p.tile(87, 17, 1, 30, 0xF0F0F0);
    const Sprite a = sprite(SPR_TEAM_BLUE), b = sprite(SPR_TEAM_ORANGE);
    if (portrait(a) && portrait(b)) {
        p.tile(26, 18, 24, 17, 0xF0F0F0);
        p.sprite(a.tpage, a.clut, a.u + 10, a.v + 14, 22, 15, 27, 19);
        p.tile(62, 18, 24, 17, 0xF0F0F0);
        p.sprite(b.tpage, b.clut, b.u + 17, b.v + 13, 22, 15, 63, 19);
    }
    link_dots(p, ARC_ICON, 13, 4, 56, 27, 2, 1);
    g.text(FONT8, 56, 37, "ONLINE", F_CENTRED);
}

// ---------------------------------------------------------------- state
bool s_room = false;     // the waiting room is on the screen
int s_prev_state = -1;   // the menu's screen at the last main loop flip (-1 = not known)
bool s_reopen = false;   // left a session: HOME says why after the soft reset (online_menu_reopen)
std::string s_reopen_note;

// ---------------------------------------------------------------- the waiting room
// Drawn from netplay_lobby(), this machine's own view of the room: the game runs offline meanwhile (everyone joins
// with the game at power-on, after the soft reset), so nothing here needs to match the other machines.
// upper case, only letters the font has
std::string printable(const Font& f, const std::string& in) {
    std::string t;
    for (char ch : in) {
        ch = ch == '[' ? '(' : ch == ']' ? ')' : (char)toupper((unsigned char)ch);
        if (ch == ' ' || (f.table && r8(f.table + (u8)ch))) t += ch;
    }
    return t;
}

// lines of at most `width` pixels, broken between words
std::vector<std::string> wrap(const Font& f, const std::string& text, int width, size_t max_lines) {
    std::vector<std::string> lines;
    std::string line;
    for (size_t p = 0; p <= text.size();) {
        size_t e = text.find(' ', p);
        if (e == std::string::npos) e = text.size();
        const std::string word = text.substr(p, e - p);
        p = e + 1;
        if (word.empty()) continue;
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && text_width(f, longer, 2) > width) { lines.push_back(line); line = word; }
        else line = longer;
    }
    if (!line.empty()) lines.push_back(line);
    if (lines.size() > max_lines) { lines.resize(max_lines); lines.back() += "..."; }
    return lines;
}

std::string room_title(const LobbyInfo& L) {
    if (L.quick) return "QUICK MATCH";
    if (!L.code.empty()) return "ROOM " + L.code;
    return L.host ? "HOSTING" : "JOINING";
}

std::string room_status(const LobbyInfo& L) {
    switch (L.stage) {
    case LOBBY_SEARCHING: return L.quick ? "LOOKING FOR PLAYERS..." : L.host ? "OPENING THE ROOM..." : "LOOKING FOR THE ROOM...";
    case LOBBY_CONNECTING: return L.host ? "OPENING THE GAME..." : "CONNECTING TO THE HOST...";
    case LOBBY_CARDS: return "GETTING THE HOST'S MEMORY CARDS";
    case LOBBY_WAITING:
        if (!L.host) return "WAITING FOR THE HOST TO START";
        if (L.count < 2) return L.code.empty() || L.quick ? "WAITING FOR PLAYERS..." : "GIVE YOUR FRIENDS THE ROOM CODE";
        return L.can_start ? "EVERYONE IS IN" : "PLAYERS ARE JOINING...";
    case LOBBY_STARTING: return "STARTING...";
    case LOBBY_LEAVING: return "LEAVING...";
    default: return "";
    }
}

// quick chat in the waiting room and the party's menus: GG, WAIT, GO, THANKS (Shift+F1-F4 work anywhere online)
const u16 CHAT_BUTTONS[4] = {PAD_L1, PAD_R1, PAD_L2, PAD_R2};

void room_input(Game& g, u32 edge, const LobbyInfo& L) {
    if (L.stage == LOBBY_FAILED) {
        if (edge & (B_CROSS | B_TRIANGLE)) { netplay_lobby_leave(); g.sound(SND_BACK); } // read: back to the items
        return;
    }
    if ((edge & B_TRIANGLE) && L.stage != LOBBY_LEAVING) { netplay_lobby_leave(); g.sound(SND_BACK); return; }
    for (int i = 0; i < 4; i++) // quick chat
        if (edge & ((u32)CHAT_BUTTONS[i] << 16)) netplay_emote(i + 1);
    if ((edge & B_CROSS) && L.host && L.can_start && L.stage == LOBBY_WAITING) { netplay_lobby_start(); g.sound(SND_SELECT); }
}

void draw_room(Prims& p, Game& g, const LobbyInfo& L) {
    const Font f8 = font(FONT8), f12 = font(FONT12);
    g.text(FONT12, 320, 28, printable(f12, room_title(L)).c_str(), F_CENTRED, rgb(224, 112, 24));
    if (!L.address.empty() && L.stage != LOBBY_FAILED)
        g.text(FONT8, 320, 46, printable(f8, (L.host ? "LAN " : "HOST ") + L.address).c_str(), F_CENTRED);
    if (L.stage == LOBBY_FAILED) {
        const std::vector<std::string> lines = wrap(f12, printable(f12, L.error), 480, 4);
        const int y0 = 96 - 9 * ((int)lines.size() - 1);
        for (size_t i = 0; i < lines.size(); i++) g.text(FONT12, 320, y0 + 18 * (int)i, lines[i].c_str(), F_CENTRED);
        g.sprite(SPR_CROSS, 64, 160);
        g.text(FONT8, 80, 176, "OK", F_CENTRED);
        g.sprite(SPR_TRIANGLE, 64, 194);
        g.text(FONT8, 80, 210, g.game_text(STR_BACK), F_CENTRED);
        return;
    }
    // the players: one row each, this machine's name in orange (the lit F_SELECTED style grows the text into the
    // next column); columns: name, tag, ping (right-aligned so it never runs into the state), state; rules between
    static const char* const state_text[] = {"OPEN", "JOINING", "IN ROOM", "READY"};
    const u32 GREY = rgb(72, 72, 72), ORANGE = rgb(224, 112, 24), GREEN = rgb(112, 208, 96);
    // a room of more than four: the rows closer together, the lines under them further down
    const int rows = std::min(std::max(L.slots, 4), 6), more = rows > 4;
    const int y0 = more ? 60 : 66, dy = more ? 16 : 18, rule = more ? 14 : 15, low = more ? 16 : 0;
    for (int i = 0; i < rows; i++) {
        const int y = y0 + dy * i;
        p.tile(148, y + rule, 344, 1, rgb(40, 40, 40));
        const int st = L.slot[i] >= LOBBY_SLOT_EMPTY && L.slot[i] <= LOBBY_SLOT_READY ? L.slot[i] : LOBBY_SLOT_EMPTY;
        const bool empty = st == LOBBY_SLOT_EMPTY, mine = i == L.me && L.me >= 0;
        const u32 col = empty ? GREY : WHITE;
        // the number is drawn by itself: the font's own space would put it where the tag starts
        const char num[2] = {(char)('1' + i), 0};
        g.text(FONT12, 156, y, "PLAYER", 0, mine ? ORANGE : col);
        g.text(FONT12, 264, y, num, 0, mine ? ORANGE : col);
        // the host's own row needs no YOU: the title says HOSTING
        const char* const tag = i == 0 ? "HOST" : mine ? "YOU" : "";
        if (*tag) g.text(FONT8, 286, y + 3, tag, 0, i == 0 ? col : ORANGE);
        const int tag_end = 286 + text_width(f8, tag, 2);
        if (L.ping[i] >= 0) {
            char ms[16];
            snprintf(ms, sizeof ms, "%d MS", L.ping[i] > 999 ? 999 : L.ping[i]);
            // a ping of three digits next to a tag starts after the tag
            g.text(FONT8, std::max(402 - text_width(f8, ms, 2), tag_end + 4), y + 3, ms, 0, col);
        }
        g.text(FONT8, 410, y + 3, state_text[st], 0, st == LOBBY_SLOT_READY ? GREEN : col);
    }
    const std::string status = printable(f8, room_status(L));
    if (!status.empty()) g.text(FONT8, 320, 144 + low, status.c_str(), F_CENTRED);
    // A private room without the matchmaking server: an ordinary host, so say why there is no room code (the window
    // title says it too, but a full screen hides the title)
    if (L.host && !L.note.empty() && L.stage == LOBBY_WAITING) {
        const std::vector<std::string> lines = wrap(f8, printable(f8, "No room code: " + L.note), 400, 2);
        for (size_t i = 0; i < lines.size(); i++)
            g.text(FONT8, 320, 158 + low + 12 * (int)i, lines[i].c_str(), F_CENTRED, ORANGE);
    }
    if (L.stage == LOBBY_CARDS) { // how much of the host's cards came
        const int w = 200 * std::min(std::max(L.percent, 0), 100) / 100;
        p.tile(220, 156 + low, 200, 4, rgb(40, 40, 40));
        if (w) p.tile(220, 156 + low, w, 4, rgb(224, 112, 24));
    }
    if (L.host && L.can_start && L.stage == LOBBY_WAITING) {
        g.sprite(SPR_CROSS, 64, 160);
        g.text(FONT8, 80, 176, "START", F_CENTRED);
    }
    if (L.stage != LOBBY_LEAVING) {
        g.sprite(SPR_TRIANGLE, 64, 194);
        g.text(FONT8, 80, 210, "LEAVE", F_CENTRED);
    }
    if (L.stage == LOBBY_WAITING) // quick chat, on the LEAVE line, under the status and its note
        g.text(FONT8, 320, 210, printable(f8, "L1 GG   R1 WAIT   L2 GO   R2 THANKS").c_str(), F_CENTRED, GREY);
}

bool main_loop_flip(CPU* c) {
    const u32 sp = c->r[29];
    if (r32(sp + 20) != RA_FLIP1) return false;
    const u32 sp2 = sp + 24;
    if (r32(sp2 + 24) != RA_FLIP2) return false;
    const u32 ra = r32(sp2 + 32 + 36);
    return ra == RA_LOOP_A || ra == RA_LOOP_B;
}

// ---------------------------------------------------------------- online: the battle first, then the teams
// In a session the menus are the game's own multiplayer screens, the other way round: from HOME every machine goes
// to BATTLE SELECT, where player 1 picks the battle (START reads NEXT), then to TEAM SELECT, the waiting room: every
// player picks a colour and gets ready (X), the strength stars are the launcher's (none without it), and player 1 starts. All of it by giving the
// game's screens other buttons than the players pressed, right before the menus' frame (rt_call to f_MNU_800C35B4),
// which reads the pads first: what is pressed is the session's shared input, so every machine does the same.
const u32 MNU_RUN = ra(0x800CF3BCu);       // 1 = the menus run (0 start, 2 leaving)
const u32 SETTINGS = ra(0x8004B394u);      // s8 +120.. pad of player 1..4 (8 and up: none); the battle at +76, +100..+108
const u32 OPTIONS = ra(0x8004A9C4u);       // namespace options
const u32 NEXT_VBLANK = ra(0x800205ACu);   // (0): waits for it
const u32 RANDOM_NUMBER = ra(0x800209DCu);
const u32 READ_MAPS = ra(0x800CE5B4u);     // (): the table of the maps to choose from, off the disc
const u32 READ_TEXTS = ra(0x80043860u);    // (): the game's words
const u32 HEAP_MARK = ra(0x8003D754u), HEAP_BACK = ra(0x8003D7B4u);   // (0 from below, 1 from above): what is taken from here on
                                           // is given back all together
const u32 TS_FN = ra(0x800C76A0u);         // TEAM SELECT (1 = open)
const u32 TS_SLOTS = ra(0x800CF320u);      // 24 bytes a team: +0 x, +2 y, +4 row (1 colour), +12 colour, +14 0 off 1 CPU 2 player,
                                      // +18 strength, 0-5 stars: what hits the team's buddies is divided by the stars + 1
const int SIX_TEAMS = 6;
const int TS_TEAMS = 4;               // the teams the screen has; players 5 and 6 (g_six) are the port's own, beside it
const int TS_GREY = 3;                // the colour of a slot that is off (six_colour never gives it)
const int FLOW_MAX = 6;
const u32 TS_CURSOR = ra(0x800CF380u), TS_EDIT = ra(0x800CF384u);
const u32 BS_TYPE = ra(0x800CD1D8u), BS_MAP = ra(0x800CF392u), BS_LIMIT = ra(0x800CF394u), BS_TOYS = ra(0x800CF398u), BS_OPT = ra(0x800CF39Au);
const u32 BS_COUNTDOWN = ra(0x800CD558u);  // s16, -1 until the battle is started
const u32 BS_GHOSTS = ra(0x800CF396u);     // s16, the GHOSTS row (Death Match)
// MNU 800C1F54, START on a battle other than Death Match: per map (by its number, a custom level's base map) a byte
// that is not 0 shows that battle type's help first and waits for a button (the first time); 0 starts the battle
const u32 BS_HELP = ra(0x800CD124u);
const u32 GHOSTS = ra(0x8004AA6Cu);        // the battle's GHOSTS: the game's START sets it from the row, BATTLE SELECT opens with it
const u32 STR_START = 780, STR_CONTINUE = 868; // with STR_SELECT: the screens' button lines, byte offsets into the game's text
const u32 TEXT_AT = HOME_FN + 0x40;   // other words for them for the frame, in code the port does not run from memory
const u32 PAD_RAW = ra(0x8004A7ACu);       // what the pad library read: 34 bytes a port (a multitap: 8 a pad, from +2),
                                      // +1 kind (high half: 4 digital, 7 analog, 8 multitap), +2 buttons (0 = held), +6 left stick
const u32 OPEN_FN = ra(0x800CC3A0u);       // makes the lists of the battles, toys and options the players' story has opened
// its words at +0, +0x18, +0xA0 (the last two add offsets of the build's data: addiu a0, s7, x and addiu v1, v0, y)
const u32 OPEN_SIG0 = 0x27BDFFC0, OPEN_SIG1 = 0x26E4F86C, OPEN_SIG2 = 0x2443D8C8;
const u32 PROFILES = ra(0x8004AA70u), PROFILE_SIZE = 780; // the 3 players' progress, each starting with 8 bytes of flags
const int OVERRIDE_FRAMES = 4;        // the game's pad reads keep the flow's buttons this long without a menu frame
const int QUIET_FRAMES = 20;          // after a session ended in these screens the game sees no button for this long

const int FLOW_HINT_X = 320, FLOW_HINT_Y = 222; // the line under the battle screen
const int FLOW_TEAMS_HINT_Y = 229;                // under the team screen (where its lower stars ended at 227)
const int FLOW_TAG_DX = 129, FLOW_TAG_DY = -13; // HOST / READY / LEFT, from a team's corner: after its PLAYER n (the pictures
                                                // are drawn after the frame's list, over anything put on them)
// 5 or 6 players: the screen's four panels make way (online_ts_hide) for six of the port's, three to a row (a row of
// two between them), each the screen's panel at three quarters: name, picture, the arrows while the colour can still
// change, HOST / READY / LEFT under it. No stars shown online (online_no_stars): the host gives them in the launcher.
const u32 TS_NAMES = ra(0x8004AA32u);      // the names of the screen's teams, 13 bytes each
const int SPR_PICTURE = 47;           // + the colour: a team's picture on the screen, 112 x 72
const int SPR_LEFT = 254, SPR_RIGHT = 255;
const int SIX_X = 204, SIX_DX = 173;  // middle of the first column, columns apart (the screen's left column ends at 113)
const int SIX_Y[2] = {18, 120};       // a row's names
const int SIX_PIC_DY = 14, SIX_PIC_W = 84, SIX_PIC_H = 54, SIX_ARROW_GAP = 6, SIX_TAG_DY = 5;
const u32 FLASH = 0xFFFFFF, FLASH_STEP = 0x0A0A0A, FLASH_END = 0x80807F; // a new colour lights the picture up, as the screen's

enum Phase { P_NONE, P_ENTER, P_BATTLE, P_TEAMS, P_GO };
enum { DRAW_NONE, DRAW_BATTLE, DRAW_TEAMS };
struct Keys { u16 held = 0, edge = 0; }; // PAD_* bits: down now, and went down this menu frame
struct Flow {
    Phase phase = P_NONE;
    bool ready[FLOW_MAX] = {};
    bool gone[FLOW_MAX] = {}; // out of the online session: counts as ready
    bool go = false;         // TEAM SELECT was left to start the battle (not back to BATTLE SELECT)
    bool setup_done = false; // the battle picked in the launcher (netplay_battle) is in BATTLE SELECT's rows
    bool launcher = false;   // the session's battles come from the launcher: TEAM SELECT goes by itself
    u32 stars = 0;           // the teams' strength stars in the battle picked in the launcher (team_star)
    u16 next_stars = 0;      // those of the host's next battle: its input says them a frame before the rest
    BattleSetup current;     // the battle the launcher picked last, which is the one that runs once the menus are left; on = 0: that
                             // one was picked by hand
    BattleSetup next;        // between battles: the host's next battle, from its input (launcher_link_input)
    struct Swap { u32 at = 0, old = 0; u8 code[8] = {}; } swaps[2]; // lines that read something else until the menus' frame is over
    int nswaps = 0;
    int players = 0;
    int draw = DRAW_NONE;    // what online_menu_frame adds to this frame
    bool tracking = false;   // held[] is the menu frame before this one
    u16 held[FLOW_MAX] = {};
    bool opened = false;     // the game's lists say every battle is open
    int quiet = 0;           // menu frames left without any button (QUIET_FRAMES)
    int shown[2] = {-1, -1}; // players 5 and 6: the colour their picture shows, and its light (FLASH)
    u32 flash[2] = {WHITE, WHITE};
    bool ask[FLOW_MAX] = {};  // by pad: the player's party dialog is open (flow_party)
    bool left[FLOW_MAX] = {}; // by pad: left the party from it (the others count it as gone from that frame)
    int cpus = 0;             // computer teams beside the players: the host's SQUARE in TEAM SELECT, or the launcher's battle
    int most = 0;             // the most teams of the battle picked in BATTLE SELECT
    int teams = 0;            // the teams of the battle the menus left for, players and those
    u8 cpu = 0;               // the screen's teams the flow makes computer teams (bits): those, and players who left
    int team_was[TS_TEAMS] = {0, -1, -1, -1}; // each team's player as the menus said (a computer team may lose its pad)
} f;

// Online every battle, toy and option is open, whatever the story: the game makes its lists as if every player had
// finished it (all progress flags set for the call, then back as they were, so no save changes). all = false: the
// lists as the story has them again. The progress words the call changes on the way are put back too.
void flow_open(CPU* c, bool all) {
    if (r32(OPEN_FN) != OPEN_SIG0 || r32(OPEN_FN + 0x18) != OPEN_SIG1 || r32(OPEN_FN + 0xA0) != OPEN_SIG2) {
        if (all) log_once("onlmenu_open", "online menu: the battle lists are not where they should be\n");
        f.opened = false;
        return;
    }
    u8 flags[3][8];
    u8* p[3];
    for (int i = 0; i < 3; i++) {
        p[i] = g_ram + ((PROFILES + PROFILE_SIZE * i) & RAM_MASK);
        memcpy(flags[i], p[i], 8);
        if (all) memset(p[i], 0xFF, 8);
    }
    const u32 s60 = r32(SETTINGS + 60), s64 = r32(SETTINGS + 64);
    { Game g(c); g.call(OPEN_FN, 0, 0, 0, 0); }
    for (int i = 0; i < 3; i++) memcpy(p[i], flags[i], 8);
    w32(SETTINGS + 60, s60);
    w32(SETTINGS + 64, s64);
    if (all && !f.opened) plog("online menu: every battle, toy and option open\n");
    if (!all && f.opened) plog("online menu: battles, toys and options as the story has them\n");
    f.opened = all;
}

void flow_off(CPU* c) {
    if (f.phase != P_NONE && !netplay_active()) f.quiet = QUIET_FRAMES;
    memset(f.ask, 0, sizeof f.ask);
    f.phase = P_NONE; f.tracking = false; g_pad_override.frames = 0;
    if (f.opened && !netplay_active() && !netplay_ghosts()) flow_open(c, false); // they stay open into the battle
}
const u32 MAP_FILE = ra(0x800CDBB4u);      // -> BATTLE SELECT's maps: +4 per map a u16 count and a u16 first record;
                                           // records of 4 bytes (most players, battle type, u16 level)
const int TYPES = tbmap::BATTLE_TYPE_COUNT;   // BS_TYPE is a place in tbmap::BATTLE_TYPES
// the most teams a map has in a battle of each type, 0: not played on it. That is the bases it has: no
// battle has more teams (a custom level's records say so too: cdrom.cpp maps_table)
void map_most(int map, int* most) {
    for (int k = 0; k < TYPES; k++) most[k] = 0;
    const u32 t = r32(MAP_FILE) | 0x80000000u, file = extra_rec((u32)map);
    if (!(t & RAM_MASK) || (t & RAM_MASK) >= RAM_BYTES - 0x1000) return;
    const u32 n = r16(t + 4 + 4 * file), first = r16(t + 6 + 4 * file);
    for (u32 i = 0; i < n && i < 8; i++) {
        const u32 rec = t + (first + i) * 4, players = r8(rec), type = extra_type((u32)map, r8(rec + 1));
        for (int k = 0; k < TYPES; k++) if (type == tbmap::BATTLE_TYPES[k].record) most[k] = std::max(most[k], (int)players);
    }
}
// five or six players in the session (not the battles where computer teams make up five or six)
bool six_players() { return g_six && !six_mixed_teams(); }
// the most computer teams beside n players in the battle picked: the map's bases say. More than four teams need the CPU
// time five or six players get (SIX_CPI), which a session's setting may not give: it stays the same from its start
int flow_room(int n) {
    const int most = std::min(f.most, n > TS_TEAMS || g_settings.cpu_cpi <= 1.0 ? SIX_TEAMS : TS_TEAMS);
    return std::max(0, most - n);
}
void flow_reset() { f = Flow(); g_pad_override = PadOverride{}; }

// What every player holds and pressed since the last menu frame, as the game reads a pad (the stick is the arrows).
void flow_read(int n, Keys* in) {
    for (int p = 0; p < n; p++) {
        const PadState& s = g_pads[p];
        u16 h = s.buttons;
        if (s.lx < 48) h |= PAD_LEFT; else if (s.lx > 208) h |= PAD_RIGHT;
        if (s.ly < 48) h |= PAD_UP; else if (s.ly > 208) h |= PAD_DOWN;
        in[p].held = h;
        in[p].edge = f.tracking ? (u16)(h & ~f.held[p]) : 0;
        f.held[p] = h;
    }
    f.tracking = true;
}

// The game's pad read of this menu frame gives these buttons. It reads what the pad library left in memory and
// compares with its own state of the frame before: both are set here, and the pads themselves answer the same
// (g_pad_override) should the library read them again before the game looks.
void flow_apply(int n, const Keys* out) {
    const bool tap = (r8(PAD_RAW + 1) >> 4) == 8;
    for (int p = 0; p < n; p++) {
        g_pad_override.buttons[p] = out[p].held;
        u32 raw = tap ? PAD_RAW + 2 + 8 * p : PAD_RAW + 34 * p;
        if (p >= 4) { // players 5 and 6: the multitap in port 2
            if (!tap || (r8(PAD_RAW + 34 + 1) >> 4) != 8) continue;
            raw = PAD_RAW + 34 + 2 + 8 * (p - 4);
        }
        w16(raw + 2, (u16)~out[p].held);
        if ((r8(raw + 1) >> 4) == 7) { g_ram[(raw + 6) & RAM_MASK] = 0x80; g_ram[(raw + 7) & RAM_MASK] = 0x80; }
        w16(PAD_EDGE + 16 * (tap ? p : 4 * p), (u16)(out[p].held & ~out[p].edge));
    }
    g_pad_override.frames = OVERRIDE_FRAMES;
}

// The player on the pad the menus gave a team (-1: none yet).
int flow_player(int team, int n) {
    const int pad = (s8)r8(SETTINGS + 120 + team);
    const bool tap = (r8(PAD_RAW + 1) >> 4) == 8;
    if (pad < 0 || pad > 7) return -1;
    const int p = tap ? pad : (pad % 4 ? -1 : pad / 4);
    return p < n ? p : -1;
}

void flow_keep_battle() { // as the game keeps the battle when it starts one: BATTLE SELECT opens with it again
    w32(SETTINGS + 76, (u32)(s32)(s16)r16(BS_OPT));
    w16(SETTINGS + 100, r16(BS_TYPE));
    w16(SETTINGS + 102, r16(BS_MAP));
    w16(SETTINGS + 104, r16(BS_TOYS));
    w16(SETTINGS + 106, r16(BS_LIMIT));
    w32(SETTINGS + 108, 1);
    // as the game's START (MNU 800C9540): else the BATTLE SELECT after TEAM SELECT opens with the GHOSTS from before
    w32(GHOSTS, r16(BS_TYPE) == 0 ? (u32)(s32)(s16)r16(BS_GHOSTS) : 0);
}

// BATTLE SELECT's rows still hold the battle the launcher picked: nobody changed them by hand
bool flow_rows_are(const BattleSetup& battle) {
    return battle.on && r16(BS_TYPE) == battle.type && r16(BS_MAP) == battle.map && r16(BS_LIMIT) == battle.limit &&
           r16(BS_TOYS) == map_toys(battle.map, battle.toys);
}

// The launcher's battle in BATTLE SELECT's rows
void flow_rows_put(const BattleSetup& battle) {
    w16(BS_TYPE, battle.type);
    w16(BS_MAP, battle.map);
    w16(BS_LIMIT, battle.limit);
    w16(BS_TOYS, (u16)map_toys(battle.map, battle.toys));
}

// A line of the game's text reads something else (7 letters at most) until flow_post
void flow_text(u32 off, const char* text) {
    const u32 t = r32(STRINGS);
    if (!ram_ptr(t) || f.nswaps >= 2) return;
    const u32 at = TEXT_AT + 8 * f.nswaps;
    Flow::Swap& w = f.swaps[f.nswaps++];
    u8* m = g_ram + (at & RAM_MASK);
    w.at = t + off;
    w.old = r32(w.at);
    memcpy(w.code, m, 8);
    memset(m, 0, 8);
    memcpy(m, text, std::min<size_t>(strlen(text), 7));
    w32(w.at, at);
}

// The party dialogs, in BATTLE SELECT and TEAM SELECT: triangle where it has no other use opens the player's own,
// DISBAND THE PARTY for player 1 (BATTLE SELECT), LEAVE THE PARTY for the others (BATTLE SELECT, and TEAM SELECT
// while not ready). X says yes, triangle no; meanwhile that pad does nothing else (its keys are taken out of in[]).
// Every machine runs this on the shared pads, so all of them know who asks; only the asking player's machine shows
// the dialog (flow_draw). Yes from player 1: every machine leaves the session (the host tells the others why, in
// case its word comes first); from another player: that machine leaves, the others mark it LEFT from this frame.
// Whoever leaves restarts offline, and HOME says why. true: this machine leaves (nothing else to do).
bool flow_party(CPU* c, int n, Keys* in) {
    const int me = netplay_local_slot();
    for (int p = 0; p < n; p++) {
        if (!f.ask[p]) continue;
        if (f.left[p] || (p > 0 && netplay_player_gone(p))) { f.ask[p] = false; continue; }
        const Keys k = in[p];
        in[p] = Keys{};
        if (k.edge & PAD_CROSS) {
            f.ask[p] = false;
            { Game g(c); g.sound(SND_SELECT); }
            if (p == 0) {
                plog("online menu: party closed by player 1\n");
                if (netplay_leave(PARTY_CLOSED)) // a client that gets here first: the host ends it too (netplay.cpp)
                    online_menu_reopen(me == 0 ? "You disbanded the party" : "The host disbanded the party");
                return true;
            }
            f.left[p] = true;
            plog("online menu: party: player %d left\n", p + 1);
            if (p == me) {
                if (netplay_leave()) online_menu_reopen("You left the party");
                return true;
            }
        } else if (k.edge & PAD_TRIANGLE) {
            f.ask[p] = false;
            Game g(c);
            g.sound(SND_BACK);
        }
    }
    return false;
}

void flow_ask(CPU* c, int p) { // opens player p's dialog
    if (f.ask[p] || f.left[p]) return;
    f.ask[p] = true;
    plog("online menu: party: player %d asks to %s\n", p + 1, p ? "leave" : "close it");
    Game g(c);
    g.sound(SND_SELECT);
}

// ---------------------------------------------------------------- offline: a quick battle
// --battle-now (g_quick): from HOME the menus are driven as a player would, MULTIPLAYER, TEAM SELECT with the players'
// teams and computer teams with the strength stars asked for, BATTLE SELECT with the battle asked for (every battle open, as online), and
// START, once. Then the players' own buttons again: after the battle the menus are the game's as ever.
struct Quick {
    bool done = false, resolved = false;
    int map = 0, type = 0, cpus = 1;
    int six = 0;              // the teams of a battle with more than the game has (six_offline), else 0
    bool left = false;        // the menus were left for it
    int frame = 0;            // menu frames driven: START goes down every other one
    int stuck = 0;            // menu frames on a screen this does not know
    int joining = 0;          // menu frames TEAM SELECT waited for a player's pad
} q;

// the battle's players, as many as the keyboard and the controllers can seat
void quick_seats() {
    gamepad_close_ranks();
    static const bool scripted = getenv("TB_INPUT2") != nullptr; // test harness: pads 2-4 come from the scripts
    const int pads = gamepad_count();
    if (!scripted) g_quick.players = std::clamp(g_quick.players, 1, std::min(pads + 1, 4));
    g_pad_first = g_quick.players > 1 && pads < g_quick.players ? 1 : 0;
}

// the map, battle type and computer teams asked for, as the map has them: the first type the map has (or the one
// asked for, if it has it), as many computer teams as its record holds (at most the 3 the screen has)
void quick_resolve() {
    q.resolved = true;
    quick_seats();
    q.map = g_quick.map;
    if (!g_quick.map_id.empty()) {
        const int f = cd_pack_file_by_id(g_quick.map_id);
        if (f < 0) plog("quick battle: no custom level %s: the first map instead\n", g_quick.map_id.c_str());
        q.map = f < 0 ? 0 : f;
    }
    int most[TYPES];
    map_most(q.map, most);
    // a type fits when the map holds the players' teams
    const int humans = g_quick.players;
    q.type = -1;
    if (g_quick.type >= 0 && g_quick.type < TYPES && most[g_quick.type] >= humans) q.type = g_quick.type;
    for (int k = 0; k < TYPES && q.type < 0; k++) if (most[k] >= humans) q.type = k;
    if (q.type < 0) { q.type = 0; most[0] = std::max(2, humans); plog("quick battle: map %d has no battle for %d players: Death Match\n", q.map, humans); }
    const int room = most[q.type] - humans;
    const int cpus = std::clamp(g_quick.cpus >= 0 ? std::min(g_quick.cpus, room) : room, humans > 1 ? 0 : 1, SIX_TEAMS - humans);
    // more teams than the game has (six.cpp, g_six): the menus know four, the match gets the others. It is set at a
    // machine reset, unseen as the way through the menus is
    q.six = humans + cpus > TS_TEAMS ? humans + cpus : 0;
    if (six_mixed_teams() != q.six) {
        six_offline(q.six);
        machine_request_reset();
    }
    q.cpus = std::min(cpus, TS_TEAMS - humans);
    plog("quick battle: map %d, battle type %d, %d players, %d computer teams (the map holds %d)\n", q.map, q.type, humans,
         cpus, most[q.type]);
}

// the strength stars of teams 5 and 6, which the screen has no slot for
void more_stars(u32 stars) { for (int i = 0; i < 2; i++) g_more_stars[i] = (u8)team_star(stars, TS_TEAMS + i); }

// The number of the mission script with the rules of a map's battle of a type, 0 when it has none
u32 mission_of(int map, int type) {
    const u32 maps = r32(MAP_FILE), entry = maps + 4 + 4 * extra_rec((u32)map);
    for (u32 i = 0; i < r16(entry); i++) {
        const u32 record = maps + 4 * (r16(entry + 2) + i);
        if (r8(record + 1) == tbmap::BATTLE_TYPES[type].record) return r16(record + 2);
    }
    return 0;
}

// The teams, each with a colour of its own: the players' first choice is the one they had last on TEAM SELECT
std::vector<BattleTeam> quick_teams() {
    std::vector<BattleTeam> teams;
    u32 taken = 0;
    for (int i = 0; i < g_quick.players + q.cpus; i++) {
        const bool player = i < g_quick.players;
        const int colour = six_colour(taken, player ? options::team_colours(OPTIONS, i) : i, 1);
        taken |= 1u << colour;
        teams.push_back({player ? BattleTeam::PLAYER : BattleTeam::COMPUTER, (u16)colour, (u16)team_star(g_quick.stars, i)});
    }
    return teams;
}

BattleRequest quick_battle() {
    BattleRequest battle;
    battle.map = map_pick((u32)q.map);
    battle.row = (u32)q.map;
    battle.type = (u32)q.type;
    battle.mission = mission_of(q.map, q.type);
    battle.length = (u32)std::clamp(g_quick.limit, 0, 4);
    battle.toys = map_toys((u32)q.map, (u32)std::clamp(g_quick.toys, 0, TOYS_SET));
    battle.teams = quick_teams();
    return battle;
}

bool quick_waits() { return !q.done && !netplay_active() && netplay_lobby().stage == LOBBY_OFF; }

void quick_start() {
    battle_setup_write(quick_battle());
    more_stars(g_quick.stars);
    battle_pick(q.map, g_quick.buddies, g_quick.more != 0);
    q.done = true;
    plog("quick battle: started by the port\n");
}

bool quick_pre(CPU* c) {
    if (q.done && six_mixed_teams() && !netplay_active()) {   // back in the menus after it: the game's own four again
        const bool menus = r32(HOME_FN) == HOME_SIG0 && r32(HOME_FN + 4) == HOME_SIG1 && r32(MNU_RUN) == 1;
        if (!menus) q.left = true;
        else if (q.left) {
            q.left = false;
            six_offline(0);
            platform_restart_hide();
            machine_request_reset();
        }
    }
    if (!g_quick.on || !quick_waits()) return false;
    if (r32(HOME_FN) != HOME_SIG0 || r32(HOME_FN + 4) != HOME_SIG1 || r32(MNU_RUN) != 1) return false;
    if (!q.resolved) quick_resolve();
    const int humans = g_quick.players;
    const int state = (int)r32(MNU_STATE);
    Keys out[FLOW_MAX] = {};
    const bool down = (++q.frame & 1) != 0;   // a press every other frame: each one a new button
    if (state == 0) { // HOME: MULTIPLAYER
        w16(HOME_SEL, (u16)SEL_MULTI);
        if (down) out[0] = Keys{PAD_CROSS, PAD_CROSS};
    } else if (state == 1) { // TEAM SELECT: the players' teams and the computer's, then on
        int join = 0;         // the first player without a team yet: it comes in with its own pad's CIRCLE, one at a time
        for (int i = 1; i < humans && !join; i++) if (r16(TS_SLOTS + 24 * i + 14) != 2) join = i;
        u32 taken = 0;        // each team a colour of its own
        for (int i = 0; i < TS_TEAMS; i++) {
            const u32 slot = TS_SLOTS + 24 * i;
            if (i == 0) { w16(slot + 14, 2); }
            else if (i < humans && r16(slot + 14) != 2) continue; // not in yet
            else if (i < humans) {}
            else if (i < humans + q.cpus) { w16(slot + 14, 1); w16(slot + 16, 1); }
            else { w16(slot + 14, 0); w16(slot + 16, 0); w16(slot + 12, TS_GREY); continue; }
            const int now = r16(slot + 12), to = six_colour(taken, i < humans && now != TS_GREY ? now : i, 1);
            if (to >= 0 && to != now) w16(slot + 12, (u16)to);
            taken |= 1u << (r16(slot + 12) & 15);
            w16(slot + 18, (u16)team_star(g_quick.stars, i));
            w16(slot + 4, 1);
        }
        more_stars(g_quick.stars);
        w16(TS_CURSOR, 0);
        w32(TS_EDIT, 1);
        if (join) {
            const int pad = flow_player(join, humans); // -1: the menus have not seen its pad yet
            if (pad > 0 && down) out[pad] = Keys{PAD_CIRCLE, PAD_CIRCLE};
            if (++q.joining > 600) { // 10 s: its controller is gone; the others play
                plog("quick battle: player %d has no controller: left out\n", join + 1);
                g_quick.players = std::max(1, join);
                q.resolved = false;
                q.joining = 0;
            }
        } else if (down) out[0] = Keys{PAD_START, PAD_START};
    } else if (state == 2) { // BATTLE SELECT: the battle, then START
        flow_open(c, true);
        w16(BS_TYPE, (u16)q.type);
        w16(BS_MAP, (u16)q.map);
        w16(BS_LIMIT, (u16)std::clamp(g_quick.limit, 0, 4));
        w16(BS_TOYS, (u16)map_toys((u32)q.map, (u32)std::clamp(g_quick.toys, 0, TOYS_SET)));
        w16(BS_GHOSTS, 0);
        battle_pick(q.map, g_quick.buddies, g_quick.more != 0);
        w8(BS_HELP + extra_file((u32)q.map), 0);   // no help screen in the way (it waits for its own button)
        if ((s16)r16(BS_COUNTDOWN) >= 0) { // started: from here the player's own buttons
            q.done = true;
            plog("quick battle: started\n");
            platform_restart_shown(); // it left HOME before a frame of it was seen: the unseen way here ends with it
            return false;
        }
        if (down) out[0] = Keys{PAD_START, PAD_START};
    } else if (++q.stuck > 600) { // 10 s on a screen this does not know: the player's own buttons
        q.done = true;
        plog("quick battle: menu screen %d is not on the way: left to the player\n", state);
        return false;
    }
    flow_apply(humans, out);
    return true;
}

void flow_pre(CPU* c) {
    if (quick_pre(c)) return;
    if (r32(HOME_FN) == HOME_SIG0 && r32(HOME_FN + 4) == HOME_SIG1 && r32(MNU_RUN) == 1) {   // the menus: is it still the battle
        const u32 state = r32(MNU_STATE);                                                     // the launcher's buddies are for?
        if (state == 0 || state == 2) battle_menu(state ? (s16)r16(BS_MAP) : -1);
    }
    f.nswaps = 0;
    f.draw = DRAW_NONE;
    if (r32(HOME_FN) != HOME_SIG0 || r32(HOME_FN + 4) != HOME_SIG1 || r32(MNU_RUN) != 1 || !netplay_active()) {
        flow_off(c);
        if (f.quiet > 0) { // a press of the session (its START) may still be on the way: the pads are found again first
            f.quiet--;
            const Keys none[TS_TEAMS] = {};
            flow_apply((r8(PAD_RAW + 1) >> 4) == 8 ? TS_TEAMS : 1, none);
            g_pad_override.frames = 0;
        }
        return;
    }
    int n = 0;
    while (n < (six_players() ? FLOW_MAX : TS_TEAMS) && g_pads[n].connected) n++;
    if (n < 2) { flow_off(c); return; }
    const int nt = std::min(n, TS_TEAMS); // the teams on the game's screen: the first four players
    f.players = n;
    const int state = (int)r32(MNU_STATE);
    const Phase was = f.phase;
    switch (f.phase) {
    case P_NONE: break;
    case P_ENTER: if (state == 2) f.phase = P_BATTLE; else if (state > 2) f.phase = P_NONE; break;
    case P_BATTLE: if (state != 2) f.phase = P_NONE; break;
    case P_TEAMS: if (state == 2) f.phase = f.go ? P_GO : P_BATTLE; else if (state != 1) f.phase = P_NONE; break;
    case P_GO: if (state != 2) f.phase = P_NONE; break;
    }
    if (f.phase == P_NONE) {
        if (state == 0) f.phase = P_ENTER;
        else if (state == 2) f.phase = P_BATTLE;
        else if (state == 1) { f.phase = P_TEAMS; memset(f.ready, 0, sizeof f.ready); memset(f.gone, 0, sizeof f.gone); }
        else { flow_off(c); return; } // a screen that is not part of this: the players' own buttons
    }
    if (f.phase != P_GO) six_online_teams(0); // back from a battle of five or six teams
    if (f.phase != was) plog("online menu: flow %d (screen %d, %d players)\n", (int)f.phase, state, n);
    online_series_menus();

    // between battles the host's launcher sends the next battle as one frame of the host's input: the right stick at
    // next_battle::MARK and a sign (psx.h; no hand holds it there), the left stick type << 6 | map and limit << 5 | toys, the buttons the computer teams and, + 8, the extended limits;
    // a frame before it, when a team has stars, the sign STARS and the stars in the left stick. Every game reads it
    // from the session's input on the same frame; the pad then reads as untouched.
    if (f.phase == P_BATTLE && next_battle_pad(g_pads[0])) {
        const u8 sign = g_pads[0].ry;
        if (sign == next_battle::STARS) f.next_stars = (u16)((g_pads[0].lx << 8 | g_pads[0].ly) % STARS_END);
        else {
            f.next = BattleSetup{1, (u8)(g_pads[0].lx >> 6), (u8)(g_pads[0].lx & 63), (u8)(g_pads[0].ly >> 5), (u8)(g_pads[0].ly & 31),
                                 (u8)(g_pads[0].buttons & 7), next_battle::buddies_of(sign), f.next_stars, (u8)(g_pads[0].buttons >> 3 & 1)};
            f.next_stars = 0;
        }
        g_pads[0].buttons = 0;
        g_pads[0].lx = g_pads[0].ly = g_pads[0].rx = g_pads[0].ry = 0x80;
    }
    Keys in[FLOW_MAX], out[FLOW_MAX];
    flow_read(n, in);
    if (f.phase == P_BATTLE || f.phase == P_TEAMS) { // quick chat: this machine's player only (it sends it)
        const int mine = netplay_local_slot();
        for (int i = 0; i < 4 && mine >= 0 && mine < n; i++) if (in[mine].edge & CHAT_BUTTONS[i]) netplay_emote(i + 1);
    }
    if (f.phase != P_BATTLE && f.phase != P_TEAMS) memset(f.ask, 0, sizeof f.ask);
    else if (flow_party(c, n, in)) { // this machine leaves: the game sees no button until the restart
        flow_apply(n, out);
        return;
    }
    const Keys press_start{PAD_START, PAD_START};
    if (state == 0) { // HOME: on to MULTIPLAYER
        w16(HOME_SEL, (u16)SEL_MULTI);
        out[0] = Keys{PAD_CROSS, PAD_CROSS};
        flow_apply(n, out);
        return;
    }
    if (state == 1) { // TEAM SELECT
        if (six_players()) f.draw = DRAW_TEAMS; // the screen's panels are not there (online_ts_hide): the port's from the start
        // computer teams (not with 5 or 6 players): as many empty slots as the host wants (those the screen has no slot
        // for come in the match: six_online_teams), and the team of a player who left (by its player as the menus said before)
        u8 cpu = 0;
        for (int i = 1; i < TS_TEAMS && !six_players(); i++) {
            const int p = f.team_was[i];
            if (i >= nt ? i < n + f.cpus : p > 0 && (netplay_player_gone(p) || f.left[p])) cpu |= (u8)(1u << i);
        }
        for (int i = 0; i < TS_TEAMS; i++) {
            const u32 t = TS_SLOTS + 24 * i;
            if (cpu >> i & 1) { w16(t + 14, 1); w16(t + 16, 1); }
            else if (i >= nt) { // no computer team (one that just was goes grey again, as the screen's off slots)
                if (f.cpu >> i & 1) w16(t + 12, TS_GREY);
                w16(t + 14, 0); w16(t + 16, 0);
                continue;
            }
            if (i == 0 && r16(t + 14) != 2) w16(t + 14, 2);
            w16(t + 18, (u16)team_star(f.stars, i));
        }
        for (int i = 0; i < TS_TEAMS; i++) { // a computer team keeps its colour while nobody else has it, else the next
            if (!(cpu >> i & 1)) continue;
            u32 taken = 0;
            for (int k = 0; k < TS_TEAMS; k++)
                if (k != i && r16(TS_SLOTS + 24 * k + 14) != 0) taken |= 1u << (r16(TS_SLOTS + 24 * k + 12) & 15);
            const int now = r16(TS_SLOTS + 24 * i + 12), to = six_colour(taken, now == TS_GREY ? i : now, 1);
            if (to >= 0 && to != now) w16(TS_SLOTS + 24 * i + 12, (u16)to);
        }
        f.cpu = cpu;
        more_stars(f.stars);
        w16(TS_CURSOR, 0);
        w32(TS_EDIT, 1);
        int who[FLOW_MAX] = {0, -1, -1, -1, -1, -1}; // the pad of player i + 1
        for (int i = 1; i < nt; i++) {
            who[i] = flow_player(i, n);
            if (who[i] < 0 && (f.cpu >> i & 1)) who[i] = f.team_was[i];
            if (who[i] < 0) { flow_apply(n, out); return; } // the menus have not seen every pad yet
            f.team_was[i] = who[i];
        }
        for (int i = nt, pad = 0; i < n; i++, pad++) { // players 5 and 6: the pads the screen gave no team
            for (int k = 0; k < nt; k++) if (who[k] == pad) { pad++; k = -1; }
            who[i] = pad < n ? pad : -1;
            if (who[i] < 0) { flow_apply(n, out); return; }
        }
        for (int i = 1; i < nt; i++) {
            if (!(f.cpu >> i & 1) && r16(TS_SLOTS + 24 * i + 14) != 2) { // the game lets one team in a frame
                out[who[i]] = Keys{PAD_CIRCLE, PAD_CIRCLE};
                flow_apply(n, out);
                return;
            }
        }
        for (int i = 0; i < nt; i++) w16(TS_SLOTS + 24 * i + 4, 1); // everyone on the colour row
        // players 5 and 6 keep a colour none of the screen's teams has, 5 before 6 (their pads reach the game as
        // nothing held: out[] of them stays empty)
        u32 taken = 0;
        for (int i = 0; i < nt; i++) taken |= 1u << (r16(TS_SLOTS + 24 * i + 12) & 15);
        for (int i = nt; i < n; i++) {
            int& pick = g_six_pick[i - nt];
            pick = six_colour(taken | (i > nt && g_six_pick[0] >= 0 ? 1u << g_six_pick[0] : 0), pick, 1);
        }
        if (f.phase == P_ENTER) { // straight on to the battle
            f.go = false;
            out[0] = press_start;
            flow_apply(n, out);
            return;
        }
        flow_text(STR_SELECT, "READY");
        flow_text(STR_CONTINUE, "START");
        const u16 arrows = PAD_LEFT | PAD_RIGHT;
        bool all = true, sound = false;
        const bool from_launcher = f.launcher; // everyone ready at once, the battle starts by itself
        for (int i = 1; i < n; i++) {
            if (from_launcher) f.ready[i] = true;
            if (netplay_player_gone(who[i]) || f.left[who[i]]) { f.ready[i] = f.gone[i] = true; continue; } // nobody waits for it
            const Keys k = in[who[i]];
            if (k.edge & PAD_CROSS) { f.ready[i] = !f.ready[i]; sound = true; }
            else if ((k.edge & PAD_TRIANGLE) && f.ready[i]) { f.ready[i] = false; sound = true; }
            else if (k.edge & PAD_TRIANGLE) flow_ask(c, who[i]); // not ready: LEAVE THE PARTY
            if (f.ready[i]) continue;
            all = false;
            if (i < nt) out[who[i]] = Keys{(u16)(k.held & arrows), (u16)(k.edge & arrows)};
            else if (k.edge & arrows) { // the next colour that way nobody has
                const int other = n > nt + 1 ? g_six_pick[i == nt ? 1 : 0] : -1, dir = k.edge & PAD_LEFT ? -1 : 1;
                int& pick = g_six_pick[i - nt];
                const int to = six_colour(taken | (other >= 0 ? 1u << other : 0), (pick + dir + 9) % 9, dir);
                if (to >= 0 && to != pick) { pick = to; sound = true; }
            }
        }
        for (int j = 0; j < 2; j++) { // players 5 and 6: a new colour lights the picture up, then it fades as the screen's
            if (g_six_pick[j] != f.shown[j]) { f.flash[j] = f.shown[j] < 0 ? WHITE : FLASH; f.shown[j] = g_six_pick[j]; }
            else if (f.flash[j] > FLASH_END && (f.flash[j] -= FLASH_STEP) <= FLASH_END) f.flash[j] = WHITE;
        }
        if ((in[0].edge & PAD_SQUARE) && flow_room(n) > 0) { // the host: one computer team more, after the most none
            f.cpus = f.cpus < flow_room(n) ? f.cpus + 1 : 0;
            sound = true;
            char note[64];
            const int more = n + f.cpus - std::max(nt, TS_TEAMS); // the screen has no picture for these
            if (!f.cpus) snprintf(note, sizeof note, "COMPUTER TEAMS OFF");
            else if (more > 0) snprintf(note, sizeof note, "COMPUTER TEAMS: %d (%d NOT SHOWN HERE)", f.cpus, more);
            else snprintf(note, sizeof note, "COMPUTER TEAMS: %d", f.cpus);
            notice_show(note, 3);
            plog("online menu: computer teams %d\n", f.cpus);
        }
        else if ((in[0].edge & PAD_SQUARE) && n < SIX_TEAMS) {
            char note[48];
            snprintf(note, sizeof note, "THIS MAP HAS %d BASES", f.most);
            notice_show(note, 3);
        }
        if (in[0].edge & PAD_TRIANGLE) { f.go = false; out[0] = press_start; }                          // back to the battle
        else if (((in[0].edge & (PAD_START | PAD_CROSS)) || from_launcher) && all) { f.go = true; out[0] = press_start; } // the battle starts
        else { out[0] = Keys{(u16)(in[0].held & arrows), (u16)(in[0].edge & arrows)}; f.draw = DRAW_TEAMS; }
        flow_apply(n, out);
        if (sound) { Game g(c); g.sound(SND_SELECT); }
        return;
    }
    // BATTLE SELECT
    if (f.phase == P_GO) { // the teams are ready: start, then nothing until the battle loads
        f.teams = n + f.cpus;
        f.current.cpus = (u8)f.cpus;
        six_online_teams(f.teams);
        if ((s16)r16(BS_COUNTDOWN) < 0) {
            if (f.current.on) flow_rows_put(f.current);   // the game opens the screen again with SHORT in place of INFINITE
            out[0] = press_start;
        }
        flow_apply(n, out);
        return;
    }
    flow_open(c, true); // every frame: the game may make its lists again
    const BattleSetup bs = f.next.on ? f.next : f.setup_done ? BattleSetup{} : netplay_battle();
    if (bs.on && bs.type < TYPES && bs.limit < 5 && bs.toys <= TOYS_SET) { // the launcher's battle: in the rows, then NEXT as the host
        f.next = BattleSetup{};
        f.current = bs;
        f.launcher = true;
        f.stars = bs.stars;
        f.cpus = bs.cpus; // no more than the map holds: at NEXT
        flow_rows_put(bs);
        w16(BS_GHOSTS, 0);
        battle_pick(bs.map, bs.buddies, bs.more != 0);
        f.setup_done = true;
        plog("online menu: the battle from the launcher (type %d, map %d, limit %d, toys %d, computer teams %d, buddies %d, stars %d, limits %d)\n", bs.type, bs.map, bs.limit, bs.toys, bs.cpus, bs.buddies, bs.stars, bs.more);
        in[0].edge |= PAD_CROSS;
    }
    for (int p = 0; p < n; p++) // triangle (BACK, which did nothing here): DISBAND / LEAVE THE PARTY
        if ((in[p].edge & PAD_TRIANGLE) && !(p > 0 && netplay_player_gone(p))) { flow_ask(c, p); in[p].edge = 0; }
    if (in[0].edge & (PAD_CROSS | PAD_START)) { // NEXT
        int most[TYPES];
        map_most((s16)r16(BS_MAP), most);
        f.most = most[r16(BS_TYPE) % TYPES];
        if (n > TS_TEAMS && f.most < n) { // the game's own check counts four at most
            notice_show("THIS MAP DOES NOT HAVE A BASE FOR EVERYONE", 4);
            plog("online menu: map %d, type %d: %d teams at most, %d players\n", (s16)r16(BS_MAP), r16(BS_TYPE), f.most, n);
            f.launcher = false;
            flow_apply(n, out);
            return;
        }
        f.cpus = std::min(f.cpus, flow_room(n));
        if (!flow_rows_are(f.current)) {
            f.current = BattleSetup{};
            weapon_set_crates_picked(false);   // the toys are what BATTLE SELECT's row says
        }
        flow_keep_battle();
        flow_apply(n, out);
        f.phase = P_TEAMS;
        memset(f.ready, 0, sizeof f.ready); memset(f.gone, 0, sizeof f.gone);
        if (netplay_local_slot() == 0 && flow_room(n) > 0) // the host's own machine: what SQUARE does there
            notice_show("SQUARE: COMPUTER TEAMS", 5);
        Game g(c);
        g.sound(SND_SELECT);
        g.call(TS_FN, 1, 0, 0, 0);
        return;
    }
    u16 own = (u16)~(PAD_TRIANGLE | PAD_CROSS | PAD_START | PAD_CIRCLE);
    out[0] = Keys{(u16)(in[0].held & own), (u16)(in[0].edge & own)};
    flow_apply(n, out);
    f.draw = DRAW_BATTLE;
    flow_text(STR_START, "NEXT");
}

void flow_post() {
    while (f.nswaps > 0) {
        const Flow::Swap& w = f.swaps[--f.nswaps];
        w32(w.at, w.old);
        memcpy(g_ram + ((TEXT_AT + 8 * f.nswaps) & RAM_MASK), w.code, 8);
    }
}

// A player's panel of the six: name, picture, the arrows while its colour can still change, HOST / READY / LEFT
void six_panel(Prims& p, Game& g, int i, int cx, int ty) {
    const u32 t = TS_SLOTS + 24 * i;
    const bool screen = i < TS_TEAMS; // one of the screen's teams: its name, colour and light are the game's
    const int k = screen ? (s16)r16(t + 12) : g_six_pick[i - TS_TEAMS];
    if (screen) g.text(FONT12, cx, ty, TS_NAMES + 13 * i, F_CENTRED);
    else {
        char name[16];
        snprintf(name, sizeof name, "PLAYER %d", i + 1);
        g.text(FONT12, cx, ty, name, F_CENTRED);
    }
    const int px = cx - SIX_PIC_W / 2, py = ty + SIX_PIC_DY;
    if (k >= 0 && k < 9) {
        const Sprite s = sprite(SPR_PICTURE + k);
        p.quad(s.tpage, s.clut, s.u, s.v, s.w, s.h, px, py, SIX_PIC_W, SIX_PIC_H,
               screen ? r32(t + 8) & 0xFFFFFF : f.flash[i - TS_TEAMS]);
        hd_front_piece(SPR_PICTURE + k, px, py, SIX_PIC_W, SIX_PIC_H);
    }
    const int ty2 = py + SIX_PIC_H + SIX_TAG_DY;
    if (i == 0) g.text(FONT8, cx, ty2, "HOST", F_CENTRED, rgb(224, 112, 24));
    else if (f.gone[i]) g.text(FONT8, cx, ty2, "LEFT", F_CENTRED, rgb(160, 160, 160));
    else if (f.ready[i]) g.text(FONT8, cx, ty2, "READY", F_CENTRED, rgb(112, 208, 96));
    if (f.gone[i] || (i > 0 && f.ready[i])) return;
    const Sprite l = sprite(SPR_LEFT), r = sprite(SPR_RIGHT);
    const int ay = py + (SIX_PIC_H - l.h) / 2;
    p.sprite(l.tpage, l.clut, l.u, l.v, l.w, l.h, px - SIX_ARROW_GAP - l.w, ay);
    p.sprite(r.tpage, r.clut, r.u, r.v, r.w, r.h, px + SIX_PIC_W + SIX_ARROW_GAP, ay);
    hd_front_piece(SPR_LEFT, px - SIX_ARROW_GAP - l.w, ay, l.w, l.h);
    hd_front_piece(SPR_RIGHT, px + SIX_PIC_W + SIX_ARROW_GAP, ay, r.w, r.h);
}

u32 prim_next() { const u32 rec = r32(DRAW_BUF); return ram_ptr(rec) ? r32(rec) & RAM_MASK : 0; }

// Player p's party dialog, over the screen: a box with an orange rim (as wide as its words need), the question, what
// it does, X DISBAND / LEAVE, triangle BACK.
// The same on every machine (the button pictures become this machine's keys or buttons on the way to the GPU).
// The packets the game's functions just added (built in [lo, hi)) are taken from the start of their depth's list,
// where the game puts what it adds (drawn first there), and put after everything at depth 0 (drawn last of all),
// in the order they were drawn in, deeper depths first.
void draw_last(u32 lo, u32 hi) {
    std::vector<u32> moved;
    for (int d = OT_LEN - 1; d >= 0; d--) {
        const u32 head = OT + 8 * d, start = head + 4; // oldest (drawn last), newest (drawn first)
        for (u32 t = r32(start); t && (t & RAM_MASK) >= lo && (t & RAM_MASK) < hi && moved.size() < 256;) {
            moved.push_back(t);
            if (t == r32(head)) { w32(start, 0); break; } // the whole list was ours
            t = 0x80000000u | (r32(t) & 0xFFFFFF);
            w32(start, t);
        }
    }
    for (const u32 t : moved) {
        if (!r32(OT + 4)) { w32(OT + 4, t); w32(OT, t); w32(t, r32(t) | 0xFFFFFF); continue; }
        const u32 last = r32(OT), after = r32(last) & 0xFFFFFF;
        w32(last, (r32(last) & 0xFF000000) | (t & 0xFFFFFF));
        w32(t, (r32(t) & 0xFF000000) | after);
        w32(OT, t);
    }
}

void party_dialog(Game& g, int p, bool mine) {
    const Font f8 = font(FONT8), f12 = font(FONT12);
    const std::string title = printable(f12, p ? "LEAVE THE PARTY?" : "DISBAND THE PARTY?");
    const std::string line = printable(f8, p ? "THE OTHERS PLAY ON" : "THE PARTY ENDS FOR EVERYONE");
    const int w = std::max(300, std::max(text_width(f12, title, 2), text_width(f8, line, 2)) + 80) & ~1;
    const int x = 320 - w / 2, y = 78, h = 92, rim = 2;
    const u32 ORANGE = rgb(224, 112, 24);
    Prims b;
    if (!b.begin()) return;
    b.tile(x, y, w, h, rgb(12, 12, 12));
    b.tile(x, y, w, rim, ORANGE);
    b.tile(x, y + h - rim, w, rim, ORANGE);
    b.tile(x, y, rim, h, ORANGE);
    b.tile(x + w - rim, y, rim, h, ORANGE);
    b.flush_over(0); // over the screen
    const u32 lo = prim_next();
    hd_front_ask_begin();
    g.text(FONT12, 320, y + 12, title.c_str(), F_CENTRED, ORANGE);
    g.text(FONT8, 320, y + 36, line.c_str(), F_CENTRED);
    g.sprite(SPR_CROSS, 238, y + 54);
    g.text(FONT8, 254, y + 72, p ? "LEAVE" : "DISBAND", F_CENTRED);
    g.sprite(SPR_TRIANGLE, 370, y + 54);
    g.text(FONT8, 386, y + 72, g.game_text(STR_BACK), F_CENTRED);
    hd_front_ask_end(x, y, mine ? w : 0, h);
    draw_last(lo, prim_next()); // the words and buttons over the box
}

// DrawOTag of a frame of the two screens: who is ready, and what to do
void flow_draw(CPU* c) {
    const int what = f.draw;
    f.draw = DRAW_NONE;
    bool asks = false;
    for (int i = 0; i < f.players && i < FLOW_MAX; i++) asks |= f.ask[i];
    if (what == DRAW_NONE && !asks) return;
    Prims p;
    if (!p.begin()) return;
    const u32 env = p.rec + 56;
    if ((r32(c->r[5]) & 0xFFFFFF) != (env & 0xFFFFFF)) return;
    hd_front_more(true); // drawn over by the port's own menu with the rest of the screen
    {
        Game g(c);
        if (what == DRAW_NONE) {}
        else if (what == DRAW_BATTLE)
            g.text(FONT8, FLOW_HINT_X, FLOW_HINT_Y, "PLAYER 1 PICKS THE BATTLE", F_CENTRED);
        else if (six_players()) { // five or six: the port's panels
            bool all = true;
            const int n = f.players;
            for (int i = 0; i < n; i++) {
                const int row = i / 3, in_row = row == 0 ? std::min(n, 3) : n - 3;
                six_panel(p, g, i, SIX_X + SIX_DX * (i % 3) + (in_row == 2 ? SIX_DX / 2 : 0), SIX_Y[row]);
                if (i > 0 && !f.ready[i]) all = false;
            }
            g.text(FONT8, FLOW_HINT_X, FLOW_TEAMS_HINT_Y, all ? "PLAYER 1 CAN START THE BATTLE" : "PICK A COLOUR AND GET READY", F_CENTRED);
        } else {
            bool all = true;
            for (int i = 0; i < f.players; i++) {
                const u32 t = TS_SLOTS + 24 * i;
                const int x = (s16)r16(t) + FLOW_TAG_DX, y = (s16)r16(t + 2) + FLOW_TAG_DY;
                if (i == 0) g.text(FONT8, x, y, "HOST", 0, rgb(224, 112, 24));
                else if (f.gone[i]) g.text(FONT8, x, y, "LEFT", 0, rgb(160, 160, 160));
                else if (f.ready[i]) g.text(FONT8, x, y, "READY", 0, rgb(112, 208, 96));
                else all = false;
            }
            g.text(FONT8, FLOW_HINT_X, FLOW_TEAMS_HINT_Y, all ? "PLAYER 1 CAN START THE BATTLE" : "PICK A COLOUR AND GET READY", F_CENTRED);
        }
        p.flush_over(0);
        // the open dialogs, each machine's GPU list without the other players' (online_view.cpp)
        const int me = netplay_local_slot();
        for (int i = 0; i < f.players && i < FLOW_MAX; i++) {
            if (!f.ask[i]) continue;
            const u32 lo = prim_next();
            party_dialog(g, i, i == me);
            const u32 hi = prim_next();
            if (i != me) view_menu_hide(lo, hi);
        }
    }
    hd_front_more(false);
    if (!relink(env)) log_once("onlmenu_link", "online menu: the frame's list has no end\n");
}

} // namespace

// SYS 8003A7E4 () -> what comes after the menus: a battle on this PC that was asked for begins without them. While the
// launcher's players still make it up, and until the reset that a battle of five or six teams needs, pictures go by
bool battle_start(CPU* c) {
    constexpr u32 A_BATTLE_FOLLOWS = 1;
    if (!(g_quick.on || launcher_solo()) || !quick_waits()) return false;
    for (u32 end : {0u, 1u}) call_game(c, HEAP_MARK, end);
    for (u32 read : {READ_TEXTS, READ_MAPS}) call_game(c, read);   // the launcher shows some of both while it waits
    platform_restart_shown();                        // nothing to hide: no menu is drawn
    platform_loading_reset();                        // the wait goes at normal pace: no picture tells that the reading is over
    for (;;) {
        if (g_quick.on && !q.resolved) quick_resolve();
        if (q.resolved && six_mixed_teams() == q.six) break;
        call_game(c, NEXT_VBLANK);
    }
    quick_start();
    call_game(c, RANDOM_NUMBER);                     // the menus take one: the battle's begin after it
    for (u32 end : {1u, 0u}) call_game(c, HEAP_BACK, end);
    c->r[2] = A_BATTLE_FOLLOWS;
    return true;
}

void online_flow_pre(CPU* c) { flow_pre(c); }
void online_flow_post(CPU*) { flow_post(); }
void online_flow_reset() { flow_reset(); }
BattleSetup online_flow_battle() { return f.current; }
bool online_flow_idle() { return f.phase == P_NONE; }
// The recompiler's entry hooks (recomp.cpp) on TEAM SELECT: in a session nobody picks a strength there (the host does, in the launcher), so
// no stars; with 5 or 6 players the screen's panels and arrows (the calls from its team loop and its panel loop, by
// their return address) are not drawn, flow_draw has all six.
bool online_no_stars() { return netplay_active(); }
bool online_ts_hide(u32 at) { return six_players() && ((at >= ra(0x800C7FA4u) && at <= ra(0x800C8660u)) || (at >= ra(0x800C877Cu) && at <= ra(0x800C89D0u))); }
bool online_flow_at_battle() { return f.phase >= P_BATTLE; }
bool online_flow_party() { return f.phase == P_BATTLE || f.phase == P_TEAMS; }
bool online_team_cpu(int team) { return team >= TS_TEAMS ? team >= f.players && team < f.teams : team >= 0 && (f.cpu >> team & 1); }
bool online_bots() { return f.cpus > 0; }
// The game gives the players' teams their views in order: a player's team that is a computer team now moves the
// views of the players after it one down.
int online_player_view(int player) {
    int v = 0;
    for (int t = 0; t < TS_TEAMS && !six_players(); t++) {
        if (f.team_was[t] == player) return f.cpu >> t & 1 ? player : v;
        if (f.team_was[t] >= 0 && !(f.cpu >> t & 1)) v++;
    }
    return player;
}
int online_team_player(int team, int players) { // the menus' four teams by their pads; with 5 or 6, teams 5 and 6
    if (team < 0 || online_team_cpu(team)) return -1;
    if (team < TS_TEAMS) return flow_player(team, std::min(players, FLOW_MAX));
    return players > TS_TEAMS && team < std::min(players, FLOW_MAX) ? team : -1;
}
void online_menu_reopen(const char* note) {
    s_reopen = note != nullptr; // nullptr: no soft reset after all
    s_reopen_note = note ? note : "";
}
bool online_menu_reopen_pending() { return s_reopen; }

void online_menu_frame(CPU* c) {
    view_menu_clear(); // this DrawOTag's list gets only the dialogs flow_draw adds now (online_view.cpp)
    if (r32(HOME_FN) != HOME_SIG0 || r32(HOME_FN + 4) != HOME_SIG1) { // not the menus
        s_room = false;
        s_prev_state = -1;
        return;
    }
    for (int i = 0; i < 8; i++) if (r16(HOME_POS + 2 * i) != LAYOUT[i]) w16(HOME_POS + 2 * i, LAYOUT[i]);
    if (!main_loop_flip(c)) { s_prev_state = -1; return; }

    const int state = (int)r32(MNU_STATE), sel = r16(HOME_SEL);
    const u32 edge = r32(PAD_EDGE);
    // HOME ran and drew this frame (it returns before drawing when X takes it to another screen, but MULTI's)
    const bool home = (state == 0 && s_prev_state <= 0) || (s_prev_state == 0 && sel == SEL_MULTI && (edge & B_CROSS));
    s_prev_state = state;
    // chosen by the port alone (flow_pre, quick_pre: again before each frame that needs it), so never left chosen
    if (sel == SEL_MULTI) w16(HOME_SEL, (u16)SEL_SINGLE);
    if (!home) {
        s_room = false;
        flow_draw(c);
        return;
    }
    log_once("onlmenu_found", "online menu: main menu found\n");
    platform_restart_shown(); // HOME is up: the unseen way here (skip_intro, the restart after a session) ends

    // the waiting room takes over the screen while it is open (from the launcher, unseen, F9 or the command line)
    const LobbyInfo L = netplay_lobby();
    const bool lobby = L.stage != LOBBY_OFF && !netplay_active();
    if (lobby && !s_room) plog("online menu: waiting room\n");
    s_room = lobby;
    if (s_reopen && !lobby && !netplay_active()) { // back from a session
        s_reopen = false;
        if (!s_reopen_note.empty()) notice_show(s_reopen_note.c_str());
        plog("online menu: back on the main menu after the restart\n");
    }
    if (!s_room) return;
    Prims p;
    if (!p.begin()) return;
    const u32 env = p.rec + 56; // the flip put the draw env packet first: sentinel -> env -> the table
    if ((r32(c->r[5]) & 0xFFFFFF) != (env & 0xFFFFFF)) { log_once("onlmenu_list", "online menu: unknown list %08X\n", c->r[5]); return; }
    Game g(c);
    room_input(g, edge, L);
    ot_clear(); // the room alone: what HOME drew this frame is left out
    draw_icon(p, g);
    draw_room(p, g, L);
    p.flush(OT_LEN - 1);
    if (!relink(env)) log_once("onlmenu_link", "online menu: the frame's list has no end\n");
}

QuickBattle g_quick;
u8 g_more_stars[2];
int g_pad_first = 0;

// --battle-now [players=1-4] [map=N|id] [type=0-3] [cpus=0-3] [limit=0-4] [toys=0-24|map] [buddies=4-12|map] [stars=N, psx.h team_star] [more=0-1] [give=weapon] [ride=vehicle]:
// map N is BATTLE SELECT's (0-47), anything else a custom level's id
bool quick_battle_args(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--battle-now") != 0) continue;
        g_quick.on = true;
        for (int k = i + 1; k < argc && strchr(argv[k], '=') && argv[k][0] != '-'; k++) {
            const std::string a = argv[k], key = a.substr(0, a.find('=')), v = a.substr(a.find('=') + 1);
            const bool num = !v.empty() && v.find_first_not_of("0123456789") == std::string::npos;
            if (key == "map" && num) g_quick.map = std::clamp(atoi(v.c_str()), 0, 63);
            else if (key == "map") g_quick.map_id = v;
            else if (key == "players") g_quick.players = std::clamp(atoi(v.c_str()), 1, 4);
            else if (key == "type") g_quick.type = v == "auto" ? -1 : atoi(v.c_str());
            else if (key == "cpus") g_quick.cpus = v == "auto" ? -1 : atoi(v.c_str());
            else if (key == "limit") g_quick.limit = atoi(v.c_str());
            else if (key == "toys") g_quick.toys = num ? atoi(v.c_str()) : TOYS_MAP;
            else if (key == "give") g_quick.give = num ? std::clamp(atoi(v.c_str()), 0, 92) : -1;   // 89 to 92: a weapon set's new ones
            else if (key == "ride") g_quick.ride = num ? atoi(v.c_str()) : -1;
            else if (key == "stars") g_quick.stars = num ? std::clamp(atoi(v.c_str()), 0, STARS_END - 1) : 0;
            else if (key == "more") g_quick.more = v == "1";
            else if (key == "buddies") g_quick.buddies = num ? std::clamp(atoi(v.c_str()), tbmap::FEWEST_MEMBERS, tbmap::MOST_MEMBERS) : 0;
        }
        plog("quick battle: asked for (%d players, map %s, type %d, computer teams %d)\n", g_quick.players,
             g_quick.map_id.empty() ? std::to_string(g_quick.map).c_str() : g_quick.map_id.c_str(), g_quick.type, g_quick.cpus);
        return true;
    }
    return false;
}
