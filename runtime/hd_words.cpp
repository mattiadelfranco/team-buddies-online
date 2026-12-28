// hd_words.cpp - what a battle writes over the picture - READY, GO, YOU WIN and YOU LOSE, the
// rows of kills, points and awards, PRESS X TO CONTINUE - in the port's letters.
//
// The game's routines (European build) are hooked (recomp/region_pal.inc): ENG 800A5EA4 draws a view's big word, one picture a
// word (view +312: 2 READY, 3 GO, 4 won, 5 lost, 6 time is up, 7 a draw), and its rows; ENG 800A2EF0 PRESS X; both write with SYS 80042490
// and ENG 80094480 (numbers). What they are asked for is kept with the span of RAM their packets went to; the packets are left
// out of the list that holds them, and the same words are drawn over its picture. Everything here only reads the game's memory.
#include "hd_front.h"
#include "hud_hd.h"
#include "hud_results.h"
#include "platform_common.h"
#include "rec.h"
#include "region.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

extern u64 g_dbg_frames; // sched.cpp: vblanks

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // hud_source.cpp's
const u32 SCREEN_W = ra(0x80046B2Cu), SCREEN_H = ra(0x80046B2Eu);
const float SX = 1440 / 640.f, SY = 1080 / 256.f; // units (1080: the picture's height) a pixel of the game's

u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

const u32 LINE_FONT = ra(0x800C0450u);                // -> the letters its lines are written in

const int TUTORIAL_WIDE = 616;                        // the tutorial's box: its rows are only 12 pixels apart
const float TUTORIAL_SIZE = 0.74f, BUTTON_ROOM = 11; // of its letters, for air between those rows; from a button's middle to the box's foot
const float PROMPT_FOOT = 228; // online, the middle of the results' button line

struct Word {
    int big = 0;              // the state of view +312, 0: a plain line
    bool box = false;         // a night plate, h high
    float wide = 0;           // the plate
    bool world = false;       // over a thing of the world: x goes with the picture's width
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
int s_at;                           // HD_AT_*: who writes now
u32 s_view;                         // the view being drawn (s16 x, y, w, h on the screen), 0: the whole screen
bool s_world;                       // a number over a thing of the world
int s_lines;                        // calls left of a text drawn in three (chosen in a menu) or in one
bool s_chosen;
Made s_text, s_number, s_box, s_table; // being written: lo 0, none
bool s_in_table;                    // the game writes the results, the port has read them already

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

bool writing() { return s_at != HD_AT_NONE && !hud_src_open() && !s_in_table; }
float fade(u32 rgb) { return std::min(1.f, (float)std::max({rgb & 255, rgb >> 8 & 255, rgb >> 16 & 255}) / 0x7F); }

// the lines of one of the game's texts
void add_text(std::vector<Word>& to, const HdTextAsked& asked, u32 pad, bool chosen) {
    std::vector<HdMenuText> texts;
    std::vector<HdMenuPic> pics;
    hd_text_read(asked, texts, pics, 0xFFFFFF, nullptr, pad);
    for (HdMenuText& t : texts) { // online: the player's own language
        std::string k;
        for (char q : t.s) if (q != ' ') k += q;
        if (const std::string* own = hd_text_translate(k)) t.s = *own;
    }
    const float alpha = fade(asked.rgb);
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
        if (chosen) w.colour = 0xFFD84A;
        // online each machine shows one view whole, and the results' PRESS X TO CONTINUE, on the split line, would lie on that
        // view's words: at the foot of the picture
        if (!w.pics.empty() && s_at == HD_AT_SCREEN && online_split_whole() && std::fabs(y - (float)(mem_read16(SCREEN_H) / 2 - 6)) < 1) w.y = PROMPT_FOOT;
        place(w, s_view);
        to.push_back(std::move(w));
    }
}

// a number of the game's: where it starts, its colour (the team's, or white: 0x80 is a texel's own)
Word number_word(int value, int x, int y, u32 rgb) {
    Word w;
    w.s = std::to_string(value);
    const bool small = mem_read16(ra(0x8004B394u)) > 2; // the game's own two sizes
    const float wide = small ? 8.f : 14.f, high = small ? 10.f : 18.f;
    w.x = (float)x + wide * (float)w.s.size() / 2;
    w.y = (float)y + (small ? 5 : 6); // level with the words of its row
    w.h = high * 0.8f;
    auto twice = [&](int b) { return std::min(255u, (rgb >> b & 255) * 2); };
    w.colour = twice(0) << 16 | twice(8) << 8 | twice(16);
    w.world = s_world;
    place(w, s_view);
    return w;
}

} // namespace

void hd_word_place(int at, u32 view) {
    s_at = at;
    s_view = at == HD_AT_VIEW ? view : 0;
    s_world = false;
    s_lines = 0;
    s_text = s_number = s_box = s_table = Made{};
    s_in_table = false;
}
void hd_word_view_end(CPU*) { hd_word_place(s_at == HD_AT_NONE ? HD_AT_NONE : HD_AT_SCREEN, 0); }
void hd_word_screen_end(CPU*) { hd_word_place(HD_AT_NONE, 0); }

void hd_word_world(bool on) { s_world = on; }
void hd_word_world_end(CPU*) { s_world = false; }

// SYS 800422A4: a line of a menu; the chosen one is drawn a pixel up, a pixel down and in its place, on the stack whether it is
void hd_word_line(CPU* c) {
    s_chosen = mem_read32(c->r[29] + 24) != 0;
    s_lines = s_chosen ? 3 : 1;
}

// a dark box of the tutorial or the pause menu, its frame included: the packets from here to hd_word_box_end
void hd_word_box(int x, int y, int wide, int h) {
    s_box = Made{};
    if (!writing()) return;
    Word w;
    w.box = true;
    w.x = (float)x + (float)wide / 2;
    w.wide = (float)wide;
    w.y = (float)y + (float)h / 2;
    w.h = (float)h;
    s_box.lo = prim_pos();
    s_box.words.push_back(std::move(w));
}
void hd_word_box_end(CPU*) { keep(s_box, prim_pos()); }

void hd_word_text(CPU* c, u32 pad) { // pad: the player's choice of buttons
    s_text = Made{};
    if (!writing()) return;
    s_text.lo = prim_pos();
    const bool chosen = s_lines > 0 && s_chosen;
    if (s_lines > 0 && --s_lines > 0) return; // left out, drawn with the last
    add_text(s_text.words, hd_text_asked(c), pad, chosen);
}

void hd_word_text_end(u32 pos) { keep(s_text, pos); }

// a number: a0 it, its place, on the stack the colour
void hd_word_number(CPU* c) {
    s_number = Made{};
    if (!writing()) return;
    s_number.lo = prim_pos();
    s_number.words.push_back(number_word((s32)c->r[4], (s16)c->r[5], (s16)c->r[6], mem_read32(c->r[29] + 16)));
}

void hd_word_number_end() { keep(s_number, prim_pos()); }

// The table of the results, from here to hd_word_table_end: what the game writes is left out, what the port shows is read
// from the records
void hd_word_table(u32 a_view) {
    s_table = Made{};
    if (!writing() || !s_view) return;
    const ResultsTable table = results_table_of(a_view, s_view);
    s_table.lo = prim_pos();
    const u32 grey = table.brightness * 0x010101;
    for (const ResultsText& t : table.texts) add_text(s_table.words, {mem_read32(LINE_FONT), t.x, t.y, t.text, 0, table.high, grey}, 0, false);
    for (const ResultsNumber& n : table.numbers) s_table.words.push_back(number_word(n.value, n.x, n.y, n.colour));
    s_in_table = true;
}
void hd_word_table_end() {
    s_in_table = false;
    keep(s_table, prim_pos());
}

void hd_word_big(u32 state, u32 packet, u32 height) {
    Word w;
    w.big = (int)(state & 0xFF);
    static const char* const WORDS[8][3] = {{}, {}, {"READY...", "PRONTI...", "LISTO..."}, {"GO!!", "VIA!!", "\241YA!"}, {"YOU WIN", "HAI VINTO", "HAS GANADO"},
                                            {"YOU LOSE", "HAI PERSO", "HAS PERDIDO"}, {}, {"DRAW", "DRAW", "DRAW"}};
    const bool clock = w.big == 6; // time is up: a crossed clock, no word
    if (w.big > 7 || (!WORDS[w.big][0] && !clock)) return;
    if (!clock) w.s = WORDS[w.big][hd_language()];
    place(w, s_view);
    w.x = w.at[2] * (float)mem_read16(SCREEN_W) / 2;
    w.y = (float)(s16)mem_read16(packet + 10) + (float)(height & 0xFF) / 2;
    w.h = clock ? (float)(height & 0xFF) : 22.f;
    Made m{packet & RAM_MASK, 0, {}, 0};
    m.words.push_back(std::move(w));
    keep(m, (packet & RAM_MASK) + 40);
}

// ---------------------------------------------------------------- the lists (hud_source.cpp)
bool hd_words_packet(u32 addr) {
    for (Made& m : s_made)
        if (addr >= m.lo && addr < m.hi) {
            // sent, another player's too (online): kept, it would take the packets the next frame writes in its place
            if (!g_gpu_skip_draw && m.age < 100)
                for (const Word& w : m.words) if (s_next.size() < HD_WORDS) s_next.push_back(w);
            m.age = 100;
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
    for (const Word& b : s_shown) {
        if (!b.box || b.wide != TUTORIAL_WIDE) continue;
        for (Word& w : s_shown) {
            if (w.box || w.big || w.world || std::fabs(w.y - b.y) > b.h / 2) continue;
            w.h *= TUTORIAL_SIZE;
            if (!w.pics.empty()) w.y = std::min(w.y, b.y + b.h / 2 - BUTTON_ROOM);
        }
    }
}

// ---------------------------------------------------------------- over the picture
namespace {

struct Drawn { VecPic p; float dx = 0, dy = 0; std::atomic<bool> ready{false}; }; // dx, dy: where the picture's corner goes from the word's place
struct Slot { FpsOverlay o; std::shared_ptr<Drawn> d; std::vector<u32> px; std::string key, place; float alpha = 1; bool used = false; u64 shown = 0; }; // px: faded; place: of the word in the picture; shown: the vblank it was last in one
const int BOXES = 2;
Slot s_slot[HD_WORDS];

// drawn round (0, 0) in a picture of its own: where that picture's corner goes from there
void paint(Drawn& t, const Word& w, float u, float h, float room) {
    if (w.box) {
        t.p.size((int)std::ceil(w.wide * SX * u), (int)std::ceil(h));
        t.dx = -t.p.w / 2.f;
        t.dy = -t.p.h / 2.f;
        hd_plate(t.p, 0, 0, (float)t.p.w, (float)t.p.h, 22 * u, u, PLATE_NIGHT, 0.86f);
        return;
    }
    const float m = std::ceil(h * 0.45f) + 2; // room for the outline
    if (w.big == 6) {
        h = std::min(h, room);
        t.p.size((int)std::ceil(h) + 4, (int)std::ceil(h) + 4);
        t.dx = t.dy = -t.p.w / 2.f;
        hd_time_up(t.p, t.p.w / 2.f, t.p.h / 2.f, h);
        return;
    }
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
    std::vector<HdMenuPic> pics = w.pics; // hd_front_button()'s
    float total = 0, gap = 12 * u;
    for (const HdMenuText& q : w.parts) v.push_back({q.x, &q, nullptr, vec_text_width(q.s, h / 0.71f)});
    for (HdMenuPic& q : pics) { q.h = 0; v.push_back({q.x, nullptr, &q, hd_button(t.p, u, q, 0, 0)}); q.h = 1; }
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

// A large word takes up to 14 ms: a thread of its own paints them (the menus' does the same, hd_front.cpp)
struct Painter {
    struct Job { std::shared_ptr<Drawn> d; Word w; float u, h, room; };
    std::mutex mx;
    std::condition_variable cv;
    std::deque<Job> jobs;
    Painter() { std::thread([this] { run(); }).detach(); }
    void ask(Job j) {
        { std::lock_guard<std::mutex> g(mx); jobs.push_back(std::move(j)); }
        cv.notify_one();
    }
    void run() {
        std::unique_lock<std::mutex> g(mx);
        for (;;) {
            cv.wait(g, [&] { return !jobs.empty(); });
            const Job j = std::move(jobs.front());
            jobs.pop_front();
            g.unlock();
            if (j.d.use_count() > 1) paint(*j.d, j.w, j.u, j.h, j.room); // else no longer wanted
            j.d->ready.store(true, std::memory_order_release);
            g.lock();
        }
    }
};

} // namespace

void hd_words_overlays(int px0, int py0, double vw, double vh, const FpsOverlay** out) {
    for (Slot& t : s_slot) t.used = false;
    const float u = (float)vh / 1080;
    for (const Word& w : s_shown) {
        const float X = px0 + w.at[0] * (float)vw, W = w.at[2] * (float)vw, edge = 20 * u;
        // the game's place round the middle of its view, however wide that is
        const float x = w.world ? X + w.x / 640 * (float)vw : X + W / 2 + (w.x - w.at[2] * 320) * SX * u, y = py0 + w.at[1] * (float)vh + w.y * SY * u, h = w.h * SY * u;
        const float room = (w.align < 0 ? X + W - x : w.align > 0 ? x - X : 2 * std::min(x - X, X + W - x)) - edge;
        if (w.world && (w.x < 0 || w.x > w.at[2] * 640 || w.y < 0 || w.y > w.at[3] * 256)) continue; // its thing is out of the view
        std::string key;
        auto put = [&](const auto& v) { key.append((const char*)&v, sizeof v); };
        put(w.big); put(w.box); put(w.wide); put(h); put(w.align); put(w.colour); put((int)room);
        key += w.s;
        for (const HdMenuText& q : w.parts) { key += q.s; put(q.x); }
        for (const HdMenuPic& q : w.pics) { put(q.n); put(q.x); put(g_input_device); }
        std::string place;
        for (const float v : {w.x, w.y, w.at[0], w.at[1]}) place.append((const char*)&v, sizeof v);
        Slot* t = nullptr;
        auto fits = [&](const Slot& q) { return !q.used && (&q < s_slot + BOXES) == w.box; }; // drawn in the slots' order: plates first
        for (Slot& q : s_slot) if (fits(q) && q.key == key) { t = &q; break; }
        if (!t) {
            for (Slot& q : s_slot) if (fits(q) && (!t || (q.key.empty() && !t->key.empty()))) t = &q;
            if (!t || room <= 0) continue;
            const Slot* same = nullptr; // another view's
            for (const Slot& q : s_slot) if (&q != t && q.key == key) same = &q;
            t->key = key;
            if (same) t->d = same->d;
            else {
                t->d = std::make_shared<Drawn>();
                Word o = w;
                for (HdMenuPic& q : o.pics) hd_front_button(q);
                if (w.world) { paint(*t->d, o, u, h, room); t->d->ready = true; } // a small number, which goes with its thing
                else {
                    static Painter* const painter = new Painter; // never freed: its thread runs until the program ends
                    painter->ask({t->d, std::move(o), u, h, room});
                }
            }
            t->place.clear();
        }
        t->used = true;
        if (!t->d->ready.load(std::memory_order_acquire)) { // what stood there until now stays until it is painted; not a word of long ago
            for (Slot& q : s_slot) if (!q.used && g_dbg_frames - q.shown <= 4 && q.place == place) { q.used = true; q.shown = g_dbg_frames; out[&q - s_slot] = &q.o; break; }
            continue;
        }
        if (t->place.empty()) { t->alpha = 1; t->o.version++; } // the first time
        t->place = place;
        const VecPic& p = t->d->p;
        if (t->alpha != w.alpha) { // premultiplied: all four parts
            t->alpha = w.alpha;
            t->px = p.px;
            const u32 a = (u32)(w.alpha * 256);
            for (u32& q : t->px) q = ((q & 0xFF00FF) * a >> 8 & 0xFF00FF) | ((q >> 8 & 0xFF00FF) * a & 0xFF00FF00);
            t->o.version++;
        }
        t->o.rgba = t->alpha == 1 ? p.px.data() : t->px.data();
        t->o.w = p.w;
        t->o.h = p.h;
        t->o.x = (int)std::lround(x + t->d->dx);
        t->o.y = (int)std::lround(y + t->d->dy);
        if (p.w > 0 && p.h > 0) { out[t - s_slot] = &t->o; t->shown = g_dbg_frames; }
    }
}
