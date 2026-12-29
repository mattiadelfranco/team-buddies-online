// loading_screen.cpp - the picture shown while a battle loads: LOADING, the map's name, Buddies at a pile of crates and how
// far the load is (loading_progress.h). A custom level's own picture, its loading.png, is shown in the place of all but the bar.
// All but the bar is painted once.
#include "loading_screen.h"
#include "hd_sheet.h"
#include "map_names.h"
#include "game/battle/match/loading_progress.h"
#include "game/data/battle_maps.h"
#include "game/data/custom_levels.h"
#include "game/hud/game_text.h"
#include "game/hd/ground/hd_world.h"
#include "game/platform/platform_common.h"
#include "game/recompiled/rec.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <memory>

extern u64 g_dbg_frames;

namespace {

// ---------------------------------------------------------------- what is loading
// Once all is read the screen stays until the battle's world is seen: the first few lists of a battle have only what is read over
// it, on black. The window can show a picture between those of the last two lists (interp.cpp), so both must have the world
enum Stage { OFF, READING, READ };
Stage s_stage = OFF;
bool s_world_in_list;          // in the one that goes out
int s_worlds;                  // frames with it, since all is read
constexpr int WORLDS_TO_SEE = 2;
Stage s_seen;                  // the last stage that the window showed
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

// All but the bar, for what loads now. Painted when that is another battle or the window has another size
const VecPic& picture_now() {
    static VecPic picture;
    static Shown painted;
    if (!(painted == s_shown)) {
        const long long t0 = plat_ticks();
        draw_all_but_bar(picture, s_shown);
        timing_add(TIME_MENU, plat_ticks() - t0);
        painted = s_shown;
    }
    return picture;
}

}  // namespace

// ---------------------------------------------------------------- the load of a battle (loading_progress.h)
namespace {

void begin(int map) {
    static const char* const LOADING[] = {"LOADING", "CARICAMENTO", "CARGANDO"};   // by hd_language()
    const int language = hd_language();
    s_shown.title = LOADING[language];
    if (!battle_maps::added_map_picked(s_shown.map)) s_shown.map = name_of_disc_map(map, language);
    const tbmap::Map* const level = custom_levels::picked();
    s_shown.authors = level ? level->loading : nullptr;
    s_stage = READING;
    s_seen = OFF;
    s_world_in_list = false;
    s_worlds = 0;
    s_since = g_dbg_frames;
}

void follow_the_load() {
    static unsigned followed = 0;                    // the number of the load on the screen
    const loading::Progress& load = loading::progress();
    if (load.number != followed) { followed = load.number; begin(load.map); }
    if (s_stage == READING && load.done) s_stage = READ;
}

}  // namespace

// ---------------------------------------------------------------- the frames
void loading_screen_world_drawn() {
    follow_the_load();
    if (s_stage == READ) s_world_in_list = true;
}

void loading_screen_frame() {
    if (s_world_in_list && ++s_worlds == WORLDS_TO_SEE) s_stage = OFF;
    s_world_in_list = false;
}

void loading_screen_reset() { s_stage = OFF; }

bool loading_screen_is_on() { return s_stage != OFF; }

bool loading_screen_due() {
    follow_the_load();
    return s_stage > s_seen;
}

const FpsOverlay* loading_screen_overlay(int ww, int wh) {
    static VecPic on_screen;
    static FpsOverlay overlay{nullptr, 0, 0, 0, 0, OUR_VERSIONS};
    static float part = -1;                          // how long the bar on it is; below 0: it is to be drawn anew
    follow_the_load();
    if (s_stage != OFF && g_dbg_frames - s_since > LONGEST) s_stage = OFF;
    if (s_stage == OFF) { part = -1; return nullptr; }
    s_seen = s_stage;
    s_shown.w = ww;
    s_shown.h = wh;
    const float done = loading::progress().part;
    if (part != done || on_screen.w != ww || on_screen.h != wh) {
        on_screen = picture_now();
        draw_bar(on_screen, done);
        part = done;
        overlay.version++;
    }
    overlay.rgba = on_screen.px.data();
    overlay.w = on_screen.w;
    overlay.h = on_screen.h;
    return &overlay;
}
