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

void hd_bubble(VecPic& p, float x, float y, float size) {
    vec_path(p, "M50 122L40 92A44 44 0 1 1 66 90Z", {x - size / 2, y - size / 2, size / 100}, WHITE, INK, 6);
}

void hd_say(VecPic& p, HdSay what, float x, float y, float size) {
    hd_bubble(p, x, y, size);
    const VecAt at{x - size / 2, y - size / 2, size / 100};
    auto ink = [&](const char* d, u32 c, float w = 5) { vec_path(p, d, at, c, INK, w); };
    switch (what) {
    case HD_SAY_NOTICE: {
        VecPic s;
        s.size(p.w, p.h);
        const char* const MARK = "M48 20H68L56 58H41Z M39 63H56L52 79H35Z";
        vec_path(p, MARK, at, INK, INK, 9);
        vec_path(s, MARK, at, WHITE);
        sunset(s, at.y + 20 * at.k, at.y + 79 * at.k);
        vec_paste(p, s, 0, 0);
        break;
    }
    case HD_SAY_ASK: ink("M28 38C28 10 74 10 74 37C74 54 58 52 58 62H43C43 46 59 47 59 38C59 29 44 29 44 38Z M42 68H59V83H42Z", 0x3AA82C); break;
    case HD_SAY_SLEEP: ink("M20 48H42V56L31 68H42V77H18V69L30 57H20Z", 0x2F6CC4, 4); ink("M46 20H78V31L61 50H78V62H43V51L60 32H46Z", 0x2F6CC4, 4); break;
    case HD_SAY_HURT: ink("M40 20H60V38H78V58H60V76H40V58H22V38H40Z", 0xDC2A20); break;
    case HD_SAY_HAPPY: ink("M50 80L22 50A17 17 0 0 1 50 30A17 17 0 0 1 78 50Z", 0xE23A22); break;
    case HD_SAY_ANGRY: ink("M50 12L58 30L76 22L70 40L88 50L70 58L76 76L58 69L50 86L42 69L24 76L30 58L12 50L30 40L24 22L42 30Z", 0xF07E1A); break;
    default: break;
    }
}
