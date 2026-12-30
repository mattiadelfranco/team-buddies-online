// hd_mark.cpp - the marks that float over things in the battle: the button that does something
// there, as a pad's, a key or a mouse with that button lit, and the arrow that says which thing it is.
#include "hud_hd.h"
#include "shared/team_colours.h"
#include <algorithm>

namespace {
const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF, DARK = 0x26282C;
}

float hd_button_width(const HdButton& b, float h) {
    if (b.kind == HdButton::MOUSE) return h * 0.78f;
    if (b.kind != HdButton::KEY) return h;
    return std::max(h, vec_text_width(b.cap, h * 0.56f) + h * 0.5f);
}

void hd_button(VecPic& p, const HdButton& b, float x, float y, float h) {
    const VecAt at{x - h / 2, y - h / 2, h / 100}; // drawings in a square of 100
    const float k = h / 100;
    auto ink = [&](const char* d, u32 c, float w = 6) { vec_path(p, d, at, c, INK, w); };
    auto line = [&](const char* d, u32 c, float w) { vec_path(p, d, at, VEC_NONE, c, w); };
    switch (b.kind) {
    case HdButton::PLAYSTATION: {
        vec_circle(p, x, y, 45 * k, DARK, INK, 9 * k);
        line("M16 50A34 34 0 0 1 50 16", 0x6A6E78, 4);
        if (b.id == 1) vec_circle(p, x, y, 20 * k, VEC_NONE, 0xFF4A38, 10 * k);
        else if (b.id == 2) line("M31 31H69V69H31Z", 0xF58ABA, 10);
        else if (b.id == 3) line("M50 26L74 67H26Z", 0x4FD06A, 10);
        else line("M32 32L68 68M68 32L32 68", 0x7CB8F6, 11);
        break;
    }
    case HdButton::XBOX: {
        static const struct { const char* t; u32 c, light; } k_x[4] = {{"A", 0x3AA82C, 0xA5E67E}, {"B", 0xDC2A20, 0xFF9A76}, {"X", 0x2F6CC4, 0x8DBCF2}, {"Y", 0xF2B90F, 0xFFF09A}};
        const auto& q = k_x[b.id & 3];
        vec_circle(p, x, y, 45 * k, q.c, INK, 9 * k);
        line("M17 50A33 33 0 0 1 50 17", q.light, 5);
        hd_line(p, q.t, x, y, 44 * k, h);
        break;
    }
    case HdButton::MOUSE: {
        static const char* const LEFT = "M47 8V44H15V36C15 20 28 8 47 8Z";
        static const char* const RIGHT = "M53 8V44H85V36C85 20 72 8 53 8Z";
        const u32 LIT = 0xDC2A20;
        ink("M50 4C74 4 89 18 89 38V62A39 34 0 0 1 11 62V38C11 18 26 4 50 4Z", WHITE, 8);
        vec_path(p, "M22 70A28 22 0 0 0 78 70", at, VEC_NONE, 0xAEB6C2, 5);
        if (b.mouse == 1) vec_path(p, LEFT, at, LIT);
        if (b.mouse == 3) vec_path(p, RIGHT, at, LIT);
        line("M50 7V46M13 46H87", INK, 6);
        const bool wheel = b.mouse == 2 || b.mouse >= 6;
        ink("M42 18A8 8 0 0 1 58 18V34A8 8 0 0 1 42 34Z", wheel ? LIT : 0xAEB6C2, 5);
        if (b.mouse == 4 || b.mouse == 5) ink(b.mouse == 4 ? "M2 58H26V78H2Z" : "M2 50H26V70H2Z", LIT, 5);
        if (b.mouse == 6 || b.mouse == 7) ink("M50 52L64 68H36Z", LIT, 5);
        if (b.mouse == 6 || b.mouse == 8) ink("M50 90L64 74H36Z", LIT, 5);
        break;
    }
    case HdButton::KEY: {
        const float w = hd_button_width(b, h), l = x - w / 2, t = y - h / 2;
        vec_rect(p, l, t, w, h, 20 * k, INK);
        vec_rect(p, l + 8 * k, t + 8 * k, w - 16 * k, h - 16 * k, 13 * k, 0xAEB6C2);
        vec_rect(p, l + 8 * k, t + 8 * k, w - 16 * k, h - 29 * k, 13 * k, WHITE);
        const float size = h * 0.56f;
        vec_text(p, b.cap, x - vec_text_width(b.cap, size) / 2, y - 6 * k + size * 0.355f, size, 0, INK, INK);
        break;
    }
    }
}

void hd_arrow_down(VecPic& p, float x, float y, float h, u32 colour) {
    const VecAt at{x - h / 2, y - h / 2, h / 100};
    vec_path(p, "M34 6H66V40H92L50 94L8 40H34Z", at, colour, INK, 11);
    if (colour == 0xF6C81C) vec_path(p, "M42 15V48H26", at, VEC_NONE, 0xFFF3A8, 5);
}

void hd_prompt(VecPic& p, const HdButton& b, float x, float y, float h) {
    hd_arrow_down(p, x, y + h * 0.29f, h * 0.42f);
    hd_button(p, b, x, y - h * 0.21f, h * 0.56f);
}

// An order's sign, in the top left of a square of 100
static void order_sign(VecPic& p, HdOrder o, const VecAt& at) {
    auto ink = [&](const char* d, u32 c, float w = 6) { vec_path(p, d, at, c, INK, w); };
    if (o == HD_ATTACK) { // a sword, its point down
        ink("M23 26H39V62L31 76L23 62Z", 0xF6C81C);
        vec_path(p, "M31 30V64", at, VEC_NONE, 0xFFF3A8, 4);
        ink("M10 18H52V28H10Z", 0xF08018);
        ink("M24 10A7 7 0 1 1 38 10V18H24Z", 0xF6C81C);
    } else if (o == HD_BUILD) { // a crate
        ink("M8 8H54V58H8Z", 0xDC2A20);
        ink("M20 21H42V45H20Z", 0xF6C81C, 5);
    } else { // a shield
        ink("M31 4L57 12V36C57 52 44 62 31 67C18 62 5 52 5 36V12Z", 0xF4F4F4);
        ink("M26 17H36V29H48V39H36V52H26V39H14V29H26Z", 0x2F6CC4, 4);
    }
}

void hd_order_sign(VecPic& p, HdOrder o, float x, float y, float h) {
    static const struct { float middle, high; } k_signs[3] = {{39.5f, 73}, {33, 50}, {35.5f, 63}}; // where each is in that square
    const float k = h / k_signs[o].high;
    order_sign(p, o, {x - 31 * k, y - k_signs[o].middle * k, k});
}

void hd_order(VecPic& p, HdOrder o, float x, float y, float h) {
    const VecAt at{x - h / 2, y - h / 2, h / 100};
    auto ink = [&](const char* d, u32 c, float w = 6) { vec_path(p, d, at, c, INK, w); };
    static const u32 k_arrow[3][2] = {{0xDC2A20, 0xFF9A76}, {0xF6C81C, 0xFFF3A8}, {0x3AA82C, 0xA5E67E}};
    order_sign(p, o, at);
    // down and to the right
    ink("M46 60L60 46L77 63L87 53V92H48L58 82Z", k_arrow[o][0], 7);
    vec_path(p, "M54 60L60 54L74 68", at, VEC_NONE, k_arrow[o][1], 4);
}

void hd_unit_bar(VecPic& p, float x, float y, float h, float full, int team) {
    const float w = h * 0.32f, l = x - w / 2, t = y - h / 2, b = h * 0.05f;
    full = std::clamp(full, 0.f, 1.f);
    vec_rect(p, l, t, w, h, w / 2, INK);
    vec_rect(p, l + b, t + b, w - 2 * b, h - 2 * b, w / 2 - b, WHITE);
    vec_rect(p, l + 1.8f * b, t + 1.8f * b, w - 3.6f * b, h - 3.6f * b, w / 2 - 1.8f * b, 0x2A2E33);
    const float iw = w - 3.6f * b, ih = (h - 3.6f * b) * full;
    if (ih < 1) return;
    vec_rect(p, l + 1.8f * b, t + h - 1.8f * b - ih, iw, ih, std::min(iw, ih) / 2, team_colours::is_a_teams(team) ? hd_team_colour(team) : 0xDCE1E6); // nobody's: a vehicle that is empty
    if (ih > iw) vec_rect(p, l + 1.8f * b + iw * 0.2f, t + h - 1.8f * b - ih + iw * 0.4f, iw * 0.18f, ih - iw * 0.8f, iw * 0.09f, WHITE, 0.45f);
}

void hd_corners(VecPic& p, float x, float y, float w, float h, float u, u32 colour) {
    const float a = std::min(w, h) * 0.24f / u;
    for (int i = 0; i < 4; i++) {
        const float sx = i & 1 ? 1.f : -1.f, sy = i & 2 ? 1.f : -1.f;
        char d[120];
        snprintf(d, sizeof d, "M%g %gH0V%g", -sx * a, 0.f, -sy * a);
        const VecAt at{x + sx * w / 2, y + sy * h / 2, u};
        vec_path(p, d, at, VEC_NONE, INK, 13);
        vec_path(p, d, at, VEC_NONE, colour, 6);
    }
}
