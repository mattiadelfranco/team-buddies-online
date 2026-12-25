// timing_log.cpp - where a second of the game goes, for a report from a PC we cannot sit at. With timing_log = true in
// teambuddies.ini (off by default) a line a second is written to timing.txt beside the log: the pictures shown, the
// longest wait between two of them, the time the game's thread worked and waited, what the HD look and the in-between
// pictures cost, the graphics card's time where the system tells it, and how much was sent to it. Before them, what the
// numbers depend on: the system, the processor, the graphics card, the window and the graphics settings. Nothing else:
// no names, no paths. TB_TIMING_LOG=file (test harness): on, and written there.
// It only measures: nothing emulated is read or written, and nothing is drawn.
#include "psx.h"
#include "platform_common.h"
#include "settings.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#ifdef _MSC_VER
#include <intrin.h>
#else
#include <cpuid.h>
#endif
#define TB_CPUID 1
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

namespace {

std::atomic<long long> s_ticks[TIME_KINDS], s_count[TIME_KINDS]; // since the last line; the menus are painted on a thread of their own
long long s_batches, s_draws, s_vertices;
long long s_from, s_last, s_worst; // the second began, the last picture, the longest wait between two
int s_pictures, s_lines;
std::string s_gpu = "?";
FILE* s_file;
bool s_failed;

std::string processor() {
    char name[64] = "";
#ifdef TB_CPUID
    unsigned r[12] = {};
    for (unsigned i = 0; i < 3; i++) {
#ifdef _MSC_VER
        int q[4];
        __cpuid(q, (int)(0x80000002u + i));
        for (int k = 0; k < 4; k++) r[i * 4 + k] = (unsigned)q[k];
#else
        __get_cpuid(0x80000002u + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
#endif
    }
    memcpy(name, r, 48);
#elif defined(__APPLE__)
    size_t n = sizeof name - 1;
    sysctlbyname("machdep.cpu.brand_string", name, &n, nullptr, 0);
#endif
    std::string s = name;
    while (!s.empty() && s.back() == ' ') s.pop_back();
    const size_t first = s.find_first_not_of(' ');
    return first == std::string::npos ? "?" : s.substr(first);
}

void head() {
    const char* e = getenv("TB_TIMING_LOG");
    s_file = fopen(e && *e ? e : (g_base_dir + "timing.txt").c_str(), "w");
    if (!s_file) { s_failed = true; plog("timing log: cannot write timing.txt\n"); return; }
    int w = 0, h = 0;
    platform_get_window_size(w, h);
    const Settings& s = g_settings;
#ifdef _WIN32
    const char* system = "Windows";
#elif defined(__APPLE__)
    const char* system = "macOS";
#else
    const char* system = "Linux";
#endif
    fprintf(s_file, "Team Buddies timing log\n");
    fprintf(s_file, "system: %s, processor: %s, %u threads\n", system, processor().c_str(), std::thread::hardware_concurrency());
    fprintf(s_file, "graphics card: %s (%s)\n", s_gpu.c_str(), s.renderer == 0 ? "software renderer" : present_backend());
    fprintf(s_file, "window: %d x %d, screen %d Hz, vsync %s\n", w, h, platform_refresh_hz(), settings_vsync(s) ? "on" : "off");
    fprintf(s_file, "settings: resolution %dx%s, anti-aliasing %s, texture filtering %s, frame rate %s, low latency %s, HD %s\n", render_scale(),
            s.scale == SCALE_SCREEN ? " (screen)" : "", k_aa_names[std::clamp(settings_aa(s), 0, AA_COUNT - 1)],
            k_tex_filter_names[std::clamp(settings_tex_filter(s), 0, TEX_COUNT - 1)],
            s.frame_rate == FRAME_RATE_MONITOR ? "monitor" : s.frame_rate >= 60 ? std::to_string(s.frame_rate).c_str() : "original",
            s.frame_low_latency ? "on" : "off", s.hd_graphics ? "on" : "off");
    fprintf(s_file, "a line a second, times in milliseconds:\n"
                    "  shown     pictures shown\n"
                    "  between   of them, in-between pictures (frame rate above the game's own)\n"
                    "  lists     display lists the game sent (its own frames; more with several views)\n"
                    "  worst     the longest wait between two pictures\n"
                    "  work      the game's thread working: the second less the two waits\n"
                    "  hd        of it, the HD look reading a list before it is drawn\n"
                    "  betw      of it, working out the in-between pictures\n"
                    "  pace      waiting for the next frame's time\n"
                    "  present   waiting in the present call (the screen, a busy graphics card)\n"
                    "  menu      painting menus, on a thread of its own (number of paintings)\n"
                    "  gpu       the graphics card's time for a picture, where the system tells it (-1: it does not)\n"
                    "  batches, draws, vertices   sent to the graphics card in the second\n");
    fprintf(s_file, "%6s %5s %7s %5s %7s %7s %7s %7s %7s %7s %10s %7s %7s %7s %9s\n", "second", "shown", "between", "lists", "worst", "work", "hd",
            "betw", "pace", "present", "menu", "gpu", "batches", "draws", "vertices");
}

void line(long long now) {
    static const long long hz = plat_tick_hz();
    auto ms = [&](long long t) { return (double)t * 1000 / (double)hz; };
    long long t[TIME_KINDS], n[TIME_KINDS];
    for (int k = 0; k < TIME_KINDS; k++) { t[k] = s_ticks[k].exchange(0); n[k] = s_count[k].exchange(0); }
    if (!s_file && !s_failed) head();
    if (s_file && s_lines < 6 * 3600) { // six hours at most
        const int gpu = present_gpu_us();
        char menu[32];
        snprintf(menu, sizeof menu, "%.1f(%lld)", ms(t[TIME_MENU]), n[TIME_MENU]);
        fprintf(s_file, "%6d %5d %7lld %5lld %7.1f %7.1f %7.1f %7.1f %7.1f %7.1f %10s %7.2f %7lld %7lld %9lld\n", ++s_lines, s_pictures, n[TIME_BETWEEN],
                n[TIME_LIST], ms(s_worst), ms(now - s_from - t[TIME_PACE] - t[TIME_PRESENT]), ms(t[TIME_LIST]), ms(t[TIME_BETWEEN]), ms(t[TIME_PACE]),
                ms(t[TIME_PRESENT]), menu, gpu < 0 ? -1.0 : gpu / 1000.0, s_batches, s_draws, s_vertices);
        fflush(s_file);
    }
    s_from = now;
    s_pictures = 0;
    s_worst = s_batches = s_draws = s_vertices = 0;
}

} // namespace

bool timing_on() {
    static const bool env = getenv("TB_TIMING_LOG") != nullptr;
    return env || g_settings.timing_log;
}

void timing_add(int kind, long long ticks) {
    if (!timing_on() || kind < 0 || kind >= TIME_KINDS) return;
    s_ticks[kind] += ticks;
    s_count[kind]++;
}

void timing_batch(size_t draws, size_t vertices) {
    if (!timing_on()) return;
    s_batches++;
    s_draws += (long long)draws;
    s_vertices += (long long)vertices;
}

void timing_gpu(const char* name) { s_gpu = name && *name ? name : "?"; }

// a picture has been shown
void timing_picture() {
    if (!timing_on()) return;
    const long long now = plat_ticks();
    if (!s_from) { s_from = s_last = now; for (int k = 0; k < TIME_KINDS; k++) { s_ticks[k] = 0; s_count[k] = 0; } return; } // from the first picture on
    timing_add(TIME_PRESENT, g_present_wait);
    s_worst = std::max(s_worst, now - s_last);
    s_last = now;
    s_pictures++;
    if (now - s_from >= plat_tick_hz()) line(now);
}

TimingScope::TimingScope(int k) : kind(k), from(timing_on() ? plat_ticks() : 0) {}
TimingScope::~TimingScope() { if (from) timing_add(kind, plat_ticks() - from); }
