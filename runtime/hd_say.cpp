// hd_say.cpp - trial of the HD look (TB_HD): the battle's big words and what a buddy says in the bubble over its head.
#include "hud_hd.h"
#include <algorithm>
#include <cmath>

namespace {
const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF;

// a drawing's colours from top to bottom: yellow, orange, red (white is what is painted)
void sunset(VecPic& s, float y0, float y1) {
    static const float at[4] = {0, 0.4f, 0.72f, 1};
    static const int c[4][3] = {{255, 226, 74}, {250, 184, 36}, {240, 118, 28}, {216, 44, 28}};
    for (int j = 0; j < s.h; j++) {
        const float t = std::clamp((j + 0.5f - y0) / std::max(1.f, y1 - y0), 0.f, 1.f);
        const int i = t < at[1] ? 0 : t < at[2] ? 1 : 2;
        const float f = (t - at[i]) / (at[i + 1] - at[i]);
        int q[3];
        for (int b = 0; b < 3; b++) q[b] = (int)std::lround(c[i][b] + (c[i + 1][b] - c[i][b]) * f);
        for (int k = 0; k < s.w; k++) {
            u32& o = s.px[(size_t)j * s.w + k];
            const u32 a = o >> 24;
            if (a) o = a << 24 | (a * q[2] / 255) << 16 | (a * q[1] / 255) << 8 | a * q[0] / 255;
        }
    }
}
} // namespace

void hd_big(VecPic& p, const std::vector<HdLetter>& word, float alpha) {
    const float CAP = 0.71f; // a capital's height in ems
    if (word.empty() || p.w <= 0) return;
    VecPic all, fill;
    all.size(p.w, p.h);
    fill.size(p.w, p.h);
    float y0 = 1e9f, y1 = -1e9f;
    auto place = [&](const HdLetter& l) {
        const float a = l.turn * 0.01745329f;
        return VecAt{l.x - std::sin(a) * l.h / 2, l.y + std::cos(a) * l.h / 2, l.h / CAP, l.turn};
    };
    for (u32 rim : {INK, WHITE})
        for (const HdLetter& l : word) vec_letter(all, l.c, place(l), rim, rim, l.h * (rim == INK ? 0.36f : 0.22f));
    for (const HdLetter& l : word) {
        vec_letter(fill, l.c, place(l), WHITE);
        y0 = std::min(y0, l.y - l.h / 2);
        y1 = std::max(y1, l.y + l.h / 2);
    }
    sunset(fill, y0, y1);
    vec_paste(all, fill, 0, 0);
    if (alpha < 1)
        for (u32& q : all.px) {
            u32 o = 0;
            for (int b = 0; b < 32; b += 8) o |= (u32)std::lround((q >> b & 255) * std::max(alpha, 0.f)) << b;
            q = o;
        }
    vec_paste(p, all, 0, 0);
}

void hd_word(VecPic& p, const std::string& s, float x, float y, float h, float room, float alpha) {
    auto wide = [&](float at) { return vec_text_width(s, at / 0.71f) + (s.size() - 1) * at * 0.1f; };
    if (s.empty() || room <= 0) return;
    h = std::min(h, h * room / (wide(h) + h * 0.36f)); // the rim's room too
    std::vector<HdLetter> v;
    float at = x - wide(h) / 2;
    for (char c : s) {
        const float w = vec_text_width(std::string(1, c), h / 0.71f);
        if (c != ' ') v.push_back({c, at + w / 2, y, h});
        at += w + h * 0.1f;
    }
    hd_big(p, v, alpha);
}

float hd_line(VecPic& p, const std::string& s, float x, float y, float h, float room, int align, u32 colour, float alpha) {
    float size = h / 0.71f, w = vec_text_width(s, size);
    if (w > room && w > 0) size *= room / w, w = room;
    const float left = align < 0 ? x : align > 0 ? x - w : x - w / 2, base = y + size * 0.355f;
    if (alpha >= 1) { vec_text(p, s, left, base, size, size * 0.19f, colour, INK); return w; }
    VecPic q; // a see-through line is painted whole first
    const int top = (int)std::floor(y - size), room_x = (int)std::ceil(size * 0.2f), x0 = (int)std::floor(left) - room_x;
    q.size((int)std::ceil(w) + 2 * room_x + 1, (int)std::ceil(size * 2));
    vec_text(q, s, left - x0, base - top, size, size * 0.19f, colour, INK);
    for (u32& o : q.px) {
        u32 r = 0;
        for (int b = 0; b < 32; b += 8) r |= (u32)std::lround((o >> b & 255) * std::max(alpha, 0.f)) << b;
        o = r;
    }
    vec_paste(p, q, x0, top);
    return w;
}

bool hd_say(VecPic& p, int cell, float x, float y, float size) {
    if (cell < 0 || cell > 15 || cell == 2 || cell == 3 || cell == 6 || cell == 7 || cell == 14) return false; // the bubble's own cells
    const VecAt at{x - size / 2, y - size / 2, size / 100};
    vec_path(p, "M50 122L40 92A44 44 0 1 1 66 90Z", at, WHITE, INK, 6);
    auto ink = [&](const char* d, u32 c, float w = 4.5f) { vec_path(p, d, at, c, INK, w); };
    auto mark = [&](const char* d, float y0, float y1) { // yellow to red in thick ink
        VecPic s;
        s.size(p.w, p.h);
        vec_path(p, d, at, INK, INK, 9);
        vec_path(s, d, at, WHITE);
        sunset(s, at.y + y0 * at.k, at.y + y1 * at.k);
        vec_paste(p, s, 0, 0);
    };
    auto known = [&](const char* name) { hd_picture(p, name, x - 0.29f * size, y - 0.29f * size, 0.58f * size); };
    switch (cell) {
    case 0: known("jeep"); break;                                       // the vehicle order
    case 1: mark("M48 20H68L56 58H41Z M39 63H56L52 79H35Z", 20, 79); break; // !
    case 4: known("shield"); break;
    case 5: mark("M33 37C35 10 76 12 74 36C72 53 57 51 54 63H40C41 45 58 46 59 36C60 27 48 27 47 38Z M38 67H54L51 81H35Z", 18, 81); break; // ?
    case 8: known("shell"); break;
    case 9: ink("M41 22H59V41H78V59H59V78H41V59H22V41H41Z", 0xDC2A20); break;
    case 10: // the sword
        ink("M50 14L58 24V58H42V24Z", 0xF08018);
        vec_path(p, "M50 22V54", at, VEC_NONE, 0xFFC878, 4);
        ink("M30 58H70V67H30Z", 0x3AA82C);
        ink("M45 67H55V84H45Z", 0x7A4A1C);
        break;
    case 11: // the drill
        ink("M14 47L36 40V54Z", 0xB9BFC7);
        ink("M36 34H76V58H36Z", 0x3AA82C);
        ink("M58 58H73V80H58Z", 0x2A6E22);
        break;
    case 12: // a crate from the front
        ink("M24 24H76V76H24Z", 0xDC2A20);
        ink("M37 37H63V63H37Z", 0xF6C81C, 4);
        break;
    case 13: // the hand tool
        ink("M18 32H70V50H18Z", 0x3AA82C);
        ink("M70 28H82V54H70Z", 0x2A6E22);
        ink("M48 50H66L70 80H54Z", 0xF6C81C);
        break;
    default: break; // 15: an empty one
    }
    return true;
}

void hd_time_up(VecPic& p, float x, float y, float h) {
    const VecAt at{x - h / 2, y - h / 2, h / 100};
    const float k = h / 100;
    vec_circle(p, x, y, 47 * k, 0xDC2A20, INK, 5 * k);
    vec_circle(p, x, y, 36 * k, WHITE, 0x96201C, 2 * k);
    vec_circle(p, x, y, 31 * k, 0x26282C);
    vec_path(p, "M50 23V29M77 50H71M50 77V71M23 50H29", at, VEC_NONE, WHITE, 4);
    vec_path(p, "M50 32V50L64 61", at, VEC_NONE, WHITE, 6);
    vec_path(p, "M22 78L78 22", at, VEC_NONE, INK, 15);
    vec_path(p, "M20 80L80 20", at, VEC_NONE, 0xDC2A20, 10);
    vec_path(p, "M20.5 38A32 32 0 0 1 38 14.5", at, VEC_NONE, 0xFF9A76, 3.5f);
}
