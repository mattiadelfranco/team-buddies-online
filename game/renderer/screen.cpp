// screen.cpp - see screen.h; and what a frame of the game does for the window: the picture that is on the screen goes to it.
#include "screen.h"
#include "game/menus/loading_screen.h"
#include <algorithm>

Renderer* g_renderer;

namespace {

constexpr int MEMORY_WIDE = 1024, MEMORY_HIGH = 512;   // of the renderer's, where both pictures are
constexpr u32 BLACK = 0;

int s_shown;                                         // the picture on the screen, 0 or 1
bool s_is_on;                                        // or else the screen is dark
int s_frames_without_new_one;

constexpr int top_of(int picture) { return picture * screen::HIGH; }
constexpr int other_than(int picture) { return 1 - picture; }

void a_new_one_is_shown() {
    s_frames_without_new_one = 0;
    hud_modern_frame();                              // the HUD and the words of the picture come with it
}

// Those of the last picture do not stay on a screen where nothing goes on: the battle is over, or loads
void take_away_old_hud() {
    constexpr int LONGEST = 4;                       // a battle has a new picture every second frame
    if (++s_frames_without_new_one >= LONGEST) a_new_one_is_shown();
}

}  // namespace

// ---------------------------------------------------------------- the two pictures

void screen::go_dark() {
    s_is_on = false;
    s_shown = 1;                                     // so the first picture is drawn below
    if (g_renderer) g_renderer->fill(0, 0, MEMORY_WIDE, MEMORY_HIGH, BLACK);
}

void screen::turn_over() {
    s_shown = other_than(s_shown);
    s_is_on = true;
    interp_flip(gpu_display());
    a_new_one_is_shown();
}

int screen::top() { return top_of(other_than(s_shown)); }

GpuDrawState screen::only_in(const Part& part) {
    GpuDrawState state = {};
    state.clip_x1 = (s16)std::max(part.left, 0);
    state.clip_y1 = (s16)(top() + std::max(part.top, 0));
    state.clip_x2 = (s16)(std::min(part.left + part.wide, WIDE) - 1);
    state.clip_y2 = (s16)(top() + std::min(part.top + part.high, HIGH) - 1);
    return state;
}

void screen::make_black(const Part& part) {
    if (g_interp_on) interp_rec_fill(part.left, top() + part.top, part.wide, part.high, BLACK);
    g_renderer->fill(part.left, top() + part.top, part.wide, part.high, BLACK);
}

void screen::darken(const Part& part, u8 by) {
    constexpr u16 TAKEN_AWAY = 2 << 5;               // how it is mixed with what is there (GpuDrawState::texpage)
    GpuDrawState state = only_in(part);
    state.texpage = TAKEN_AWAY;
    const int left = part.left, top_row = top() + part.top;
    if (g_interp_on) interp_rec_rect(left, top_row, part.wide, part.high, by * 0x010101u, 0, 0, PF_SEMI, state, false, false);
    g_renderer->rect(left, top_row, part.wide, part.high, by, by, by, 0, 0, PF_SEMI, state, false, false);
}

// ---------------------------------------------------------------- the window

static u16* s_vram;                                  // the renderer's own copy of its memory

u16* gpu_vram() { return s_vram; }

void gpu_init() {
    s_vram = new u16[MEMORY_WIDE * MEMORY_HIGH]();
    gpu_power_on();
}

void gpu_power_on() { screen::go_dark(); }

DisplayInfo gpu_display() {
    DisplayInfo shown = {};
    shown.y = top_of(s_shown);
    shown.w = screen::WIDE;
    shown.h = screen::HIGH;
    shown.enabled = s_is_on;
    return shown;
}

namespace {

// The window keeps its picture while the game runs ahead: an online session starts, or this PC catches up with the others (one too
// slow to draw every frame shows fewer pictures and stays with them), the game starts again, or loads fast
bool runs_unseen() { return netplay_warping() || netplay_rushing() || platform_restart_hidden() || platform_loading_hold(); }

}  // namespace

void gpu_vblank() {
    static bool was_unseen = false;
    take_away_old_hud();
    if (!g_renderer) return;
    const bool is_unseen = launcher_background() || (runs_unseen() && !loading_screen_due());
    if (is_unseen) {
        g_renderer->flush();
        platform_hold_frame();
    } else {
        if (was_unseen) interp_reset();              // nothing of the frames nobody saw is blended in
        const DisplayInfo shown = gpu_display();
        g_renderer->next_frame();
        if (!interp_present(shown)) g_renderer->present(shown);   // a frame in between instead
    }
    was_unseen = is_unseen;
}
