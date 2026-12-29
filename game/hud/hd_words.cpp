// hd_words.cpp - what a battle writes over the picture - READY, GO, YOU WIN and YOU LOSE, the
// rows of kills, points and awards, PRESS X TO CONTINUE - in the port's letters.
//
// A view's big word (big_word.cpp), the table of the results (hud_results.cpp), the text at the foot of the screen and the numbers
// over things of the world (scene_numbers.h) are read from the records as the view begins, and drawn with the view. PRESS X is
// written over all views, and goes with the list of the last. Everything here only reads the game's memory.
#include "hd_words.h"
#include "big_word.h"
#include "game_text.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/hd/ground/hd_world.h"
#include "hud_hd.h"
#include "hud_results.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

extern u64 g_dbg_frames; // next_frame.cpp: vblanks

namespace {

const u32 SCREEN_W = ra(0x80046B2Cu), SCREEN_H = ra(0x80046B2Eu);
const float SX = 1440 / 640.f, SY = 1080 / 256.f; // units (1080: the picture's height) a pixel of the game's

const u32 LINE_FONT = ra(0x800C0450u);                // -> the letters its lines are written in
const u32 TEXTS = ra(0x80046B14u);                    // -> the level's texts, the address of each

const u32 MESSAGE = ra(0x800C0498u);                  // -> the text at the foot of the screen, 0 none
const u32 MESSAGE_BOX = ra(0x800C0454u);              // screen_box: where it stands
const u32 BUTTONS_CHOSEN = ra(0x800C04B4u);           // the player's choice of buttons, for the texts that name one

const float PROMPT_FOOT = 228; // online, the middle of the results' button line

struct Word {
    int big = 0;              // big_word::Word, 0: a plain line
    bool world = false;       // over a thing of the world: x goes with the picture's width
    std::string s;
    std::vector<HdTextPart> parts; // a line with buttons: its texts and them, from the left
    std::vector<HdTextButton> buttons;
    float x = 0, y = 0, h = 0;     // the game's pixels in its view: where it starts, its middle or its end; its middle; a capital's height
    int align = 0;
    u32 colour = 0xFFFFFF;
    float alpha = 1;
    float at[4] = {0, 0, 1, 1};    // the view's part of the picture
};
struct OfView { int number; std::vector<Word> words; };
std::vector<Word> s_way_on;         // the button that leaves the results, until the list being made is sent
std::vector<NumberOver> s_over_things; // of the view that begins next
std::deque<OfView> s_of_views;      // of the last views that began, those not sent yet
std::vector<Word> s_next, s_shown;

void place(Word& w, u32 view) {
    if (!view) return;
    const float sw = (float)std::max<int>(1, mem_read16(SCREEN_W)), sh = (float)std::max<int>(1, mem_read16(SCREEN_H));
    for (u32 i = 0; i < 4; i++) w.at[i] = (float)(s16)mem_read16(view + 2 * i) / (i & 1 ? sh : sw);
    if (w.at[2] <= 0 || w.at[3] <= 0) w.at[0] = w.at[1] = 0, w.at[2] = w.at[3] = 1;
}

float fade(u32 rgb) { return std::min(1.f, (float)std::max({rgb & 255, rgb >> 8 & 255, rgb >> 16 & 255}) / 0x7F); }

// the lines of one of the game's texts
void add_text(std::vector<Word>& to, const HdTextAsked& asked, u32 pad, u32 view) {
    std::vector<HdTextPart> texts;
    std::vector<HdTextButton> buttons;
    hd_text_read(asked, texts, buttons, pad);
    for (HdTextPart& t : texts) { // online: the player's own language
        std::string k;
        for (char q : t.s) if (q != ' ') k += q;
        if (const std::string* own = hd_text_translate(k)) t.s = *own;
    }
    const float alpha = fade(asked.rgb);
    std::vector<float> rows;
    for (const HdTextPart& t : texts) if (std::find(rows.begin(), rows.end(), t.y) == rows.end()) rows.push_back(t.y);
    for (float y : rows) {
        Word w;
        float x0 = 1e9f, x1 = -1e9f;
        for (const HdTextPart& t : texts)
            if (t.y == y) { w.parts.push_back(t); w.align = t.align; x0 = std::min(x0, t.x); x1 = std::max(x1, t.x + t.w); w.h = t.h; }
        for (const HdTextButton& q : buttons)
            if (std::fabs(q.y - y) < 4) { w.buttons.push_back(q); x0 = std::min(x0, q.x); x1 = std::max(x1, q.x + q.w); }
        if (w.buttons.empty() && w.parts.size() == 1) { w.s = w.parts[0].s; w.parts.clear(); }
        w.x = w.align < 0 ? x0 : w.align > 0 ? x1 : (x0 + x1) / 2;
        w.y = y + w.h / 2;
        w.h *= 0.84f; // without their outline
        w.alpha = alpha;
        place(w, view);
        to.push_back(std::move(w));
    }
}

// a number of the game's: where it starts, its colour (the team's, or white: 0x80 is a texel's own)
Word number_word(int value, int x, int y, u32 rgb, u32 view) {
    Word w;
    w.s = std::to_string(value);
    const bool small = mem_read16(ra(0x8004B394u)) > 2; // the game's own two sizes
    const float wide = small ? 8.f : 14.f, high = small ? 10.f : 18.f;
    w.x = (float)x + wide * (float)w.s.size() / 2;
    w.y = (float)y + (small ? 5 : 6); // level with the words of its row
    w.h = high * 0.8f;
    auto twice = [&](int b) { return std::min(255u, (rgb >> b & 255) * 2); };
    w.colour = twice(0) << 16 | twice(8) << 8 | twice(16);
    place(w, view);
    return w;
}

void add_big_word(std::vector<Word>& to, u32 a_view, u32 its_picture) {
    static const char* const WORDS[8][3] = {{}, {}, {"READY...", "PRONTI...", "LISTO..."}, {"GO!!", "VIA!!", "\241YA!"}, {"YOU WIN", "HAI VINTO", "HAS GANADO"},
                                            {"YOU LOSE", "HAI PERSO", "HAS PERDIDO"}, {}, {"DRAW", "DRAW", "DRAW"}};
    constexpr float LETTERS = 22;
    const u32 word = view::word(a_view);
    if (word < big_word::READY || word > big_word::DRAW) return;
    const big_word::Place stands = big_word::place_of(a_view, its_picture);
    const bool clock = word == big_word::TIME_IS_UP; // a crossed clock, no word
    Word w;
    w.big = (int)word;
    if (!clock) w.s = WORDS[word][hd_language()];
    place(w, its_picture);
    w.x = w.at[2] * (float)mem_read16(SCREEN_W) / 2;
    w.y = (float)stands.middle;
    w.h = clock ? (float)stands.high : LETTERS;
    to.push_back(std::move(w));
}

void add_results(std::vector<Word>& to, u32 a_view, u32 its_picture) {
    const ResultsTable table = results_table_of(a_view, its_picture);
    const u32 grey = table.brightness * 0x010101;
    for (const ResultsText& t : table.texts) add_text(to, {mem_read32(LINE_FONT), t.x, t.y, t.text, 0, table.high, grey}, 0, its_picture);
    for (const ResultsNumber& n : table.numbers) to.push_back(number_word(n.value, n.x, n.y, n.colour, its_picture));
}

void add_message(std::vector<Word>& to, u32 its_picture) {
    constexpr int FROM_LEFT = 16, FROM_TOP = 8, LOWEST = 300;
    constexpr u32 ITS_OWN_COLOUR = 0x808080;
    const u32 text = mem_read32(MESSAGE);
    if (!text) return;
    const int x = screen_box::left(MESSAGE_BOX) + FROM_LEFT, y = screen_box::top(MESSAGE_BOX) + FROM_TOP;
    add_text(to, {mem_read32(LINE_FONT), x, y, text, 0, LOWEST, ITS_OWN_COLOUR}, mem_read32(BUTTONS_CHOSEN), its_picture);
}

} // namespace

// In the middle at the foot of the picture, or between the views. Online each machine shows one view whole, and between two of them it
// would lie on that view's words
void hd_words_way_on() {
    constexpr int MIDDLE = 270, AT_FOOT = 241, BETWEEN_VIEWS = 122, LOWEST = 256;
    constexpr u32 PRESS_TO_GO_ON = 9, ITS_OWN_COLOUR = 0x808080;
    const u32 text = mem_read32(mem_read32(TEXTS) + 4 * PRESS_TO_GO_ON);
    const int y = setup::views(MATCH_SETUP) < 2 ? AT_FOOT : BETWEEN_VIEWS;
    s_way_on.clear();
    add_text(s_way_on, {mem_read32(LINE_FONT), MIDDLE, y, text, 0, LOWEST, ITS_OWN_COLOUR}, mem_read32(BUTTONS_CHOSEN), 0);
    if (online_split_whole())
        for (Word& line : s_way_on) line.y = PROMPT_FOOT;
}

// ---------------------------------------------------------------- what a view says by itself
void hd_words_over_things(std::vector<NumberOver> numbers) { s_over_things = std::move(numbers); }

void hd_words_view_begins(int number, u32 a_view, u32 its_picture) {
    constexpr size_t KEPT = 32; // lists wait for the one before
    OfView of{number, {}};
    add_big_word(of.words, a_view, its_picture);
    if (results_are_shown(a_view)) add_results(of.words, a_view, its_picture);
    add_message(of.words, its_picture);
    for (const NumberOver& n : s_over_things) {
        of.words.push_back(number_word(n.value, (int)n.x, (int)n.y, n.colour, its_picture));
        of.words.back().world = true;
    }
    s_over_things.clear();
    s_of_views.push_back(std::move(of));
    if (s_of_views.size() > KEPT) s_of_views.pop_front();
}

void hd_words_view_reaches_screen(int number) {
    const auto of = std::find_if(s_of_views.begin(), s_of_views.end(), [&](const OfView& q) { return q.number == number; });
    if (of == s_of_views.end()) return;
    for (const Word& w : of->words) if (s_next.size() < HD_WORDS) s_next.push_back(w);
    s_of_views.erase(of);
}

// ---------------------------------------------------------------- the lists (gpu.cpp)
void hd_words_list_end() {
    for (Word& word : s_way_on) if (s_next.size() < HD_WORDS) s_next.push_back(std::move(word));
    s_way_on.clear();
}

void hd_words_frame() {
    s_shown.swap(s_next);
    s_next.clear();
}

// ---------------------------------------------------------------- over the picture
namespace {

struct Drawn { VecPic p; float dx = 0, dy = 0; std::atomic<bool> ready{false}; }; // dx, dy: where the picture's corner goes from the word's place
struct Slot { FpsOverlay o; std::shared_ptr<Drawn> d; std::vector<u32> px; std::string key, place; float alpha = 1; bool used = false; u64 shown = 0; }; // px: faded; place: of the word in the picture; shown: the vblank it was last in one
Slot s_slot[HD_WORDS];

// drawn round (0, 0) in a picture of its own: where that picture's corner goes from there
void paint(Drawn& t, const Word& w, float u, float h, float room) {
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
    struct Part { float x; const HdTextPart* t; const HdTextButton* q; float w; };
    std::vector<Part> v;
    float total = 0, gap = 12 * u;
    for (const HdTextPart& q : w.parts) v.push_back({q.x, &q, nullptr, vec_text_width(q.s, h / 0.71f)});
    for (const HdTextButton& q : w.buttons) v.push_back({q.x, nullptr, &q, hd_text_button_width(q, u)});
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
        else hd_text_button(t.p, u, *q.q, at + q.w / 2, -t.dy);
        at += q.w + gap;
    }
}

// A large word takes up to 14 ms: a thread of its own paints them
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
        put(w.big); put(h); put(w.align); put(w.colour); put((int)room);
        key += w.s;
        for (const HdTextPart& q : w.parts) { key += q.s; put(q.x); }
        for (const HdTextButton& q : w.buttons) { put(q.icon); put(q.x); put(g_input_device); }
        std::string place;
        for (const float v : {w.x, w.y, w.at[0], w.at[1]}) place.append((const char*)&v, sizeof v);
        Slot* t = nullptr;
        for (Slot& q : s_slot) if (!q.used && q.key == key) { t = &q; break; }
        if (!t) {
            for (Slot& q : s_slot) if (!q.used && (!t || (q.key.empty() && !t->key.empty()))) t = &q;
            if (!t || room <= 0) continue;
            const Slot* same = nullptr; // another view's
            for (const Slot& q : s_slot) if (&q != t && q.key == key) same = &q;
            t->key = key;
            if (same) t->d = same->d;
            else {
                t->d = std::make_shared<Drawn>();
                Word o = w;
                for (HdTextButton& q : o.buttons) hd_text_button_now(q);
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
