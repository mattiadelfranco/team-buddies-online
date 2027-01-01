// sdl_system.cpp - see sdl_system.h: what plat.h asks for that SDL and POSIX answer alike on every one of these systems.
#include "sdl_system.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/ui.h"
#include "launcher/ui/words.h"
#include "shared/keys.h"
#include "shared/phone.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

// CHANGELOG.md, in .rodata (build.sh / build_mac.sh pass TB_CHANGELOG)
#ifdef __APPLE__ // Mach-O: read-only data is __TEXT,__const and C names carry a leading underscore
__asm__(".section __TEXT,__const\n.p2align 4\n.globl _tb_changelog\n.private_extern _tb_changelog\n_tb_changelog:\n.incbin \"" TB_CHANGELOG
        "\"\n.globl _tb_changelog_end\n.private_extern _tb_changelog_end\n_tb_changelog_end:\n.byte 0\n.previous\n");
#else
__asm__(".section .rodata\n.balign 16\n.globl tb_changelog\n.hidden tb_changelog\ntb_changelog:\n.incbin \"" TB_CHANGELOG
        "\"\n.globl tb_changelog_end\n.hidden tb_changelog_end\ntb_changelog_end:\n.byte 0\n.previous\n");
#endif
extern "C" const char tb_changelog[], tb_changelog_end[];

namespace sdl_system {
SDL_Window* window;
bool running = true, dirty = true;
std::string (*to_file)(const std::string& chosen);
} // namespace sdl_system
using namespace sdl_system;

static Uint32 s_ev_app, s_ev_file; // posted app messages; a file dialog's answer
static std::mutex s_chosen_mutex;
static std::string s_chosen;       // the file picked (s_ev_file), "" if the dialog failed (then s_dialog_error)
static std::string s_dialog_error;
static std::atomic<bool> s_dialog_open{false};
static float s_to_dips = 1;        // window coordinates, as the last event had it
static std::atomic<int> s_dialog_kind{0};   // what the dialog picks: 0 the disc, 1 a custom level (.tbmap)
struct Timer { int ms; unsigned long long next; };
static std::map<int, Timer> s_timers;

// ---------------------------------------------------------------- plat.h
namespace plat {
const wchar_t kSep = L'/';

std::wstring from_utf8(const std::string& s) {
    std::wstring w;
    w.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        unsigned cp = 0xFFFD;
        int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n == 1) cp = c;
        else if (n && i + n <= s.size()) {
            cp = c & (0x7F >> n);
            for (int k = 1; k < n; k++) {
                const unsigned char d = (unsigned char)s[i + k];
                if ((d >> 6) != 2) { n = k; cp = 0xFFFD; break; }
                cp = cp << 6 | (d & 0x3F);
            }
            // overlong forms, surrogates and what is past Unicode are not text
            if (cp != 0xFFFD && ((n == 2 && cp < 0x80) || (n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)))
                cp = 0xFFFD;
        } else n = 1;
        w += (wchar_t)cp;
        i += n;
    }
    return w;
}

std::string to_utf8(const std::wstring& w) {
    std::string s;
    s.reserve(w.size());
    for (wchar_t wc : w) {
        unsigned c = (unsigned)wc;
        if (c > 0x10FFFF || (c >= 0xD800 && c < 0xE000)) c = 0xFFFD;
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 0x3F)); }
        else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
        else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | ((c >> 12) & 0x3F)); s += (char)(0x80 | ((c >> 6) & 0x3F)); s += (char)(0x80 | (c & 0x3F)); }
    }
    return s;
}

// the game opens the ini's paths as they are (UTF-8 on any current system)
std::wstring from_ini_path(const std::string& s) { return from_utf8(s); }
bool to_ini_path(const std::wstring& w, std::string& out) {
    for (wchar_t c : w)
        if (c < 0x20 || c == 0x7F || c == 0xFFFD) return false; // a line break can't be in the ini; U+FFFD: not a real name
    out = to_utf8(w);
    return !out.empty();
}

FileInfo file_info(const std::wstring& path) {
    FileInfo f;
    struct stat st;
    if (stat(to_utf8(path).c_str(), &st) != 0) return f;
    f.exists = true;
    f.dir = S_ISDIR(st.st_mode);
    f.size = (long long)st.st_size;
    f.mtime = (long long)st.st_mtime;
    return f;
}

std::vector<std::wstring> list_files(const std::wstring& dir, const std::wstring& suffix) {
    std::vector<std::wstring> v;
    const std::string d = to_utf8(dir), suf = to_utf8(suffix);
    DIR* dp = opendir(d.c_str());
    if (!dp) return v;
    while (struct dirent* e = readdir(dp)) {
        const std::string n = e->d_name;
        if (n.size() <= suf.size() || strcasecmp(n.c_str() + n.size() - suf.size(), suf.c_str()) != 0) continue;
        struct stat st;
        if (stat((d + n).c_str(), &st) == 0 && S_ISREG(st.st_mode)) v.push_back(from_utf8(n));
        if (v.size() > 4096) break; // bounded
    }
    closedir(dp);
    return v;
}

FILE* open_file(const std::wstring& path, const char* mode) {
    return fopen(to_utf8(path).c_str(), (std::string(mode) + "e").c_str()); // e: not inherited by the game
}

bool write_secret(const std::wstring& path, const std::string& text) {
    const std::string p = to_utf8(path), part = p + ".part";
    ::unlink(part.c_str());
    const int fd = ::open(part.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return false;
    const bool ok = ::write(fd, text.data(), text.size()) == (ssize_t)text.size();
    ::close(fd);
    if (ok && ::rename(part.c_str(), p.c_str()) == 0) return true;
    ::unlink(part.c_str());
    return false;
}
std::string read_secret(const std::wstring& path) {
    std::string s;
    if (FILE* f = open_file(path, "rb")) {
        char b[1024];
        s.assign(b, fread(b, 1, sizeof b, f));
        fclose(f);
    }
    return s;
}
void make_dirs(const std::wstring& dir) {
    const std::string d = to_utf8(dir);
    for (size_t i = 1; i <= d.size(); i++)
        if (i == d.size() || d[i] == '/') mkdir(d.substr(0, i).c_str(), 0755);
}

long long now_seconds() { return (long long)time(nullptr); }

std::string changelog() { return std::string(tb_changelog, tb_changelog_end); }

unsigned long long ticks_ms() { return SDL_GetTicks(); }
void redraw() { dirty = true; }
void set_timer(int id, int ms) { s_timers[id] = {std::max(ms, 1), SDL_GetTicks() + (unsigned)std::max(ms, 1)}; }
void kill_timer(int id) { s_timers.erase(id); }
void post(int msg, int arg) {
    SDL_Event e = {};
    e.type = s_ev_app;
    e.user.code = msg;
    e.user.data1 = (void*)(intptr_t)arg;
    SDL_PushEvent(&e);
}
bool run_thread(void (*fn)()) {
    try {
        std::thread(fn).detach();
        return true;
    } catch (...) {
        return false;
    }
}
int monitor_hz() {
    const SDL_DisplayMode* m = window ? SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window)) : nullptr;
    const int hz = m ? (int)std::lround(m->refresh_rate) : 0;
    return hz > 1 ? hz : 60;
}
void open_url(const std::wstring& url) { SDL_OpenURL(to_utf8(url).c_str()); }
bool copy_text(const std::string& utf8) { return SDL_SetClipboardText(utf8.c_str()); }
void text_input(bool on) {
    static bool asked; // since then the text goes to a field
    if (!window) return;
    const bool active = SDL_TextInputActive(window);
    if (on && asked && !active && frame::phone()) { // the player put the phone's keyboard away: the field is left as well
        asked = false;
        ui::type_in(0);
        redraw();
        return;
    }
    asked = on;
    if (on == active) return;
    if (!on) {
        SDL_StopTextInput(window);
        return;
    }
    const Rc r = ui::typing_at(); // a phone's own keyboard comes up, and must not cover it
    const SDL_Rect at = {(int)(r.x / s_to_dips), (int)(r.y / s_to_dips), (int)(r.w / s_to_dips), (int)(r.h / s_to_dips)};
    SDL_SetTextInputArea(window, &at, 0);
    SDL_StartTextInput(window);
}

static void SDLCALL dialog_done(void*, const char* const* files, int) {
    {
        std::lock_guard<std::mutex> g(s_chosen_mutex);
        s_chosen = files && files[0] ? files[0] : "";
        s_dialog_error = files ? "" : SDL_GetError();
    }
    s_dialog_open = false;
    if (files && (!files[0] || !files[0][0])) return; // cancelled (SDL's zenity path reports it as one empty name)
    SDL_Event e = {};
    e.type = s_ev_file;
    SDL_PushEvent(&e);
}
void choose_disc() {
    // the game opens the .cue, which lists the disc's track files; a .bin picked instead leads to it, and
    // for the others app_disc_chosen says what to do, which an empty folder would not
    static std::string name;
    static SDL_DialogFileFilter filters[] = {{"", "cue;bin;zip;7z;rar;iso;img;chd"}};
    if (s_dialog_open.exchange(true)) return; // one at a time
    s_dialog_kind = 0;
    name = to_utf8(T(L"Team Buddies disc image (*.cue)"));
    filters[0].name = name.c_str();
    static SDL_PropertiesID props;
    if (!props) {
        props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, (void*)filters);
        SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 1);
    }
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, to_utf8(T(L"Choose the .cue file of your Team Buddies disc (Europe, SCES-02986)")).c_str());
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, dialog_done, nullptr, props);
}
void choose_map() {
    static std::string name;
    static SDL_DialogFileFilter filters[] = {{"", "tbmap;tbweapons"}};
    if (s_dialog_open.exchange(true)) return;
    s_dialog_kind = 1;
    name = to_utf8(T(L"Team Buddies custom level (*.tbmap)"));
    filters[0].name = name.c_str();
    static SDL_PropertiesID props;
    if (!props) {
        props = SDL_CreateProperties();
        SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, (void*)filters);
        SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, 1);
    }
    SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, to_utf8(T(L"Add a custom level (.tbmap)")).c_str());
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, dialog_done, nullptr, props);
}
} // namespace plat

// ---------------------------------------------------------------- events
namespace sdl_system {
void events_start() {
    s_ev_app = SDL_RegisterEvents(2);
    s_ev_file = s_ev_app + 1;
}

static void file_chosen() {
    std::string path, error;
    {
        std::lock_guard<std::mutex> g(s_chosen_mutex);
        path = s_chosen;
        error = s_dialog_error;
    }
    if (to_file && !path.empty()) {
        path = to_file(path);
        if (path.empty()) return;
    }
    if (!path.empty() && s_dialog_kind == 1) app_map_chosen(plat::from_utf8(path));
    else if (!path.empty()) app_disc_chosen(plat::from_utf8(path));
    else if (s_dialog_kind == 1)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, PROGRAM_NAME,
                                 plat::to_utf8(TF(L"No file chooser could be opened ({0}). Put the .tbmap file in the maps folder next to the game instead (Open folder).",
                                                  {plat::from_utf8(error)})).c_str(), window);
    else
#ifdef __APPLE__
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, PROGRAM_NAME,
                                 plat::to_utf8(TF(L"No file chooser could be opened ({0}). Put the disc image's path in teambuddies.ini instead: disc = /path/to/Team Buddies.cue",
                                                  {plat::from_utf8(error)})).c_str(),
                                 window);
#else
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, PROGRAM_NAME,
                                 plat::to_utf8(TF(L"No file chooser could be opened ({0}). Install zenity or a desktop portal, or put the disc image's path in teambuddies.ini: disc = /path/to/Team Buddies.cue",
                                                  {plat::from_utf8(error)})).c_str(),
                                 window);
#endif
    dirty = true;
}

bool event(const SDL_Event& e, float to_dips) {
    s_to_dips = to_dips;
    switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION:
        ui::in.touch = e.motion.which == SDL_TOUCH_MOUSEID;
        ui::in.mx = e.motion.x * to_dips;
        ui::in.my = e.motion.y * to_dips;
        dirty = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button != SDL_BUTTON_LEFT) { // the Buttons tab waiting for a key: the other mouse buttons
            if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button <= 5 && app_mouse_capture(e.button.button)) dirty = true;
            break;
        }
        ui::in.touch = e.button.which == SDL_TOUCH_MOUSEID;
        ui::in.mx = e.button.x * to_dips;
        ui::in.my = e.button.y * to_dips;
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) ui::in.down = ui::in.pressed = true;
        else { ui::in.down = false; ui::in.released = true; }
        dirty = true;
        break;
    case SDL_EVENT_FINGER_CANCELED: // after the button that SDL lets go for it
        ui::in.cancelled = dirty = true;
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (app_mouse_capture(6)) { dirty = true; break; }
        ui::in.wheel += e.wheel.y; // as it comes: the system has applied the user's scroll direction already
        dirty = true;
        break;
    case SDL_EVENT_KEY_DOWN:
        if (!e.key.repeat && app_key_capture(key_by_sdl(e.key.key), e.key.key == SDLK_ESCAPE)) { dirty = true; break; }
        if (e.key.key == SDLK_ESCAPE) ui::in.escape = true;
        if (e.key.key == SDLK_BACKSPACE && SDL_TextInputActive(window)) app_char(L'\b');
        if ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && !e.key.repeat) app_key_enter();
        else {
            const SDL_Keycode k = e.key.key;
            const int nk = k == SDLK_TAB ? ((e.key.mod & SDL_KMOD_SHIFT) ? NK_PREV : NK_NEXT) : k == SDLK_LEFT ? NK_LEFT
                : k == SDLK_RIGHT ? NK_RIGHT : k == SDLK_UP ? NK_UP : k == SDLK_DOWN ? NK_DOWN : k == SDLK_PAGEUP ? NK_PAGE_UP
                : k == SDLK_PAGEDOWN ? NK_PAGE_DOWN : k == SDLK_SPACE && !e.key.repeat ? NK_CHOOSE : -1;
            if (nk >= 0) app_key_nav(nk);
        }
        dirty = true;
        break;
    case SDL_EVENT_TEXT_INPUT: // each field takes the letters it wants
        for (const char* p = e.text.text; p && *p;) app_char((wchar_t)SDL_StepUTF8(&p, nullptr));
        dirty = true;
        break;
    default:
        if (e.type == s_ev_app) app_message(e.user.code, (int)(intptr_t)e.user.data1);
        else if (e.type == s_ev_file) file_chosen();
        else return false;
        break;
    }
    return true;
}

long long timers_wait() {
    const unsigned long long now = SDL_GetTicks();
    long long wait = -1;
    for (const auto& t : s_timers) {
        const long long left = (long long)(t.second.next - std::min(t.second.next, now));
        wait = wait < 0 ? left : std::min(wait, left);
    }
    return wait;
}

void run_timers() {
    const unsigned long long now = SDL_GetTicks();
    std::vector<int> due;
    for (auto& t : s_timers)
        if (now >= t.second.next) due.push_back(t.first);
    for (int id : due) {
        auto it = s_timers.find(id);
        if (it == s_timers.end()) continue; // killed by an earlier one
        it->second.next = std::max(it->second.next + it->second.ms, now + 1);
        app_timer(id);
    }
}
} // namespace sdl_system
