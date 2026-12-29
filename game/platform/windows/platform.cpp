// platform.cpp - Win32 window, keyboard (+ SDL3 controllers, gamepad.cpp), XAudio2; SDL draws into the window (sdl/): SDL GPU on
// Direct3D 12 or Vulkan, or a plain picture on a PC with neither.
// What the Linux (SDL3) platform layer shares with this one is in platform_common.cpp: logging, screenshots,
// frame pacing, input and the hotkeys.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dxgi1_6.h>
#include <xaudio2.h>
#include <mmdeviceapi.h>
#include <algorithm>
#include <atomic>
#include <timeapi.h>
#include "game/platform/platform_common.h"
#include "game/tests/hd_left.h"
#include "game/platform/sdl_platform.h"
#include <ctime>
#include <string>
#include <vector>

#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "xaudio2.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "winmm.lib")

// ---------------------------------------------------------------- window
static HWND s_hwnd;
static bool s_fullscreen;
static RECT s_saved_rect;
static bool s_focus = true;

void* platform_hwnd() { return s_hwnd; }

// ---------------------------------------------------------------- hooks for platform_common.cpp
long long plat_ticks() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
long long plat_tick_hz() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }
void plat_sleep_ms(int ms) { Sleep((DWORD)ms); }
// frame waits: a high-resolution waitable timer (Windows 10 1803 and later); without one, Sleep in whole ms
// (timeBeginPeriod(1)) and a longer spin
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
static HANDLE s_wait_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
void plat_sleep_us(long long us) {
    if (us < 0) us = 0;
    LARGE_INTEGER due;
    due.QuadPart = -us * 10; // relative, in 100 ns units
    if (s_wait_timer && SetWaitableTimer(s_wait_timer, &due, 0, nullptr, nullptr, FALSE))
        WaitForSingleObject(s_wait_timer, (DWORD)(us / 1000 + 50));
    else
        Sleep((DWORD)(us / 1000));
}
int plat_sleep_slack_us() { return s_wait_timer ? 500 : 2000; }
void plat_yield() { YieldProcessor(); }
// only for a debugger: with another program listening for debug output (seen while Valorant ran) each call
// can block for seconds
void plat_debug_out(const char* s) { if (IsDebuggerPresent()) OutputDebugStringA(s); }
void plat_error_box(const char* s) { MessageBoxA(nullptr, s, "Team Buddies", MB_OK | MB_ICONERROR); }
static void graphics_work();
static void graphics_forget();
void plat_exit(int code) {
    if (code == EXIT_NO_GRAPHICS) graphics_forget();
    else if (code != EXIT_GRAPHICS_LOST) graphics_work(); // an end before TRIAL_FRAMES that the graphics are not to blame for
    ExitProcess(code);
}
bool plat_focused() { return s_focus; }
bool plat_key(int k) {
    if (const int m = key_mouse(k)) { // a button: only while the pointer is over the picture (not the title bar)
        POINT p;
        RECT r;
        if (m > 5 || !GetCursorPos(&p) || WindowFromPoint(p) != s_hwnd || !ScreenToClient(s_hwnd, &p) ||
            !GetClientRect(s_hwnd, &r) || !PtInRect(&r, p))
            return false;
        int vk = key_info(k).vk; // the left and right buttons as the system has them (swapped for left-handed use)
        if (GetSystemMetrics(SM_SWAPBUTTON) && (vk == VK_LBUTTON || vk == VK_RBUTTON)) vk = vk == VK_LBUTTON ? VK_RBUTTON : VK_LBUTTON;
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }
    return k >= 0 && k < KEY_COUNT && (GetAsyncKeyState(key_info(k).vk) & 0x8000) != 0;
}

bool plat_mouse(int& x, int& y, bool& left) {
    POINT pt;
    RECT r;
    // only while the pointer is over this window's picture: a hidden or covered window must not see another
    // window's clicks (as plat_key's mouse buttons)
    if (!s_focus || !s_hwnd || !GetCursorPos(&pt) || WindowFromPoint(pt) != s_hwnd || !ScreenToClient(s_hwnd, &pt) ||
        !GetClientRect(s_hwnd, &r))
        return false;
    if (pt.x < 0 || pt.y < 0 || pt.x >= r.right || pt.y >= r.bottom) return false; // not over the picture
    x = pt.x;
    y = pt.y;
    left = (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000) != 0;
    return true;
}

static void set_screen_mode(bool on);
static int s_full_mode = DISPLAY_BORDERLESS; // what F11 switches to: borderless or exclusive

static void set_fullscreen(bool on) {
    if (on == s_fullscreen) return;
    if (!on) set_screen_mode(false);
    s_fullscreen = on;
    if (on) {
        GetWindowRect(s_hwnd, &s_saved_rect);
        MONITORINFO mi = {sizeof mi};
        GetMonitorInfo(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowLongPtr(s_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(s_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
        if (s_full_mode == DISPLAY_FULLSCREEN) set_screen_mode(true);
    } else {
        SetWindowLongPtr(s_hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(s_hwnd, nullptr, s_saved_rect.left, s_saved_rect.top, s_saved_rect.right - s_saved_rect.left,
                     s_saved_rect.bottom - s_saved_rect.top, SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
}

void platform_toggle_fullscreen() {
    set_fullscreen(!s_fullscreen);
    g_settings.display = s_fullscreen ? s_full_mode : DISPLAY_WINDOW;
}

void platform_get_window_size(int& w, int& h) {
    RECT r;
    GetClientRect(s_hwnd, &r);
    w = r.right - r.left;
    h = r.bottom - r.top;
}

static LRESULT CALLBACK wndproc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CLOSE: platform_request_quit(); return 0;
    case WM_SIZE: return 0; // SDL sees it too, before this
    case WM_DPICHANGED: // moved to a screen with other scaling (game.manifest: per monitor): the size Windows gives
        if (!s_fullscreen) {
            const RECT* r = (const RECT*)l;
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    case WM_ACTIVATE:
        s_focus = LOWORD(w) != WA_INACTIVE;
        return 0;
    case WM_SYSKEYDOWN:
        if (w == VK_RETURN && (l & (1 << 29))) { platform_toggle_fullscreen(); return 0; }
        if (w == VK_F10) { // F10 arrives as a system key (it would open the window menu)
            if (!(l & (1 << 30))) hotkey(10, GetKeyState(VK_SHIFT) < 0);
            return 0;
        }
        break;
    case WM_KEYDOWN:
        if (!(l & (1 << 30)) && w >= VK_F1 && w <= VK_F12) hotkey((int)(w - VK_F1) + 1, GetKeyState(VK_SHIFT) < 0);
        return 0;
    case WM_MOUSEWHEEL: { // whole notches; a precise touchpad's small steps add up to them
        static int acc = 0;
        acc += GET_WHEEL_DELTA_WPARAM(w);
        const int n = acc / WHEEL_DELTA;
        acc -= n * WHEEL_DELTA;
        platform_mouse_wheel(n);
        return 0;
    }
    }
    return DefWindowProc(h, m, w, l);
}

// ---------------------------------------------------------------- the picture
const char* present_backend() { return sdl_backend(); }

// video memory this process holds on the adapter the game draws with (dedicated memory); -1: DXGI cannot say
static IDXGIAdapter3* s_adapter3;
int present_vram_mb() {
    DXGI_QUERY_VIDEO_MEMORY_INFO info;
    if (!s_adapter3 || FAILED(s_adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) return -1;
    return (int)(info.CurrentUsage >> 20);
}
double sdl_vram_budget() {
    DXGI_QUERY_VIDEO_MEMORY_INFO info;
    return s_adapter3 && SUCCEEDED(s_adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)) ? (double)info.Budget : 0;
}

// display = fullscreen: SDL GPU has no exclusive mode on Windows, so it is the borderless window, on a screen switched to
// fullscreen_resolution when one is chosen (Windows switches it back by itself if the game goes away)
static void set_screen_mode(bool on) {
    static wchar_t device[CCHDEVICENAME]; // the screen switched, "" for none
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof mi;
    const HMONITOR mon = MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST);
    if (!on) {
        if (device[0]) ChangeDisplaySettingsExW(device, nullptr, nullptr, 0, nullptr);
        device[0] = 0;
        return;
    }
    const int w = g_settings.fullscreen_w, h = g_settings.fullscreen_h;
    if (w <= 0 || h <= 0 || !GetMonitorInfoW(mon, &mi)) return;
    const DWORD desk = (DWORD)platform_refresh_hz();
    DEVMODEW best = {}, m = {};
    m.dmSize = sizeof m;
    for (DWORD i = 0; EnumDisplaySettingsW(mi.szDevice, i, &m); i++) { // the desktop's refresh rate, else the highest
        if ((int)m.dmPelsWidth != w || (int)m.dmPelsHeight != h || m.dmBitsPerPel != 32) continue;
        const auto score = [&](const DEVMODEW& d) { return d.dmDisplayFrequency == desk ? 1000000 : d.dmDisplayFrequency; };
        if (!best.dmSize || score(m) > score(best)) best = m;
    }
    if (!best.dmSize || ChangeDisplaySettingsExW(mi.szDevice, &best, nullptr, CDS_FULLSCREEN, nullptr) != DISP_CHANGE_SUCCESSFUL) {
        plog("display: no %dx%d mode on this monitor, fullscreen keeps the desktop's\n", w, h);
        return;
    }
    wcscpy_s(device, mi.szDevice);
    plog("display: fullscreen %dx%d at %lu Hz\n", w, h, best.dmDisplayFrequency);
    if (GetMonitorInfoW(mon, &mi))
        SetWindowPos(s_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED);
}

// ---------------------------------------------------------------- SDL draws into the game's own window
// Its input, sound and messages stay the ones of this file. What SDL draws with is the first of these that works; a
// start that ended before TRIAL_FRAMES frames (a driver that crashed or hung) makes the next one begin a step further.
enum { GPU_D3D12, GPU_VULKAN, GPU_PLAIN, GPU_STEPS }; // plain: no hardware renderer, only the software one's picture
static const char* const k_steps[GPU_STEPS] = {"d3d12", "vulkan", "plain"};
static SDL_Window* s_sdl_window; // s_hwnd, wrapped
SDL_Window* sdl_window() { return s_sdl_window; }

static const int TRIAL_FRAMES = 120;
static const long long TRIAL_AGAIN = 7 * 24 * 3600; // after a week the first step gets another chance (a new driver)
static int s_step;                 // what this start draws with
static long long s_step_since;     // when an earlier start failed and left s_step to this one (0: none did)
static bool s_trial;               // the file below holds this process, for this start
static std::string trial_path() { return g_ini_path + ".gpu"; } // "step process since"; process 0: that step works

static void trial_write(int step, unsigned long pid) {
    if (FILE* f = fopen(trial_path().c_str(), "w")) {
        fprintf(f, "%d %lu %lld\n", step, pid, s_step_since);
        fclose(f);
    }
}

static void graphics_work() {
    if (!s_trial) return;
    s_trial = false;
    if (s_step_since) trial_write(s_step, 0);
    else remove(trial_path().c_str());
}

// no step works: the next start tries them all again, the player may have a new driver by then
static void graphics_forget() {
    s_trial = false;
    remove(trial_path().c_str());
}

// the step to begin with, from the file an earlier start left
static int trial_read() {
    FILE* f = fopen(trial_path().c_str(), "r");
    if (!f) return GPU_D3D12;
    int step = 0;
    unsigned long pid = 0;
    long long since = 0;
    const bool read = fscanf(f, "%d %lu %lld", &step, &pid, &since) == 3 && step >= 0 && step < GPU_STEPS;
    fclose(f);
    const long long now = (long long)time(nullptr);
    if (!read || (since && (now < since || now - since > TRIAL_AGAIN))) return GPU_D3D12;
    if (pid && pid != GetCurrentProcessId()) { // one that is starting right now, a second game, does not count
        const HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid);
        const bool runs = p && WaitForSingleObject(p, 0) == WAIT_TIMEOUT;
        if (p) CloseHandle(p);
        if (runs) pid = 0;
    }
    if (pid) {
        plog("gpu: the game stopped while starting with %s\n", k_steps[step]);
        step = std::min(step + 1, (int)GPU_PLAIN);
        since = now;
    }
    s_step_since = since;
    return step;
}

// what is drawn with from here on: `step`, or the first after it that works
static bool graphics_start(int step) {
    static const char* const fail = getenv("TB_GPU_FAIL"); // test harness: the steps that do not work, "d3d12,vulkan"
    for (; step < GPU_STEPS; step++) {
        s_step = step;
        s_trial = true;
        trial_write(step, GetCurrentProcessId());
        if (fail && strstr(fail, k_steps[step])) plog("gpu: %s fails (TB_GPU_FAIL)\n", k_steps[step]);
        else if (step == GPU_PLAIN) { if (sdl_plain_init()) return true; }
        else {
            sdl_present_init(step == GPU_D3D12);
            if (sdl_gpu()) return true;
        }
        plog("gpu: %s not used\n", k_steps[step]);
    }
    return false;
}

static bool graphics_init() {
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1"); // SDL would hold it off
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) return false;
    const SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetPointerProperty(p, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, s_hwnd);
    s_sdl_window = SDL_CreateWindowWithProperties(p);
    SDL_DestroyProperties(p);
    if (!s_sdl_window) return false;
    int first = trial_read();
    if (const char* force = getenv("TB_GPU_API")) // test harness: one of k_steps to begin with
        for (int i = 0; i < GPU_STEPS; i++)
            if (!strcmp(force, k_steps[i])) first = i;
    if (!graphics_start(first)) return false;
    // the FPS counter's video memory: the adapter SDL chooses too
    IDXGIFactory6* f6 = nullptr;
    if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory6), (void**)&f6))) {
        f6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter3), (void**)&s_adapter3);
        f6->Release();
    }
    return true;
}

Renderer* renderer_create_hardware(u16* vram) {
    if (g_settings.renderer != 1) return nullptr;
    while (sdl_gpu()) {
        static const char* const fail = getenv("TB_GPU_FAIL"); // "renderer": SDL GPU starts, its renderer does not
        if (!fail || !strstr(fail, "renderer"))
            if (Renderer* r = renderer_create_sdlgpu(vram)) return r;
        plog("gpu: no renderer with %s\n", k_steps[s_step]);
        sdl_present_shutdown();
        if (!graphics_start(s_step + 1)) graphics_end(EXIT_NO_GRAPHICS, "Windows gives no way to draw into the window (%s)", SDL_GetError());
    }
    if (s_step == GPU_PLAIN) notice_show("Simple graphics\nNeither Direct3D 12 nor Vulkan starts on this PC. A newer graphics driver may help.", 10);
    return nullptr;
}

void platform_reshow(bool shot) {
    if (sdl_gpu()) sdl_reshow(shot);
    else sdl_plain_reshow(shot);
}

static void present_image(const u32* rgba, int w, int h, int stride, bool enabled, bool movie) {
    if (!sdl_present_image(rgba, w, h, stride, enabled, movie)) sdl_plain_image(rgba, w, h, stride, enabled);
    platform_frame_pace();
    platform_pump();
}
void platform_present_image(const u32* rgba, int w, int h, int stride, bool enabled) { present_image(rgba, w, h, stride, enabled, false); }
void platform_present_movie(const u32* rgba, int w, int h, int stride, bool enabled) { present_image(rgba, w, h, stride, enabled, true); }

void platform_show_window() {
    if (!s_hwnd) return;
    ShowWindow(s_hwnd, SW_SHOW);
    SetForegroundWindow(s_hwnd);
    if (g_settings.display != DISPLAY_WINDOW) { // fullscreen waited for the window to show
        s_full_mode = g_settings.display;
        set_fullscreen(true);
    }
}

void platform_hide_window() {
    if (!s_hwnd) return;
    if (g_settings.display != DISPLAY_WINDOW) set_fullscreen(false); // it comes back as it was (platform_show_window)
    ShowWindow(s_hwnd, SW_HIDE);
}

void platform_hold_frame() {
    sdl_submit(false); // the frame's drawing goes to the GPU as a present would send it
    platform_frame_pace();
    platform_pump();
}

// the exact refresh rate of the screen GDI calls `device` (\\.\DISPLAY1): its display path's rational rate
// (59.94 Hz is 60000/1001, which the mode's whole number calls 59); 0 when Windows does not say
static double exact_rate(const wchar_t* device) {
    UINT32 np = 0, nm = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm) != ERROR_SUCCESS || !np) return 0;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(np);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(nm);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, paths.data(), &nm, modes.data(), nullptr) != ERROR_SUCCESS)
        return 0; // a screen came or went meanwhile: the next check
    for (UINT32 i = 0; i < np; i++) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME name = {};
        name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        name.header.size = sizeof name;
        name.header.adapterId = paths[i].sourceInfo.adapterId;
        name.header.id = paths[i].sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&name.header) != ERROR_SUCCESS) continue;
        if (std::wstring(name.viewGdiDeviceName) != device) continue;
        const DISPLAYCONFIG_RATIONAL r = paths[i].targetInfo.refreshRate;
        if (r.Numerator && r.Denominator) return (double)r.Numerator / r.Denominator;
    }
    return 0;
}

// refresh rate of the monitor the window is on (checked at most once a second)
static std::atomic<double> s_hz_exact{0}; // the same, not rounded (exact_rate)
int platform_refresh_hz() {
    static int hz = 60;
    static ULONGLONG last = 0;
    ULONGLONG now = GetTickCount64();
    if (last && now - last < 1000) return hz;
    last = now;
    MONITORINFOEXW mi = {};
    mi.cbSize = sizeof mi;
    DEVMODEW dm = {};
    dm.dmSize = sizeof dm;
    static std::wstring asked; // the screen and mode exact_rate was last asked for (slow on some drivers)
    if (GetMonitorInfoW(MonitorFromWindow(s_hwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
        EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1) {
        hz = (int)dm.dmDisplayFrequency;
        const std::wstring now_on = std::wstring(mi.szDevice) + L" " + std::to_wstring(dm.dmPelsWidth) + L"x" +
                                    std::to_wstring(dm.dmPelsHeight) + L"@" + std::to_wstring(dm.dmDisplayFrequency);
        if (now_on != asked) {
            asked = now_on;
            s_hz_exact = exact_rate(mi.szDevice);
            plog("display: %d Hz (exactly %.4f)\n", hz, s_hz_exact.load());
        }
    }
    return hz;
}

// the exact rate, for the game to follow the screen (platform_common.cpp pace_hz); 0 = not known or a hidden test
// run: the game keeps its own rate (a rounded rate is never used: 60 for a 59.94 Hz screen drifts a frame a minute)
double platform_refresh_exact() {
    if (!s_hwnd || hidden_run()) return 0;
    platform_refresh_hz();
    return s_hz_exact;
}

bool platform_pump_messages() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return !platform_quit_requested();
}

void platform_set_title(const char* text) { if (s_hwnd) SetWindowTextA(s_hwnd, text); }

bool platform_pump() {
    static int frames = 0;
    if (s_trial && ++frames > TRIAL_FRAMES) graphics_work();
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    poll_input();
    platform_quit_if_requested();
    return true;
}

// ---------------------------------------------------------------- audio
static IXAudio2* s_xa;
static IXAudio2MasteringVoice* s_master;
static IXAudio2SourceVoice* s_src;
static const int AUDIO_BUFS = 32; // a ring of AUDIO_CHUNK blocks: at most AUDIO_MOST (21 blocks) + 1 are queued
static s16 s_abuf[AUDIO_BUFS][AUDIO_CHUNK * 2];
static int s_abuf_i, s_afill;
static double s_aratio = 1.0; // the voice plays this much faster (platform_audio_step)

// Audio survives device loss and default-device switches (headset plugged/unplugged): XAudio2 reports
// a critical error, the MMDevice notifier reports a new default device; both just flag a rebuild that
// platform_audio_push() performs on the emulation thread.
static std::atomic<bool> s_audio_reset{false};

struct AudioEngineCallback : IXAudio2EngineCallback {
    // declared as the SDK declares them (STDMETHOD_ adds __declspec(nothrow), which clang wants on overrides too)
    STDMETHOD_(void, OnProcessingPassStart)() override {}
    STDMETHOD_(void, OnProcessingPassEnd)() override {}
    STDMETHOD_(void, OnCriticalError)(HRESULT) override { s_audio_reset = true; } // XAudio2 thread: flag only
};
static AudioEngineCallback s_audio_cb;

struct DeviceNotifier : IMMNotificationClient {
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
        if (riid == __uuidof(IUnknown) || riid == __uuidof(IMMNotificationClient)) { *out = this; return S_OK; }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && role == eConsole) s_audio_reset = true;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
static DeviceNotifier s_dev_notifier;

static void audio_shutdown() {
    if (s_src) { s_src->DestroyVoice(); s_src = nullptr; }
    if (s_master) { s_master->DestroyVoice(); s_master = nullptr; }
    if (s_xa) { s_xa->UnregisterForCallbacks(&s_audio_cb); s_xa->Release(); s_xa = nullptr; }
}

static bool audio_init() {
    if (hidden_run()) return false; // silent
    static bool notifier = false;
    if (!notifier) {
        notifier = true;
        IMMDeviceEnumerator* en = nullptr;
        if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&en))))
            en->RegisterEndpointNotificationCallback(&s_dev_notifier); // kept for the process lifetime
    }
    if (FAILED(XAudio2Create(&s_xa, 0, XAUDIO2_DEFAULT_PROCESSOR))) { s_xa = nullptr; return false; }
    s_xa->RegisterForCallbacks(&s_audio_cb);
    if (FAILED(s_xa->CreateMasteringVoice(&s_master))) { s_master = nullptr; audio_shutdown(); return false; }
    WAVEFORMATEX wf = {};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = 2;
    wf.nSamplesPerSec = 44100;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = 4;
    wf.nAvgBytesPerSec = 44100 * 4;
    if (FAILED(s_xa->CreateSourceVoice(&s_src, &wf))) { s_src = nullptr; audio_shutdown(); return false; }
    s_aratio = 1.0;
    s_src->Start(0);
    return true;
}

// rebuild after a device change; with no device, retry every ~2 s so plugging one in works
static void audio_recover() {
    static ULONGLONG next_try = 0;
    if (s_audio_reset.exchange(false)) { plog("audio: device changed or lost, reopening\n"); audio_shutdown(); next_try = 0; }
    ULONGLONG now = GetTickCount64();
    if (s_src || now < next_try) return;
    next_try = now + 2000;
    if (audio_init()) plog("audio: output opened\n");
}

int platform_audio_queued() {
    if (!s_src) return 0;
    XAUDIO2_VOICE_STATE vs;
    s_src->GetState(&vs, XAUDIO2_VOICE_NOSAMPLESPLAYED);
    return (int)vs.BuffersQueued * AUDIO_CHUNK;
}

int g_dbg_audio_peak;
void platform_audio_push(const s16* stereo, int frames) {
    for (int i = 0; i < frames * 2; i++) { int a = stereo[i] < 0 ? -stereo[i] : stereo[i]; if (a > g_dbg_audio_peak) g_dbg_audio_peak = a; }
    if (!s_src || s_audio_reset) audio_recover();
    if (!s_src) return;
    for (int i = 0; i < frames; i++) {
        s_abuf[s_abuf_i][s_afill * 2] = stereo[i * 2];
        s_abuf[s_abuf_i][s_afill * 2 + 1] = stereo[i * 2 + 1];
        if (++s_afill == AUDIO_CHUNK) {
            s_afill = 0;
            const AudioStep st = platform_audio_step(platform_audio_queued());
            if (st.ratio != s_aratio && SUCCEEDED(s_src->SetFrequencyRatio((float)st.ratio))) s_aratio = st.ratio;
            static const s16 zero[AUDIO_CHUNK * 2] = {}; // silence: the same block queued as often as needed
            XAUDIO2_BUFFER b = {};
            b.AudioBytes = AUDIO_CHUNK * 4;
            for (int k = 0; k < st.silence / AUDIO_CHUNK; k++) {
                b.pAudioData = (const BYTE*)zero;
                s_src->SubmitSourceBuffer(&b);
            }
            if (st.take) {
                b.pAudioData = (const BYTE*)s_abuf[s_abuf_i];
                s_src->SubmitSourceBuffer(&b);
                s_abuf_i = (s_abuf_i + 1) % AUDIO_BUFS;
            }
        }
    }
}

// ---------------------------------------------------------------- hang watchdog (debugging aid)
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#include <psapi.h>
#pragma comment(lib, "psapi.lib")

int platform_private_mb() {
    PROCESS_MEMORY_COUNTERS_EX pmc = {};
    GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof pmc);
    return (int)(pmc.PrivateUsage >> 20);
}
extern u64 g_dbg_frames, g_dbg_exceptions;
static HANDLE s_main_thread;

// symbolized stack of a thread (from its context) into the log
static void log_stack(HANDLE thread, CONTEXT ctx) {
    static bool sym = false;
    HANDLE proc = GetCurrentProcess();
    if (!sym) { SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); SymInitialize(proc, nullptr, TRUE); sym = true; }
    STACKFRAME64 sf = {};
    sf.AddrPC.Offset = ctx.Rip; sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Offset = ctx.Rbp; sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Offset = ctx.Rsp; sf.AddrStack.Mode = AddrModeFlat;
    for (int i = 0; i < 40; i++) {
        if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, thread, &sf, &ctx, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) break;
        char buf[sizeof(SYMBOL_INFO) + 256];
        SYMBOL_INFO* si = (SYMBOL_INFO*)buf;
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = 255;
        DWORD64 disp = 0;
        if (SymFromAddr(proc, sf.AddrPC.Offset, &disp, si)) plog("  %s+0x%llX\n", si->Name, disp);
        else plog("  %016llX\n", sf.AddrPC.Offset);
    }
    plog("  cpu: ra=%08X sp=%08X v0=%08X a0=%08X a1=%08X sr=%08X istat=%03X imask=%03X frame=%llu\n", g_cpu.r[31], g_cpu.r[29],
         g_cpu.r[2], g_cpu.r[4], g_cpu.r[5], g_cpu.cop0[12], g_istat, g_imask, g_dbg_frames);
}

// debugging aid: where the emulation thread is right now (native frames name the recompiled functions)
void platform_log_stack_here() {
    CONTEXT ctx = {};
    RtlCaptureContext(&ctx);
    log_stack(GetCurrentThread(), ctx);
}

static LONG WINAPI crash_filter(EXCEPTION_POINTERS* ep) {
    plog("CRASH: exception %08lX at %p\n", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
    log_stack(GetCurrentThread(), *ep->ContextRecord);
    if (!hidden_run()) MessageBoxA(nullptr, "Team Buddies crashed. Details were written to teambuddies.log.", "Team Buddies", MB_OK | MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

static std::atomic<u32> s_alive; // platform_watchdog_alive
void platform_watchdog_alive() { s_alive.fetch_add(1, std::memory_order_relaxed); }

static DWORD WINAPI watchdog(void*) {
    u64 last = 0;
    u32 last_alive = 0;
    int stuck = 0;
    bool dumped = false;
    for (;;) {
        Sleep(1000);
        // progress = frames advance and interrupts keep being taken, or a wait on purpose goes round (netplay waiting
        // for a player logs that itself; a wait that hangs stops going round, and then this still fires)
        static u64 last_frames;
        const u32 alive = s_alive.load(std::memory_order_relaxed);
        bool moving = (g_dbg_frames != last_frames && g_dbg_exceptions != last) || alive != last_alive;
        last_frames = g_dbg_frames;
        last = g_dbg_exceptions;
        last_alive = alive;
        if (moving) { stuck = 0; dumped = false; continue; }
        if (++stuck < 3 || dumped) continue;
        dumped = true;
        SuspendThread(s_main_thread);
        CONTEXT ctx = {};
        ctx.ContextFlags = CONTEXT_FULL;
        GetThreadContext(s_main_thread, &ctx);
        plog("watchdog: no frame for 3 s, main thread stack:\n");
        log_stack(s_main_thread, ctx);
        ResumeThread(s_main_thread);
    }
}

u32 g_watch_lo, g_watch_len;

void watch_hit(u32 a, u32 v, int size) {
    if (hd_left_wrote(a)) return;
    static const long long from = getenv("TB_WATCH_FROM") ? atoll(getenv("TB_WATCH_FROM")) : 0; // from that vblank on
    if ((long long)g_dbg_frames < from) return;
    static int hits = 0;
    if (++hits > 20) return;
    static bool sym = false;
    HANDLE proc = GetCurrentProcess();
    if (!sym) { SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS); SymInitialize(proc, nullptr, TRUE); sym = true; }
    plog("watch: write%d %08X = %08X (frame %llu, ra=%08X sp=%08X)\n", size * 8, a, v, g_dbg_frames, g_cpu.r[31], g_cpu.r[29]);
    void* frames[24];
    USHORT n = RtlCaptureStackBackTrace(0, 24, frames, nullptr);
    for (USHORT i = 1; i < n; i++) {
        char buf[sizeof(SYMBOL_INFO) + 256];
        SYMBOL_INFO* si = (SYMBOL_INFO*)buf;
        si->SizeOfStruct = sizeof(SYMBOL_INFO);
        si->MaxNameLen = 255;
        DWORD64 disp = 0;
        if (SymFromAddr(proc, (DWORD64)frames[i], &disp, si)) plog("    %s+0x%llX\n", si->Name, disp);
    }
}

void platform_start_watchdog() {
    if (const char* w = getenv("TB_WATCH")) {
        unsigned lo = 0, len = 4;
        sscanf(w, "%x:%x", &lo, &len);
        g_watch_lo = lo & RAM_MASK;
        g_watch_len = len;
        plog("watching writes to %06X..%06X\n", g_watch_lo, g_watch_lo + g_watch_len);
    }
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &s_main_thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    CreateThread(nullptr, 0, watchdog, nullptr, 0, nullptr);
    SetUnhandledExceptionFilter(crash_filter);
}

// ---------------------------------------------------------------- init
// the window as large as Windows showed it before the game was DPI aware (window_width x window_height at 100 %,
// 1.5x at 150 %), but sharp: sized in the pixels of its screen
static void size_for_dpi() {
    using DpiFn = UINT(WINAPI*)(HWND);
    using AdjustFn = BOOL(WINAPI*)(RECT*, DWORD, BOOL, DWORD, UINT);
    const HMODULE u = GetModuleHandleA("user32.dll");
    const auto dpi_of = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(u, "GetDpiForWindow")));
    const auto adjust =
        reinterpret_cast<AdjustFn>(reinterpret_cast<void*>(GetProcAddress(u, "AdjustWindowRectExForDpi")));
    const UINT dpi = dpi_of ? dpi_of(s_hwnd) : 96; // Windows 10 1607 and later
    if (dpi <= 96 || !adjust) return;
    RECT r = {0, 0, MulDiv(g_settings.window_w, (int)dpi, 96), MulDiv(g_settings.window_h, (int)dpi, 96)};
    adjust(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, dpi);
    const int w = r.right - r.left, h = r.bottom - r.top;
    SetWindowPos(s_hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    plog("display: screen scaling %u %%, window %dx%d\n", dpi * 100 / 96, w, h);
}

bool platform_init() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    timeBeginPeriod(1); // 1 ms Sleep for the frame pacing
    gamepad_init();
    WNDCLASSA wc = {};
    wc.lpfnWndProc = wndproc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(1));
    wc.lpszClassName = "TeamBuddiesWnd";
    RegisterClassA(&wc);
    RECT r = {0, 0, g_settings.window_w, g_settings.window_h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    s_hwnd = CreateWindowA("TeamBuddiesWnd", "Team Buddies", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                           r.right - r.left, r.bottom - r.top, nullptr, nullptr, wc.hInstance, nullptr);
    if (!s_hwnd) return false;
    // test harness: TB_HIDDEN runs without showing the window (no focus taken), without sound and at low
    // priority, so a test doesn't disturb whoever is using the PC
    const bool hidden = hidden_run();
    if (!hidden) size_for_dpi(); // hidden test runs keep window_width x window_height pixels
    if (hidden) SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    else if (!launcher_background()) ShowWindow(s_hwnd, SW_SHOW); // --background: shown when the match begins
    if (!graphics_init()) graphics_end(EXIT_NO_GRAPHICS, "Windows gives no way to draw into the window (%s)", SDL_GetError());
    if (hidden) {
        plog("hidden test run: no window, no sound, low priority\n");
    } else if (g_settings.display != DISPLAY_WINDOW && !launcher_background()) { // --background: at the match
        s_full_mode = g_settings.display;
        set_fullscreen(true);
    }
    if (!hidden && !audio_init()) plog("audio: XAudio2 unavailable, running without sound\n");
    g_gpu_widescreen_hack = g_settings.widescreen;
    return true;
}

void platform_shutdown() {
    graphics_work();
    set_screen_mode(false);
    sdl_present_shutdown();
    sdl_plain_shutdown();
    if (s_src) s_src->DestroyVoice();
    if (s_master) s_master->DestroyVoice();
    if (s_xa) s_xa->Release();
}
