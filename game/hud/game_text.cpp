// game_text.cpp - a text as the game's routine for one (SYS 80042490) is asked to write it, read for the port to write it
// itself, and the buttons that stand among its words. Everything here only reads the game's memory.
#include "game_text.h"
#include "hud_hd.h"
#include "icon_atlas.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <map>

int hd_language() {
    const u32 CHOSEN = ra(0x8004A9C4u);
    const int shown = hd_text_language(); // online the game runs in English, the player's own is only shown
    const u32 language = shown > 0 ? (u32)shown : mem_read32(CHOSEN);
    return language < 3 ? (int)language : 0;
}

// ---------------------------------------------------------------- the text
// "\n" begins a line; "_" and a letter: the rest of the line in the middle of the screen (C), round x (D) or ending at x (R),
// else a button: a letter names it, a digit what it does (pad: the player's choice of buttons, a mask each; 4 is kept last)
static IconId button_of(u8 k, u32 pad) {
    if (k == 'S') return ICON_START;
    u32 mask = k == 'x' ? PAD_CROSS : k == 't' ? PAD_TRIANGLE : k == 'q' ? PAD_SQUARE : k == 'o' ? PAD_CIRCLE : 0;
    if (k >= '0' && k <= '9' && pad) mask = mem_read16(mem_read32(pad + 24) + 2 * (k == '4' ? 11 : k - '0'));
    return hd_icon_of(mask);
}

IconId hd_icon_of(u32 pad_button) {
    switch (pad_button) {
    case PAD_CROSS: return ICON_CROSS;
    case PAD_TRIANGLE: return ICON_TRIANGLE;
    case PAD_SQUARE: return ICON_SQUARE;
    case PAD_CIRCLE: return ICON_CIRCLE;
    case PAD_L1: return ICON_L1;
    case PAD_R1: return ICON_R1;
    case PAD_L2: return ICON_L2;
    case PAD_R2: return ICON_R2;
    }
    return ICON_NONE;
}

HdTextAsked hd_text_asked(const CPU* c) {
    const u32 sp = c->r[29];
    return {c->r[4], (s16)c->r[5], (s16)c->r[6], c->r[7], (s16)mem_read16(sp + 16), (s16)mem_read16(sp + 20), mem_read32(sp + 28)};
}

void hd_text_read(const HdTextAsked& asked, std::vector<HdTextPart>& texts, std::vector<HdTextButton>& buttons, u32 pad) {
    const u32 glyphs = mem_read32(asked.font), rgb = asked.rgb;
    const int x0 = asked.x, top = asked.top, bottom = asked.bottom;
    auto glyph = [&](u8 ch) { return glyphs + 256 + 8u * mem_read8(glyphs + ch); };
    const u32 a = glyph('A');
    const int row = mem_read8(a + 3), under = (s8)mem_read8(a + 5), next = mem_read8(glyph(' ') + 4);
    HdTextPart t;
    t.h = (float)row;
    const int r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
    if (r > 0x70 && g > 0x70 && b > 0x70) t.colour = 0xFFFFFF;
    else if (std::max({r, g, b}) - std::min({r, g, b}) > 0x20) t.colour = (u32)std::min(r * 2, 255) << 16 | (u32)std::min(g * 2, 255) << 8 | (u32)std::min(b * 2, 255);
    else t.colour = 0x9AA29C;
    u32 s = asked.text;
    float y = (float)asked.y;
    for (int line = 0; line < 40 && mem_read8(s); line++) {
        int n = 0;
        while (n < 400 && mem_read8(s + n) && mem_read8(s + n) != '\n') n++;
        const bool seen = y + under + row > top && y + under < bottom;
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
                    const IconId button = button_of(k, pad);
                    if (button != ICON_NONE && seen) buttons.push_back({button, pen, y, 24});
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

// ---------------------------------------------------------------- the buttons
namespace {

constexpr u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF, CAP = 0xC9CED6; // CAP: the shoulder buttons'
constexpr float LETTERS = 28;                                    // of a key's name

float key_width(const std::string& name) { return std::max(52.f, vec_text_width(name, LETTERS) + 30); }

// The picture of another kind of pad's button (icon_atlas.h), nullptr: the port draws it
const u32* picture_of(int slot) {
    int w, h;
    const u32* atlas = icon_atlas_pixels(w, h);
    if (slot < 0 || !atlas) return nullptr;
    static std::map<int, std::vector<u32>> cells;
    std::vector<u32>& cell = cells[slot];
    if (cell.empty()) {
        cell.resize((size_t)ICON_CELL * ICON_CELL);
        const u32* from = atlas + (size_t)(slot / ICON_COUNT) * ICON_CELL * w + (slot % ICON_COUNT) * ICON_CELL;
        for (int y = 0; y < ICON_CELL; y++)
            for (int x = 0; x < ICON_CELL; x++) {
                const u32 p = from[(size_t)y * w + x];
                cell[(size_t)y * ICON_CELL + x] = (p & 0xFF00FF00u) | (p >> 16 & 255) | (p & 255) << 16;
            }
    }
    return cell.data();
}

float picture_width(IconId icon) { return icon == ICON_START || icon == ICON_SELECT ? 96.f : 64.f; }

} // namespace

void hd_text_button_now(HdTextButton& b) {
    if (g_input_device == DEV_KEYBOARD) {
        if (const char* name = icon_key(b.icon)) b.key = name;
        return;
    }
    b.picture = picture_of(icon_slot(g_input_device, b.icon));
}

float hd_text_button_width(const HdTextButton& b, float u) {
    if (!b.key.empty()) return (key_width(b.key) + 8) * u;
    return (b.picture ? picture_width(b.icon) : 68.f) * u;
}

void hd_text_button(VecPic& p, float u, const HdTextButton& b, float x, float y) {
    const auto plate = [&](float w, float h, float round, u32 colour, float down = 0) { // round (x, y), or that much below
        vec_rect(p, x - w / 2 * u, y + (down - h / 2) * u, w * u, h * u, round * u, colour);
    };
    const auto shape = [&](const char* d, u32 fill, u32 line, float width) { vec_path(p, d, {x, y, u}, fill, line, width); };
    if (!b.key.empty()) {
        const float w = key_width(b.key);
        plate(w + 8, 60, 13, INK);
        plate(w, 52, 9, 0xAEB6C2);
        plate(w, 42, 9, WHITE, -5);
        vec_text(p, b.key, x - vec_text_width(b.key, LETTERS) / 2 * u, y + 5 * u, LETTERS * u, 0, INK, INK);
        return;
    }
    if (b.picture) {
        const float w = picture_width(b.icon);
        vec_image(p, b.picture, ICON_CELL, ICON_CELL, x - w / 2 * u, y - 32 * u, w * u, 64 * u);
        return;
    }
    switch (b.icon) {
    case ICON_L1: case ICON_R1: case ICON_L2: case ICON_R2: {
        static const char* const NAME[] = {"L1", "R1", "L2", "R2"};
        constexpr float SIZE = 32, ROOM = 50;
        plate(68, 44, 14, INK);
        plate(58, 34, 10, CAP);
        const std::string name = NAME[b.icon - ICON_L1];
        const float size = SIZE * std::min(1.f, ROOM / vec_text_width(name, SIZE));
        vec_text(p, name, x - vec_text_width(name, size) / 2 * u, y + 0.355f * size * u, size * u, 0, INK, INK);
        return;
    }
    case ICON_START: case ICON_SELECT:
        plate(68, 34, 17, INK);
        shape(b.icon == ICON_START ? "M-8 -10L12 0L-8 10Z" : "M-14 -7H14V7H-14Z", WHITE, VEC_NONE, 0);
        return;
    default: break;
    }
    vec_circle(p, x, y, 28 * u, 0x2A2C32, INK, 5 * u);
    switch (b.icon) {
    case ICON_TRIANGLE: shape("M0 -15L15 11H-15Z", VEC_NONE, 0x4FD06A, 5); break;
    case ICON_SQUARE: shape("M-12 -12H12V12H-12Z", VEC_NONE, 0xF58ABA, 5); break;
    case ICON_CIRCLE: vec_circle(p, x, y, 13 * u, VEC_NONE, 0xFF5A4A, 5 * u); break;
    default: shape("M-11 -11L11 11M11 -11L-11 11", VEC_NONE, 0x7CB8F6, 6);
    }
}
