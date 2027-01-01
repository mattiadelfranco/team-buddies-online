// main_linux.cpp - TeamBuddiesLauncher on Linux and macOS: an SDL3 window with the launcher's own title bar (drawn by
// ui_soft.cpp), and the system calls of plat.h on POSIX; the launcher itself is app.cpp, shared with Windows.
#include "launcher/boot/install.h"
#include "sdl_system.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "shared/keys.h"
#include "shared/settings.h"
#include "launcher/ui/window_size.h"
#include "launcher/ui/ui.h"
#include "shared/platform_compat.h"
#include "shared/sdl/app_icon.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <climits>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <spawn.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

extern char** environ;
using sdl_system::dirty;
using sdl_system::running;
using sdl_system::window;

static const float kTitleH = 36; // DIPs

static float s_scale = 1, s_density = 1; // DIPs to pixels; window coordinates to pixels
static float s_screen_scale = 1, s_zoom = 1; // s_scale's parts: the screen's, and the window's own when it does not fill it (fit_window)
static unsigned long long s_resized_at;  // the size changed then and is not written yet, 0: it is
static int s_fit_w, s_fit_h;             // the size fit_window gave it: not the player's
static void fit_window(bool first);
static bool fullscreen() { return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN); }
static bool s_hidden;
static unsigned long long s_last_frame;
static Uint32 s_ev_show; // opened again
static int s_lock = -1;            // single instance: a flock held while running

// ---------------------------------------------------------------- plat.h
namespace plat {
const wchar_t* const kGameExe = L"TeamBuddies";
#ifdef __APPLE__
const wchar_t* const kSystem = L"macOS";
#else
const wchar_t* const kSystem = L"Linux";
#endif

void minimize() { if (window) SDL_MinimizeWindow(window); }
// full screen counts: the window fills its screen, and the title bar's button takes it back from there
bool maximized() { return window && (SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN)); }
void fullscreen(bool on) {
    if (window && on != ::fullscreen()) SDL_SetWindowFullscreen(window, on);
    dirty = true;
}
void size_changed() { if (window) fit_window(false); }
void maximize() {
    if (!window) return;
    if (::fullscreen()) app_fullscreen(false);
    else if (maximized()) SDL_RestoreWindow(window);
    else SDL_MaximizeWindow(window);
}
void close() {
    if (app_can_close()) running = false;
}
void screen_modes(int& desk_w, int& desk_h, std::vector<std::pair<int, int>>& sizes) {
    const SDL_DisplayID d = SDL_GetPrimaryDisplay();
    if (!d) return;
    if (const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(d)) {
        desk_w = (int)std::lround(m->w * m->pixel_density);
        desk_h = (int)std::lround(m->h * m->pixel_density);
    }
    int n = 0;
    if (SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(d, &n)) {
        for (int i = 0; i < n; i++) {
            std::pair<int, int> z = {(int)std::lround(modes[i]->w * modes[i]->pixel_density), (int)std::lround(modes[i]->h * modes[i]->pixel_density)};
            if (z.first < 640 || z.second < 480 || z == std::make_pair(desk_w, desk_h) || std::find(sizes.begin(), sizes.end(), z) != sizes.end())
                continue;
            sizes.push_back(z);
        }
        SDL_free(modes);
    }
    std::sort(sizes.begin(), sizes.end(), [](const auto& a, const auto& b) { return a > b; }); // widest first
}

static std::string file_url(const std::wstring& path) {
    static const char hexd[] = "0123456789ABCDEF";
    std::string u = "file://";
    for (unsigned char c : to_utf8(path)) {
        if (isalnum(c) || strchr("/-._~", c)) u += (char)c;
        else { u += '%'; u += hexd[c >> 4]; u += hexd[c & 15]; }
    }
    return u;
}
void open_folder(const std::wstring& dir) { SDL_OpenURL(file_url(dir).c_str()); }
static bool spawn(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args, pid_t& pid, int& err) {
    const std::string e = to_utf8(exe), d = to_utf8(dir);
    std::vector<char*> argv = {const_cast<char*>(e.c_str())};
    for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addchdir_np(&fa, d.c_str());
    err = posix_spawn(&pid, e.c_str(), &fa, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    return err == 0;
}
static std::atomic<pid_t> s_game_pid{0};
void stop_game() {
    if (const pid_t pid = s_game_pid) kill(pid, SIGKILL);
}
bool start_game(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args, std::wstring& err,
                bool hide) {
    pid_t pid = 0;
    int e = 0;
    if (!spawn(exe, dir, args, pid, e)) {
        err = from_utf8(strerror(e));
        return false;
    }
    if (hide) hide_window();
    s_game_pid = pid;
    std::thread([pid] {
        siginfo_t si;
        while (waitid(P_PID, (id_t)pid, &si, WEXITED | WNOWAIT) < 0 && errno == EINTR) {}
        s_game_pid = 0; // before its number is free for another program
        int st = 0;
        while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
        post(MSG_GAME_EXITED, WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : 1);
    }).detach();
    return true;
}
void hide_window() {
    if (window) SDL_HideWindow(window);
    s_hidden = true;
}
int run_wait(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args) {
    pid_t pid = 0;
    int e = 0, st = 0;
    if (!spawn(exe, dir, args, pid, e)) return -1;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
// bg_*: the process is the leader of its own group, so stopping it ends what it started too (prepare.py's renders)
static std::map<pid_t, int> s_bg_ended;   // exit codes of the ones reaped and not yet forgotten
long long bg_start(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args,
                   const std::vector<std::string>& env, const std::wstring& log) {
    const std::string e = to_utf8(exe), d = to_utf8(dir), l = to_utf8(log);
    std::vector<char*> argv = {const_cast<char*>(e.c_str())};
    for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    std::vector<std::string> keep;
    for (char** p = environ; *p; p++) {
        const std::string v = *p;
        bool replaced = false;
        for (const std::string& x : env) replaced |= v.compare(0, x.find('=') + 1, x, 0, x.find('=') + 1) == 0;
        if (!replaced) keep.push_back(v);
    }
    keep.insert(keep.end(), env.begin(), env.end());
    std::vector<char*> envp;
    for (std::string& v : keep) envp.push_back(&v[0]);
    envp.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addchdir_np(&fa, d.c_str());
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, l.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&fa, 1, 2);
    posix_spawnattr_t at;
    posix_spawnattr_init(&at);
    posix_spawnattr_setflags(&at, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&at, 0);
    pid_t pid = 0;
    const int err = posix_spawn(&pid, e.c_str(), &fa, &at, argv.data(), envp.data());
    posix_spawnattr_destroy(&at);
    posix_spawn_file_actions_destroy(&fa);
    return err == 0 ? (long long)pid : 0;
}
bool bg_running(long long h, int* code) {
    if (code) *code = -1;
    if (h <= 0) return false;
    const pid_t pid = (pid_t)h;
    auto it = s_bg_ended.find(pid);
    if (it == s_bg_ended.end()) {
        int st = 0;
        const pid_t r = waitpid(pid, &st, WNOHANG);
        if (r == 0) return true;
        it = s_bg_ended.emplace(pid, r == pid && WIFEXITED(st) ? WEXITSTATUS(st) : -1).first;
    }
    if (code) *code = it->second;
    return false;
}
void bg_stop(long long h) {
    if (h <= 0) return;
    const pid_t pid = (pid_t)h;
    if (bg_running(h)) {
        kill(-pid, SIGTERM);
        for (int i = 0; i < 50 && bg_running(h); i++) usleep(20000);
        if (bg_running(h)) { kill(-pid, SIGKILL); bg_running(h); }
    }
    kill(-pid, SIGTERM); // what it started and left behind
    s_bg_ended.erase(pid);
}
void show_window() {
    s_hidden = false;
    if (window) { SDL_ShowWindow(window); SDL_RaiseWindow(window); }
    dirty = true;
}
void game_ended() { show_window(); }
bool restart_updated(const std::wstring& dir) {
    if (s_lock >= 0) { ::close(s_lock); s_lock = -1; } // or the new one would find this one still running
    pid_t pid = 0;
    int e = 0;
    return spawn(dir + L"TeamBuddiesLauncher", dir, {"--updated"}, pid, e);
}
void quit() { running = false; }
} // namespace plat

// ---------------------------------------------------------------- window
static float dip(float window_coord) { return window_coord * s_density / s_scale; }

static SDL_HitTestResult SDLCALL hit_test(SDL_Window*, const SDL_Point* p, void*) {
    const float x = dip((float)p->x), y = dip((float)p->y);
#ifndef __APPLE__ // there the system has the border of a resizable window
    if (!plat::maximized()) {
        static const SDL_HitTestResult k_side[3][3] = {
            {SDL_HITTEST_RESIZE_TOPLEFT, SDL_HITTEST_RESIZE_TOP, SDL_HITTEST_RESIZE_TOPRIGHT},
            {SDL_HITTEST_RESIZE_LEFT, SDL_HITTEST_NORMAL, SDL_HITTEST_RESIZE_RIGHT},
            {SDL_HITTEST_RESIZE_BOTTOMLEFT, SDL_HITTEST_RESIZE_BOTTOM, SDL_HITTEST_RESIZE_BOTTOMRIGHT}};
        const winsize::Side s = winsize::side(x, y, ui::W, ui::H);
        if (s.x || s.y) return k_side[s.y + 1][s.x + 1];
    }
#endif
    return y < kTitleH && x < ui::W - winsize::kTitleButtons && !fullscreen() ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

// before each picture: the automatic size draws a window that fills its screen larger, as much as fits (window_size.h)
static void zoom_window() {
    float zoom = s_zoom;
    if (g_settings.launcher_size == LAUNCHER_SIZE_AUTO && plat::maximized()) {
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        const float k = s_density / s_screen_scale;
        zoom = winsize::filled_zoom((float)w * k, (float)h * k, zoom);
    }
    s_scale = s_screen_scale * zoom;
    ui::set_dpi(96 * s_scale);
}

// the window for the screen it is on: at the size it was left at (window_size.h)
static void fit_window(bool first) {
    const float sc = SDL_GetWindowDisplayScale(window), dn = SDL_GetWindowPixelDensity(window);
    s_screen_scale = sc > 0 ? sc : 1;
    s_density = dn > 0 ? dn : 1;
    SDL_Rect work = {};
    SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &work);
    const float k = s_density / s_screen_scale;
    const winsize::Fit f = winsize::fit((float)work.w * k, (float)work.h * k, (float)g_settings.launcher_width, (float)g_settings.launcher_height,
                                        g_settings.launcher_size);
    s_zoom = f.zoom;
    s_scale = s_screen_scale * s_zoom; // the least size and the window's are in this one, whatever zoom_window makes of it
    const auto units = [](float dips) { return (int)std::lround(dips * s_scale / s_density); };
    SDL_SetWindowMinimumSize(window, units(winsize::kMinW), units(winsize::kMinH));
    s_fit_w = units(f.w);
    s_fit_h = units(f.h);
    if (!plat::maximized()) SDL_SetWindowSize(window, s_fit_w, s_fit_h);
    if (first) SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    if (first && g_settings.launcher_maximized) SDL_MaximizeWindow(window);
    if (first && g_settings.launcher_fullscreen) SDL_SetWindowFullscreen(window, true);
    zoom_window();
    dirty = true;
}

static void keep_size() { // the size as the player left it, once they are done with it
    s_resized_at = 0;
    if (fullscreen()) return; // the screen's size is not the window's
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    const bool max = plat::maximized(), ours = std::abs(w - s_fit_w) <= 1 && std::abs(h - s_fit_h) <= 1;
    if (max || !ours) app_window_size((int)std::lround(dip((float)w)), (int)std::lround(dip((float)h)), max);
    else app_window_size(g_settings.launcher_width, g_settings.launcher_height, false);
}

// while the border is dragged the system may keep the event loop to itself (macOS): the picture follows from here
static bool SDLCALL live_resize(void*, SDL_Event* e) {
    if (e->type == SDL_EVENT_WINDOW_EXPOSED && e->window.data1 && !s_hidden) { zoom_window(); app_draw(); }
    return true;
}

static void handle(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: plat::close(); break;
    case SDL_EVENT_DROP_FILE: // a file dragged onto the window: a custom level (.tbmap) or the disc
        if (e.drop.data) app_file_dropped(plat::from_utf8(e.drop.data));
        dirty = true;
        break;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_MAXIMIZED:
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
    case SDL_EVENT_WINDOW_RESIZED: s_resized_at = SDL_GetTicks(); dirty = true; break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: dirty = true; break;
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: fit_window(false); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: app_activated(); break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: ui::in.mx = ui::in.my = -1; dirty = true; break;
    case SDL_EVENT_KEY_DOWN:
        if (e.key.key == SDLK_F11 && !e.key.repeat) {
            if (!app_key_capture(key_by_sdl(SDLK_F11), false)) app_fullscreen(!fullscreen());
            dirty = true;
        } else sdl_system::event(e, dip(1));
        break;
    default:
        if (e.type == s_ev_show) SDL_RestoreWindow(window), SDL_RaiseWindow(window);
        else sdl_system::event(e, dip(1));
        break;
    }
}

// one launcher at a time, whose lock tools/appimage/AppRun looks at too (the updater's test harness has its own, next to one the player may have open)
static std::string lock_path() {
    const char* rt = getenv("XDG_RUNTIME_DIR");
    std::string path = rt && *rt ? std::string(rt) : std::string("/tmp");
    path += getenv("TB_UPDATE_SERVER") ? "/TeamBuddiesLauncherTest" : "/" INSTALL_LAUNCHER;
    if (!(rt && *rt)) path += "-" + std::to_string(getuid());
    return path;
}

static bool lock_instance() {
    const int fd = open((lock_path() + ".lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0) return true; // can't tell: run
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) { ::close(fd); return false; }
    s_lock = fd;
    return true;
}

// a launcher started while this one is open sends a byte here, and this one's window comes to the front
static bool show_address(sockaddr_un& a) {
    const std::string path = lock_path() + ".show";
    if (path.size() >= sizeof a.sun_path) return false;
    a.sun_family = AF_UNIX;
    memcpy(a.sun_path, path.c_str(), path.size() + 1);
    return true;
}

static bool show_other_instance() {
    sockaddr_un a{};
    const int fd = show_address(a) ? socket(AF_UNIX, SOCK_DGRAM, 0) : -1;
    if (fd < 0) return false;
    const bool ok = sendto(fd, "", 1, 0, (const sockaddr*)&a, sizeof a) == 1;
    ::close(fd);
    return ok;
}

static void listen_for_show() {
    sockaddr_un a{};
    const int fd = s_lock >= 0 && show_address(a) ? socket(AF_UNIX, SOCK_DGRAM, 0) : -1;
    if (fd < 0) return;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    unlink(a.sun_path); // left by a launcher that crashed: this one holds the lock
    if (bind(fd, (const sockaddr*)&a, sizeof a) != 0) { ::close(fd); return; }
    chmod(a.sun_path, 0600);
    std::thread([fd] {
        char c;
        while (recv(fd, &c, 1, 0) >= 0 || errno == EINTR) {
            SDL_Event e{};
            e.type = s_ev_show;
            SDL_PushEvent(&e);
        }
    }).detach();
}

int main(int argc, char** argv) {
    signal(SIGPIPE, SIG_IGN);
    const char* shot_dir = getenv("TB_LAUNCHER_SHOTS");
    if (!shot_dir && !lock_instance()) {
        if (show_other_instance()) return 0;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Team Buddies", "The Team Buddies launcher is already open.", nullptr);
        return 0;
    }
    char exe[PATH_MAX];
    const long n = tb_exe_path(exe, sizeof exe - 1); // /proc/self/exe on Linux, the real path on macOS
    std::string dir = n > 0 ? std::string(exe, (size_t)n) : std::string(argv[0]);
    dir.erase(dir.find_last_of('/') + 1);
    if (dir.empty()) dir = "./";
    AppStart st;
    st.dir = plat::from_utf8(dir);
    st.ini = getenv("TB_INI") ? getenv("TB_INI") : dir + "teambuddies.ini";
    if (const char* cd = getenv("TB_CARD_DIR")) st.card_dir = plat::from_utf8(cd);
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--updated")) st.updated = true;

    SDL_SetHint(SDL_HINT_APP_NAME, "Team Buddies");
    SDL_SetAppMetadata("Team Buddies", nullptr, "io.github.lostthecodeinside.TeamBuddies");
#ifdef __APPLE__ // the window is not key again after the disc sheet closes; without this the next click only focuses it
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
#endif
    if (shot_dir) { // test harness: every page to PNGs, no window
        SDL_Init(0);
        app_init(st);
        if (!ui::init(nullptr)) return 1;
        std::string d = shot_dir;
        if (d.empty() || d.back() != '/') d += '/';
        app_shots(plat::from_utf8(d));
        ui::shutdown();
        app_shutdown();
        return ui::reach_failed() ? 1 : 0; // TB_LAUNCHER_REACH: a screen has something the arrows do not reach
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        fprintf(stderr, "TeamBuddiesLauncher: no display (%s)\n", SDL_GetError());
        return 1;
    }
    sdl_system::events_start();
    s_ev_show = SDL_RegisterEvents(1);
    app_init(st);
    window = SDL_CreateWindow("Team Buddies", (int)winsize::kMinW, (int)winsize::kMinH, SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window || !ui::init(window)) {
        fprintf(stderr, "TeamBuddiesLauncher: couldn't open the window (%s)\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    tb_set_app_icon(window); // cosmetic: the window opens with the default icon if it fails
    fit_window(true);
    SDL_SetWindowHitTest(window, hit_test, nullptr);
    SDL_AddEventWatch(live_resize, nullptr);
    SDL_ShowWindow(window);
    listen_for_show();
    app_start();
    while (running) {
        unsigned long long now = SDL_GetTicks();
        long long wait = sdl_system::timers_wait();
        const unsigned long long frame_ms = 1000 / (unsigned long long)std::clamp(plat::monitor_hz(), 30, 240);
        if (s_resized_at) wait = wait < 0 ? 500 : std::min(wait, 500LL);
        if (dirty && !s_hidden) {
            const long long left = (long long)(s_last_frame + frame_ms) - (long long)now;
            wait = wait < 0 ? std::max(0LL, left) : std::min(wait, std::max(0LL, left));
        }
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, (Sint32)std::min(wait, 1000000LL))) {
            handle(e);
            while (running && SDL_PollEvent(&e)) handle(e);
        }
        sdl_system::run_timers();
        now = SDL_GetTicks();
        if (s_resized_at && now >= s_resized_at + 500) keep_size();
        if (running && dirty && !s_hidden && now >= s_last_frame + frame_ms) {
            dirty = false;
            s_last_frame = now;
            zoom_window();
            app_draw(); // ui::end_frame marks the next frame while something animates
        }
    }
    if (s_resized_at) keep_size();
    SDL_RemoveEventWatch(live_resize, nullptr);
    ui::shutdown(); // the renderer before its window
    SDL_DestroyWindow(window);
    app_shutdown();
    if (s_lock >= 0) ::close(s_lock);
    return 0;
}
