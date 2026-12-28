// online_menu.cpp - what the port has over the game's main menu: its boxes, and the waiting room.
//
// Playing with others starts in the launcher (Online, Offline Battle), so the main menu (HOME, f_MNU_800C38B4 in the MNU
// overlay) offers SINGLE, OPTIONS and CONTROL. The game's fourth box, MULTI, is not there: battles begin without the menus
// (battle_start.cpp).
// The waiting room (the players, their ping, the host's START) takes over HOME while it is open: from the launcher,
// where the game runs unseen, F9 or the command line. Right before the frame's list goes to the GPU (DrawOTag of the
// flip: rt_call with ra 0x8001C204) the ordering table is emptied, filled with the room (the game's own functions where
// it has them: text, button icons, sounds) and linked again. HOME keeps running under it, inert.
// When everyone is in, every machine restarts the game into the session (session_battle.cpp).
// Emulated time does not move while the port calls the game's functions.
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/platform/platform_common.h"
#include "shared/settings.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- the game
const u32 HOME_FN = ra(0x800C38B4u), HOME_SIG0 = 0x27BDFFB0, HOME_SIG1 = 0xAFBF004C; // MNU is loaded
const u32 MNU_STATE = ra(0x800CF3C0u);  // the menu's screen, 0 = HOME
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
const u32 STR_BACK = 616;
constexpr u32 rgb(int r, int g, int b) { return (u32)b << 16 | (u32)g << 8 | (u32)r; }
const u32 WHITE = 0x808080;        // unshaded
const u32 F_CENTRED = 2, F_SELECTED = 16;

// the boxes: SINGLE on top, OPTIONS and CONTROL below (the game's own corners: 112/368 x 24/128); MULTI is not drawn and
// not reached (region_*.inc: HOME)
const u16 LAYOUT[8] = {240, 24, 368, 24, 112, 128, 368, 128};

// ---------------------------------------------------------------- emulated memory
u32 r32(u32 a) { u32 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~3u)), 4); return v; }
u16 r16(u32 a) { u16 v; memcpy(&v, g_ram + (a & (RAM_MASK & ~1u)), 2); return v; }
u8 r8(u32 a) { return g_ram[a & RAM_MASK]; }
void w32(u32 a, u32 v) { memcpy(g_ram + (a & (RAM_MASK & ~3u)), &v, 4); }
void w16(u32 a, u16 v) { memcpy(g_ram + (a & (RAM_MASK & ~1u)), &v, 2); }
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

// A host whose room is not the launcher's has no way to choose the battle here
void say_where_battles_are_chosen(const LobbyInfo& L) {
    if (!L.host || L.stage != LOBBY_WAITING || launcher_background()) return;
    notice_status("To choose the battle, open the room from the launcher\nFrom here it is a Death Match on the first map with room for everyone");
}

bool main_loop_flip(CPU* c) {
    const u32 sp = c->r[29];
    if (r32(sp + 20) != RA_FLIP1) return false;
    const u32 sp2 = sp + 24;
    if (r32(sp2 + 24) != RA_FLIP2) return false;
    const u32 ra = r32(sp2 + 32 + 36);
    return ra == RA_LOOP_A || ra == RA_LOOP_B;
}

} // namespace

void online_menu_reopen(const char* note) {
    s_reopen = note != nullptr; // nullptr: no soft reset after all
    s_reopen_note = note ? note : "";
}
bool online_menu_reopen_pending() { return s_reopen; }

void online_menu_frame(CPU* c) {
    if (r32(HOME_FN) != HOME_SIG0 || r32(HOME_FN + 4) != HOME_SIG1) { // not the menus
        s_room = false;
        s_prev_state = -1;
        return;
    }
    for (int i = 0; i < 8; i++) if (r16(HOME_POS + 2 * i) != LAYOUT[i]) w16(HOME_POS + 2 * i, LAYOUT[i]);
    if (!main_loop_flip(c)) { s_prev_state = -1; return; }

    const int state = (int)r32(MNU_STATE);
    const u32 edge = r32(PAD_EDGE);
    // HOME ran and drew this frame (it returns before drawing when X takes it to another screen)
    const bool home = state == 0 && s_prev_state <= 0;
    s_prev_state = state;
    if (!home) {
        s_room = false;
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
    say_where_battles_are_chosen(L);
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
