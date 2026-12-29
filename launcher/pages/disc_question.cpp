// disc_question.cpp - see disc_question.h
#include "disc_question.h"
#include "launcher/ui/look.h"
#include "launcher/ui/plat.h"
#include "launcher/ui/ui.h"
#include "launcher/ui/words.h"
#include <algorithm>
#include <cmath>

enum { ID_FIRST = 930, ID_SECOND }; // a step's two buttons; app.cpp leaves them free

enum Step { CLOSED, ASK, FIND, READY };
static Step s_step = CLOSED;
static bool s_have;                           // a CD that works is chosen
static bool s_just_found;                     // it was chosen here, not in an earlier version
static std::wstring s_trouble;                // ASK: what is wrong with the CD of an earlier version
static std::wstring s_refused, s_refused_why; // FIND: the file just chosen is not the CD
static int s_focus;                           // the button the keys are on: 0 or 1
static bool s_keys, s_pressed;                // the keys are in use; they pressed it

static void go(Step step) {
    s_step = step;
    s_focus = 0;
    s_pressed = false;
    s_refused.clear();
    s_refused_why.clear();
    ui::close_popup();
    ui::request_frame();
}

void disc_question_open(bool have, const std::wstring& trouble) {
    s_have = have;
    s_just_found = false;
    s_trouble = trouble;
    s_keys = false;
    go(have ? READY : ASK);
}

void disc_question_close() { go(CLOSED); }
bool disc_question_is_open() { return s_step != CLOSED; }

void disc_question_found() {
    s_have = s_just_found = true;
    go(READY);
}

void disc_question_refused(const std::wstring& title, const std::wstring& what) {
    go(FIND);
    s_refused = title;
    s_refused_why = what;
}

void disc_question_key(int key) {
    if (key == NK_BACK || key == NK_PAGE_UP || key == NK_PAGE_DOWN) return;
    if (key == NK_CHOOSE) s_pressed = s_keys; // the first key only shows where they are
    else if (s_keys) s_focus = key == NK_LEFT || key == NK_UP ? 0 : key == NK_RIGHT || key == NK_DOWN ? 1 : 1 - s_focus;
    s_keys = true;
    ui::request_frame();
}

// ---------------------------------------------------------------- what the steps are made of
static bool step_button(int which, Rc r, const std::wstring& label, wchar_t glyph, bool main) {
    const int id = ID_FIRST + which;
    const bool clicked = main ? ui::button_hero(id, r, label, glyph) : ui::button_text(id, r, label, glyph);
    const bool focused = s_keys && s_focus == which;
    if (focused) ui::stroke(r.inset(-4, -4), col::tertiary, 16, 3);
    return clicked || (focused && s_pressed);
}

// The question's own page over the whole window; returns where what is under its title begins
static float head(const std::wstring& title, const std::wstring& sub, float top) {
    using namespace ui;
    look::use_night();
    fill({0, 0, W, H}, col::surface);
    look::art("logo", {W / 2 - 110, top, 220, 84});
    text(title, {40, top + 92, W - 80, 40}, F_HEADLINE, col::on_surface, A_CENTER);
    const float width = 860, height = text_height(sub, F_BODY, width);
    text(sub, {(W - width) / 2, top + 136, width, height}, F_BODY, col::on_surface_variant, A_CENTER, true);
    return top + 136 + height + 18;
}

// One line of what a way gives, doesn't, or will give soon; returns the next one's top
enum Given { YES, NO, SOON };
static float given(Given is, const std::wstring& what, const std::wstring& more, float x, float y, float width) {
    using namespace ui;
    circle(x + 13, y + 13, 13, is == YES ? col::success : is == NO ? col::error : col::tertiary);
    icon(is == YES ? ic::check : is == NO ? ic::close : ic::hourglass, {x, y, 26, 26}, 0xFFFFFFFF);
    text(what, {x + 38, y, width - 38, 24}, F_TITLE, col::on_surface);
    const float height = text_height(more, F_BODY_SMALL, width - 38);
    text(more, {x + 38, y + 24, width - 38, height}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    return y + 24 + height + 13;
}

// ---------------------------------------------------------------- the steps
// One way to play, on a board of its own, with its button at the foot
struct Way { const char* art; std::wstring title, needs, button; wchar_t glyph; bool cd; };
static bool way_board(int which, Rc r, const Way& way) {
    using namespace ui;
    look::board(r, 20);
    const float x = r.x + 26, width = r.w - 52;
    look::art(way.art, {x, r.y + 18, 60, 52});
    text(way.title, {x + 74, r.y + 18, width - 74, 30}, F_TITLE_LARGE, col::on_surface);
    text(way.needs, {x + 74, r.y + 48, width - 74, 22}, F_BODY, col::on_surface_variant);
    line(x, r.y + 84, r.r() - 26, r.y + 84, col::outline_variant, 2);
    float y = r.y + 98;
    y = given(YES, T(L"Online and Offline Battle"), T(L"All the modes, with friends or against the computer"), x, y, width);
    y = given(YES, T(L"Maps, weapons and Community"), T(L"The Level Editor too"), x, y, width);
    y = way.cd ? given(YES, T(L"The original voices"), T(L"The Buddies speak in every battle, online and offline"), x, y, width)
               : given(NO, T(L"No original voices"), T(L"The Buddies don't speak. Music and effects are there"), x, y, width);
    way.cd ? given(YES, T(L"Story Mode"), T(L"The missions of the original game"), x, y, width)
           : given(NO, T(L"No Story Mode"), T(L"Its missions are on the CD"), x, y, width);
    return step_button(which, {x, r.b() - 70, width, 48}, way.button, way.glyph, true);
}

static DiscQuestionWay ask() {
    using namespace ui;
    const float top = std::max(14.0f, std::round((H - 660) / 2));
    const std::wstring sub = s_trouble.empty() ? T(L"You can play either way: the CD adds the original voices and Story Mode.")
                                               : T(L"The CD you had chosen can't be used now.") + std::wstring(L" ") + s_trouble;
    const float y = head(T(L"Do you have the original Team Buddies CD?"), sub, top);
    const float gap = 24, width = std::min(470.0f, (W - 48 - gap) / 2), x = std::round((W - 2 * width - gap) / 2), height = 402;
    const Way without = {"online", T(L"Without the CD"), T(L"Ready now: nothing else is needed"), T(L"Play without the CD"), ic::play, false};
    const Way with = {"story", T(L"With the CD"), T(L"You need a copy of it on this PC"), T(L"Use my CD"), ic::disc, true};
    const bool plays = way_board(0, {x, y, width, height}, without), finds = way_board(1, {x + width + gap, y, width, height}, with);
    look::use_night();
    text(T(L"Players with and without the CD play online together."), {40, y + height + 16, W - 80, 22}, F_TITLE, col::on_surface, A_CENTER);
    text(T(L"Not sure? Play without: you can add the CD whenever you like, on the Story Mode page."), {40, y + height + 40, W - 80, 22}, F_BODY,
         col::on_surface_variant, A_CENTER);
    if (finds) go(FIND);
    return plays ? DISC_WAY_WITHOUT : DISC_WAY_NONE;
}

// One of the two files of a CD's copy, as the player sees them in the folder
static void file_tile(Rc r, const std::wstring& name, const std::wstring& what, bool choose) {
    using namespace ui;
    fill(r, choose ? col::primary_container : 0xFFFFFFFF, 12);
    stroke(r, choose ? col::on : col::outline_variant, 12, choose ? 3.0f : 2.0f);
    icon(choose ? ic::notes : ic::disc, {r.x + 14, r.y, 28, r.h}, col::on_surface, F_ICON_LARGE);
    text(name, {r.x + 54, r.y + 9, r.w - 64, 24}, F_TITLE, col::on_surface);
    text(what, {r.x + 54, r.y + 32, r.w - 64, 20}, F_BODY_SMALL, col::on_surface_variant);
}

static float numbered(int n, const std::wstring& what, const std::wstring& more, float x, float y, float width) {
    using namespace ui;
    circle(x + 15, y + 15, 15, col::tertiary);
    text(std::to_wstring(n), {x, y, 30, 30}, F_HEAD, col::on_tertiary, A_CENTER);
    text(what, {x + 44, y + 3, width - 44, 24}, F_TITLE, col::on_surface);
    const float height = more.empty() ? 0 : text_height(more, F_BODY_SMALL, width - 44);
    if (height > 0) text(more, {x + 44, y + 28, width - 44, height}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    return y + 28 + height + 14;
}

static DiscQuestionWay find() {
    using namespace ui;
    const float width = 800, x = std::round((W - width) / 2), inner = width - 56, tx = x + 28;
    const float refused = s_refused.empty() ? 0 : 24 + 24 + text_height(s_refused_why, F_BODY_SMALL, inner - 60);
    const float top = std::max(14.0f, std::round((H - 610 - refused) / 2));
    float y = head(T(L"Find the copy of your CD"), T(L"The game reads the CD from files on your PC, not from the CD drive."), top);
    const Rc board = {x, y, width, 354 + refused};
    look::board(board, 20);
    y += 22;
    if (refused > 0) {
        const Rc r = {tx, y, inner, refused - 12};
        fill(r, col::error_container, 12);
        icon(ic::warning, {r.x + 14, r.y, 28, r.h}, col::error, F_ICON_LARGE);
        text(s_refused, {r.x + 52, r.y + 6, r.w - 62, 24}, F_TITLE, col::on_error_container);
        text(s_refused_why, {r.x + 52, r.y + 30, r.w - 60, r.h - 32}, F_BODY_SMALL, col::on_error_container, A_LEFT, true);
        y += refused;
    }
    y = numbered(1, T(L"Open the folder with the copy of your CD"),
                 T(L"It must be the European CD in English, Italian and Spanish: the code SCES-02986 is printed on it."), tx, y, inner);
    y = numbered(2, T(L"You will see two files: keep them together"), L"", tx, y, inner);
    const float tile = (inner - 44 - 16) / 2;
    file_tile({tx + 44, y - 6, tile, 60}, L"Team Buddies.cue", T(L"Very small: choose this one"), true);
    file_tile({tx + 44 + tile + 16, y - 6, tile, 60}, L"Team Buddies.bin", T(L"Very big: leave it where it is"), false);
    y += 72;
    numbered(3, T(L"Choose the file that ends in .cue"), T(L"You can also drag it onto this window."), tx, y, inner);
    const float by = board.b() - 72;
    const bool chooses = step_button(0, {tx + 44, by, 300, 48}, T(L"Choose the file"), ic::folder, true);
    const std::wstring back = T(L"Back");
    const bool backs = step_button(1, {tx + 44 + 300 + 16, by + 4, text_width(back, F_LABEL) + 32, 40}, back, 0, false);
    look::use_night();
    text(T(L"Only have the CD itself? First save a copy of it on this PC, with a program that makes BIN and CUE files."),
         {(W - width) / 2, board.b() + 16, width, 44}, F_BODY, col::on_surface_variant, A_CENTER, true);
    if (backs || in.escape) go(s_have ? READY : ASK);
    return chooses ? DISC_WAY_CHOOSE : DISC_WAY_NONE;
}

static DiscQuestionWay ready() {
    using namespace ui;
    const float width = 640, x = std::round((W - width) / 2), height = 296;
    const float top = std::max(14.0f, std::round((H - 540) / 2));
    const float y = head(s_just_found ? T(L"CD found!") : T(L"Your CD is already set"),
                         s_just_found ? T(L"You have the whole game: there is nothing else to do.")
                                      : T(L"Battles no longer need it: now it gives the original voices and Story Mode."), top);
    const Rc board = {x, y, width, height};
    look::board(board, 20);
    look::art("buddy_cheer", {board.r() - 176, board.y + 24, 150, 180});
    const float tx = x + 28, inner = width - 56 - 170;
    float gy = given(YES, T(L"Online and Offline Battle"), T(L"You can play right now"), tx, y + 26, inner);
    gy = given(SOON, T(L"The original voices"), T(L"They get ready by themselves while you use the launcher"), tx, gy, inner);
    given(SOON, T(L"Story Mode"), T(L"It gets ready after the voices: its page tells you when"), tx, gy, inner);
    const float by = board.b() - 72;
    const bool plays = step_button(0, {tx, by, 260, 48}, T(L"Go to the game"), ic::play, true);
    const std::wstring other = T(L"Choose another file");
    const bool changes = step_button(1, {tx + 276, by + 4, text_width(other, F_LABEL) + 32, 40}, other, 0, false);
    if (changes) go(FIND);
    return plays ? DISC_WAY_WITH : DISC_WAY_NONE;
}

DiscQuestionWay disc_question_draw() {
    if (s_step == CLOSED) return DISC_WAY_NONE;
    ui::modal_drawing(true);
    const Step step = s_step;
    const DiscQuestionWay way = step == ASK ? ask() : step == FIND ? find() : ready();
    ui::modal_drawing(false);
    s_pressed = false;
    return way;
}
