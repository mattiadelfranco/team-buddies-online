// graphics_notice.cpp - see graphics_notice.h
#include "graphics_notice.h"
#include "launcher/services/graphics_check.h"
#include "launcher/ui/look.h"
#include "launcher/ui/ui.h"
#include "launcher/ui/words.h"
#include "shared/game_exit.h"
#include <algorithm>
#include <cmath>

enum { ID_NOTICE = 920, ID_NOTICE_YES, ID_NOTICE_NO, ID_NOTICE_WAY }; // app.cpp leaves them free

enum Notice { CLOSED, NO_GRAPHICS, GRAPHICS_LOST };
static Notice s_notice = CLOSED;
static bool s_said;       // the battles' pages have said it, in this run of the launcher
static bool s_again;      // "Try again" was pressed, and its answer is awaited or has come

static void open(Notice notice) {
    s_notice = notice;
    s_again = false;
    ui::close_popup();
    ui::request_frame();
}

void graphics_notice_battles() {
    if (s_said || graphics_check() != GRAPHICS_MISSING) return;
    s_said = true;
    open(NO_GRAPHICS);
}

bool graphics_notice_stops_battle() {
    if (graphics_check() != GRAPHICS_MISSING) return false;
    s_said = true;
    open(NO_GRAPHICS);
    return true;
}

bool graphics_notice_game_ended(int code) {
    if (code != EXIT_NO_GRAPHICS && code != EXIT_GRAPHICS_LOST) return false;
    if (code == EXIT_NO_GRAPHICS) {
        graphics_check_set(GRAPHICS_MISSING);
        s_said = true;
    }
    open(code == EXIT_NO_GRAPHICS ? NO_GRAPHICS : GRAPHICS_LOST);
    return true;
}

bool graphics_notice_shows() { return s_notice != CLOSED; }
void graphics_notice_close() { s_notice = CLOSED; }

std::wstring graphics_notice_line() {
    return graphics_check() == GRAPHICS_MISSING ? T(L"Battles can't start on this PC: its graphics can't draw them.") : L"";
}

GraphicsNoticeWay graphics_notice_draw() {
    using namespace ui;
    const GraphicsAnswer answer = graphics_check();
    if (s_notice == NO_GRAPHICS && s_again && answer != GRAPHICS_ASKING && answer != GRAPHICS_MISSING) {
        s_notice = CLOSED;
        return answer == GRAPHICS_FINE ? NOTICE_FINE : NOTICE_NONE; // no answer at all promises nothing
    }
    const bool shows = s_notice != CLOSED, none = s_notice == NO_GRAPHICS, asking = answer == GRAPHICS_ASKING;
    const float t = anim(ID_NOTICE, shows ? 1.0f : 0.0f, shows ? 14.0f : 1000.0f);
    if (!shows) return NOTICE_NONE;
#ifdef _WIN32
    const wchar_t* const needs = N_(L"Battles need Direct3D 12 or Vulkan, and neither starts on this PC.");
#else
    const wchar_t* const needs = N_(L"Battles need Vulkan, and it doesn't start on this PC.");
#endif
    const std::wstring title = none ? T(L"This PC can't draw the battles") : T(L"The graphics card stopped");
    const std::wstring body = none ? T(needs) + std::wstring(L" ") + T(L"A newer driver for your graphics card often fixes it: get it from the card maker's website, then try again. Story Mode works all the same.")
                                   : T(L"The graphics card or its driver stopped answering, so the game closed. If it happens again, install the latest driver for your graphics card, or pick a lower resolution in Settings.");
    const std::wstring still = none && s_again && !asking ? T(L"Tried again just now: still no luck.") : L"";
    const std::wstring yes = !none ? T(L"OK") : asking ? T(L"Trying...") : T(L"Try again");
    const std::wstring way = none ? T(L"Go to Story Mode") : T(L"Open Settings"), no = T(L"Close");
    const float pad = 24, dw = std::min(520.0f, W - 48), nw = dw - 2 * pad, bh = text_height(body, F_BODY, nw), sh = still.empty() ? 0.0f : 30.0f;
    const float dh = pad + 24 + 16 + 30 + 12 + bh + sh + 24 + 40 + pad;
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2 + (1 - t) * 24), dw, dh};
    look::scrim(t);
    modal_drawing(true);
    look::board(d, 20);
    float y = d.y + pad;
    icon(ic::warning, {d.x, y, d.w, 24}, col::error, F_ICON_LARGE);
    y += 24 + 16;
    text(title, {d.x + pad, y, nw, 30}, F_TITLE_LARGE, col::on_surface, A_CENTER);
    y += 30 + 12;
    text(body, {d.x + pad, y, nw, bh}, F_BODY, col::on_surface_variant, A_LEFT, true);
    y += bh;
    if (sh > 0) text(still, {d.x + pad, y + 8, nw, 22}, F_LABEL, col::error);
    y += sh + 24;
    const auto wide = [](const std::wstring& label, float around) { return text_width(label, F_LABEL) + around; };
    const Rc ry = {d.r() - pad - wide(yes, 48), y, wide(yes, 48), 40};
    const Rc rn = {ry.x - 8 - wide(no, 24), y, wide(no, 24), 40};
    const Rc rw = {d.x + pad - 12, y, wide(way, 24), 40};
    const bool said_way = button_text(ID_NOTICE_WAY, rw, way);
    const bool said_no = none && button_text(ID_NOTICE_NO, rn, no);
    const bool said_yes = button_filled(ID_NOTICE_YES, ry, yes, 0, !(none && asking));
    modal_drawing(false);
    if (said_yes && none) {
        s_again = true;
        graphics_check_again();
        request_frame();
    } else if (said_yes || said_no || said_way || in.escape) {
        s_notice = CLOSED;
        request_frame();
    }
    return !said_way ? NOTICE_NONE : none ? NOTICE_STORY : NOTICE_SETTINGS;
}
