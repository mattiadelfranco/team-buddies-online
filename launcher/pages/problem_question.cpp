// problem_question.cpp - see problem_question.h
#include "problem_question.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/look.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/words.h"
#include "question.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <utility>
#include <vector>

enum { ID_ANSWERS = 932, ID_REPORT = 934, ID_REPORT_COPY, ID_REPORT_CLOSE, ID_REPORT_SCROLL }; // app.cpp leaves them free

static bool s_asks;
static question::Answers s_answers = {ID_ANSWERS};

void problem_question_open() {
    s_asks = true;
    ui::close_popup();
    ui::request_frame();
}
void problem_question_close() { s_asks = false; ui::request_frame(); }
bool problem_question_is_open() { return s_asks; }

// ---------------------------------------------------------------- the question
struct Line { const wchar_t *what, *more; };

static void list_board(Rc r, wchar_t glyph, const std::wstring& title, question::Given is, const std::vector<Line>& lines) {
    using namespace ui;
    look::board(r, 20);
    const float x = r.x + 26, width = r.w - 52;
    icon(glyph, {x, r.y + 18, 28, 30}, col::on_surface, F_ICON_LARGE);
    text(title, {x + 40, r.y + 18, width - 40, 30}, F_TITLE_LARGE, col::on_surface);
    line(x, r.y + 62, r.r() - 26, r.y + 62, col::outline_variant, 2);
    float y = r.y + 78;
    for (const Line& one : lines) y = question::given(is, T(one.what), T(one.more), x, y, width);
}

ProblemAnswer problem_question_draw() {
    using namespace ui;
    if (!s_asks) return PROBLEM_NONE;
    static const std::vector<Line> holds = {
        {N_(L"What went wrong"), N_(L"A crash, a freeze, an error, a slow battle or an online one out of step")},
        {N_(L"What your PC is made of"), N_(L"System, processor, memory, graphics card and its driver")},
        {N_(L"How the battle was going"), N_(L"Map, teams, framerate, graphics settings and, online, the ping")},
        {N_(L"The game's technical notes"), N_(L"Only the lines needed to find the fault")},
    };
    static const std::vector<Line> never = {
        {N_(L"Who you are"), N_(L"Nickname, account, the name of your PC's user")},
        {N_(L"What you write"), N_(L"Chats and room codes")},
        {N_(L"What is yours"), N_(L"Folders, saves, the names of custom maps and weapons")},
        {N_(L"Where you connect from"), N_(L"Your IP address is not kept with the report")},
    };
    modal_drawing(true);
    const float top = std::max(14.0f, std::round((H - 660) / 2));
    const float y = question::head(T(L"Tell us when something goes wrong?"),
                                   T(L"If the game crashes, freezes or runs slowly, the launcher can send us a report by itself: it helps us fix it. The game works the same either way."), top);
    const float gap = 24, width = std::min(470.0f, (W - 48 - gap) / 2), x = std::round((W - 2 * width - gap) / 2), height = 338;
    static float scroll; // a phone's screen is lower than the lists
    const Rc view = {0, y, W, std::min(height, H - y - 106)};
    scroll_area(view, height, scroll);
    push_clip({view.x, view.y - 2, view.w, view.h + 4}); // the boards' outlines are around them
    list_board({x, y - scroll, width, height}, ic::send, T(L"In a report"), question::YES, holds);
    list_board({x + width + gap, y - scroll, width, height}, ic::lock, T(L"Never in a report"), question::NO, never);
    pop_clip();
    const float by = y + view.h + 20;
    look::use_night();
    const bool yes = s_answers.button(0, {x, by, width, 48}, T(L"Yes, send them"), ic::check, true);
    const bool no = s_answers.button(1, {x + width + gap, by, width, 48}, T(L"No, thanks"), ic::close, true);
    look::use_night();
    text(T(L"Reports are deleted after 90 days. In Settings, under Game, you can change your mind and read the last one."), {40, by + 64, W - 80, 22}, F_BODY,
         col::on_surface_variant, A_CENTER);
    modal_drawing(false);
    return yes ? PROBLEM_YES : no ? PROBLEM_NO : PROBLEM_NONE;
}

// ---------------------------------------------------------------- the last report
struct ReportLine { std::wstring name, value; }; // name "": a line of the log
static bool s_reads, s_sent;
static std::string s_json;
static std::vector<ReportLine> s_lines;
static float s_scroll;

struct Label { const char* field; const wchar_t* name; const wchar_t* unit; };
static const Label k_labels[] = {
    {"kind", N_(L"What went wrong"), L""}, {"where", N_(L"Where"), L""}, {"version", N_(L"Game version"), L""}, {"game", N_(L"Game"), L""},
    {"system", N_(L"System"), L""}, {"cpu", N_(L"Processor"), L""}, {"threads", N_(L"Processor threads"), L""}, {"ram_mb", N_(L"Memory"), L" MB"},
    {"gpu", N_(L"Graphics card"), L""}, {"gpu_driver", N_(L"Graphics driver"), L""}, {"gpu_api", N_(L"Drawn with"), L""},
    {"vram_mb", N_(L"Graphics card's memory"), L" MB"}, {"refresh_hz", N_(L"Screen"), L" Hz"}, {"window", N_(L"Window"), L""},
    {"resolution", N_(L"Resolution"), L""}, {"anti_aliasing", N_(L"Anti-aliasing"), L""}, {"frame_rate", N_(L"Frame rate"), L""}, {"vsync", L"V-Sync", L""},
    {"map", N_(L"Map"), L""}, {"type", N_(L"Battle type"), L""}, {"teams", N_(L"Teams"), L""}, {"buddies", L"Buddies", L""},
    {"players", N_(L"Players online"), L""}, {"seconds", N_(L"Battle length"), L" s"}, {"fps", N_(L"Pictures a second"), L""},
    {"fps_wanted", N_(L"Pictures a second expected"), L""}, {"fps_low", N_(L"Pictures a second when slow"), L""}, {"low_seconds", N_(L"Slow for"), L" s"},
    {"worst_ms", N_(L"Longest wait for a picture"), L" ms"}, {"steps_hz", N_(L"Game steps a second"), L""},
    {"card_wait", N_(L"Time waiting for the graphics card"), L"%"}, {"ping_ms", L"Ping", L" ms"}, {"ping_most_ms", N_(L"Highest ping"), L" ms"},
    {"waits", N_(L"Waiting for other players"), L" s"}, {"exit_code", N_(L"Exit code"), L""},
};

static std::wstring value_of(const tbmap::Json& value) {
    if (value.kind == tbmap::Json::STR) return plat::from_utf8(value.str);
    wchar_t text[32];
    swprintf(text, 32, std::floor(value.num) == value.num ? L"%.0f" : L"%.1f", value.num);
    return text;
}

static std::wstring what_went_wrong(const std::string& kind) {
    static const std::pair<const char*, const wchar_t*> k_kinds[] = {
        {"crash", N_(L"The game closed by itself")}, {"hang", N_(L"The game froze")}, {"error", N_(L"The game stopped with an error")},
        {"apart", N_(L"An online battle went out of step")}, {"slow", N_(L"A battle was slow")},
    };
    for (const auto& one : k_kinds) if (kind == one.first) return T(one.second);
    return plat::from_utf8(kind);
}

void last_report_open(const std::string& json, bool sent) {
    s_reads = true;
    s_sent = sent;
    s_json = json;
    s_lines.clear();
    s_scroll = 0;
    tbmap::Json report;
    if (tbmap::json_read(json, report)) {
        for (const Label& label : k_labels)
            if (const tbmap::Json* const value = report.get(label.field))
                s_lines.push_back({T(label.name), !strcmp(label.field, "kind") ? what_went_wrong(value->str) : value_of(*value) + label.unit});
        const tbmap::Json* const log = report.get("log");
        std::wstring rest = log ? plat::from_utf8(log->str) : L"";
        if (!rest.empty()) s_lines.push_back({T(L"The game's technical notes"), L""});
        for (size_t end; (end = rest.find(L'\n')) != std::wstring::npos; rest.erase(0, end + 1)) s_lines.push_back({L"", rest.substr(0, end)});
    }
    ui::close_popup();
    ui::request_frame();
}
void last_report_close() { s_reads = false; ui::request_frame(); }
bool last_report_is_open() { return s_reads; }

static float line_height(const ReportLine& one, float width) {
    const bool log = one.name.empty();
    return log ? ui::text_height(one.value, F_BODY_SMALL, width) + 2 : std::max(26.0f, ui::text_height(one.value, F_BODY, width - 250) + 4);
}

static void lines_draw(Rc view) {
    using namespace ui;
    const float width = view.w - 20;
    float total = 0;
    for (const ReportLine& one : s_lines) total += line_height(one, width);
    const float most = scroll_area(view, total, s_scroll, 72);
    const float shown = anim(ID_REPORT_SCROLL, s_scroll, 20);
    push_clip(view);
    float y = view.y - shown;
    for (const ReportLine& one : s_lines) {
        const float height = line_height(one, width);
        if (y + height >= view.y && y <= view.b()) {
            const bool log = one.name.empty();
            if (!log) text(one.name, {view.x, y, 240, 22}, F_LABEL, col::on_surface_variant);
            text(one.value, log ? Rc{view.x, y, width, height} : Rc{view.x + 250, y, width - 250, height}, log ? F_BODY_SMALL : F_BODY, col::on_surface, A_LEFT, true);
        }
        y += height;
    }
    pop_clip();
    if (most <= 0) return;
    const float thumb = std::max(32.0f, view.h * view.h / total);
    fill({view.r() - 4, view.y + (view.h - thumb) * (shown / most), 4, thumb}, col::alpha(col::on_surface_variant, 0.38f), 2);
}

void last_report_draw() {
    using namespace ui;
    const float t = anim(ID_REPORT, s_reads ? 1.0f : 0.0f, s_reads ? 14.0f : 1000.0f);
    if (!s_reads) return;
    const bool none = s_lines.empty();
    const std::wstring sub = none ? T(L"Nothing has gone wrong so far, so there is no report.")
                           : s_sent ? T(L"This is all that was sent, word for word.") : T(L"This is all that will be sent, word for word, at the next chance.");
    const float pad = 24, dw = std::min(760.0f, W - 48), dh = none ? 190.0f : std::min(560.0f, H - 60);
    const Rc d = {std::round((W - dw) / 2), std::round((H - dh) / 2 + (1 - t) * 24), dw, dh};
    look::scrim(t);
    modal_drawing(true);
    look::board(d, 20);
    text(T(L"The last report"), {d.x + pad, d.y + pad, dw - 2 * pad, 30}, F_TITLE_LARGE, col::on_surface);
    text(sub, {d.x + pad, d.y + pad + 34, dw - 2 * pad, 24}, F_BODY, col::on_surface_variant);
    const float by = d.b() - pad - 40;
    if (!none) lines_draw({d.x + pad, d.y + pad + 72, dw - 2 * pad, by - 16 - (d.y + pad + 72)});
    const std::wstring close = T(L"Close"), copy = T(L"Copy it all");
    const float close_width = text_width(close, F_LABEL) + 48, copy_width = text_width(copy, F_LABEL) + 60;
    const bool closes = button_filled(ID_REPORT_CLOSE, {d.r() - pad - close_width, by, close_width, 40}, close);
    if (!none && button_text(ID_REPORT_COPY, {d.r() - pad - close_width - 8 - copy_width, by, copy_width, 40}, copy, ic::copy)) plat::copy_text(s_json);
    modal_drawing(false);
    if (closes || in.escape) last_report_close();
}
