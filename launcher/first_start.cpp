// first_start.cpp - see first_start.h.
#include "first_start.h"
#include "plat.h"
#include "ui.h"
#include <algorithm>
#include <cmath>

namespace {
enum Page { PG_DISC, PG_CONFIRM, PG_MAKING, PG_FAILED, PG_READY };
enum { ID_FS = 950, ID_FS_CHOOSE, ID_FS_MAKE, ID_FS_OTHER, ID_FS_CANCEL, ID_FS_RETRY, ID_FS_COPY, ID_FS_HELP, ID_FS_ONLINE, ID_FS_STORY, ID_FS_LANG, ID_FS_BAR };

std::wstring s_dir;
FirstStartDisc s_disc;
bool s_open;            // shown: from the first look at a disc that is not ready to a choice on the last page
Page s_page;
std::wstring s_bad, s_bad_why; // what was wrong with the file picked last
long long s_job;
int s_pct;
unsigned long long s_since; // when this run began, and how far it was once the compiler was at work
int s_since_pct;
std::wstring s_err_kind, s_err_text;
bool s_copied;
bool s_again;           // made anew after an update, or gone on with: started without asking
bool s_enter;           // Enter was pressed: the page's main button

#ifdef _WIN32
const wchar_t* const kExe = L".exe";
#else
const wchar_t* const kExe = L"";
#endif

bool exists(const std::wstring& p) { return plat::file_info(p).exists; }
std::wstring maker() { return s_dir + L"maker" + plat::kSep; }
std::wstring log_path() { return s_dir + L"making.log"; }
bool has_maker() { return exists(maker() + L"make_game" + kExe); }

std::string read_text(const std::wstring& path, size_t most) {
    std::string s;
    if (FILE* f = plat::open_file(path, "rb")) {
        char b[4096];
        for (size_t n; s.size() < most && (n = fread(b, 1, sizeof b, f)) > 0;) s.append(b, n);
        fclose(f);
    }
    return s;
}

void failed(const std::wstring& kind, const std::wstring& text) {
    s_err_kind = kind;
    s_err_text = text;
    s_copied = false;
    s_page = PG_FAILED;
}

void make() {
    if (s_job) return;
    s_pct = 0;
    s_since = 0;
    s_page = PG_MAKING;
    s_job = plat::bg_start(maker() + L"make_game" + kExe, s_dir,
                           {plat::to_utf8(s_disc.cue), plat::to_utf8(s_dir.substr(0, s_dir.size() - 1)), plat::to_utf8(s_disc.game)}, {}, log_path());
    if (!s_job) { failed(exists(log_path()) ? L"TOOLS" : L"WRITE", L"make_game didn't start"); return; }
    plat::set_timer(TIMER_FIRST, 250);
}

void stop() {
    if (!s_job) return;
    plat::kill_timer(TIMER_FIRST);
    plat::bg_stop(s_job);
    s_job = 0;
}

// the words for each of make_game's errors: what happened, and what to do about it
struct Words { const wchar_t *title, *what; bool other_disc; };
Words words() {
    if (s_err_kind == L"DISC")
        return {L"This copy of the disc can't be used", L"The game's files on it are damaged or were changed. Make a new copy of your disc, or choose another one.", true};
    if (s_err_kind == L"SPACE")
        return {L"Not enough room on the disk", L"Making the game needs about 300 MB, most of it only for a few minutes. Free some space, then try again.", false};
    if (s_err_kind == L"WRITE")
        return {L"This folder can't be written to", L"Move the whole Team Buddies folder somewhere of yours, like Documents or the desktop, and open the launcher there.", false};
    if (s_err_kind == L"TOOLS")
        return {L"A part of Team Buddies is missing or blocked", L"An antivirus may have stopped it, or the folder wasn't unpacked whole. Unpack the download again; if it happens again, "
                                                                 L"allow this folder in your antivirus.", false};
    return {L"The game couldn't be made", L"Try again: it goes on from where it stopped. If it stops again, copy the report and paste it on our Discord.", false};
}

std::wstring time_left() {
    if (!s_since || s_pct <= s_since_pct + 3) return L"From half a minute to a few minutes, only once";
    const double secs = (double)(plat::ticks_ms() - s_since) / 1000 / (s_pct - s_since_pct) * (100 - s_pct);
    if (secs < 20 && s_pct >= 70) return L"Almost there";
    if (secs < 40) return L"Less than a minute left";
    if (secs < 75) return L"About a minute left";
    return L"About " + std::to_wstring((int)std::ceil(secs / 60)) + L" minutes left";
}

void report() {
    std::string s = "Team Buddies: the game could not be made\n" + plat::to_utf8(plat::kSystem) + ", " + plat::to_utf8(s_disc.game) + ", " +
                    plat::to_utf8(s_err_kind + L" " + s_err_text) + "\n";
    const std::wstring work = s_dir + L"making" + plat::kSep;
    std::vector<std::wstring> logs = {log_path(), work + L"recomp.log", work + L"link.log"};
    for (const std::wstring& n : plat::list_files(work + L"obj" + plat::kSep, L".log")) logs.push_back(work + L"obj" + plat::kSep + n.substr(n.find_last_of(L"\\/") + 1));
    for (const std::wstring& l : logs) {
        const std::string t = read_text(l, 1 << 20);
        if (t.empty()) continue;
        s += "\n== " + plat::to_utf8(l.substr(s_dir.size())) + "\n" + t.substr(t.size() > 1500 ? t.size() - 1500 : 0);
    }
    // it gets pasted in public: the folders, which often name the player, stay out
    for (const std::wstring& path : {s_disc.cue, s_dir}) {
        const std::string dir = plat::to_utf8(path.substr(0, path.find_last_of(L"\\/") + 1));
        for (size_t at = 0; dir.size() > 1 && (at = s.find(dir, at)) != std::string::npos;) s.erase(at, dir.size());
    }
    s_copied = plat::copy_text(s);
}

float column() { return std::min(620.0f, ui::W - 120); }

// the three steps along the top: done, now, to come
void steps(int now) {
    using namespace ui;
    const wchar_t* names[] = {L"Your disc", L"Making the game", L"Play"};
    const float w = 190, x0 = (W - 3 * w) / 2, y = 112;
    for (int i = 0; i < 3; i++) {
        const float cx = x0 + w * i + w / 2;
        if (i) line(cx - w + 24, y, cx - 24, y, i <= now ? col::primary : col::outline_variant, 2);
        circle(cx, y, 15, i <= now ? col::primary : col::surface_highest);
        if (i < now) icon(ic::check, {cx - 12, y - 12, 24, 24}, col::on_primary);
        else text(std::to_wstring(i + 1), {cx - 15, y - 12, 30, 24}, F_LABEL, i == now ? col::on_primary : col::on_surface_variant, A_CENTER);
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

void first_start_init(const std::wstring& dir) { s_dir = dir; }

bool first_start_ready(const std::wstring& game) {
    if (!has_maker()) return exists(s_dir + game + kExe);
    const std::string id = read_text(maker() + L"id.txt", 256);
    return exists(s_dir + game + L".code") && !id.empty() && read_text(s_dir + game + L".code.id", 256) == id;
}

void first_start_disc(const FirstStartDisc& d, bool chosen) {
    const bool other = chosen || d.cue != s_disc.cue || d.state != s_disc.state;
    if (s_job && !(d.cue == s_disc.cue && d.state == 1)) stop();
    if (s_job) return; // the disc being made is still the one
    s_disc = d;
    if (d.state == 1 && first_start_ready(d.game)) {
        if (s_page != PG_READY) s_open = false; // a disc whose game is there already
        return;
    }
    if (d.state == 1 && !has_maker()) { s_open = false; return; } // a build of one's own: the pages say what is missing
    if (s_open && !other) return;
    s_open = true;
    s_bad.clear();
    s_page = d.state == 1 ? PG_CONFIRM : PG_DISC;
    if (d.state == 3) first_start_problem(d.title, d.detail);
    const bool begun = plat::file_info(s_dir + L"making").dir;
    if (d.state == 1 && !chosen && (begun || exists(s_dir + d.game + L".code"))) { // stopped halfway, or an update: no question to ask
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

FirstStartAsk first_start_draw(int& language) {
    using namespace ui;
    FirstStartAsk ask = FS_NOTHING;
    const bool enter = s_enter; // for the page that was up when it was pressed
    s_enter = false;
    fill({0, 0, W, H}, col::surface);
    text(L"TEAM BUDDIES", {0, 40, W, 36}, F_WORDMARK, col::primary, A_CENTER);
    steps(s_page == PG_READY ? 2 : s_page == PG_MAKING || s_page == PG_FAILED ? 1 : 0);
    const float top = 206;
    if (s_page == PG_DISC) {
        float y = heading(top, L"Which disc do you have?", L"Team Buddies plays from a copy of your own PlayStation disc. Choose its .cue file, or drop it on this window.");
        const Rc drop = centred(y, column(), 150);
        fill(drop, col::surface_container, 20);
        stroke(drop, col::outline_variant, 20, 1.5f);
        if (button_hero(ID_FS_CHOOSE, {drop.x + drop.w / 2 - 130, drop.y + 28, 260, 56}, L"Choose the disc", ic::disc) || enter) ask = FS_CHOOSE_DISC;
        text(L"The .cue sits next to a big .bin file: keep the two together", {drop.x + 16, drop.y + 102, drop.w - 32, 22}, F_BODY_SMALL, col::on_surface_variant, A_CENTER);
        y = drop.b() + 20;
        if (!s_bad.empty()) {
            const float w = column(), th = text_height(s_bad_why, F_BODY, w - 80);
            const Rc c = centred(y, w, 54 + th);
            fill(c, col::error_container, 16);
            icon(ic::warning, {c.x + 18, c.y + 14, 24, 24}, col::on_error_container);
            text(s_bad, {c.x + 56, c.y + 14, w - 80, 22}, F_LABEL, col::on_error_container);
            text(s_bad_why, {c.x + 56, c.y + 38, w - 80, th + 2}, F_BODY, col::on_error_container, A_LEFT, true);
        } else
            text(L"Discs that work: USA (SLUS-00869), Europe (SCES-02986 and SCES-01923)", centred(y, column(), 22), F_BODY_SMALL, col::on_surface_variant, A_CENTER);
    } else if (s_page == PG_CONFIRM) {
        float y = heading(top, L"Found your disc", L"The game is made from it on this computer, once. Nothing is downloaded or installed.");
        const Rc c = centred(y, column(), s_disc.pick_language ? 156 : 92);
        fill(c, col::surface_container, 20);
        circle(c.x + 46, c.y + 46, 24, col::primary_container);
        icon(ic::disc, {c.x + 34, c.y + 34, 24, 24}, col::on_primary_container, F_ICON_LARGE);
        text(s_disc.title, {c.x + 88, c.y + 22, c.w - 110, 26}, F_TITLE_LARGE, col::on_surface);
        text(s_disc.languages + L" \u00B7 " + s_disc.detail, {c.x + 88, c.y + 50, c.w - 110, 22}, F_BODY_SMALL, col::on_surface_variant);
        if (s_disc.pick_language) {
            const std::vector<std::wstring> names = {L"English", L"Italian", L"Spanish"};
            int v = std::clamp(language, 0, 2);
            const float sw = segmented_width(names);
            text(L"Play in", {c.x + 88, c.y + 100, 120, 24}, F_TITLE, col::on_surface);
            if (segmented(ID_FS_LANG, {c.r() - 22 - sw, c.y + 92, sw, 40}, names, v)) language = v;
        }
        y = c.b() + 28;
        if (button_hero(ID_FS_MAKE, centred(y, 260, 56), L"Make the game", ic::play) || enter) {
            if (s_disc.pick_language) language = std::clamp(language, 0, 2);
            s_again = false;
            make();
        }
        if (button_text(ID_FS_OTHER, centred(y + 68, 200, 40), L"Choose another disc")) ask = FS_CHOOSE_DISC;
    } else if (s_page == PG_MAKING) {
        float y = heading(top, s_again ? L"Updating your game" : L"Making your game", L"You can use the computer meanwhile. If you close this, it goes on next time.");
        const Rc bar = centred(y + 16, column(), 12);
        fill(bar, col::surface_highest, 6);
        const float share = anim(ID_FS_BAR, (float)s_pct / 100, 6);
        if (share > 0.01f) fill({bar.x, bar.y, std::max(12.0f, bar.w * share), bar.h}, col::primary, 6);
        text(std::to_wstring(s_pct) + L"%", {bar.x, bar.y + 26, 100, 24}, F_TITLE, col::on_surface);
        text(time_left(), {bar.x + 100, bar.y + 26, bar.w - 100, 24}, F_BODY, col::on_surface_variant, A_RIGHT);
        if (button_text(ID_FS_CANCEL, centred(bar.y + 84, 140, 40), L"Stop")) { stop(); s_page = PG_CONFIRM; }
    } else if (s_page == PG_FAILED) {
        const Words w = words();
        const float y = heading(top, w.title, w.what) + 12;
        const bool again = w.other_disc ? button_hero(ID_FS_OTHER, centred(y, 260, 56), L"Choose another disc", ic::disc)
                                        : button_hero(ID_FS_RETRY, centred(y, 260, 56), L"Try again", ic::reset);
        if (again || enter) { if (w.other_disc) ask = FS_CHOOSE_DISC; else make(); }
        if (button_text(ID_FS_COPY, centred(y + 68, 220, 40), s_copied ? L"Report copied" : L"Copy the report", s_copied ? ic::check : (wchar_t)0)) report();
        if (button_text(ID_FS_HELP, centred(y + 112, 220, 40), L"Get help on Discord")) ask = FS_HELP;
        if (!w.other_disc && button_text(ID_FS_OTHER, centred(y + 156, 220, 40), L"Choose another disc")) ask = FS_CHOOSE_DISC;
    } else {
        const float y = heading(top, L"Ready to play!", L"To play another disc later, press Change disc at the bottom.") + 12;
        const Rc a = {W / 2 - 270, y, 260, 56}, b = {W / 2 + 10, y, 260, 56};
        if (button_hero(ID_FS_ONLINE, a, L"Play online", ic::game) || enter) { s_open = false; ask = FS_ONLINE; }
        if (button_tonal(ID_FS_STORY, b, L"Story Mode", ic::play)) { s_open = false; ask = FS_STORY; }
    }
    return ask;
}

void first_start_tick() {
    if (!s_job) { plat::kill_timer(TIMER_FIRST); return; }
    int code = -1;
    const bool running = plat::bg_running(s_job, &code); // asked first: the log is whole once it has ended
    const std::string log = read_text(log_path(), 1 << 20);
    std::wstring kind = L"BUILD", why = L"make_game ended with " + std::to_wstring(code);
    for (size_t at = 0; at < log.size();) {
        size_t end = log.find('\n', at);
        if (end == std::string::npos) end = log.size();
        std::string l = log.substr(at, end - at);
        at = end + 1;
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.rfind("PROGRESS ", 0) == 0) s_pct = std::clamp(atoi(l.c_str() + 9), 0, 100);
        else if (l.rfind("ERROR ", 0) == 0) {
            const size_t sp = std::min(l.find(' ', 6), l.size());
            kind = plat::from_utf8(l.substr(6, sp - 6));
            why = plat::from_utf8(l.substr(std::min(sp + 1, l.size())));
        }
    }
    if (!s_since && s_pct >= 6) { s_since = plat::ticks_ms(); s_since_pct = s_pct; }
    if (!running) {
        stop();
        if (code == 0 && first_start_ready(s_disc.game)) s_page = PG_READY;
        else failed(log.empty() ? L"TOOLS" : kind, why);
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
    s_bad.clear();
    s_disc = {1, L"Team Buddies (Europe)", L"SCES-02986", L"English, Italian and Spanish", true, L"TeamBuddiesEU", L""};
    shot(PG_CONFIRM, L"confirm");
    s_disc.title = L"Team Buddies (USA)";
    s_disc.detail = L"SLUS-00869";
    s_disc.languages = L"English";
    s_disc.pick_language = false;
    shot(PG_CONFIRM, L"confirm_usa");
    s_pct = 42;
    s_since = plat::ticks_ms() - 60000;
    s_since_pct = 6;
    shot(PG_MAKING, L"making", 12);
    for (const wchar_t* k : {L"DISC", L"SPACE", L"WRITE", L"TOOLS", L"BUILD"}) {
        s_err_kind = k;
        shot(PG_FAILED, (std::wstring(L"failed_") + k).c_str());
    }
    shot(PG_READY, L"ready");
    s_disc = had;
    s_open = open;
    s_page = page;
}
