// game_text.cpp - where the parts of a text go, and the buttons that stand among its words, as the game's routine for one (SYS
// 80042490) put them. Everything here only reads the game's memory: the widths of its letters.
#include "game_text.h"
#include "hud_hd.h"
#include "icon_atlas.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/settings.h"
#include <algorithm>
#include <map>
#include <sstream>

int hd_language() { return g_settings.language >= 0 && g_settings.language < 3 ? g_settings.language : 0; }

// ---------------------------------------------------------------- the text
static IconId button_of(char letter) {
    return hd_icon_of(letter == 'x' ? PAD_CROSS : letter == 't' ? PAD_TRIANGLE : letter == 'q' ? PAD_SQUARE : letter == 'o' ? PAD_CIRCLE : 0);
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

void hd_text_read(const HdTextAsked& asked, std::vector<HdTextPart>& texts, std::vector<HdTextButton>& buttons) {
    constexpr char BUTTON = '_';                     // and a letter that names it
    constexpr int BUTTON_WIDE = 24, FROM_BUTTON_TO_NEXT = 26, BUTTON_COUNTS = 16, SCREEN_WIDE = 640;
    const u32 glyphs = mem_read32(asked.font), rgb = asked.rgb;
    const int top = asked.top, bottom = asked.bottom;
    const auto is_known = [&](char ch) { return (u8)ch >= ' ' && mem_read8(glyphs + (u8)ch); };
    const auto glyph = [&](char ch) { return glyphs + 256 + 8u * mem_read8(glyphs + (u8)ch); };
    const auto width_of = [&](char ch) { return (int)mem_read8(glyph(ch) + 2); };
    const u32 a = glyph('A');
    const int row = mem_read8(a + 3), under = (s8)mem_read8(a + 5), next = mem_read8(glyph(' ') + 4);
    HdTextPart t;
    t.h = (float)row;
    const int r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
    if (r > 0x70 && g > 0x70 && b > 0x70) t.colour = 0xFFFFFF;
    else if (std::max({r, g, b}) - std::min({r, g, b}) > 0x20) t.colour = (u32)std::min(r * 2, 255) << 16 | (u32)std::min(g * 2, 255) << 8 | (u32)std::min(b * 2, 255);
    else t.colour = 0x9AA29C;
    t.align = asked.centred ? 0 : -1;
    const auto width_of_line = [&](const std::string& line) {
        int wide = 0;
        for (size_t i = 0; i < line.size(); i++) {
            if (line[i] == BUTTON) { wide += BUTTON_COUNTS; i++; } else if (is_known(line[i])) wide += width_of(line[i]);
        }
        return wide;
    };
    std::istringstream lines(asked.text);
    float y = (float)asked.y;
    for (std::string line; std::getline(lines, line); y += next) {
        const bool seen = y + under + row > top && y + under < bottom;
        float pen = asked.centred ? (SCREEN_WIDE - width_of_line(line)) / 2.f : (float)asked.x;
        t.y = y + under;
        t.x = pen;
        t.s.clear();
        const auto put = [&] {
            while (!t.s.empty() && t.s.back() == ' ') { t.s.pop_back(); pen -= width_of(' '); }
            t.w = pen - t.x;
            if (!t.s.empty() && seen) texts.push_back(t);
            t.s.clear();
        };
        for (size_t i = 0; i < line.size(); i++) {
            const char ch = line[i];
            if (ch == BUTTON && i + 1 < line.size()) {
                put();
                const IconId button = button_of(line[++i]);
                if (button != ICON_NONE && seen) buttons.push_back({button, pen, y, BUTTON_WIDE});
                pen += FROM_BUTTON_TO_NEXT;
                t.x = pen;
                continue;
            }
            if (!is_known(ch)) continue;
            pen += width_of(ch);
            if (t.s.empty() && ch == ' ') t.x = pen;
            else t.s += ch;
        }
        put();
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
