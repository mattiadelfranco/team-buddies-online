// notice.cpp - short messages over the game's picture, for what happens while playing and must not stop the game
// (a player left the online game, the session ended): a dark chip at the top of the window, in the port's
// letters, that fades in, stays a few seconds and fades out. Up to three at a time, the oldest on top. Any thread
// may show one; the presenters draw what notice_overlay() gives them (screenshots include it).
#include "hud_hd.h"
#include "game/platform/platform_common.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

// a line of a notice in the launcher's language, also online, where the game itself runs in English: only this machine draws it
std::string in_players_language(const std::string& line) {
    static const char* const k_words[][3] = {
#include "notice_words.inc"
    };
    const int lang = g_settings.language;
    if (lang < 1 || lang > 2) return line;
    for (const auto& w : k_words) {
        std::string parts[4]; // what stands in the {}s
        size_t n = 0, at = 0;
        const std::string en = w[0];
        bool same = true;
        for (size_t p = 0; same;) {
            const size_t next = en.find("{}", p);
            const std::string lit = en.substr(p, next == std::string::npos ? next : next - p);
            const size_t found = n == 0 ? (line.compare(0, lit.size(), lit) == 0 ? 0 : std::string::npos)
                                 : lit.empty() ? line.size() : line.find(lit, at + 1);
            same = found != std::string::npos;
            if (!same) break;
            if (n > 0) parts[n - 1] = in_players_language(line.substr(at, found - at));
            at = found + lit.size();
            if (next == std::string::npos) { same = at == line.size(); break; }
            p = next + 2;
            same = ++n < 5 && at < line.size();
        }
        if (!same) continue;
        std::string s;
        size_t k = 0;
        for (const char* c = w[lang]; *c; c++) {
            if (c[0] == '{' && c[1] == '}') { s += parts[k++]; c++; }
            else if ((u8)*c >= 0xC2 && (u8)*c <= 0xC3 && c[1]) { s += (char)(((u8)c[0] & 3) << 6 | ((u8)c[1] & 0x3F)); c++; } // the port's letters are Latin-1
            else s += *c;
        }
        return s;
    }
    return line;
}

namespace {

// layout in units; a letter takes 6 at most
const int ADV = 6, GLYPH_H = 7, PAD_X = 6, PAD_Y = 5, LINE_GAP = 3, MARGIN = 6, CHIP_GAP = 3;
const int WRAP = 36;                 // letters a line
const size_t MAX_SHOWN = 3;
const int FADE_IN_MS = 150, FADE_OUT_MS = 400, ALPHA_STEPS = 16;

struct Line { std::string text; bool dim; };
struct Notice {
    std::string key;                 // the text as given: showing it again only makes it stay longer
    std::vector<Line> lines;
    long long from = 0, until = 0;   // plat_ticks()
    unsigned id = 0;
    bool status = false;             // notice_status's: its text changes in place
};

std::mutex s_mtx;
std::vector<Notice> s_shown;         // guarded
unsigned s_next_id = 1;
VecPic s_pic;                        // the presenter's thread
std::vector<int> s_drawn;            // what s_pic shows: unit, width, then id and alpha of every notice
FpsOverlay s_overlay;

int text_w(const std::string& s) { return std::max(0, (int)s.size() * ADV - 1); }

// the text before the first line break is the message, the rest its explanation (dimmed); long lines wrap at words
std::vector<Line> layout(const char* text) {
    std::vector<Line> out;
    bool dim = false;
    std::string para;
    for (const char* p = text;; p++) {
        if (*p && *p != '\n') { para += *p; continue; }
        para = in_players_language(para);
        std::string line;
        for (size_t i = 0; i <= para.size();) {
            size_t end = para.find(' ', i);
            if (end == std::string::npos) end = para.size();
            std::string word = para.substr(i, end - i);
            i = end + 1;
            if (word.empty()) continue;
            if (!line.empty() && line.size() + 1 + word.size() > (size_t)WRAP) { out.push_back({line, dim}); line.clear(); }
            while (word.size() > (size_t)WRAP) { out.push_back({word.substr(0, WRAP), dim}); word.erase(0, WRAP); }
            line += (line.empty() ? "" : " ") + word;
        }
        if (!line.empty()) out.push_back({line, dim});
        para.clear();
        dim = true;
        if (!*p) break;
    }
    return out;
}

} // namespace

void notice_show(const char* text, int seconds) {
    if (!text || !*text) return;
    const long long now = plat_ticks(), hz = plat_tick_hz();
    std::lock_guard<std::mutex> lk(s_mtx);
    for (Notice& n : s_shown)
        if (!n.status && n.key == text) { // already there: no second one
            const long long fade = hz * FADE_OUT_MS / 1000;
            if (n.until - now > fade) n.until = std::max(n.until, now + seconds * hz);
            else { n.from = now; n.until = now + seconds * hz; }
            return;
        }
    Notice n;
    n.key = text;
    n.lines = layout(text);
    if (n.lines.empty()) return;
    n.from = now;
    n.until = now + seconds * hz;
    n.id = s_next_id++;
    if (s_shown.size() >= MAX_SHOWN) s_shown.erase(s_shown.begin());
    s_shown.push_back(std::move(n));
}

void notice_status(const char* text) {
    const long long now = plat_ticks(), hz = plat_tick_hz(), fade = hz * FADE_OUT_MS / 1000;
    std::lock_guard<std::mutex> lk(s_mtx);
    auto it = std::find_if(s_shown.begin(), s_shown.end(), [](const Notice& n) { return n.status; });
    if (!text || !*text) { // fades out from where it is
        if (it != s_shown.end()) it->until = std::min(it->until, now + fade);
        return;
    }
    if (it != s_shown.end() && it->until - now > fade) { // up: the text changes in place, no fade
        if (it->key != text) {
            it->key = text;
            it->lines = layout(text);
            it->id = s_next_id++; // drawn again
        }
        it->until = now + 2 * hz;
        return;
    }
    if (it != s_shown.end()) s_shown.erase(it); // fading out: a new one
    Notice n;
    n.key = text;
    n.lines = layout(text);
    if (n.lines.empty()) return;
    n.status = true;
    n.from = now;
    n.until = now + 2 * hz;
    n.id = s_next_id++;
    if (s_shown.size() >= MAX_SHOWN) s_shown.erase(s_shown.begin());
    s_shown.push_back(std::move(n));
}

const FpsOverlay* notice_overlay(int window_w, int window_h) {
    if (window_w <= 0 || window_h <= 0) return nullptr;
    const long long now = plat_ticks(), hz = plat_tick_hz();
    std::lock_guard<std::mutex> lk(s_mtx);
    s_shown.erase(std::remove_if(s_shown.begin(), s_shown.end(), [now](const Notice& n) { return n.until <= now; }), s_shown.end());
    if (s_shown.empty()) { s_drawn.clear(); return nullptr; }

    // the chips' sizes in units: as wide as the widest line
    int wide = 0, high = 0;
    for (const Notice& n : s_shown) {
        for (const Line& l : n.lines) wide = std::max(wide, text_w(l.text));
        high += 2 * PAD_Y + (int)n.lines.size() * GLYPH_H + ((int)n.lines.size() - 1) * LINE_GAP;
    }
    high += ((int)s_shown.size() - 1) * CHIP_GAP;
    int unit = std::max(1, (window_h + 180) / 360); // 2 screen pixels a unit at 540 to 899 lines, 3 at 1080
    while (unit > 1 && ((wide + 2 * PAD_X + 2 * MARGIN) * unit > window_w || (high + 2 * MARGIN) * unit > window_h)) unit--;

    std::vector<int> sig = {unit, window_w};
    std::vector<int> alpha;
    for (const Notice& n : s_shown) {
        const double in = (double)(now - n.from) * 1000.0 / (double)hz / FADE_IN_MS;
        const double out = (double)(n.until - now) * 1000.0 / (double)hz / FADE_OUT_MS;
        const int a = (int)std::lround(std::clamp(std::min(in, out), 0.0, 1.0) * ALPHA_STEPS);
        alpha.push_back(a);
        sig.push_back((int)n.id);
        sig.push_back(a);
    }
    if (sig == s_drawn) return &s_overlay;
    s_drawn = sig;

    s_overlay.w = (wide + 2 * PAD_X) * unit;
    s_overlay.h = high * unit;
    s_overlay.x = (window_w - s_overlay.w) / 2;
    s_overlay.y = MARGIN * unit;
    s_pic.size(s_overlay.w, s_overlay.h);
    int top = 0;
    for (size_t i = 0; i < s_shown.size(); i++) {
        const Notice& n = s_shown[i];
        const int a = alpha[i];
        int chip_w = 0;
        for (const Line& l : n.lines) chip_w = std::max(chip_w, text_w(l.text));
        chip_w = (chip_w + 2 * PAD_X) * unit;
        const int chip_h = (2 * PAD_Y + (int)n.lines.size() * GLYPH_H + ((int)n.lines.size() - 1) * LINE_GAP) * unit;
        const int left = (s_overlay.w - chip_w) / 2;
        const float fade = (float)a / ALPHA_STEPS;
        float mid = top + (PAD_Y + GLYPH_H / 2.f) * unit;
        hd_plate(s_pic, (float)left, (float)top, (float)chip_w, (float)chip_h, 5.f * unit, unit / 3.f, PLATE_NIGHT, 0.9f * fade);
        for (const Line& l : n.lines) {
            hd_line(s_pic, l.text, left + chip_w / 2.f, mid, 7.f * unit, chip_w - 1.2f * PAD_X * unit, 0, l.dim ? 0xB9C8BC : 0xFFFFFF, fade);
            mid += (GLYPH_H + LINE_GAP) * unit;
        }
        top += chip_h + CHIP_GAP * unit;
    }
    s_overlay.rgba = s_pic.px.data();
    s_overlay.version++;
    return &s_overlay;
}
