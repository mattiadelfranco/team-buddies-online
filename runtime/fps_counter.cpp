// fps_counter.cpp - the chips in the window's top corners, drawn in the port's letters; the presenters put them
// over the picture (screenshots include them).
// Top left, the FPS counter (show_fps, Shift+F10), one line: what draws the window, the frames presented per
// second (in-between frames included) and the time one of them took, measured over half-second windows; then
// the GPU's time for a frame, this process's memory and the video memory in use, each only where the
// presenter can say (present_gpu_us, present_vram_mb).
// Top right, online, the ping chip (show_ping): this machine's round trip to each other player, a line a player.
#include "platform_common.h"
#include "hud_hd.h"
#include "hud_views.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// ---------------------------------------------------------------- measuring
// events per second between the first and the last event of a window, so a steady rate reads exactly
struct Rate {
    long long first = 0, last = 0;
    int n = -1; // intervals since `first` (-1: no event yet)
    void hit(long long t) {
        if (n < 0) { first = t; n = 0; }
        else { n++; last = t; }
    }
    // the rate (hundredths: the time of one event in 0.01 ms), then a new window from the last event;
    // -1 = too few events yet (keep the value shown)
    int take(long long now, long long hz, int& hundredths) {
        if (n >= 1 && last > first) {
            int r = (int)std::lround((double)n * (double)hz / (double)(last - first));
            hundredths = (int)std::lround((double)(last - first) * 100000.0 / ((double)n * (double)hz));
            first = last;
            n = 0;
            return r;
        }
        if (n < 0 || now - first > hz) { n = -1; hundredths = 0; return 0; } // nothing for a second: stopped
        return -1;
    }
};

static Rate s_presents;
static int s_fps = -1, s_hundredths = 0; // -1: not measured yet
static int s_gpu_us = -1, s_ram_mb = -1, s_vram_mb = -1; // read with the rate, twice a second; -1: not known
int platform_private_mb();

void fps_game_frame() {} // the game's own rate is no longer shown

void fps_frame_presented() {
    timing_picture();
    static const long long hz = plat_tick_hz();
    const long long now = plat_ticks();
    s_presents.hit(now);
    if (s_presents.n < 1 || now - s_presents.first < hz / 2) return;
    int hundredths = 0;
    const int r = s_presents.take(now, hz, hundredths);
    if (r >= 0) { s_fps = r; s_hundredths = hundredths; }
    if (!g_settings.show_fps) return;
    s_gpu_us = present_gpu_us();
    s_ram_mb = platform_private_mb();
    s_vram_mb = present_vram_mb();
}

// ---------------------------------------------------------------- drawing
// sizes in units (chip_unit)
const float CAPS = 8, LINE = 12, PAD_X = 6, PAD_Y = 5, MARGIN = 4; // a capital's height, a line's
static const u32 WHITE = 0xFFFFFF, ORANGE = 0xFF9628;

struct Chip {
    VecPic pic;
    FpsOverlay overlay;
    std::vector<std::string> lines;
    std::vector<u32> colors;
    float unit = 0;

    // the chip with these lines, drawn again only when they change; its size is set, its place is the caller's
    void set(const std::vector<std::string>& l, const std::vector<u32>& c, float u) {
        if (l == lines && c == colors && u == unit) return;
        lines = l;
        colors = c;
        unit = u;
        float wide = 0;
        for (const std::string& s : lines) wide = std::max(wide, vec_text_width(s, CAPS * u / 0.71f)); // as hd_line sets them
        const int n = (int)lines.size(), w = (int)std::ceil(wide + 2 * PAD_X * u), h = (int)std::ceil((2 * PAD_Y + CAPS + (n - 1) * LINE) * u);
        pic.size(w, h);
        hd_plate(pic, 0, 0, (float)w, (float)h, 5 * u, u / 4, PLATE_NIGHT, 0.9f);
        for (int i = 0; i < n; i++) hd_line(pic, lines[i], PAD_X * u, (PAD_Y + CAPS / 2 + i * LINE) * u, CAPS * u, wide + 1, -1, colors[i]);
        overlay.rgba = pic.px.data();
        overlay.w = w;
        overlay.h = h;
        overlay.version++;
    }
};

// small at every size, and never below what can be read
static float chip_unit(int window_h) { return std::max(1.f, (float)window_h / 1080); }

const FpsOverlay* fps_overlay(int window_w, int window_h) {
    if (!g_settings.show_fps || window_h <= 0) return nullptr;
    static Chip chip;
    char b[96];
    const char* backend = g_settings.renderer == 0 ? "SOFTWARE" : present_backend();
    int n;
    if (s_fps >= 0)
        n = snprintf(b, sizeof b, "%s %dFPS %d.%02dMS", backend, std::min(s_fps, 9999),
                     std::min(s_hundredths / 100, 9999), s_hundredths % 100);
    else n = snprintf(b, sizeof b, "%s --FPS", backend);
    const auto more = [&](const char* f, int v0, int v1) {   // a value the backend could not give is left out
        if (n > 0 && n < (int)sizeof b) n += snprintf(b + n, sizeof b - (size_t)n, f, v0, v1);
    };
    if (s_gpu_us >= 0) more(" GPU %d.%02dMS", std::min(s_gpu_us / 1000, 9999), s_gpu_us % 1000 / 10);
    if (s_ram_mb >= 0) more(" RAM %dMB", std::min(s_ram_mb, 999999), 0);
    if (s_vram_mb >= 0) more(" VRAM %dMB", std::min(s_vram_mb, 999999), 0);
    const float unit = chip_unit(window_h);
    chip.set(std::vector<std::string>(1, b), std::vector<u32>(1, WHITE), unit);
    chip.overlay.x = chip.overlay.y = (int)std::lround(MARGIN * unit);
    // with 3 or 4 views: the first player's buddies are in that corner, and the timer is not at the top
    if (hud_views_count() > 2) chip.overlay.x = std::max(chip.overlay.x, (window_w - chip.overlay.w) / 2);
    return &chip.overlay;
}

// "P2 PING  34MS", a line a player; H / S after it: through the host / through the server's relay; orange: this
// machine just waited for that player's input. Shown while the game plays, not in the party's menus.
const FpsOverlay* ping_overlay(int window_w, int window_h) {
    if (!g_settings.show_ping || window_w <= 0 || window_h <= 0 || !netplay_active()) return nullptr;
    if (online_flow_party()) return nullptr; // BATTLE SELECT / TEAM SELECT use that corner (six players: 5 lines)
    if (hud_modern_panel()) return nullptr;  // the player list shows the pings
    const PingInfo pi = netplay_pings();
    std::vector<std::string> lines;
    std::vector<u32> colors;
    for (int j = 0; j < pi.players && j < 6; j++) {
        if (j == pi.me || !pi.there[j]) continue;
        char b[32];
        const char* via = pi.via[j] == 1 ? " H" : pi.via[j] == 2 ? " S" : "";
        if (pi.ms[j] >= 0) snprintf(b, sizeof b, "P%d PING %3dMS%s", j + 1, std::min(pi.ms[j], 999), via);
        else snprintf(b, sizeof b, "P%d PING  --MS%s", j + 1, via);
        lines.push_back(b);
        colors.push_back(pi.stall[j] ? ORANGE : WHITE);
    }
    if (lines.empty()) return nullptr;
    static Chip chip;
    const float unit = chip_unit(window_h);
    chip.set(lines, colors, unit);
    chip.overlay.y = (int)std::lround(MARGIN * unit);
    chip.overlay.x = window_w - chip.overlay.w - chip.overlay.y;
    return &chip.overlay;
}
