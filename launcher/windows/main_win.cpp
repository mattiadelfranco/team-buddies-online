// main_win.cpp - TeamBuddiesLauncher.exe's window and system calls on Windows (plat.h): a Win32 window with its
// own title bar, drawn by ui_d2d.cpp; the launcher itself is app.cpp.
#include "launcher/boot/install.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "shared/keys.h"
#include "shared/settings.h"
#include "launcher/ui/ui.h"
#include "launcher/ui/window_size.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <objbase.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <algorithm>
#include <map>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const wchar_t* kClass = INSTALL_WIDE(INSTALL_LAUNCHER);
static const float kTitleH = 36; // DIPs
static const UINT WM_APP_MSG = WM_APP + 1;                 // wParam: AppMsg, lParam: its argument

static HWND s_hwnd;
static float s_zoom = 1;           // on top of the screen's scale: the window's own, when it does not fill the screen (window_size.h)
static UINT s_dpi = 96;            // of the monitor the window is on
static bool s_opened;               // on screen: from here on a new size is the player's
static HANDLE s_mutex;
static HANDLE s_game;
static int s_show = SW_SHOWNORMAL; // how the launcher was asked to show (its restart after an update does the same)

// ---------------------------------------------------------------- plat.h
namespace plat {
const wchar_t kSep = L'\\';
const wchar_t* const kGameExe = L"TeamBuddies.exe";
const wchar_t* const kSystem = L"Windows";

static std::wstring widen(const std::string& s, UINT cp) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(cp, 0, s.c_str(), (int)s.size(), &w[0], n);
    return w;
}
std::wstring from_utf8(const std::string& s) { return widen(s, CP_UTF8); }
std::string to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring from_ini_path(const std::string& s) { return widen(s, CP_ACP); }
// the game opens files with the ANSI code page; a path it cannot represent is refused
bool to_ini_path(const std::wstring& w, std::string& out) {
    BOOL lossy = FALSE;
    int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.c_str(), (int)w.size(), nullptr, 0, nullptr, &lossy);
    if (lossy || n <= 0) return false;
    out.assign(n, 0);
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, w.c_str(), (int)w.size(), &out[0], n, nullptr, &lossy);
    return !lossy;
}

static long long unix_time(FILETIME ft) {
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (long long)(u.QuadPart / 10000000ULL) - 11644473600LL;
}
FileInfo file_info(const std::wstring& path) {
    FileInfo f;
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fa)) return f;
    f.exists = true;
    f.dir = (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    f.size = ((long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
    f.mtime = unix_time(fa.ftLastWriteTime);
    return f;
}
std::vector<std::wstring> list_files(const std::wstring& dir, const std::wstring& suffix) {
    std::vector<std::wstring> v;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((dir + L"*" + suffix).c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return v;
    do {
        // the pattern also matches longer extensions through their 8.3 alias ("*.cue" finds "x.cuex")
        const std::wstring n = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && n.size() > suffix.size() &&
            _wcsicmp(n.c_str() + n.size() - suffix.size(), suffix.c_str()) == 0)
            v.push_back(n);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return v;
}
FILE* open_file(const std::wstring& path, const char* mode) {
    std::wstring m(mode, mode + strlen(mode));
    return _wfopen(path.c_str(), m.c_str());
}
bool write_secret(const std::wstring& path, const std::string& text) {
    DATA_BLOB in = {(DWORD)text.size(), (BYTE*)text.data()}, out = {};
    if (!CryptProtectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    FILE* f = open_file(path, "wb");
    const bool ok = f && fwrite(out.pbData, 1, out.cbData, f) == out.cbData;
    if (f) fclose(f);
    LocalFree(out.pbData);
    return ok;
}
std::string read_secret(const std::wstring& path) {
    BYTE b[4096];
    FILE* f = open_file(path, "rb");
    if (!f) return "";
    DATA_BLOB in = {(DWORD)fread(b, 1, sizeof b, f), b}, out = {};
    fclose(f);
    if (!CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return "";
    std::string s((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return s;
}
void make_dirs(const std::wstring& dir) {
    for (size_t i = 3; i <= dir.size(); i++)
        if (i == dir.size() || dir[i] == L'\\' || dir[i] == L'/') CreateDirectoryW(dir.substr(0, i).c_str(), nullptr);
}
long long now_seconds() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    return unix_time(ft);
}
std::string changelog() {
    HRSRC r = FindResourceW(nullptr, MAKEINTRESOURCEW(100), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    HGLOBAL g = r ? LoadResource(nullptr, r) : nullptr;
    if (!g) return "";
    return std::string((const char*)LockResource(g), SizeofResource(nullptr, r));
}

unsigned long long ticks_ms() { return GetTickCount64(); }
void redraw() { if (s_hwnd) InvalidateRect(s_hwnd, nullptr, FALSE); }
void set_timer(int id, int ms) { if (s_hwnd) SetTimer(s_hwnd, (UINT_PTR)id, (UINT)ms, nullptr); }
void kill_timer(int id) { if (s_hwnd) KillTimer(s_hwnd, (UINT_PTR)id); }
void minimize() { ShowWindow(s_hwnd, SW_MINIMIZE); }
bool maximized() { return s_hwnd && IsZoomed(s_hwnd); }
void maximize() { ShowWindow(s_hwnd, maximized() ? SW_RESTORE : SW_MAXIMIZE); }
void close() { PostMessageW(s_hwnd, WM_CLOSE, 0, 0); }
void post(int msg, int arg) { PostMessageW(s_hwnd, WM_APP_MSG, (WPARAM)msg, (LPARAM)arg); }
static DWORD WINAPI thread_main(void* fn) {
    ((void (*)())fn)();
    return 0;
}
bool run_thread(void (*fn)()) {
    HANDLE t = CreateThread(nullptr, 0, thread_main, (void*)fn, 0, nullptr);
    if (!t) return false;
    CloseHandle(t);
    return true;
}
int monitor_hz() {
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof mi;
    DEVMODEW dm = {};
    dm.dmSize = sizeof dm;
    if (GetMonitorInfoW(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi) &&
        EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
        return (int)dm.dmDisplayFrequency;
    return 60;
}
void screen_modes(int& desk_w, int& desk_h, std::vector<std::pair<int, int>>& sizes) {
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof mi;
    if (!GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &mi)) return;
    DEVMODEW dm = {};
    dm.dmSize = sizeof dm;
    if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) { desk_w = (int)dm.dmPelsWidth; desk_h = (int)dm.dmPelsHeight; }
    for (DWORD i = 0; EnumDisplaySettingsW(mi.szDevice, i, &dm); i++) {
        std::pair<int, int> z = {(int)dm.dmPelsWidth, (int)dm.dmPelsHeight};
        if (dm.dmBitsPerPel != 32 || (dm.dmDisplayFlags & DM_INTERLACED) || z.first < 640 || z.second < 480 ||
            z == std::make_pair(desk_w, desk_h) || std::find(sizes.begin(), sizes.end(), z) != sizes.end())
            continue;
        sizes.push_back(z);
    }
    std::sort(sizes.begin(), sizes.end(), [](const auto& a, const auto& b) { return a > b; }); // widest first
}

void open_folder(const std::wstring& dir) { ShellExecuteW(s_hwnd, L"explore", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
void open_url(const std::wstring& url) { ShellExecuteW(s_hwnd, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
void choose_disc() {
    wchar_t buf[MAX_PATH] = L"";
    OPENFILENAMEW ofn = {sizeof ofn};
    ofn.hwndOwner = s_hwnd;
    ofn.lpstrFilter = L"Team Buddies disc image (*.cue)\0*.cue;*.bin;*.zip;*.7z;*.rar;*.iso;*.img;*.chd\0"; // the .cue lists the track files (.bin)
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = T(L"Choose the .cue file of your Team Buddies disc (Europe, SCES-02986)");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) app_disc_chosen(buf); // the dialog is modal: the answer is there when it returns
}
void choose_map() {
    wchar_t buf[MAX_PATH] = L"";
    OPENFILENAMEW ofn = {sizeof ofn};
    ofn.hwndOwner = s_hwnd;
    ofn.lpstrFilter = L"Team Buddies custom level (*.tbmap)\0*.tbmap;*.tbweapons\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = T(L"Add a custom level (.tbmap)");
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) app_map_chosen(buf);
}
static DWORD WINAPI wait_game(void* h) {
    WaitForSingleObject((HANDLE)h, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess((HANDLE)h, &code);
    post(MSG_GAME_EXITED, (int)code);
    return 0;
}
// the command line: the program and each argument in quotes (the launcher's arguments hold no quotes); backslashes at
// an argument's end (a folder) are doubled, or the last would make the closing quote part of the argument
static std::wstring command_line(const std::wstring& exe, const std::vector<std::string>& args) {
    std::wstring cmd = L"\"" + exe + L"\"";
    for (const std::string& a : args) {
        const std::wstring w = from_utf8(a);
        const size_t last = w.find_last_not_of(L'\\');
        cmd += L" \"" + w + std::wstring(w.size() - (last == std::wstring::npos ? 0 : last + 1), L'\\') + L"\"";
    }
    return cmd;
}
bool start_game(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args, std::wstring& err,
                bool hide) {
    std::wstring cmd = command_line(exe, args);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) {
        err = TF(L"Windows error {0}", {std::to_wstring(GetLastError())});
        return false;
    }
    CloseHandle(pi.hThread);
    s_game = pi.hProcess;
    if (hide) hide_window();
    if (HANDLE t = CreateThread(nullptr, 0, wait_game, s_game, 0, nullptr)) CloseHandle(t);
    return true;
}
void stop_game() { if (s_game) TerminateProcess(s_game, 1); }
void hide_window() { ShowWindow(s_hwnd, SW_HIDE); }
int run_wait(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args) {
    std::wstring cmd = command_line(exe, args);
    STARTUPINFOW si = {sizeof si};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi))
        return -1;
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = (DWORD)-1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return (int)code;
}
// bg_*: each in a job object, so stopping it ends what it started too
static std::map<long long, HANDLE> s_bg_jobs;
long long bg_start(const std::wstring& exe, const std::wstring& dir, const std::vector<std::string>& args,
                   const std::vector<std::string>& env, const std::wstring& log) {
    std::wstring block; // the launcher's environment, the names in env replaced
    if (wchar_t* all = GetEnvironmentStringsW()) {
        for (const wchar_t* p = all; *p; p += wcslen(p) + 1) {
            const std::wstring v = p;
            bool replaced = false;
            for (const std::string& x : env) {
                const std::wstring name = from_utf8(x.substr(0, x.find('=') + 1));
                replaced |= _wcsnicmp(v.c_str(), name.c_str(), name.size()) == 0;
            }
            if (!replaced) { block += v; block.push_back(0); }
        }
        FreeEnvironmentStringsW(all);
    }
    for (const std::string& x : env) { block += from_utf8(x); block.push_back(0); }
    block.push_back(0);
    SECURITY_ATTRIBUTES sa = {sizeof sa, nullptr, TRUE};
    HANDLE out = CreateFileW(log.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) return 0;
    std::wstring cmd = command_line(exe, args);
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nullptr;
    si.hStdOutput = si.hStdError = out;
    PROCESS_INFORMATION pi = {};
    const BOOL ok = CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED,
                                   &block[0], dir.c_str(), &si, &pi);
    CloseHandle(out);
    if (!ok) return 0;
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; // and when the launcher goes
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
        AssignProcessToJobObject(job, pi.hProcess);
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    s_bg_jobs[(long long)(intptr_t)pi.hProcess] = job;
    return (long long)(intptr_t)pi.hProcess;
}
bool bg_running(long long h, int* code) {
    if (code) *code = -1;
    if (!h) return false;
    HANDLE p = (HANDLE)(intptr_t)h;
    if (WaitForSingleObject(p, 0) == WAIT_TIMEOUT) return true;
    DWORD c = (DWORD)-1;
    if (code && GetExitCodeProcess(p, &c)) *code = (int)c;
    return false;
}
void bg_stop(long long h) {
    if (!h) return;
    auto it = s_bg_jobs.find(h);
    HANDLE p = (HANDLE)(intptr_t)h;
    if (it != s_bg_jobs.end() && it->second) { TerminateJobObject(it->second, 1); CloseHandle(it->second); }
    else TerminateProcess(p, 1);
    WaitForSingleObject(p, 2000);
    CloseHandle(p);
    if (it != s_bg_jobs.end()) s_bg_jobs.erase(it);
}
static bool s_text_input; // WM_CHAR goes to app_char
void text_input(bool on) { s_text_input = on; }
bool copy_text(const std::string& utf8) { // SDL's needs its video part, which this launcher doesn't start
    std::wstring w;
    for (wchar_t c : from_utf8(utf8)) { if (c == L'\n') w += L'\r'; w += c; }
    HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
    void* p = m ? GlobalLock(m) : nullptr;
    if (!p) { if (m) GlobalFree(m); return false; }
    memcpy(p, w.c_str(), (w.size() + 1) * sizeof(wchar_t));
    GlobalUnlock(m);
    bool ok = false;
    if (OpenClipboard(s_hwnd)) {
        ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, m); // the clipboard's from here
        CloseClipboard();
    }
    if (!ok) GlobalFree(m);
    return ok;
}
void show_window() {
    ShowWindow(s_hwnd, SW_SHOW);
    SetForegroundWindow(s_hwnd);
}
void game_ended() {
    if (s_game) { CloseHandle(s_game); s_game = nullptr; }
    show_window();
}
bool restart_updated(const std::wstring& dir) {
    if (s_mutex) { CloseHandle(s_mutex); s_mutex = nullptr; } // or the new one would find this one still running
    std::wstring exe = dir + L"TeamBuddiesLauncher.exe", cmd = L"\"" + exe + L"\" --updated";
    STARTUPINFOW si = {sizeof si};
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = (WORD)s_show;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}
void quit() { DestroyWindow(s_hwnd); }
} // namespace plat

// ---------------------------------------------------------------- window
static void track_leave() {
    TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, s_hwnd, 0};
    TrackMouseEvent(&t);
}

// the size for the monitor the window is on (mon), at its dpi; sets the zoom
static winsize::Fit fit_monitor(HMONITOR mon, UINT dpi) {
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(mon, &mi);
    const float k = 96.0f / (float)dpi;
    const winsize::Fit f = winsize::fit((float)(mi.rcWork.right - mi.rcWork.left) * k, (float)(mi.rcWork.bottom - mi.rcWork.top) * k,
                                        (float)g_settings.launcher_width, (float)g_settings.launcher_height, g_settings.launcher_size);
    s_zoom = f.zoom;
    s_dpi = dpi;
    return f;
}
// the automatic size draws a window that fills its screen larger, as much as fits (window_size.h), as main_linux.cpp does
static void zoom_window(HWND h) {
    float zoom = s_zoom;
    if (g_settings.launcher_size == LAUNCHER_SIZE_AUTO && IsZoomed(h)) {
        RECT r;
        GetClientRect(h, &r);
        const float k = 96.0f / (float)s_dpi;
        zoom = winsize::filled_zoom((float)r.right * k, (float)r.bottom * k, zoom);
    }
    ui::set_dpi((float)s_dpi * zoom); // and the picture's size with it (on_resize)
}
void plat::size_changed() { // the window as it would open, where it is
    if (!s_hwnd) return;
    const winsize::Fit f = fit_monitor(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), s_dpi);
    const float px = (float)s_dpi / 96 * s_zoom;
    if (!IsZoomed(s_hwnd) && !IsIconic(s_hwnd))
        SetWindowPos(s_hwnd, nullptr, 0, 0, (int)std::lround(f.w * px), (int)std::lround(f.h * px), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    zoom_window(s_hwnd);
    InvalidateRect(s_hwnd, nullptr, FALSE);
}
static void keep_size() { // the size as the player left it
    if (IsIconic(s_hwnd)) return;
    RECT r;
    GetWindowRect(s_hwnd, &r);
    const float k = 1 / ui::pixel_scale();
    app_window_size((int)std::lround((float)(r.right - r.left) * k), (int)std::lround((float)(r.bottom - r.top) * k), plat::maximized());
}

static WPARAM s_taken; // the key the Buttons tab took last, until it is let go

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    const float scale = 1 / ui::pixel_scale();
    static RECT s_sizing; // the window when its border or title was taken
    switch (m) {
    case WM_NCCALCSIZE:
        if (w) { // the whole window is client area; DWM keeps the shadow and rounded corners
            if (IsZoomed(h)) { // a maximized window hangs over the screen by its border
                const UINT dpi = GetDpiForWindow(h);
                const int edge = GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi), bx = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + edge,
                          by = GetSystemMetricsForDpi(SM_CYSIZEFRAME, dpi) + edge;
                InflateRect(&((NCCALCSIZE_PARAMS*)l)->rgrc[0], -bx, -by);
            }
            return 0;
        }
        break;
    case WM_NCHITTEST: {
        POINT p = {(short)LOWORD(l), (short)HIWORD(l)};
        ScreenToClient(h, &p);
        float x = p.x * scale, y = p.y * scale;
        if (!IsZoomed(h)) {
            static const LRESULT k_side[3][3] = {{HTTOPLEFT, HTTOP, HTTOPRIGHT}, {HTLEFT, HTCLIENT, HTRIGHT}, {HTBOTTOMLEFT, HTBOTTOM, HTBOTTOMRIGHT}};
            const winsize::Side s = winsize::side(x, y, ui::W, ui::H);
            if (s.x || s.y) return k_side[s.y + 1][s.x + 1];
        }
        if (y < kTitleH && x < ui::W - winsize::kTitleButtons) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
        MINMAXINFO* mm = (MINMAXINFO*)l;
        const float px = (float)s_dpi / 96 * s_zoom; // not the zoom of a maximized window: it has to go back to its size
        mm->ptMinTrackSize = {(LONG)std::lround(winsize::kMinW * px), (LONG)std::lround(winsize::kMinH * px)};
        return 0;
    }
    case WM_ENTERSIZEMOVE: GetWindowRect(h, &s_sizing); return 0;
    case WM_EXITSIZEMOVE: {
        RECT r;
        GetWindowRect(h, &r);
        if (r.right - r.left != s_sizing.right - s_sizing.left || r.bottom - r.top != s_sizing.bottom - s_sizing.top) keep_size();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(h, &ps);
        app_draw();
        EndPaint(h, &ps);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        zoom_window(h);
        InvalidateRect(h, nullptr, FALSE);
        if (s_opened && (w == SIZE_MAXIMIZED || (w == SIZE_RESTORED && g_settings.launcher_maximized)))
            app_window_size(g_settings.launcher_width, g_settings.launcher_height, w == SIZE_MAXIMIZED);
        return 0;
    case WM_DPICHANGED: {
        const RECT r = *(RECT*)l;
        fit_monitor(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), HIWORD(w));
        ui::set_dpi((float)HIWORD(w) * s_zoom);
        SetWindowPos(h, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
        zoom_window(h); // a maximized one may keep its size, and no WM_SIZE comes
        return 0;
    }
    case WM_MOUSEMOVE:
        ui::in.mx = (short)LOWORD(l) * scale;
        ui::in.my = (short)HIWORD(l) * scale;
        track_leave();
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_MOUSELEAVE: ui::in.mx = ui::in.my = -1; InvalidateRect(h, nullptr, FALSE); return 0;
    case WM_LBUTTONDOWN:
        SetCapture(h);
        ui::in.mx = (short)LOWORD(l) * scale;
        ui::in.my = (short)HIWORD(l) * scale;
        ui::in.down = ui::in.pressed = true;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP:
        ReleaseCapture();
        ui::in.mx = (short)LOWORD(l) * scale;
        ui::in.my = (short)HIWORD(l) * scale;
        ui::in.down = false;
        ui::in.released = true;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        if (!app_mouse_capture(6)) ui::in.wheel += GET_WHEEL_DELTA_WPARAM(w) / (float)WHEEL_DELTA;
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_RBUTTONDOWN: // the Buttons tab waiting for a key: the other mouse buttons
    case WM_MBUTTONDOWN:
    case WM_XBUTTONDOWN:
        if (app_mouse_capture(m == WM_RBUTTONDOWN ? 3 : m == WM_MBUTTONDOWN ? 2 : GET_XBUTTON_WPARAM(w) == XBUTTON1 ? 4 : 5))
            InvalidateRect(h, nullptr, FALSE);
        return m == WM_XBUTTONDOWN ? TRUE : 0;
    case WM_SYSKEYUP: // a key the Buttons tab took: Alt or F10 let go would open the window menu, which eats the
    case WM_KEYUP:    // next key press, so that WM_SYSKEYUP is not the system's
        if (w == s_taken && s_taken) {
            s_taken = 0;
            if (m == WM_SYSKEYUP) return 0;
        }
        break;
    case WM_SYSKEYDOWN: // Alt, and keys with Alt held
    case WM_KEYDOWN: {
        // the Buttons tab waiting for a key: Shift, Ctrl and Alt as their left or right key
        UINT vk = (UINT)w;
        if (vk == VK_SHIFT) vk = MapVirtualKeyW((l >> 16) & 0xFF, MAPVK_VSC_TO_VK_EX);
        else if (vk == VK_CONTROL) vk = (l & (1 << 24)) ? VK_RCONTROL : VK_LCONTROL;
        else if (vk == VK_MENU) vk = (l & (1 << 24)) ? VK_RMENU : VK_LMENU;
        if (!(l & (1 << 30)) && app_key_capture(key_by_vk(vk), vk == VK_ESCAPE)) {
            s_taken = w;
            InvalidateRect(h, nullptr, FALSE);
            return 0;
        }
        if (m == WM_SYSKEYDOWN) break; // Alt+F4 and the rest: the system's
    }
        if (w == VK_ESCAPE) ui::in.escape = true;
        if (w == VK_RETURN) app_key_enter();
        else if (w == VK_TAB) app_key_nav(GetKeyState(VK_SHIFT) < 0 ? NK_PREV : NK_NEXT);
        else if (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN || w == VK_PRIOR || w == VK_NEXT)
            app_key_nav(w == VK_LEFT ? NK_LEFT : w == VK_RIGHT ? NK_RIGHT : w == VK_UP ? NK_UP : w == VK_DOWN ? NK_DOWN
                : w == VK_PRIOR ? NK_PAGE_UP : NK_PAGE_DOWN);
        else if (w == VK_SPACE && !(l & (1 << 30))) app_key_nav(NK_CHOOSE);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    case WM_CHAR:
        if (plat::s_text_input) { app_char((wchar_t)w); InvalidateRect(h, nullptr, FALSE); }
        return 0;
    case WM_DROPFILES: { // files dragged onto the window: the first, a custom level (.tbmap) or the disc
        const HDROP drop = (HDROP)w;
        std::wstring f(DragQueryFileW(drop, 0, nullptr, 0) + 1, L'\0');
        f.resize(DragQueryFileW(drop, 0, &f[0], (UINT)f.size()));
        DragFinish(drop);
        if (!f.empty()) app_file_dropped(f);
        InvalidateRect(h, nullptr, FALSE);
        return 0;
    }
    case WM_TIMER: app_timer((int)w); return 0;
    case WM_ACTIVATE:
        if (LOWORD(w) != WA_INACTIVE) app_activated();
        break;
    case WM_APP_MSG: app_message((int)w, (int)l); return 0;
    case WM_CLOSE:
        if (app_can_close()) DestroyWindow(h);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const wchar_t* shot_dir = _wgetenv(L"TB_LAUNCHER_SHOTS");
    // one launcher at a time: a second start brings the first one forward
    // (the updater's test harness runs its own, next to a launcher the player may have open)
    s_mutex = CreateMutexW(nullptr, TRUE, _wgetenv(L"TB_UPDATE_SERVER") ? L"Local\\TeamBuddiesLauncherTest" : L"Local\\" INSTALL_WIDE(INSTALL_LAUNCHER));
    if (!shot_dir && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND other = FindWindowW(kClass, nullptr)) { ShowWindow(other, SW_RESTORE); SetForegroundWindow(other); }
        return 0;
    }
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    AppStart st;
    st.dir = exe;
    st.dir.erase(st.dir.find_last_of(L"\\/") + 1);
    std::string dir_a;
    plat::to_ini_path(st.dir, dir_a);
    st.ini = getenv("TB_INI") ? getenv("TB_INI") : dir_a + "teambuddies.ini";
    if (const wchar_t* cd = _wgetenv(L"TB_CARD_DIR")) st.card_dir = cd;
    st.updated = wcsstr(GetCommandLineW(), L"--updated") != nullptr;
    s_show = show;
    app_init(st);

    WNDCLASSW wc = {};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = kClass;
    RegisterClassW(&wc);
    // centred on the primary monitor at its DPI
    HMONITOR mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi = {sizeof mi};
    GetMonitorInfoW(mon, &mi);
    UINT dpi = 96, dpiy = 96;
    typedef HRESULT(WINAPI * GetDpiForMonitor_t)(HMONITOR, int, UINT*, UINT*);
    if (HMODULE sh = LoadLibraryW(L"shcore.dll"))
        if (auto f = (GetDpiForMonitor_t)GetProcAddress(sh, "GetDpiForMonitor")) f(mon, 0, &dpi, &dpiy);
    const winsize::Fit fit = fit_monitor(mon, dpi);
    const float px = (float)dpi / 96 * s_zoom;
    const int ww = (int)std::lround(fit.w * px), wh = (int)std::lround(fit.h * px);
    int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - ww) / 2, y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - wh) / 2;
    s_hwnd = CreateWindowExW(0, kClass, L"Team Buddies", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME, x, y, ww, wh, nullptr, nullptr, inst, nullptr);
    if (!s_hwnd) return 1;
    DragAcceptFiles(s_hwnd, TRUE);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(s_hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    int corners = 2; // DWMWCP_ROUND (Windows 11)
    DwmSetWindowAttribute(s_hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corners, sizeof corners);
    COLORREF border = RGB(0x45, 0x46, 0x4F);
    DwmSetWindowAttribute(s_hwnd, 34 /* DWMWA_BORDER_COLOR */, &border, sizeof border);
    SetWindowPos(s_hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    if (!ui::init(s_hwnd)) {
        MessageBoxW(nullptr, T(L"Direct2D is not available on this PC."), L"Team Buddies", MB_ICONERROR);
        return 1;
    }
    ui::set_dpi((float)dpi * s_zoom);
    if (shot_dir) {
        std::wstring d = shot_dir;
        if (!d.empty() && d.back() != L'\\' && d.back() != L'/') d += L'\\';
        app_shots(d);
        ui::shutdown();
        return ui::reach_failed() ? 1 : 0; // TB_LAUNCHER_REACH: a screen has something the arrows do not reach
    }
    ShowWindow(s_hwnd, g_settings.launcher_maximized && show == SW_SHOWNORMAL ? SW_MAXIMIZE : show);
    s_opened = true;
    app_start();
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        // While something animates, each frame asks for the next one (ui_d2d.cpp), so a paint is always waiting and
        // GetMessage never makes a WM_TIMER: the timers (the level editor's steps, the waiting room, pads and saves)
        // stopped for as long as anything moved. A WM_TIMER asked for by name still comes, so after each frame the
        // timers that are due get their turn.
        if (msg.message == WM_PAINT)
            while (PeekMessageW(&msg, nullptr, WM_TIMER, WM_TIMER, PM_REMOVE)) DispatchMessageW(&msg);
    }
    ui::shutdown();
    app_shutdown();
    if (s_mutex) CloseHandle(s_mutex);
    return 0;
}
