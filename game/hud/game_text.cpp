// game_text.cpp - where the parts of a text go, and the buttons that stand among its words. The letters are the port's own.
#include "game_text.h"
#include "hud_hd.h"
#include "icon_atlas.h"
#include "game/platform/platform_common.h"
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

// How a text stands, in the game's pixels, of which the screen has 640 by 256 whatever its shape
namespace {

constexpr float SCREEN_WIDE = 640, SCREEN_HIGH = 256;
constexpr float CAPITAL = 10, MIDDLE = 6, FROM_LINE_TO_NEXT = 12;   // of a line: how high a capital is, and how far below its top its middle is

// As wide as they are drawn (hd_line)
float width_of(const std::string& letters) {
    constexpr float PICTURE_WIDE = 1440, PICTURE_HIGH = 1080, CAPITAL_OF_SIZE = 0.71f;
    return vec_text_width(letters, CAPITAL * PICTURE_HIGH / SCREEN_HIGH / CAPITAL_OF_SIZE) * SCREEN_WIDE / PICTURE_WIDE;
}

// The game's colours: 0x80 is a letter's own
u32 colour_of(u32 rgb) {
    constexpr int WHITE_FROM = 0x70, COLOURED_FROM = 0x20;
    constexpr u32 WHITE = 0xFFFFFF, GREY = 0x9AA29C;
    const int r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255;
    if (std::min({r, g, b}) > WHITE_FROM) return WHITE;
    if (std::max({r, g, b}) - std::min({r, g, b}) <= COLOURED_FROM) return GREY;
    return (u32)std::min(r * 2, 255) << 16 | (u32)std::min(g * 2, 255) << 8 | (u32)std::min(b * 2, 255);
}

struct Line {
    std::vector<HdTextPart> texts;
    std::vector<HdTextButton> buttons;
    float wide = 0;
};

// Its parts from the left, the first at 0
Line line_of(const std::string& written) {
    constexpr char BUTTON = '_';                     // and a letter that names it
    constexpr float BUTTON_WIDE = 24, FROM_BUTTON_TO_NEXT = 26;
    Line line;
    std::string letters;
    const auto put = [&] {
        const size_t first = letters.find_first_not_of(' '), last = letters.find_last_not_of(' ');
        if (first != std::string::npos) {
            const std::string seen = letters.substr(first, last + 1 - first);
            line.texts.push_back({seen, line.wide + width_of(letters.substr(0, first)), 0, width_of(seen), CAPITAL});
        }
        line.wide += width_of(letters);
        letters.clear();
    };
    for (size_t i = 0; i < written.size(); i++) {
        if (written[i] != BUTTON || i + 1 == written.size()) {
            letters += written[i];
            continue;
        }
        put();
        const IconId button = button_of(written[++i]);
        if (button != ICON_NONE) line.buttons.push_back({button, line.wide, 0, BUTTON_WIDE, {}});
        line.wide += FROM_BUTTON_TO_NEXT;
    }
    put();
    return line;
}

} // namespace

void hd_text_read(const HdTextAsked& asked, std::vector<HdTextPart>& texts, std::vector<HdTextButton>& buttons) {
    std::istringstream lines(asked.text);
    float middle = (float)asked.y + MIDDLE;
    for (std::string written; std::getline(lines, written); middle += FROM_LINE_TO_NEXT) {
        if (middle + CAPITAL / 2 <= (float)asked.top || middle - CAPITAL / 2 >= (float)asked.bottom) continue;
        Line line = line_of(written);
        const float begins = asked.centred ? (SCREEN_WIDE - line.wide) / 2 : (float)asked.x;
        for (HdTextPart& part : line.texts) {
            part.x += begins;
            part.y = middle;
            part.colour = colour_of(asked.rgb);
            part.align = asked.centred ? 0 : -1;
            texts.push_back(std::move(part));
        }
        for (HdTextButton& button : line.buttons) {
            button.x += begins;
            button.y = middle;
            buttons.push_back(std::move(button));
        }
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
