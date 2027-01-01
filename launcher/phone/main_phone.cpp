// main_phone.cpp - the launcher on a phone: the whole screen, lying, touched with the fingers (ui.cpp, Finger). The launcher
// itself is app.cpp, as on a computer; what only the phone's own system can do is behind phone.h.
#include "phone.h"
#include "launcher/sdl/sdl_system.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/music.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/ui.h"
#include "launcher/ui/window_size.h"
#include "shared/phone.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h> // the system starts the program and SDL calls main
#include <algorithm>
#include <csignal>
#include <cstdio>

using sdl_system::dirty;
using sdl_system::running;
using sdl_system::window;

static float s_scale = 1, s_density = 1; // DIPs to pixels; window coordinates to pixels
static bool s_seen = true;               // the launcher is on the screen, not behind the game or another app

// ---------------------------------------------------------------- plat.h: what a phone has no use for
namespace plat {
void minimize() { if (window) SDL_MinimizeWindow(window); }
bool maximized() { return true; }
void maximize() {}
void fullscreen(bool) {}
void size_changed() {}
void close() {}
void quit() {}
void screen_modes(int&, int&, std::vector<std::pair<int, int>>&) {}
void open_folder(const std::wstring&) {}
bool restart_updated(const std::wstring&) { return false; }
long long bg_start(const std::wstring&, const std::wstring&, const std::vector<std::string>&, const std::vector<std::string>&, const std::wstring&) { return 0; }
bool bg_running(long long, int* code) {
    if (code) *code = -1;
    return false;
}
void bg_stop(long long) {}
} // namespace plat

// ---------------------------------------------------------------- the screen
// before each picture: how large things are, and what the camera and the round corners take at the sides
static void fit_screen() {
    const float screen = std::max(1.0f, SDL_GetWindowDisplayScale(window));
    s_density = std::max(0.1f, SDL_GetWindowPixelDensity(window));
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    SDL_Rect safe = {0, 0, w, h};
    SDL_GetWindowSafeArea(window, &safe);
    const float dips = s_density / screen; // of a window's unit, before the zoom
    const float left = (float)safe.x * dips, right = (float)(w - safe.x - safe.w) * dips;
    const float zoom = winsize::phone_zoom((float)w * dips - left - right, (float)h * dips);
    s_scale = screen * zoom;
    frame::set_edges({left / zoom, right / zoom});
    ui::set_dpi(96 * s_scale);
}

static void handle(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_DID_ENTER_BACKGROUND: s_seen = false; music_want(false, 0); break; // and no drawing: there is no screen to draw on
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        s_seen = dirty = true;
        app_activated();
        if (phone::battle_in_front()) plat::hide_window(); // the player came back through the launcher
        break;
    case SDL_EVENT_RENDER_DEVICE_RESET: // what was on the graphics card is lost
        ui::shutdown();
        ui::init(window);
        dirty = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.key == SDLK_AC_BACK) {
            if (!app_back()) plat::minimize();
            dirty = true;
            break;
        }
        sdl_system::event(e, s_density / s_scale);
        break;
    default:
        if (!sdl_system::event(e, s_density / s_scale)) dirty |= e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST;
        break;
    }
}

int main(int, char**) {
    signal(SIGPIPE, SIG_IGN);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0"); // it follows the battle from behind it
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
    AppStart start;
    start.dir = plat::from_utf8(phone::folder());
    start.ini = phone::folder() + "teambuddies.ini";
    sdl_system::events_start();
    sdl_system::to_file = phone::chosen_file;
    app_init(start);
    window = SDL_CreateWindow(PROGRAM_NAME, 0, 0, SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window || !ui::init(window)) {
        SDL_Log("the launcher has no window (%s)", SDL_GetError());
        return 1;
    }
    fit_screen();
    app_start();
    unsigned long long last_frame = 0;
    while (running) {
        const bool draws = dirty && s_seen;
        const unsigned long long frame_ms = 1000 / (unsigned long long)std::clamp(plat::monitor_hz(), 30, 120);
        long long wait = sdl_system::timers_wait();
        if (draws) {
            const long long left = std::max(0LL, (long long)(last_frame + frame_ms) - (long long)SDL_GetTicks());
            wait = wait < 0 ? left : std::min(wait, left);
        }
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, (Sint32)std::min(wait, 1000000LL))) {
            handle(e);
            while (running && SDL_PollEvent(&e)) handle(e);
        }
        sdl_system::run_timers();
        const unsigned long long now = SDL_GetTicks();
        if (dirty && s_seen && now >= last_frame + frame_ms) {
            dirty = false;
            last_frame = now;
            fit_screen();
            app_draw();
        }
    }
    ui::shutdown();
    SDL_DestroyWindow(window);
    app_shutdown();
    return 0;
}
