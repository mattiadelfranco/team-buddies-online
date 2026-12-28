// loading_screen.cpp - the picture shown while a battle loads: LOADING, the map's name, Buddies at a pile of crates and how
// far the disc is. It begins and ends with the game's own (SYS 8003A6CC, 8003ABB8, 8003B070; recomp/region_pal.inc), which it
// covers. A mission's, which lists its tasks, stays the game's.
//
// All but the bar is painted once, by a thread of its own as it takes longer than a frame may; the screen is black until then.
#include "loading_screen.h"
#include "hd_front.h"
#include "hd_sheet.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

extern u64 g_dbg_frames;

namespace {

// ---------------------------------------------------------------- what is loading
// Once the disc is done the screen stays until the first frame of the battle is shown: its list goes out, then it is seen
enum Stage { OFF, READING, READ, FRAME_ON_ITS_WAY };
Stage s_stage = OFF;
float s_part = 0;              // of the disc's work that is done, 0 to 1
u64 s_since;                   // the frame it began at

constexpr u64 LONGEST = 3000;  // frames: a load that never ends does not keep the screen

struct Shown {
    std::string title, map;    // map: empty when its name is not known
    std::shared_ptr<const tbmap::Image> authors;   // the picture a custom level brings, in the place of all but the bar
    int w = 0, h = 0;          // the window's size
    bool operator==(const Shown& o) const { return title == o.title && map == o.map && authors == o.authors && w == o.w && h == o.h; }
};
Shown s_shown;

// The window shows this in the place of the menus' picture, and copies a picture again when its version is another number
constexpr unsigned OUR_VERSIONS = 1u << 31;

// ---------------------------------------------------------------- the drawing, in units (hd_sheet.h)
float unit(int w, int h) { return std::min(h / 1080.f, w / 1440.f); }
Sheet sheet_on(VecPic& p) {
    const float u = unit(p.w, p.h);
    return {p, u, (p.w - 1440 * u) / 2};
}

void scene(Sheet& s) { // buddies at a pile of crates
    tree(s, 250, 470, 2.0f);
    tree(s, 1000, 450, 2.1f);
    stack(s, 720, 600, 104, 2, 2, 2);
    hd_buddy(s.p, s.X(420), 440 * s.u, 1.75f * s.u, 7);
    hd_buddy(s.p, s.X(790), 460 * s.u, 1.75f * s.u, 0);
}

void draw_all_but_bar(VecPic& p, const Shown& shown) {
    p.size(shown.w, shown.h);
    vec_rect(p, 0, 0, (float)p.w, (float)p.h, 0, 0x000000);
    Sheet s = sheet_on(p);
    if (const tbmap::Image* own = shown.authors.get()) {
        vec_image(p, own->rgba.data(), own->w, own->h, s.X(0), 0, 1440 * s.u, 1080 * s.u);
        return;
    }
    scene(s);
    s.words(shown.title, 720, 150, 170, 1200, YELLOW);
    if (!shown.map.empty()) s.words(shown.map, 720, 330, 84, 1200);
}

void draw_bar(VecPic& p, float part) {
    constexpr float X = 360, Y = 971.4f, WIDE = 720, HIGH = 40, RIM = 5;
    Sheet s = sheet_on(p);
    auto box = [&](float x, float y, float w, float h, float round, u32 colour) {
        vec_rect(p, s.X(x), y * s.u, w * s.u, h * s.u, round * s.u, colour);
    };
    box(X - RIM, Y - RIM, WIDE + 2 * RIM, HIGH + 2 * RIM, 14, INK);
    box(X, Y, WIDE, HIGH, 10, 0x2C3A30);
    if (part <= 0.02f) return;
    box(X, Y, WIDE * part, HIGH, 10, GOLD);
    box(X + 8, Y + 6, std::max(0.f, WIDE * part - 16), 6, 3, 0xFFEC8A);   // the light on it
}

// ---------------------------------------------------------------- the painter
struct Painter {
    std::mutex mx;
    std::condition_variable asked;
    bool started = false;
    Shown wanted, painted;
    std::shared_ptr<const VecPic> picture;   // of `painted`
};
Painter& painter() {
    static Painter* const p = new Painter; // never freed: its thread runs until the program ends
    return *p;
}

void paint() {
    Painter& t = painter();
    std::unique_lock<std::mutex> lock(t.mx);
    for (;;) {
        t.asked.wait(lock, [&] { return !(t.wanted == t.painted); });
        const Shown shown = t.wanted;
        lock.unlock();
        const long long t0 = plat_ticks();
        auto picture = std::make_shared<VecPic>();
        draw_all_but_bar(*picture, shown);
        timing_add(TIME_MENU, plat_ticks() - t0);
        lock.lock();
        t.picture = picture;
        t.painted = shown;
    }
}

// The picture for what loads now, asked for if there is none; nullptr: not painted yet
std::shared_ptr<const VecPic> picture_now() {
    if (!s_shown.w || !s_shown.h) return nullptr;
    Painter& t = painter();
    std::lock_guard<std::mutex> g(t.mx);
    if (t.painted == s_shown) return t.picture;
    if (!(t.wanted == s_shown)) {
        t.wanted = s_shown;
        if (!t.started) { t.started = true; std::thread(paint).detach(); }
        t.asked.notify_one();
    }
    return nullptr;
}

}  // namespace

// ---------------------------------------------------------------- the game's loading, from its hooks
// map: the battle's, -1 none yet. Painted from here on, before the disc has given the game's own
void loading_screen_begins(int map, bool mission) {
    s_stage = OFF;
    if (mission) return;
    hd_menu_levels();
    const int language = hd_language();
    constexpr int LOADING = 1100, FIRST_CARD = 15;   // hd_menu_words.inc
    s_shown.title = hd_menu_word(LOADING, language);
    s_shown.map.clear();
    s_shown.authors = map >= 0 ? cd_map_loading_picture() : nullptr;
    if (map >= 0) {
        const int cover = cd_map_cover((u32)map, s_shown.map);
        if (const char* name = cover < 0 ? nullptr : hd_menu_word(FIRST_CARD + cover, language)) s_shown.map = name;
    }
    s_stage = READING;
    s_part = 0;
    s_since = g_dbg_frames;
    picture_now();
}

// target: how long the game's own bar is to be, in its pixels
void loading_screen_bar(int target) {
    constexpr float WHOLE = 224;
    s_part = std::clamp((float)target / WHOLE, 0.f, 1.f);
}

void loading_screen_disc_done() {
    if (s_stage == READING) s_stage = READ;
}

// ---------------------------------------------------------------- the frames
void loading_screen_list() {
    if (s_stage == READ) s_stage = FRAME_ON_ITS_WAY;
}

void loading_screen_frame() {
    if (s_stage == FRAME_ON_ITS_WAY) s_stage = OFF;
}

void loading_screen_reset() { s_stage = OFF; }

const FpsOverlay* loading_screen_overlay(int ww, int wh) {
    static VecPic shown;
    static FpsOverlay overlay{nullptr, 0, 0, 0, 0, OUR_VERSIONS};
    static std::shared_ptr<const VecPic> under;      // what the bar was drawn over
    static float part = -1;
    if (s_stage != OFF && g_dbg_frames - s_since > LONGEST) s_stage = OFF;
    s_shown.w = ww;                                  // known before the next load begins
    s_shown.h = wh;
    if (s_stage == OFF) { part = -1; under.reset(); return nullptr; }
    const std::shared_ptr<const VecPic> picture = picture_now();
    if (part != s_part || under != picture || shown.w != ww || shown.h != wh) {
        if (picture) shown = *picture;
        else {
            shown.size(ww, wh);
            vec_rect(shown, 0, 0, (float)ww, (float)wh, 0, 0x000000);
        }
        draw_bar(shown, s_part);
        under = picture;
        part = s_part;
        overlay.version++;
    }
    overlay.rgba = shown.px.data();
    overlay.w = shown.w;
    overlay.h = shown.h;
    return &overlay;
}
