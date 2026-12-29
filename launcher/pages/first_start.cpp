// first_start.cpp - see first_start.h.
#include "first_start.h"
#include "launcher/services/game_maker.h"
#include "launcher/ui/look.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "launcher/ui/ui.h"
#include "converter/game_data.h"
#include <algorithm>

namespace {
enum Page { PG_DISC, PG_CONFIRM, PG_MAKING, PG_FAILED, PG_READY };
enum { ID_FS = 950, ID_FS_CHOOSE, ID_FS_MAKE, ID_FS_OTHER, ID_FS_CANCEL, ID_FS_RETRY, ID_FS_COPY, ID_FS_HELP, ID_FS_ONLINE, ID_FS_STORY, ID_FS_LANG, ID_FS_BAR };

std::wstring s_dir;
FirstStartDisc s_disc;
bool s_open;            // shown: from the first look at a disc that is not ready to a choice on the last page
Page s_page;
std::wstring s_bad, s_bad_why; // what was wrong with the file picked last
GameMaker s_maker("TeamBuddiesEU", L"making", L"making.log");
bool s_copied;
bool s_again;           // made anew after an update, or gone on with: started without asking
bool s_enter;           // Enter was pressed: the page's main button

#ifdef _WIN32
const wchar_t* const kExe = L".exe";
#else
const wchar_t* const kExe = L"";
#endif

bool exists(const std::wstring& p) { return plat::file_info(p).exists; }
void make() {
    if (s_maker.running()) return;
    s_copied = false;
    s_maker.start(s_dir, s_disc.cue);
    s_page = s_maker.running() ? PG_MAKING : PG_FAILED;
    if (s_maker.running()) plat::set_timer(TIMER_FIRST, 250);
}

void stop() {
    plat::kill_timer(TIMER_FIRST);
    s_maker.stop();
}

float column() { return std::min(620.0f, ui::W - 120); }

// the three steps along the top: done, now, to come
void steps(int now) {
    using namespace ui;
    const wchar_t* names[] = {T(L"Your disc"), T(L"Making the game"), T(L"Play")};
    const float w = 190, x0 = (W - 3 * w) / 2, y = 122;
    for (int i = 0; i < 3; i++) {
        const float cx = x0 + w * i + w / 2;
        if (i) line(cx - w + 24, y, cx - 24, y, i <= now ? col::on : col::outline_variant, 3);
        circle(cx, y, 17, kInk);
        circle(cx, y, 15, i < now ? col::on : i == now ? col::primary : 0xFF2A47A8);
        if (i < now) icon(ic::check, {cx - 12, y - 12, 24, 24}, col::on_primary);
        else text(std::to_wstring(i + 1), {cx - 15, y - 12, 30, 24}, F_BUTTON, i == now ? col::on_primary : col::on_surface_variant, A_CENTER);
        text(names[i], {cx - w / 2, y + 22, w, 22}, F_LABEL, i == now ? col::on_surface : col::on_surface_variant, A_CENTER);
    }
}

// a heading and its text, centred; returns where the next thing goes
float heading(float y, const std::wstring& title, const std::wstring& what) {
    using namespace ui;
    const float w = column(), x = (W - w) / 2;
    text(title, {x, y, w, 44}, F_HEADLINE, col::on_surface, A_CENTER);
    const float h = text_height(what, F_BODY, w);
    text(what, {x, y + 54, w, h + 4}, F_BODY, col::on_surface_variant, A_CENTER, true);
    return y + 54 + h + 28;
}

Rc centred(float y, float w, float h) { return {(ui::W - w) / 2, y, w, h}; }
} // namespace

void first_start_init(const std::wstring& dir) { s_dir = s_maker.dir = dir; }

// the data files are those of this version: their list begins as it does
static bool data_ready() {
    const std::string first = game_data::first_line_of_list();
    const std::wstring list = plat::from_utf8(game_data::FOLDER) + plat::kSep + plat::from_utf8(game_data::LIST);
    return maker_text(s_dir + list, first.size()).compare(0, first.size(), first) == 0;
}

// another version of the game was made ready here: up to 0.19 that was a library of its code
static bool was_ready(const std::wstring& game) {
    return exists(s_dir + game + L".code") || exists(s_dir + plat::from_utf8(game_data::FOLDER) + plat::kSep + plat::from_utf8(game_data::LIST));
}

bool first_start_ready(const std::wstring& game) {
    return maker_there(s_dir) ? data_ready() : exists(s_dir + game + kExe);
}

void first_start_disc(const FirstStartDisc& d, bool chosen) {
    const bool other = chosen || d.cue != s_disc.cue || d.state != s_disc.state;
    if (s_maker.running() && !(d.cue == s_disc.cue && d.state == 1)) stop();
    if (s_maker.running()) return; // the disc being made is still the one
    s_disc = d;
    if (d.state == 1 && first_start_ready(d.game)) {
        if (s_page != PG_READY) s_open = false; // a disc whose game is there already
        return;
    }
    if (d.state == 1 && !maker_there(s_dir)) { s_open = false; return; } // a build of one's own: the pages say what is missing
    if (s_open && !other) return;
    s_open = true;
    s_bad.clear();
    s_page = d.state == 1 ? PG_CONFIRM : PG_DISC;
    if (d.state >= 2) first_start_problem(d.title, d.detail + (d.state == 2 ? L"." : L""));
    const bool begun = s_maker.begun();
    if (d.state == 1 && !chosen && (begun || was_ready(d.game))) { // stopped halfway, or an update: no question to ask
        s_again = !begun;
        make();
    }
}

bool first_start_problem(const std::wstring& title, const std::wstring& what) {
    if (!s_open || s_page != PG_DISC) return false;
    s_bad = title;
    s_bad_why = what;
    return true;
}

void first_start_enter() {
    s_enter = true;
    plat::redraw();
}

bool first_start_on() { return s_open; }
bool first_start_over() { return !s_open || s_page == PG_READY; }

FirstStartAsk first_start_draw(int& language) {
    using namespace ui;
    FirstStartAsk ask = FS_NOTHING;
    const bool enter = s_enter; // for the page that was up when it was pressed
    s_enter = false;
    look::set_ground(look::G_GRASS);
    look::land_full(H - 78);
    look::art("crates_pile", {18, H - 210, 180, 150});
    look::art(s_page == PG_READY ? "buddy_cheer" : "bot", {W - 188, H - 210, 164, 150});
    look::use_night();
    look::art("logo", {W / 2 - 120, 4, 240, 97});
    steps(s_page == PG_READY ? 2 : s_page == PG_MAKING || s_page == PG_FAILED ? 1 : 0);
    const float top = 192;
    if (s_page == PG_DISC) {
        float y = heading(top, T(L"Which disc do you have?"), T(L"Team Buddies plays from a copy of your own PlayStation disc. Choose its .cue file, or drop it on this window."));
        const Rc drop = centred(y, column(), 150);
        look::board(drop, 18);
        if (button_hero(ID_FS_CHOOSE, {drop.x + drop.w / 2 - 130, drop.y + 28, 260, 56}, T(L"Choose the disc"), ic::disc) || enter) ask = FS_CHOOSE_DISC;
        text(T(L"The .cue sits next to a big .bin file: keep the two together"), {drop.x + 16, drop.y + 102, drop.w - 32, 22}, F_BODY_SMALL, col::on_surface_variant, A_CENTER);
        y = drop.b() + 20;
        look::use_night();
        if (!s_bad.empty()) {
            const float w = column(), th = text_height(s_bad_why, F_BODY, w - 80);
            const Rc c = centred(y, w, 54 + th);
            look::board(c);
            icon(ic::warning, {c.x + 18, c.y + 14, 24, 24}, col::error);
            text(s_bad, {c.x + 56, c.y + 14, w - 80, 22}, F_BUTTON, col::error);
            text(s_bad_why, {c.x + 56, c.y + 38, w - 80, th + 2}, F_BODY, col::on_surface, A_LEFT, true);
        } else
            text(T(L"The disc that works: the European one in English, Spanish and Italian (SCES-02986)"), centred(y, column(), 22), F_BODY_SMALL, col::on_surface_variant, A_CENTER);
    } else if (s_page == PG_CONFIRM) {
        float y = heading(top, T(L"Found your disc"), T(L"The game is made from it on this computer, once. Nothing is downloaded or installed."));
        const Rc c = centred(y, column(), 156);
        look::board(c, 18);
        look::art("story", {c.x + 18, c.y + 18, 58, 58});
        text(s_disc.title, {c.x + 88, c.y + 22, c.w - 110, 26}, F_TITLE_LARGE, col::on_surface);
        text(T(L"English, Italian and Spanish") + (L" \u00B7 " + s_disc.detail), {c.x + 88, c.y + 50, c.w - 110, 22}, F_BODY_SMALL, col::on_surface_variant);
        const std::vector<std::wstring> names = {L"English", L"Italiano", L"Espa\u00F1ol"};
        int v = std::clamp(language, 0, 2);
        const float sw = segmented_width(names);
        text(T(L"Play in"), {c.x + 88, c.y + 100, 120, 24}, F_TITLE, col::on_surface);
        if (segmented(ID_FS_LANG, {c.r() - 22 - sw, c.y + 92, sw, 40}, names, v)) language = v;
        y = c.b() + 28;
        look::use_night();
        if (button_hero(ID_FS_MAKE, centred(y, 260, 56), T(L"Make the game"), ic::play) || enter) {
            language = std::clamp(language, 0, 2);
            s_again = false;
            make();
        }
        if (button_text(ID_FS_OTHER, centred(y + 68, 200, 40), T(L"Choose another disc"))) ask = FS_CHOOSE_DISC;
    } else if (s_page == PG_MAKING) {
        float y = heading(top, s_again ? T(L"Updating your game") : T(L"Making your game"), T(L"You can use the computer meanwhile. If you close this, it goes on next time."));
        const Rc bar = centred(y + 16, column(), 12);
        const float share = anim(ID_FS_BAR, (float)s_maker.pct / 100, 6);
        look::bar(bar, 0, share);
        text(std::to_wstring(s_maker.pct) + L"%", {bar.x, bar.y + 26, 100, 24}, F_TITLE, col::on_surface);
        const std::wstring left = s_maker.time_left();
        text(left.empty() ? T(L"Usually less than a minute, only once") : left, {bar.x + 100, bar.y + 26, bar.w - 100, 24}, F_BODY, col::on_surface_variant, A_RIGHT);
        if (button_text(ID_FS_CANCEL, centred(bar.y + 84, 140, 40), T(L"Stop"))) { stop(); s_page = PG_CONFIRM; }
    } else if (s_page == PG_FAILED) {
        const MakerWords w = maker_words(s_maker.error);
        const float y = heading(top, w.title, w.what) + 12;
        const bool again = w.other_disc ? button_hero(ID_FS_OTHER, centred(y, 260, 56), T(L"Choose another disc"), ic::disc)
                                        : button_hero(ID_FS_RETRY, centred(y, 260, 56), T(L"Try again"), ic::reset);
        if (again || enter) { if (w.other_disc) ask = FS_CHOOSE_DISC; else make(); }
        if (button_text(ID_FS_COPY, centred(y + 68, 220, 40), s_copied ? T(L"Report copied") : T(L"Copy the report"), s_copied ? ic::check : (wchar_t)0)) s_copied = s_maker.copy_report();
        if (button_text(ID_FS_HELP, centred(y + 112, 220, 40), T(L"Get help on Discord"))) ask = FS_HELP;
        if (!w.other_disc && button_text(ID_FS_OTHER, centred(y + 156, 220, 40), T(L"Choose another disc"))) ask = FS_CHOOSE_DISC;
    } else {
        const float y = heading(top, T(L"Ready to play!"), T(L"Online and Offline Battle are ready now. The story gets ready in the background: its page shows how far it is.")) + 12;
        const Rc a = {W / 2 - 270, y, 260, 56}, b = {W / 2 + 10, y, 260, 56};
        if (button_hero(ID_FS_ONLINE, a, T(L"Play online"), ic::game) || enter) { s_open = false; ask = FS_ONLINE; }
        if (button_tonal(ID_FS_STORY, b, T(L"Story Mode"), ic::play)) { s_open = false; ask = FS_STORY; }
    }
    return ask;
}

void first_start_tick() {
    if (!s_maker.running()) { plat::kill_timer(TIMER_FIRST); return; }
    if (s_maker.poll()) {
        plat::kill_timer(TIMER_FIRST);
        s_page = s_maker.done && first_start_ready(s_disc.game) ? PG_READY : PG_FAILED;
    }
    plat::redraw();
}

void first_start_stop() { stop(); }

void first_start_shots(const std::wstring& dir, void (*frame)()) {
    const FirstStartDisc had = s_disc;
    const bool open = s_open;
    const Page page = s_page;
    s_open = true;
    s_again = false;
    const auto shot = [&](Page p, const wchar_t* name, int frames = 3) {
        s_page = p;
        ui::snapshot(dir + L"launcher_first_" + name + L".png", frame, frames);
    };
    s_bad.clear();
    shot(PG_DISC, L"disc");
    first_start_problem(L"Track file missing", L"Team Buddies (Europe).bin is not next to the .cue. Put the two files in the same folder, then choose the .cue again.");
    shot(PG_DISC, L"disc_problem");
    first_start_problem(L"This disc no longer works", L"You need the European disc in English, Spanish and Italian (SCES-02986). Yours is the USA one.");
    shot(PG_DISC, L"disc_usa");
    s_bad.clear();
    s_disc = {1, L"Team Buddies (Europe)", L"SCES-02986", L"TeamBuddiesEU", L""};
    shot(PG_CONFIRM, L"confirm");
    s_maker.pct = 42;
    shot(PG_MAKING, L"making", 12);
    for (const wchar_t* k : {L"DISC", L"SPACE", L"WRITE", L"TOOLS", L"BUILD"}) {
        s_maker.error = k;
        shot(PG_FAILED, (std::wstring(L"failed_") + k).c_str());
    }
    shot(PG_READY, L"ready");
    s_disc = had;
    s_open = open;
    s_page = page;
}
