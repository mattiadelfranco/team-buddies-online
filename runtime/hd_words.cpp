// hd_words.cpp - trial of the HD look (TB_HD): what a battle writes over the picture - READY, GO, YOU WIN and YOU LOSE, the
// rows of kills, points and awards, PRESS X TO CONTINUE - in the port's letters.
//
// The game's routines (European build) are hooked (recomp/region_pal.inc): ENG 800A5EA4 draws a view's big word, one picture a
// word (view +312: 2 READY, 3 GO, 4 won, 5 lost, 7 a draw), and its rows; ENG 800A2EF0 PRESS X; both write with SYS 80042490
// and ENG 80094480 (numbers). What they are asked for is kept with the span of RAM their packets went to; the packets are left
// out of the list that holds them, and the same words are drawn over its picture. Everything here only reads the game's memory.
#include "hd_front.h"
#include "hud_hd.h"
#include "platform_common.h"
#include "rec.h"
#include "region.h"
#include <algorithm>
#include <cmath>

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // hud_source.cpp's
const u32 SCREEN_W = ra(0x80046B2Cu), SCREEN_H = ra(0x80046B2Eu);
const float SX = 1440 / 640.f, SY = 1080 / 256.f; // units (1080: the picture's height) a pixel of the game's

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Word {
    int big = 0;              // the state of view +312, 0: a plain line
    std::string s;
    std::vector<HdMenuText> parts; // a line with buttons: its texts and them, from the left
    std::vector<HdMenuPic> pics;
    float x = 0, y = 0, h = 0;     // the game's pixels in its view: where it starts, its middle or its end; its middle; a capital's height
    int align = 0;
    u32 colour = 0xFFFFFF;
    float alpha = 1;
    float at[4] = {0, 0, 1, 1};    // the view's part of the picture
};
struct Made { u32 lo, hi; std::vector<Word> words; int age = 0; };
std::vector<Made> s_made;           // written, their list not sent yet
std::vector<Word> s_next, s_shown;
struct Writer { int at; u32 view, sp; };
std::vector<Writer> s_writers;      // the routines open now, one inside the other (their stacks go down)
u32 s_view, s_drawn;                // the view the text goes to; the one being drawn (s16 x, y, w, h on the screen); 0: the whole screen
Made s_text, s_number;              // being written: lo 0, none

void keep(Made& m, u32 hi) {
    m.hi = hi;
    if (m.lo && m.hi > m.lo && s_made.size() < 256) s_made.push_back(std::move(m));
    m = Made{};
}

void place(Word& w, u32 view) {
    if (!view) return;
    const float sw = (float)std::max<int>(1, mem_read16(SCREEN_W)), sh = (float)std::max<int>(1, mem_read16(SCREEN_H));
    for (u32 i = 0; i < 4; i++) w.at[i] = (float)(s16)mem_read16(view + 2 * i) / (i & 1 ? sh : sw);
    if (w.at[2] <= 0 || w.at[3] <= 0) w.at[0] = w.at[1] = 0, w.at[2] = w.at[3] = 1;
}

// the drawing's stack is in the scratchpad, called from routines whose own is in the RAM: that is further up
u32 stack(u32 sp) { return sp >> 12 == 0x1F800 ? sp & 0xFFF : 0x1000 + (sp & RAM_MASK); }
bool writing(CPU* c) {
    while (!s_writers.empty() && s_writers.back().sp <= stack(c->r[29])) s_writers.pop_back(); // it has returned
    if (!hud_hd_on() || s_writers.empty()) return false;
    s_view = s_writers.back().view;
    return true;
}
float fade(u32 rgb) { return std::min(1.f, (float)std::max({rgb & 255, rgb >> 8 & 255, rgb >> 16 & 255}) / 0x7F); }

} // namespace

void hd_word_view(u32 view) { s_drawn = view; }

void hd_word_place(int at, u32 sp) {
    sp = stack(sp);
    while (!s_writers.empty() && (at == HD_AT_NONE || s_writers.back().sp <= sp)) s_writers.pop_back();
    if (at != HD_AT_NONE) s_writers.push_back({at, at == HD_AT_VIEW ? s_drawn : 0, sp});
    s_text = s_number = Made{};
}

void hd_word_text(CPU* c) {
    s_text = Made{};
    if (!writing(c)) return;
    s_text.lo = prim_pos();
    std::vector<HdMenuText> texts;
    std::vector<HdMenuPic> pics;
    hd_text_read(c, texts, pics, 0xFFFFFF, nullptr);
    for (HdMenuText& t : texts) { // online: the player's own language
        std::string k;
        for (char q : t.s) if (q != ' ') k += q;
        if (const std::string* own = hd_text_translate(k)) t.s = *own;
    }
    const float alpha = fade(mem_read32(c->r[29] + 28));
    std::vector<float> rows;
    for (const HdMenuText& t : texts) if (std::find(rows.begin(), rows.end(), t.y) == rows.end()) rows.push_back(t.y);
    for (float y : rows) {
        Word w;
        float x0 = 1e9f, x1 = -1e9f;
        for (const HdMenuText& t : texts)
            if (t.y == y) { w.parts.push_back(t); w.align = t.align; x0 = std::min(x0, t.x); x1 = std::max(x1, t.x + t.w); w.h = t.h; }
        for (const HdMenuPic& q : pics)
            if (std::fabs(q.y - y) < 4) { w.pics.push_back(q); x0 = std::min(x0, q.x); x1 = std::max(x1, q.x + q.w); }
        if (w.pics.empty() && w.parts.size() == 1) { w.s = w.parts[0].s; w.parts.clear(); }
        w.x = w.align < 0 ? x0 : w.align > 0 ? x1 : (x0 + x1) / 2;
        w.y = y + w.h / 2;
        w.h *= 0.84f; // without their outline
        w.alpha = alpha;
        place(w, s_view);
        s_text.words.push_back(std::move(w));
    }
}

void hd_word_text_end(u32 pos) { keep(s_text, pos); }

// a number: a0 it, its place, on the stack the colour (the team's, or white: 0x80 is a texel's own)
void hd_word_number(CPU* c) {
    s_number = Made{};
    if (!writing(c)) return;
    Word w;
    w.s = std::to_string((s32)c->r[4]);
    const bool small = mem_read16(ra(0x8004B394u)) > 2; // the game's own two sizes
    const float wide = small ? 8.f : 14.f, high = small ? 10.f : 18.f;
    w.x = (float)(s16)c->r[5] + wide * (float)w.s.size() / 2;
    w.y = (float)(s16)c->r[6] + (small ? 5 : 6); // level with the words of its row
    w.h = high * 0.8f;
    const u32 rgb = mem_read32(c->r[29] + 16);
    auto twice = [&](int b) { return std::min(255u, (rgb >> b & 255) * 2); };
    w.colour = twice(0) << 16 | twice(8) << 8 | twice(16);
    place(w, s_view);
    s_number.lo = prim_pos();
    s_number.words.push_back(std::move(w));
}

void hd_word_number_end() { keep(s_number, prim_pos()); }

void hd_word_big(u32 view, u32 packet, u32 height) {
    if (!hud_hd_on()) return;
    Word w;
    w.big = mem_read8(view + 312);
    static const char* const WORDS[8][3] = {{}, {}, {"READY...", "PRONTI...", "LISTO..."}, {"GO!!", "VIA!!", "\241YA!"}, {"YOU WIN", "HAI VINTO", "HAS GANADO"},
                                            {"YOU LOSE", "HAI PERSO", "HAS PERDIDO"}, {}, {"DRAW", "DRAW", "DRAW"}};
    if (w.big > 7 || !WORDS[w.big][0]) return; // the clock crossed out stays the game's
    w.s = WORDS[w.big][hd_language()];
    place(w, s_drawn);
    w.x = w.at[2] * (float)mem_read16(SCREEN_W) / 2;
    w.y = (float)(s16)mem_read16(packet + 10) + (float)(height & 0xFF) / 2;
    w.h = 22;
    Made m{packet & RAM_MASK, 0, {}, 0};
    m.words.push_back(std::move(w));
    keep(m, (packet & RAM_MASK) + 40);
}

// ---------------------------------------------------------------- the lists (hud_source.cpp)
bool hd_words_packet(u32 addr) {
    for (Made& m : s_made)
        if (addr >= m.lo && addr < m.hi) {
            if (!g_gpu_skip_draw && m.age < 100) {
                m.age = 100;
                for (const Word& w : m.words) if (s_next.size() < HD_WORDS) s_next.push_back(w);
            }
            return true;
        }
    return false;
}

void hd_words_list_end() {
    s_made.erase(std::remove_if(s_made.begin(), s_made.end(), [](Made& m) { return ++m.age > 3; }), s_made.end());
}

void hd_words_frame() {
    s_shown.swap(s_next);
    s_next.clear();
}

// ---------------------------------------------------------------- over the picture
namespace {

struct Slot { FpsOverlay o; VecPic p; std::vector<u32> px; std::string key; float dx = 0, dy = 0, alpha = 1; bool used = false; }; // px: faded
Slot s_slot[HD_WORDS];

// drawn round (0, 0) in a picture of its own: where that picture's corner goes from there
void paint(Slot& t, const Word& w, float u, float h, float room) {
    const float m = std::ceil(h * 0.45f) + 2; // room for the outline
    if (w.big) {
        const float wide = std::min(room, vec_text_width(w.s, h / 0.71f) * 1.3f + h);
        t.p.size((int)std::ceil(wide + 2 * m), (int)std::ceil(h * 1.6f + 2 * m));
        t.dx = -t.p.w / 2.f;
        t.dy = -t.p.h / 2.f;
        hd_word(t.p, w.s, -t.dx, -t.dy, h, room);
        return;
    }
    if (w.parts.empty()) {
        const float wide = std::min(room, vec_text_width(w.s, h / 0.71f));
        t.p.size((int)std::ceil(wide + 2 * m), (int)std::ceil(h * 1.5f + 2 * m)); // accents, commas
        t.dx = -m - (w.align < 0 ? 0 : w.align > 0 ? wide : wide / 2);
        t.dy = -t.p.h / 2.f;
        hd_line(t.p, w.s, m, -t.dy, h, wide + 1, -1, w.colour);
        return;
    }
    // texts and buttons, one after the other as the game has them
    struct Part { float x; const HdMenuText* t; const HdMenuPic* q; float w; };
    std::vector<Part> v;
    std::vector<HdMenuPic> pics = w.pics;
    float total = 0, gap = 12 * u;
    for (const HdMenuText& q : w.parts) v.push_back({q.x, &q, nullptr, vec_text_width(q.s, h / 0.71f)});
    for (HdMenuPic& q : pics) { hd_front_button(q); q.h = 0; v.push_back({q.x, nullptr, &q, hd_button(t.p, u, q, 0, 0)}); q.h = 1; }
    std::sort(v.begin(), v.end(), [](const Part& a, const Part& b) { return a.x < b.x; });
    for (const Part& q : v) total += q.w;
    total += gap * (float)(v.size() - 1);
    const float high = std::max(h * 1.5f, 70 * u);
    t.p.size((int)std::ceil(total + 2 * m), (int)std::ceil(high + 2 * m));
    t.dx = -m - (w.align < 0 ? 0 : w.align > 0 ? total : total / 2);
    t.dy = -t.p.h / 2.f;
    float at = m;
    for (const Part& q : v) {
        if (q.t) hd_line(t.p, q.t->s, at, -t.dy, h, q.w + 1, -1, w.colour);
        else hd_button(t.p, u, *q.q, at + q.w / 2, -t.dy);
        at += q.w + gap;
    }
}

} // namespace

void hd_words_overlays(int px0, int py0, double vw, double vh, const FpsOverlay** out) {
    for (Slot& t : s_slot) t.used = false;
    const float u = (float)vh / 1080;
    for (const Word& w : s_shown) {
        const float X = px0 + w.at[0] * (float)vw, W = w.at[2] * (float)vw, edge = 20 * u;
        // the game's place round the middle of its view, however wide that is
        const float x = X + W / 2 + (w.x - w.at[2] * 320) * SX * u, y = py0 + w.at[1] * (float)vh + w.y * SY * u, h = w.h * SY * u;
        const float room = (w.align < 0 ? X + W - x : w.align > 0 ? x - X : 2 * std::min(x - X, X + W - x)) - edge;
        std::string key;
        auto put = [&](const auto& v) { key.append((const char*)&v, sizeof v); };
        put(w.big); put(h); put(w.align); put(w.colour); put((int)room);
        key += w.s;
        for (const HdMenuText& q : w.parts) { key += q.s; put(q.x); }
        for (const HdMenuPic& q : w.pics) { put(q.n); put(q.x); put(g_input_device); }
        Slot* t = nullptr;
        for (Slot& q : s_slot) if (!q.used && q.key == key) { t = &q; break; }
        if (!t) {
            for (Slot& q : s_slot) if (!q.used && (!t || (q.key.empty() && !t->key.empty()))) t = &q;
            if (!t || room <= 0) continue;
            const Slot* same = nullptr; // another view's
            for (const Slot& q : s_slot) if (&q != t && q.key == key) same = &q;
            t->key = key;
            if (same) { t->p = same->p; t->dx = same->dx; t->dy = same->dy; }
            else paint(*t, w, u, h, room);
            t->alpha = 1;
            t->o.version++;
        }
        t->used = true;
        if (t->alpha != w.alpha) { // premultiplied: all four parts
            t->alpha = w.alpha;
            t->px = t->p.px;
            const u32 a = (u32)(w.alpha * 256);
            for (u32& q : t->px) q = ((q & 0xFF00FF) * a >> 8 & 0xFF00FF) | ((q >> 8 & 0xFF00FF) * a & 0xFF00FF00);
            t->o.version++;
        }
        t->o.rgba = t->alpha == 1 ? t->p.px.data() : t->px.data();
        t->o.w = t->p.w;
        t->o.h = t->p.h;
        t->o.x = (int)std::lround(x + t->dx);
        t->o.y = (int)std::lround(y + t->dy);
        if (t->p.w > 0 && t->p.h > 0) out[t - s_slot] = &t->o;
    }
}
