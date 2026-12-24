// hd_mark.cpp - trial of the HD look (TB_HD): the marks that float over things in the battle: the button that does something
// there, as a pad's, a key or a mouse with that button lit, and the arrow that says which thing it is.
#include "hud_hd.h"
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
