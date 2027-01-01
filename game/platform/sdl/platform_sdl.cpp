// platform_sdl.cpp - SDL3 platform layer (Linux, macOS, Android; it builds on Windows too, for testing): window, keyboard
// (controllers: gamepad.cpp), presentation through the SDL GPU API (sdl_present.cpp), crash and hang
// reports. What it shares with the Win32 layer is in platform_common.cpp.
#include "game/platform/platform_common.h"
#include "game/battle/camera/wide_picture.h"
#include "game/recompiled/rec.h"
#include "shared/files.h"
#include "game/platform/sdl_platform.h"
#include "shared/sdl/app_icon.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <thread>
#ifdef __ANDROID__
#include "battle_activity.h"
#include <android/log.h>
#include <jni.h>
#elif defined(__linux__) || defined(__APPLE__)
#define OWN_CRASH_REPORTS // Android writes its own, with the native stack, in its log
#include <csignal>
#include <execinfo.h>
#include <pthread.h>
#include <fcntl.h>
#endif
#ifdef __APPLE__
#include <mach/mach.h>
#endif

void gamepad_event(const SDL_Event& e); // gamepad.cpp
extern bool g_gamepad_events_external;

// ---------------------------------------------------------------- window
static SDL_Window* s_window;
static bool s_fullscreen;
static bool s_focus = true;
static SDL_Scancode s_scan[KEY_COUNT]; // keys.h's keys, where the keyboard layout has them

SDL_Window* sdl_window() { return s_window; }
void* platform_hwnd() { return s_window; }

static void map_keys() {
    for (int i = 0; i < KEY_COUNT; i++) s_scan[i] = SDL_GetScancodeFromKey((SDL_Keycode)key_info(i).sdl, nullptr);
}

// ---------------------------------------------------------------- hooks for platform_common.cpp
long long plat_ticks() { return (long long)SDL_GetPerformanceCounter(); }
long long plat_tick_hz() { return (long long)SDL_GetPerformanceFrequency(); }
void plat_sleep_ms(int ms) { SDL_Delay((Uint32)ms); }
void plat_sleep_us(long long us) { SDL_DelayNS(us > 0 ? (Uint64)us * 1000 : 0); }
int plat_sleep_slack_us() { return 250; } // nanosleep / mach_wait_until: usually well under 0.1 ms late
void plat_yield() { SDL_CPUPauseInstruction(); }
#ifdef __ANDROID__
void plat_debug_out(const char* line) { __android_log_write(ANDROID_LOG_INFO, "TeamBuddies", line); }
#else
void plat_debug_out(const char*) {}
#endif
void plat_error_box(const char* s) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Team Buddies", s, s_window); }
void plat_exit(int code) {
    session_watch_end(code);
    fflush(stdout);
#ifdef __ANDROID__
    battle_activity::end(code);
#endif
    _Exit(code); // no static destructors: the audio and watchdog threads are still running
}
bool plat_focused() { return s_window && s_focus; }
bool plat_key(int k) {
    if (const int m = key_mouse(k)) // a button: only while the pointer is over the game's window
        return m <= 5 && s_window && SDL_GetMouseFocus() == s_window && (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(m));
    const bool* st = SDL_GetKeyboardState(nullptr);
    return st && k >= 0 && k < KEY_COUNT && s_scan[k] != SDL_SCANCODE_UNKNOWN && st[s_scan[k]];
}

bool plat_mouse(int& x, int& y, bool& left) {
    if (!s_window || !s_focus || SDL_GetMouseFocus() != s_window) return false;
    float fx = 0, fy = 0;
    const SDL_MouseButtonFlags b = SDL_GetMouseState(&fx, &fy); // in the window's points
    const float d = SDL_GetWindowPixelDensity(s_window);
    x = (int)(fx * d);
    y = (int)(fy * d);
    left = (b & SDL_BUTTON_LMASK) != 0;
    return true;
}

static int s_full_mode = DISPLAY_BORDERLESS; // what F11 switches to: borderless or exclusive (the ini's choice)

static void set_fullscreen(bool on) {
    if (!s_window || on == s_fullscreen) return;
    s_fullscreen = on;
    // exclusive: fullscreen_resolution (at the desktop's refresh rate or the closest) or the desktop's own mode,
    // set explicitly; borderless: no mode (Wayland only has that one)
    const SDL_DisplayMode* m = nullptr;
    SDL_DisplayMode chosen;
    if (on && s_full_mode == DISPLAY_FULLSCREEN) {
        const SDL_DisplayID d = SDL_GetDisplayForWindow(s_window);
        m = SDL_GetDesktopDisplayMode(d);
        const int w = g_settings.fullscreen_w, h = g_settings.fullscreen_h;
        if (w > 0 && h > 0) {
            if (SDL_GetClosestFullscreenDisplayMode(d, w, h, m ? m->refresh_rate : 0.0f, false, &chosen) && chosen.w == w && chosen.h == h) {
                m = &chosen;
                plog("display: fullscreen %dx%d at %.2f Hz\n", w, h, chosen.refresh_rate);
            } else plog("display: the monitor has no %dx%d mode, fullscreen keeps the desktop's\n", w, h);
        }
    }
    SDL_SetWindowFullscreenMode(s_window, m);
    SDL_SetWindowFullscreen(s_window, on);
}

void platform_toggle_fullscreen() {
    set_fullscreen(!s_fullscreen);
    g_settings.display = s_fullscreen ? s_full_mode : DISPLAY_WINDOW;
}

void platform_get_window_size(int& w, int& h) {
    w = h = 0;
    if (s_window) SDL_GetWindowSizeInPixels(s_window, &w, &h);
    else { w = g_settings.window_w; h = g_settings.window_h; } // hidden runs draw at the window size from the ini
}

void platform_set_title(const char* text) { if (s_window) SDL_SetWindowTitle(s_window, text); }

// refresh rate of the display the window is on (checked at most once a second)
static double s_hz_exact = 0; // 0: the screen does not say
int platform_refresh_hz() {
    static int hz = 60;
    static Uint64 last = 0;
    Uint64 now = SDL_GetTicks();
    if (last && now - last < 1000) return hz;
    last = now;
    SDL_DisplayID d = s_window ? SDL_GetDisplayForWindow(s_window) : SDL_GetPrimaryDisplay();
    if (const SDL_DisplayMode* m = d ? SDL_GetCurrentDisplayMode(d) : nullptr)
        if (m->refresh_rate > 1) {
            hz = (int)std::lround(m->refresh_rate);
            s_hz_exact = m->refresh_rate_denominator > 0 ? (double)m->refresh_rate_numerator / m->refresh_rate_denominator : (double)m->refresh_rate;
        }
    return hz;
}

// the same, not rounded; 0 when the game has no window on a screen (hidden test runs)
double platform_refresh_exact() {
    if (!s_window || hidden_run()) return 0;
    platform_refresh_hz();
    return s_hz_exact;
}

// ---------------------------------------------------------------- events
void plat_text_input(bool is_on) {
    if (!s_window) return;
    if (is_on) SDL_StartTextInput(s_window);
    else SDL_StopTextInput(s_window);
}
static void tell_letters(const char* utf8) {
    while (const Uint32 letter = SDL_StepUTF8(&utf8, nullptr)) chat_letter(letter);
}
#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL Java_it_tbonline_battles_BattleActivity_nativeScreenEdges(JNIEnv*, jclass, jint left, jint top, jint right, jint bottom) {
    screen_edges_are({left, top, right, bottom});
}
#endif

// Android's own answer has the corners in it, which SDL's for that system has not (BattleActivity.java)
static void safe_area_event() {
#ifdef SDL_PLATFORM_IOS
    SDL_Rect safe;
    int w = 0, h = 0;
    if (!s_window || !SDL_GetWindowSafeArea(s_window, &safe) || !SDL_GetWindowSize(s_window, &w, &h)) return;
    const float d = SDL_GetWindowPixelDensity(s_window); // from points
    const auto pixels = [&](int points) { return (int)((float)points * d); };
    screen_edges_are({pixels(safe.x), pixels(safe.y), pixels(w - safe.x - safe.w), pixels(h - safe.y - safe.h)});
#endif
}

static void finger_event(const SDL_TouchFingerEvent& f, touch_pad::Finger what) {
    if (!touch_pad::A_PHONE) return;
    int w = 0, h = 0;
    if (s_window) SDL_GetWindowSizeInPixels(s_window, &w, &h);
    touch_pad::finger((long long)f.fingerID, what, (int)(f.x * (float)w), (int)(f.y * (float)h));
}

static void handle_event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: platform_request_quit(); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: s_focus = true; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: s_focus = false; break;
    // full screen entered or left some other way (the title bar's button on macOS, a window manager's key)
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: // also when the system switched it (macOS: the green button, the menu)
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
        s_fullscreen = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
        g_settings.display = s_fullscreen ? s_full_mode : DISPLAY_WINDOW; // saved at exit, like the game's own switch
        break;
    case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED: safe_area_event(); break;
    case SDL_EVENT_KEYMAP_CHANGED: map_keys(); break;
    case SDL_EVENT_MOUSE_WHEEL: { // whole notches; a touchpad's small steps add up to them
        static float acc = 0;
        acc += e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
        const int n = (int)acc;
        acc -= (float)n;
#ifdef __APPLE__ // where Ctrl and the wheel may be the system's own zoom
        const SDL_Keymod ctrl = SDL_KMOD_CTRL | SDL_KMOD_GUI;
#else
        const SDL_Keymod ctrl = SDL_KMOD_CTRL;
#endif
        platform_mouse_wheel(n, (SDL_GetModState() & ctrl) != 0);
        break;
    }
    case SDL_EVENT_FINGER_DOWN: finger_event(e.tfinger, touch_pad::Finger::DOWN); break;
    case SDL_EVENT_FINGER_MOTION: finger_event(e.tfinger, touch_pad::Finger::MOVED); break;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: finger_event(e.tfinger, touch_pad::Finger::UP); break;
    case SDL_EVENT_TEXT_INPUT: tell_letters(e.text.text); break;
    case SDL_EVENT_KEY_DOWN:
        if (chat_key_down(key_by_sdl(e.key.key), e.key.repeat) || e.key.repeat) break;
        if (e.key.key == SDLK_AC_BACK && touch_pad::A_PHONE) { touch_pad::back(); break; }
        if (e.key.key == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT)) { platform_toggle_fullscreen(); break; }
        if (e.key.key >= SDLK_F1 && e.key.key <= SDLK_F12) hotkey((int)(e.key.key - SDLK_F1) + 1, (e.key.mod & SDL_KMOD_SHIFT) != 0);
        break;
    default: gamepad_event(e); break;
    }
}

bool platform_pump_messages() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) handle_event(e);
    return !platform_quit_requested();
}

#ifdef __ANDROID__
// Another app has the screen in the middle of a battle: nothing is heard, and a battle without others waits for the player
static void wait_while_unseen() {
    const bool away = s_window && !battle_activity::seen() && !(SDL_GetWindowFlags(s_window) & SDL_WINDOW_HIDDEN);
    static bool was;
    if (away != was) platform_audio_mute(was = away);
    if (!away || netplay_active()) return;
    while (!battle_activity::seen() && !platform_quit_requested()) SDL_WaitEventTimeout(nullptr, 200);
    platform_audio_mute(was = false);
}
#else
static void wait_while_unseen() {}
#endif

bool platform_pump() {
    platform_pump_messages();
    wait_while_unseen();
    poll_input();
    platform_quit_if_requested();
    return true;
}

// ---------------------------------------------------------------- presentation
// with the GPU presenter (sdl_present.cpp) it goes to the window like the hardware renderer's pictures, otherwise (no GPU) only
// screenshots are taken
void platform_present_image(const u32* rgba, int w, int h, int stride, bool enabled) {
    if (!sdl_present_image(rgba, w, h, stride, enabled)) {
        if (shot_due()) shot_save((const u8*)rgba, w, h, stride * 4);
        g_present_wait = 0;
    }
    platform_frame_pace();
    platform_pump();
}

void platform_reshow(bool shot) { sdl_reshow(shot); }

Renderer* renderer_create_hardware() {
    Renderer* r = renderer_create_sdlgpu();
    if (!r) plog("gpu: no hardware renderer\n");
    return r;
}
// SDL GPU does not report video memory: the FPS counter leaves it out
int graphics_memory_mb() {
    int most = 0; // Linux, the driver of AMD's cards: of several cards, the one with the most
    for (int card = 0; card < 8; card++) {
        const std::string path = "/sys/class/drm/card" + std::to_string(card) + "/device/mem_info_vram_total";
        FILE* const file = fopen(path.c_str(), "r");
        if (!file) continue;
        unsigned long long bytes = 0;
        if (fscanf(file, "%llu", &bytes) == 1) most = std::max(most, (int)(bytes >> 20));
        fclose(file);
    }
    return most;
}
int present_vram_mb() { return -1; }
double sdl_vram_budget() { return 0; }
const char* present_backend() { return sdl_backend(); }

void platform_show_window() {
    if (!s_window) return;
#ifdef __ANDROID__
    battle_activity::to_front();
#endif
    SDL_ShowWindow(s_window);
    SDL_RaiseWindow(s_window);
    sdl_present_window();
    if (g_settings.display != DISPLAY_WINDOW) { // fullscreen waited for the window to show
        s_full_mode = g_settings.display;
        set_fullscreen(true);
    }
}

void platform_hide_window() {
    if (!s_window) return;
    if (g_settings.display != DISPLAY_WINDOW) set_fullscreen(false); // it comes back as it was (platform_show_window)
    SDL_HideWindow(s_window);
#ifdef __ANDROID__
    battle_activity::behind_the_launcher();
#endif
}

void platform_hold_frame() {
    sdl_submit(false); // the frame's drawing goes to the GPU as a present would send it
    platform_frame_pace();
    platform_pump();
}

// ---------------------------------------------------------------- crash and hang reports (debugging aids)
u32 g_watch_lo, g_watch_len;
extern u64 g_dbg_frames;

int platform_private_mb() {
#ifdef __linux__
    FILE* f = fopen("/proc/self/status", "r");
    if (!f) return 0;
    char line[256];
    long kb = 0;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "RssAnon: %ld kB", &kb) == 1) break;
    fclose(f);
    return (int)(kb >> 10);
#elif defined(__APPLE__)
    task_vm_info_data_t vi;
    mach_msg_type_number_t cnt = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&vi, &cnt) != KERN_SUCCESS) return 0;
    return (int)(vi.phys_footprint >> 20);
#else
    return 0;
#endif
}

#ifdef OWN_CRASH_REPORTS
// opened before the handlers are installed: a signal handler must not allocate or build a path
static int s_log_fd = -1;
static int log_fd() { return s_log_fd >= 0 ? s_log_fd : 2; }
// the native frames have the names of the functions (linked with -rdynamic)
static void write_stack(int fd) {
    void* f[48];
    int n = backtrace(f, 48);
    backtrace_symbols_fd(f, n, fd);
    char buf[200];
    int len = snprintf(buf, sizeof buf, "  cpu: ra=%08X sp=%08X v0=%08X a0=%08X a1=%08X frame=%llu\n", g_cpu.r[31], g_cpu.r[29],
                       g_cpu.r[2], g_cpu.r[4], g_cpu.r[5], (unsigned long long)g_dbg_frames);
    if (len > 0 && write(fd, buf, (size_t)len) < 0) {}
}
static pthread_t s_main_thread;
static void on_stack_request(int) { write_stack(log_fd()); }
static void on_crash(int sig) {
    char buf[64];
    int len = snprintf(buf, sizeof buf, "CRASH: signal %d\n", sig);
    int fd = log_fd();
    if (len > 0 && write(fd, buf, (size_t)len) < 0) {}
    write_stack(fd);
    _Exit(1);
}
#endif

void platform_log_stack_here() {
#ifdef OWN_CRASH_REPORTS
    write_stack(log_fd());
#endif
}

void watch_hit(u32 a, u32 v, int size) {
    static const long long from = getenv("TB_WATCH_FROM") ? atoll(getenv("TB_WATCH_FROM")) : 0; // from that vblank on
    if ((long long)g_dbg_frames < from) return;
    static int hits = 0;
    if (++hits > 20) return;
    plog("watch: write%d %08X = %08X (frame %llu, ra=%08X sp=%08X)\n", size * 8, a, v, (unsigned long long)g_dbg_frames, g_cpu.r[31], g_cpu.r[29]);
    platform_log_stack_here();
}

static std::atomic<u32> s_alive; // platform_watchdog_alive
void platform_watchdog_alive() { s_alive.fetch_add(1, std::memory_order_relaxed); }

static void watchdog() {
    u64 last_frames = 0;
    u32 last_alive = 0;
    int stuck = 0;
    bool dumped = false;
    for (;;) {
        SDL_Delay(1000);
        // progress = frames advance, or a wait on purpose goes round (netplay waiting
        // for a player logs that itself; a wait that hangs stops going round, and then this still fires)
        const u32 alive = s_alive.load(std::memory_order_relaxed);
        bool moving = g_dbg_frames != last_frames || alive != last_alive;
        last_frames = g_dbg_frames;
        last_alive = alive;
        if (moving) {
            if (dumped) plog("watchdog: frames again after %d s\n", stuck);
            stuck = 0;
            dumped = false;
            continue;
        }
        stuck++;
        if (stuck < 3 || dumped) continue;
        dumped = true;
        plog("watchdog: no frame for 3 s, main thread stack:\n");
#ifdef OWN_CRASH_REPORTS
        pthread_kill(s_main_thread, SIGUSR1);
#endif
    }
}

void platform_start_watchdog() {
    if (const char* w = getenv("TB_WATCH")) {
        unsigned lo = 0, len = 4;
        sscanf(w, "%x:%x", &lo, &len);
        g_watch_lo = lo & RAM_MASK;
        g_watch_len = len;
        plog("watching writes to %06X..%06X\n", g_watch_lo, g_watch_len + g_watch_lo);
    }
#ifdef OWN_CRASH_REPORTS
    s_main_thread = pthread_self();
    {
        const std::string p = getenv("TB_LOG") ? getenv("TB_LOG") : g_base_dir + "teambuddies.log";
        s_log_fd = open(p.c_str(), O_WRONLY | O_APPEND | O_CREAT | O_CLOEXEC, 0644);
    }
    // glibc's first backtrace() loads libgcc, which allocates: in a handler that interrupts an allocation it would wait for ever
    void* first[1];
    backtrace(first, 1);
    signal(SIGUSR1, on_stack_request);
    for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) signal(sig, on_crash);
#endif
    std::thread(watchdog).detach();
}

// ---------------------------------------------------------------- init
bool platform_init() {
    const bool hidden = hidden_run();
    // test harness: hidden runs never open a window (the offscreen driver needs no display) and have no sound
    if (hidden) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight"); // on a phone: never upright
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0"); // it goes on behind the launcher, and a match online behind anything
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); // it opens the battle's menu
    if (touch_pad::A_PHONE) SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); // a finger is the touch pad's, not a mouse that shoots
    g_gamepad_events_external = true;
    gamepad_init();
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        plog("sdl: %s\n", SDL_GetError());
        return false;
    }
    plog("sdl: %d.%d.%d, video %s\n", SDL_VERSIONNUM_MAJOR(SDL_GetVersion()), SDL_VERSIONNUM_MINOR(SDL_GetVersion()),
         SDL_VERSIONNUM_MICRO(SDL_GetVersion()), SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "?");
#ifdef __ANDROID__
    battle_activity::start();
#endif
    map_keys();
    if (!hidden) {
        s_window = SDL_CreateWindow("Team Buddies", g_settings.window_w, g_settings.window_h,
                                    SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (launcher_background() ? SDL_WINDOW_HIDDEN : 0));
        if (!s_window) { plog("sdl: no window (%s)\n", SDL_GetError()); return false; }
        if (!tb_set_app_icon(s_window)) plog("sdl: no window icon (%s)\n", SDL_GetError());
        // a window larger than the screen's free area (a 1600 x 900 window on a 1440 x 900 laptop) gets smaller,
        // in the same shape, with room for its title bar; the ini keeps the size asked for
        SDL_Rect area;
        if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(s_window), &area) && area.w > 0 && area.h > 64) {
            const int w = g_settings.window_w, h = g_settings.window_h;
            const double k = std::min({1.0, (double)area.w / w, (double)(area.h - 48) / h});
            if (k < 1.0) {
                const int fw = std::max(320, (int)(w * k)), fh = std::max(240, (int)(h * k));
                SDL_SetWindowSize(s_window, fw, fh);
                SDL_SetWindowPosition(s_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
                plog("sdl: window %dx%d does not fit the screen (%dx%d free): %dx%d\n", w, h, area.w, area.h, fw, fh);
            }
        }
    } else {
        plog("hidden test run: no window, no sound\n");
    }
    sdl_present_init(); // the GPU device and the window's swapchain; without one, frames are only screenshots
    if (!hidden && g_settings.display != DISPLAY_WINDOW && !launcher_background()) {
        s_full_mode = g_settings.display;
        set_fullscreen(true);
    }
#ifdef __ANDROID__
    if (launcher_background()) battle_activity::behind_the_launcher(); // the window is made: it is what needed the screen
#endif
    audio_output_open();
    wide_picture::is_on = g_settings.widescreen;
    return true;
}
