// team_name.cpp - the name on TEAM EDIT, typed on the keyboard.
//
// The game writes it with the pad alone (MNU 800CE350): left and right change the last letter, Cross repeats it. While the
// name is the row in use the keyboard types instead: letters, digits, the space and Backspace go to the game's own buffer,
// at the start of the screen's frame (MNU 800C6B7C). The arrows, Enter (START) and Escape (Triangle) go on as the pad's
// buttons whatever the player has put on them, and no other key does anything: many of them are letters. The controllers
// and the mouse are left alone.
#include "shared/keys.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "menu_routines.h"
#include <string>

namespace {

const u32 NAME = ra(0x800CFA24u), ROW = ra(0x800CFA1Au); // the letters, 0 at the end; s16, 0 the team, 1 the name
const u32 PRESSED = ra(0x8004CE38u);                     // pad 1's buttons just pressed, in the high half
const u32 PRESSED_START = 0x00080000u;
const u32 LETTERS = 8;                                   // the game's own limit
const int GAP = 10;                                      // vblanks without the screen's frame: it has gone
const int REPEAT_FIRST = 25, REPEAT_NEXT = 3;            // Backspace held, in vblanks

int s_open;                // the name can be typed, for this many more vblanks
bool s_was[KEY_COUNT];     // held at the last look
bool s_mine[KEY_COUNT];    // pressed while typing: no button of the pad's until it is released
int s_held;                // Backspace, for how long
std::string s_typed;       // for the screen's next frame; '\b' takes a letter away

char letter_of(int k) {
    const unsigned c = key_info(k).sdl;
    if (c >= 'a' && c <= 'z') return (char)(c - 32);
    if ((c >= '0' && c <= '9') || c == ' ' || c == '\b') return (char)c;
    const std::string n = key_info(k).name;
    return n.size() == 5 && n.compare(0, 4, "Num ") == 0 && n[4] >= '0' && n[4] <= '9' ? n[4] : 0;
}

u16 button_of(int k) {
    static const struct { const char* key; u16 b; } t[] = {{"Up", PAD_UP}, {"Down", PAD_DOWN}, {"Left", PAD_LEFT},
        {"Right", PAD_RIGHT}, {"Enter", PAD_START}, {"Escape", PAD_TRIANGLE}};
    for (const auto& e : t) if (k == key_by_name(e.key)) return e.b;
    return 0;
}

bool held(const char* a, const char* b) { return plat_key(key_by_name(a)) || plat_key(key_by_name(b)); }

} // namespace

bool team_name_key(int k) { return k >= 0 && k < KEY_COUNT && s_mine[k]; }

u16 team_name_poll(bool focus, bool& used) {
    static bool busy; // typing, or a key of then still held
    used = false;
    if (s_open > 0) s_open--;
    if (!s_open && !busy) return 0;
    const bool start = !busy, chord = held("Left Ctrl", "Right Ctrl") || held("Left Alt", "Right Alt");
    busy = s_open > 0;
    u16 buttons = 0;
    for (int k = 0; k < KEY_COUNT; k++) {
        if (key_mouse(k)) continue;
        const bool down = focus && plat_key(k), press = down && !s_was[k] && !start; // what was held on the way here types nothing
        s_was[k] = down;
        if (!down) { s_mine[k] = false; continue; }
        const char c = letter_of(k);
        if (press && s_open) {
            s_mine[k] = used = true;
            if (c && !chord) s_typed += c;
            if (c == '\b') s_held = 0;
        }
        if (!s_mine[k]) continue;
        busy = true;
        if (!s_open) continue;
        buttons |= button_of(k);
        if (c == '\b' && ++s_held >= REPEAT_FIRST && (s_held - REPEAT_FIRST) % REPEAT_NEXT == 0) s_typed += c;
    }
    return buttons;
}

void team_name_frame(CPU* c) {
    if (c->r[4]) return; // the screen is being set up
    const std::string typed = std::move(s_typed);
    s_typed.clear();
    if (mem_read16(ROW) == 1) {
        s_open = GAP;
        u32 n = 0;
        while (n < LETTERS && mem_read8(NAME + n)) n++;
        for (const char ch : typed) {
            if (ch == '\b') { if (n) mem_write8(NAME + --n, 0); }
            else if (n < LETTERS) { mem_write8(NAME + n++, (u8)ch); mem_write8(NAME + n, 0); }
        }
    } else s_open = 0;
    // a name can be empty now: the game, which cuts the spaces off its end, would look for a letter before its first
    for (u32 i = 0; i < LETTERS && mem_read8(NAME + i); i++) if (mem_read8(NAME + i) != ' ') return;
    mem_write32(PRESSED, mem_read32(PRESSED) & ~PRESSED_START);
}
