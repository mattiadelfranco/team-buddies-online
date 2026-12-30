// order_drawing.cpp - orders with the mouse as the presenter draws them (order_pointer.cpp says what): the word at the pointer,
// the corners round what it is about, the numbers over the Buddies, the two menus and the panel of who is at what.
//
// Each is a piece of its own, painted again only when what it shows changes.
#include "order_shown.h"
#include "hud_hd.h"
#include "game/battle/memory/game_records.h"
#include "game/menus/loading_screen.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace order_hud {

const char* const WORD[WORDS] = {"", "ATTACK", "ATTACK THE BASE", "DEFEND THE BASE", "DESTROY", "FETCH THE CRATE", "GET IN", "FOLLOW ME", "GO THERE", "STAY THERE"};

bool never_ends(int word) { return word == W_DEFEND_BASE || word == W_STAY; }

// ---------------------------------------------------------------- where things are
Window window_of(int ww, int wh) {
    const float LARGER = 1.3f; // than the HUD's corners: all of this is read at a glance, in the middle of a fight, and clicked on
    Window win;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    win.w = ww;
    win.h = wh;
    win.left = (int)std::floor((ww - vw) / 2);
    win.top = (int)std::floor((wh - vh) / 2);
    win.wide = (int)std::lround(vw);
    win.high = (int)std::lround(vh);
    win.u = hud_hd_unit(vh) * LARGER;
    return win;
}

namespace {
Box box(float x, float y, float w, float h) { return {(int)std::lround(x), (int)std::lround(y), (int)std::lround(w), (int)std::lround(h)}; }
}  // namespace

const float PAD_FOOT = 38; // units: the line under a menu of the pad's that says its buttons

MenuLayout menu_layout(float u, int members, bool by_pad) {
    const int IN_ROW = 6;
    const float edge = 18 * u, disc = 64 * u, gap = 12 * u, all_wide = 118 * u, head = 86 * u, least = by_pad ? 430 * u : 330 * u;
    MenuLayout m;
    float right = 0, bottom = head;
    for (int i = 0; i <= members; i++) {
        const bool all = i == members;
        const int row = all ? (std::max(members, 1) - 1) / IN_ROW : i / IN_ROW, column = all ? members - row * IN_ROW : i % IN_ROW;
        const float x = edge + column * (disc + gap), y = head + row * (disc + gap), w = all ? all_wide : disc;
        m.chips.push_back(box(x, y, w, disc));
        right = std::max(right, x + w);
        bottom = std::max(bottom, y + disc);
    }
    m.w = (int)std::ceil(std::max(right + edge, least));
    m.h = (int)std::ceil(bottom + edge + (by_pad ? PAD_FOOT * u : 0));
    return m;
}

MateLayout mate_layout(float u, bool by_pad) {
    const float edge = 14 * u, wide = 500 * u, head = 78 * u, row = 72 * u, gap = 8 * u;
    MateLayout m;
    for (int i = 0; i < MATE_ROWS; i++) m.rows[i] = box(edge, head + i * (row + gap), wide - 2 * edge, row);
    m.w = (int)std::ceil(wide);
    m.h = (int)std::ceil(head + MATE_ROWS * (row + gap) - gap + edge + (by_pad ? PAD_FOOT * u : 0));
    return m;
}

PanelLayout panel_layout(float u, const std::vector<PanelRow>& rows, bool open, bool by_pad) {
    const float edge = 12 * u, wide = 400 * u, head = 50 * u, tick = 58 * u, row = 52 * u, gap = 6 * u, disc = 38 * u, cross = 44 * u, button = 46 * u;
    const float then = 36 * u, then_left = 74 * u, sign = 34 * u; // what comes after: the line's height, the room of its word, a sign's
    PanelLayout m;
    m.w = (int)std::ceil(wide);
    m.head = box(0, 0, wide, head);
    m.h = (int)std::ceil(head);
    if (!open) return m;
    m.queue = box(edge, head, wide - 2 * edge, tick);
    float y = head + tick + gap;
    for (const PanelRow& r : rows) {
        const float high = row + (r.then.empty() ? 0 : then);
        PanelRowLayout one;
        one.row = box(edge, y, wide - 2 * edge, high);
        one.back = box(wide - edge - cross, y + (row - cross) / 2, cross, cross);
        const int chips = r.everyone ? 0 : std::min((int)r.places.size(), MOST_CHIPS);
        for (int i = 0; i < chips; i++) one.chips.push_back(box(edge + 8 * u + i * (disc + 4 * u), y + (row - disc) / 2, disc, disc));
        for (int i = 0; i < (int)r.then.size(); i++) one.then.push_back(box(edge + then_left + i * sign, y + row - 6 * u, sign, then));
        m.rows.push_back(one);
        y += high + gap;
    }
    if (!rows.empty()) {
        m.all = box(edge, y + 2 * u, wide - 2 * edge, button);
        y += button + 2 * u + gap;
    }
    m.h = (int)std::ceil(y + edge - gap + (by_pad ? PAD_FOOT * u : 0));
    return m;
}

// ---------------------------------------------------------------- the pieces
namespace {

const u32 GOLD = 0xFFD84A, YELLOW = 0xF6C81C, INK = 0x0D0D0E, WHITE = 0xFFFFFF, GREY = 0xB8C0BA, ROW = 0x24503A, RED = 0xF58A6A;

struct Piece {
    VecPic p;
    FpsOverlay o;
    std::string key;
    // true: it is to be painted again, w x h
    bool begin(const std::string& its_key, int w, int h) {
        if (its_key == key) return false;
        key = its_key;
        p.size(w, h);
        return true;
    }
    const FpsOverlay* at(int x, int y) {
        if (o.rgba != p.px.data() || o.w != p.w || o.h != p.h) o.version++;
        o.rgba = p.px.data();
        o.w = p.w;
        o.h = p.h;
        o.x = x;
        o.y = y;
        return &o;
    }
    void painted() { o.version++; }
};

Piece s_mark, s_tag[team::UNIT_PLACES], s_word, s_menu_piece, s_mate_piece, s_panel_piece;

std::string words(const char* english) { return in_players_language(english); }
std::string number(int n) { return std::to_string(n); }

// A cross round (x, y), `half` from its middle to each tip
void cross(VecPic& p, float x, float y, float half, float thick, u32 colour) {
    vec_path(p, "M-1 -1L1 1M-1 1L1 -1", {x, y, half}, VEC_NONE, colour, thick / half);
}

// The sign of what never ends by itself, round (x, y) and `high` high: two rings side by side
float no_end(VecPic& p, float x, float y, float high, u32 colour) {
    const float r = high * 0.36f, thick = high * 0.2f;
    vec_circle(p, x - r + thick / 4, y, r, VEC_NONE, colour, thick);
    vec_circle(p, x + r - thick / 4, y, r, VEC_NONE, colour, thick);
    return 4 * r;
}

// A small arrowhead round (x, y) that points down, or up
void caret(VecPic& p, float x, float y, float half, bool up, u32 colour) {
    vec_path(p, up ? "M-1 0.5L0 -0.6L1 0.5Z" : "M-1 -0.5L0 0.6L1 -0.5Z", {x, y, half}, colour);
}

// An order's sign, `high` high round (x, y): the game's own that float over a Buddy who was told (hd_mark.cpp), and for the
// orders that have none there a flag on the place to keep and a wheel to get in at
void sign(VecPic& p, int word, float x, float y, float high) {
    const float k = high / 76;
    const VecAt at{x - 31 * k, y - 40 * k, k};
    switch (word) {
    case W_ATTACK: case W_ATTACK_BASE: case W_DESTROY: hd_order_sign(p, HD_ATTACK, x, y, high); break;
    case W_FETCH: hd_order_sign(p, HD_BUILD, x, y, high); break;
    case W_DEFEND_BASE: hd_order_sign(p, HD_DEFEND, x, y, high); break;
    case W_GO: case W_STAY:
        vec_path(p, "M19 6L62 25L19 46Z", at, 0x3AA82C, INK, 6);
        vec_path(p, "M7 4H21V76H7Z", at, 0xF4F4F4, INK, 6);
        break;
    case W_GET_IN:
        vec_circle(p, x, y, 29 * k, VEC_NONE, INK, 16 * k);
        vec_path(p, "M31 40V14M31 40L8 53M31 40L54 53", at, VEC_NONE, INK, 14);
        vec_circle(p, x, y, 29 * k, VEC_NONE, 0xDCE1E6, 8 * k);
        vec_path(p, "M31 40V14M31 40L8 53M31 40L54 53", at, VEC_NONE, 0xDCE1E6, 6);
        vec_circle(p, x, y, 9 * k, 0xDCE1E6, INK, 4 * k);
        break;
    default: break;
    }
}

// The sign of what waits: two bars
void pause_sign(VecPic& p, float x, float y, float high) {
    const float k = high / 76;
    vec_path(p, "M12 14H26V66H12ZM36 14H50V66H36Z", {x - 31 * k, y - 40 * k, k}, GOLD, INK, 6);
}

// Under what the pad is on, round the height y: its buttons as the player has them, each with what it does there. One of no
// button (0) is what letting the orders button go does
struct FootButton { u16 button; const char* does; u32 colour; };
void pad_foot(VecPic& p, float x, float y, float room, float u, std::initializer_list<FootButton> buttons) {
    const float high = 12.5f * u, button = 24 * u, gap = 16 * u;
    const float right = x + room;
    for (const FootButton& one : buttons) {
        HdButton its;
        if (one.button && !hd_button_of(0, one.button, its)) continue;
        if (one.button) {
            const float wide = hd_button_width(its, button);
            hd_button(p, its, x + wide / 2, y, button);
            x += wide + 6 * u;
        }
        x += hd_line(p, words(one.does), x, y, high, std::max(1.f, right - x), -1, one.colour) + gap;
    }
}

// The line of a menu of the pad's: what answers it, as `answer` words it for the orders button let go and for a button pressed,
// then the buttons that take the order back and turn the tick
void menu_foot(VecPic& p, const Shown& s, float x, float y, float room, float u, const char* let_go, const char* press) {
    const FootButton answer = s.by_press ? FootButton{PAD_CROSS, press, WHITE} : FootButton{0, let_go, WHITE};
    pad_foot(p, x, y, room, u, {answer, {PAD_CIRCLE, "CANCEL", GREY}, {PAD_SQUARE, "QUEUE", s.queued ? GOLD : GREY}});
}

const FpsOverlay* mark_piece(const Shown& s, float u) {
    if (!s.mark) return nullptr;
    if (s.mark_on_ground) { // over the place, its tip on it
        const int size = (int)std::ceil(56 * u);
        if (s_mark.begin("arrow " + number(size), size, size)) {
            hd_arrow_down(s_mark.p, size / 2.f, size / 2.f, size * 0.86f);
            s_mark.painted();
        }
        return s_mark.at(s.mark_x - size / 2, s.mark_y - size);
    }
    const int room = (int)std::ceil(14 * u), w = s.mark_w + 2 * room, h = s.mark_h + 2 * room;
    if (s_mark.begin("corners " + number(w) + " " + number(h), w, h)) {
        hd_corners(s_mark.p, w / 2.f, h / 2.f, (float)s.mark_w, (float)s.mark_h, u, GOLD);
        s_mark.painted();
    }
    return s_mark.at(s.mark_x - w / 2, s.mark_y - h / 2);
}

const FpsOverlay* tag_piece(Piece& piece, const Tag& tag, float u) {
    const float r = 20 * u;
    const int size = (int)std::ceil(2 * r + 8 * u);
    if (piece.begin(number(tag.number) + (tag.gold ? " gold " : " ") + number(size), size, size)) {
        hd_number(piece.p, tag.number, size / 2.f, size / 2.f, r, u, tag.gold);
        piece.painted();
    }
    return piece.at(tag.x - size / 2, tag.y - size);
}

// The word at the pointer: the order, then who goes, and under them the half second that makes it everyone's
const FpsOverlay* word_piece(const Shown& s, const Window& win) {
    if (!s.giving || s.word == W_NONE) return nullptr;
    const float u = win.u, edge = 16 * u, high = 26 * u, disc = 19 * u;
    const bool anyone = s.number > 0 || s.all;
    // with the panel's tick on a plus comes first: this one is added to what he has to do
    const std::string word = (s.queued && anyone ? "+ " : "") + words(WORD[s.word]), all = words("ALL");
    const std::string nobody = words(s.unarmed ? "NO ONE HAS A WEAPON" : s.full ? "QUEUES FULL" : "NO ONE TO SEND");
    const std::string who = s.all ? all : anyone ? std::string() : nobody;
    const float word_w = vec_text_width(word, high / 0.71f), who_w = !who.empty() ? vec_text_width(who, high / 0.71f) : s.number > 0 ? 2 * disc : 0;
    // under them, small: what a click does, which nobody finds out alone
    const char* const HINT[2][2] = {{"CLICK: WHO GOES?", "CLICK: MORE ORDERS"}, {"HOLD: WHO GOES?", "HOLD: MORE ORDERS"}}; // the mouse's, the pad's
    const std::string hint = anyone ? words(HINT[s.by_pad][s.to_mate]) : std::string();
    const float hint_high = 15 * u, hint_w = hint.empty() ? 0 : vec_text_width(hint, hint_high / 0.71f);
    const int w = (int)std::ceil(edge + std::max(word_w + 14 * u + who_w, hint_w) + edge), h = (int)std::ceil((hint.empty() ? 64 : 86) * u);
    const std::string key = word + "|" + who + "|" + hint + "|" + number(s.number) + "|" + number(s.filled) + "|" + number(w);
    if (s_word.begin(key, w, h)) {
        VecPic& p = s_word.p;
        hd_plate(p, 0, 0, (float)w, (float)h, 18 * u, u, PLATE_NIGHT, 0.9f);
        const float middle = 27 * u;
        hd_line(p, word, edge, middle, high, word_w + 1, -1, anyone ? GOLD : GREY);
        const float x = edge + word_w + 14 * u;
        if (!who.empty()) hd_line(p, who, x, middle, high, who_w + 1, -1, WHITE);
        else if (s.number > 0) hd_number(p, s.number, x + disc, middle, disc, u, true);
        // the bar fills while the button is held: full, it is for all
        const float bar_w = w - 2 * edge, bar_y = 49 * u, bar_h = 5 * u;
        if (anyone) {
            vec_rect(p, edge, bar_y, bar_w, bar_h, bar_h / 2, INK, 0.8f);
            if (s.filled > 0) vec_rect(p, edge, bar_y, bar_w * s.filled / FILLED, bar_h, bar_h / 2, s.all ? GOLD : WHITE);
        }
        if (!hint.empty()) hd_line(p, hint, edge, 69 * u, hint_high, hint_w + 1, -1, GREY);
        s_word.painted();
    }
    // below the pointer, to its right; inside the picture
    const int x = std::clamp(s.x + (int)(26 * u), win.left, std::max(win.left, win.left + win.wide - w));
    const int y = std::clamp(s.y + (int)(30 * u), win.top, std::max(win.top, win.top + win.high - h));
    return s_word.at(x, y);
}

const FpsOverlay* menu_piece(const Shown& s, const Window& win) {
    if (!s.menu) return nullptr;
    const float u = win.u;
    const int members = (int)s.numbers.size();
    const MenuLayout m = menu_layout(u, members, s.by_pad);
    std::string key = number(s.menu_word) + "|" + number(s.hot) + "|" + number(s.nearest) + "|" + number(m.w) + "|" + number(g_settings.language) + "|" +
                      number(s.queued) + "|" + number(s.by_pad) + "|" + number(g_input_device);
    for (int one : s.numbers) key += "," + number(one);
    if (s_menu_piece.begin(key, m.w, m.h)) {
        VecPic& p = s_menu_piece.p;
        hd_plate(p, 0, 0, (float)m.w, (float)m.h, 22 * u, u, PLATE_NIGHT, 0.93f);
        const float edge = 18 * u, room = m.w - 2 * edge;
        hd_line(p, (s.queued ? "+ " : "") + words(WORD[s.menu_word]), edge, 32 * u, 26 * u, room, -1, GOLD);
        hd_line(p, words("WHO GOES?"), edge, 64 * u, 16 * u, room, -1, WHITE);
        for (int i = 0; i <= members; i++) {
            const Box& c = m.chips[i];
            const bool hot = i == s.hot;
            const float cx = c.x + c.w / 2.f, cy = c.y + c.h / 2.f, r = c.h / 2.f - 3 * u;
            if (i < members) {
                // a ring round the one a tap would have sent
                if (i == s.nearest && !hot) vec_circle(p, cx, cy, r + 4 * u, VEC_NONE, GOLD, 3 * u);
                hd_number(p, s.numbers[i], cx, cy, r, u, hot);
                continue;
            }
            vec_rect(p, (float)c.x, c.y + 3 * u, (float)c.w, c.h - 6 * u, r, hot ? YELLOW : WHITE, hot ? 1 : 0.9f);
            vec_rect(p, c.x + 2.5f * u, c.y + 5.5f * u, c.w - 5 * u, c.h - 11 * u, r - 2.5f * u, hot ? YELLOW : INK);
            const std::string all = words("ALL");
            const float size = 30 * u, w = std::min(vec_text_width(all, size), c.w - 16 * u);
            vec_text(p, all, cx - w / 2, cy + size * 0.36f, size * w / std::max(1.f, vec_text_width(all, size)), 0, hot ? INK : WHITE);
        }
        if (s.by_pad) menu_foot(p, s, edge, m.h - (PAD_FOOT / 2 + 6) * u, room, u, "LET GO: SEND", "SEND");
        s_menu_piece.painted();
    }
    return s_menu_piece.at(s.menu_x, s.menu_y);
}

// A row that can be clicked: lighter, with a gold edge, under the pointer
void row_plate(VecPic& p, const Box& b, float u, bool hot, float alpha = 1) {
    const float r = 12 * u;
    if (hot) vec_rect(p, b.x - 2.5f * u, b.y - 2.5f * u, b.w + 5 * u, b.h + 5 * u, r + 2.5f * u, GOLD);
    vec_rect(p, (float)b.x, (float)b.y, (float)b.w, (float)b.h, r, hot ? 0x3A6A3C : ROW, alpha);
}

// The menu of a teammate: who he is and what he is at, then what he can be told, each with what it does
const FpsOverlay* mate_piece(const Shown& s, const Window& win) {
    if (!s.mate) return nullptr;
    static const struct { const char* word; const char* does; } ROWS[MATE_ROWS] = {
        {"FOLLOW ME", "DROPS WHAT HE DOES AND COMES WITH YOU"},
        {"DEFEND THE BASE", "GOES TO THE BASE AND FIGHTS WHO ATTACKS IT"},
        {"STAY THERE", "HOLDS HIS PLACE AND FIGHTS WHO COMES NEAR"},
        {"SWITCH TO HIM", "YOU STEER HIM: HIS ORDERS WAIT FOR YOU"}};
    const float u = win.u;
    const MateLayout m = mate_layout(u, s.by_pad);
    const std::string key = number(s.mate_number) + "|" + number(s.mate_job) + "|" + number(s.mate_hot) + "|" + number(s.mate_has_base) + "|" + number(m.w) +
                            "|" + number(g_settings.language) + "|" + number(s.by_pad) + "|" + number(s.by_press) + "|" + number(s.queued) + "|" +
                            number(g_input_device);
    if (s_mate_piece.begin(key, m.w, m.h)) {
        VecPic& p = s_mate_piece.p;
        hd_plate(p, 0, 0, (float)m.w, (float)m.h, 22 * u, u, PLATE_NIGHT, 0.94f);
        const float edge = 22 * u, disc = 24 * u, text = edge + 2 * disc + 14 * u, room = m.w - text - edge;
        hd_number(p, s.mate_number, edge + disc, 40 * u, disc, u, true);
        hd_line(p, "BUDDY " + number(s.mate_number), text, 29 * u, 22 * u, room, -1, WHITE);
        hd_line(p, words("NOW") + ": " + words(s.mate_job == W_NONE ? "WITH YOU" : WORD[s.mate_job]), text, 56 * u, 14 * u, room, -1, GREY);
        for (int i = 0; i < MATE_ROWS; i++) {
            const Box& b = m.rows[i];
            const bool dim = i == ROW_DEFEND && !s.mate_has_base, hot = i == s.mate_hot && !dim;
            row_plate(p, b, u, hot, dim ? 0.45f : 1);
            const float x = b.x + 18 * u, inside = b.w - 36 * u, high = 20 * u;
            const std::string word = words(ROWS[i].word);
            const float wide = hd_line(p, word, x, b.y + 25 * u, high, inside - 3 * high, -1, dim ? GREY : hot ? GOLD : WHITE, dim ? 0.6f : 1);
            if (never_ends(i == ROW_DEFEND ? W_DEFEND_BASE : i == ROW_STAY ? W_STAY : W_NONE)) no_end(p, x + wide + 1.4f * high, b.y + 25 * u, high, dim ? GREY : GOLD);
            hd_line(p, words(dim ? "THE TEAM HAS NO BASE" : ROWS[i].does), x, b.y + 52 * u, 13.5f * u, inside, -1, GREY, dim ? 0.6f : 1);
        }
        if (s.by_pad) menu_foot(p, s, edge, m.h - (PAD_FOOT / 2 + 4) * u, m.w - 2 * edge, u, "LET GO: TELL HIM", "TELL HIM");
        s_mate_piece.painted();
    }
    return s_mate_piece.at(s.mate_x, s.mate_y);
}

// The panel: its name, the tick that has new orders wait, then who is at what and what each does after it, the cross that calls
// them back, and the button that calls everyone
const FpsOverlay* panel_piece(const Shown& s, const Window& win) {
    if (!s.panel) return nullptr;
    const float u = win.u;
    const PanelLayout m = panel_layout(u, s.panel_rows, s.panel_open, s.panel_by_pad);
    std::string key = number(s.panel_open) + "|" + number(s.panel_hot.part) + "|" + number(s.panel_hot.row) + "|" + number(s.panel_hot.chip) + "|" + number(m.w) +
                      "|" + number(g_settings.language) + "|" + number(s.queued) + "|" + number(s.panel_by_pad) + "|" + number(g_input_device);
    for (const PanelRow& r : s.panel_rows) {
        key += ";" + number(r.word) + (r.everyone ? "*" : "") + (r.paused ? "p" : "") + "/" + number(r.crates) + "/" + number(r.holds);
        for (int place : r.places) key += "," + number(place);
        for (int word : r.then) key += ">" + number(word);
    }
    if (s_panel_piece.begin(key, m.w, m.h)) {
        VecPic& p = s_panel_piece.p;
        const PanelHot& hot = s.panel_hot;
        hd_plate(p, 0, 0, (float)m.w, (float)m.h, 18 * u, u, PLATE_NIGHT, 0.9f);
        const float edge = 20 * u, head_y = m.head.h / 2.f + 1 * u;
        const float name_w = hd_line(p, words("ORDERS"), edge, head_y, 19 * u, m.w / 2.f, -1, hot.part == PanelHot::HEAD ? GOLD : WHITE);
        int busy = 0;
        for (const PanelRow& r : s.panel_rows) busy += (int)r.places.size();
        if (!s.panel_open && busy) hd_number(p, busy, edge + name_w + 28 * u, head_y, 15 * u, u, false);
        caret(p, m.w - edge - 10 * u, head_y, 10 * u, s.panel_open, hot.part == PanelHot::HEAD ? GOLD : GREY);
        HdButton onto;
        if (!s.panel_by_pad && hd_button_of(0, PAD_R3, onto)) { // the button that puts the pad on the panel, for who has it on one
            const float high = 22 * u;
            hd_button(p, onto, m.w - edge - 30 * u - hd_button_width(onto, high) / 2, head_y, high);
        }
        if (m.queue.w > 0) { // the tick, its name and under it what it does as it is now
            const Box& b = m.queue;
            const bool on = hot.part == PanelHot::QUEUE;
            row_plate(p, b, u, on);
            const float side = 28 * u, x = b.x + 12 * u, y = b.y + (b.h - side) / 2, text = x + side + 12 * u, room = b.x + b.w - text - 10 * u;
            vec_rect(p, x, y, side, side, 7 * u, s.queued ? 0x3AA82C : WHITE);
            if (s.queued) vec_path(p, "M-0.55 0.02L-0.15 0.42L0.58 -0.4", {x + side / 2, y + side / 2, side / 2}, VEC_NONE, WHITE, 0.24f);
            else vec_rect(p, x + 3 * u, y + 3 * u, side - 6 * u, side - 6 * u, 4.5f * u, INK);
            hd_line(p, words("QUEUE"), text, b.y + 20 * u, 17 * u, room, -1, on || s.queued ? GOLD : WHITE);
            hd_line(p, words(s.queued ? "A NEW ORDER WAITS FOR ITS TURN" : "A NEW ORDER REPLACES THE OLD ONES"), text, b.y + 42 * u, 12.5f * u, room, -1, GREY);
        }
        for (int i = 0; i < (int)m.rows.size(); i++) {
            const PanelRowLayout& at = m.rows[i];
            const PanelRow& r = s.panel_rows[i];
            const bool on_row = hot.row == i;
            row_plate(p, at.row, u, on_row);
            const float middle = at.back.y + at.back.h / 2.f;
            float x = at.row.x + 10 * u;
            if (r.everyone) {
                const std::string all = words("ALL");
                const float high = 16 * u, wide = vec_text_width(all, high / 0.71f) + 20 * u;
                vec_rect(p, x, middle - 17 * u, wide, 34 * u, 17 * u, WHITE);
                hd_line(p, all, x + wide / 2, middle, high, wide, 0, INK);
                x += wide + 10 * u;
            } else {
                for (int c = 0; c < (int)at.chips.size(); c++) {
                    const Box& b = at.chips[c];
                    const bool more = c == MOST_CHIPS - 1 && (int)r.places.size() > MOST_CHIPS;
                    if (more) hd_line(p, "+" + number((int)r.places.size() - c), b.x + b.w / 2.f, middle, 15 * u, (float)b.w, 0, GREY);
                    else hd_number(p, r.places[c] + 1, b.x + b.w / 2.f, middle, b.w / 2.f - 2 * u, u, hot.part == PanelHot::CHIP && hot.row == i && hot.chip == c);
                    x = b.x + b.w + 10 * u;
                }
            }
            // the order's sign and its word, which gives way to the numbers when they leave it no room
            const float sign_high = 30 * u, sign_wide = 30 * u, high = 16 * u, least_room = 70 * u;
            if (r.paused) pause_sign(p, x + sign_wide / 2, middle, sign_high);
            else sign(p, r.word, x + sign_wide / 2, middle, sign_high);
            x += sign_wide + 8 * u;
            const float square = 17 * u, squares = r.holds * (square + 3 * u);
            const float room = at.back.x - x - (never_ends(r.word) ? 44 * u : 8 * u) - (r.holds ? squares + 8 * u : 0);
            const float wide = room < least_room ? 0 : hd_line(p, words(r.paused ? "PAUSED" : WORD[r.word]), x, middle, high, room, -1, WHITE);
            if (never_ends(r.word)) no_end(p, x + wide + (wide > 0 ? 1.3f : 0.9f) * high, middle, high, GOLD);
            // the crates of his vehicle: a square for each it holds, gold when it has one there
            for (int c = 0; c < r.holds; c++) {
                const float left = x + wide + 10 * u + c * (square + 3 * u), top = middle - square / 2;
                vec_rect(p, left, top, square, square, 3 * u, c < r.crates ? INK : GREY);
                vec_rect(p, left + 2.5f * u, top + 2.5f * u, square - 5 * u, square - 5 * u, 1.5f * u, c < r.crates ? GOLD : ROW);
            }
            const bool back = hot.part == PanelHot::BACK && hot.row == i;
            if (back) vec_circle(p, at.back.x + at.back.w / 2.f, middle, 17 * u, 0x5C1210);
            cross(p, at.back.x + at.back.w / 2.f, middle, 8 * u, 4 * u, back ? RED : GREY);
            if (at.then.empty()) continue;
            // under them what he does after it: a sign each, and the name of the one under the pointer, which a click takes out
            const float then_y = at.then[0].y + at.then[0].h / 2.f, small = 12.5f * u;
            hd_line(p, words("THEN"), at.row.x + 12 * u, then_y, small, at.then[0].x - at.row.x - 16 * u, -1, GREY);
            float right = 0;
            for (int c = 0; c < (int)at.then.size(); c++) {
                const Box& b = at.then[c];
                const bool out = hot.part == PanelHot::THEN && hot.row == i && hot.chip == c;
                if (out) vec_circle(p, b.x + b.w / 2.f, then_y, 16 * u, 0x5C1210);
                sign(p, r.then[c], b.x + b.w / 2.f, then_y, 26 * u);
                right = (float)(b.x + b.w);
                if (never_ends(r.then[c])) right += no_end(p, right + 9 * u, then_y, 13 * u, GOLD) + 4 * u;
            }
            if (hot.part == PanelHot::THEN && hot.row == i && hot.chip < (int)r.then.size()) {
                cross(p, right + 12 * u, then_y, 5 * u, 3 * u, RED);
                hd_line(p, words(WORD[r.then[hot.chip]]), right + 24 * u, then_y, small, at.row.x + at.row.w - right - 32 * u, -1, RED);
            }
        }
        if (m.all.w > 0) {
            const bool on = hot.part == PanelHot::ALL;
            row_plate(p, m.all, u, on);
            hd_line(p, words("FOLLOW ME, ALL"), m.all.x + m.all.w / 2.f, m.all.y + m.all.h / 2.f, 16 * u, m.all.w - 24 * u, 0, on ? GOLD : WHITE);
        }
        if (s.panel_by_pad) { // what the pad's button does where it is, and the one that leaves
            const char* does = hot.part == PanelHot::QUEUE ? (s.queued ? "TURN OFF" : "TURN ON") : hot.part == PanelHot::CHIP ? "HIS ORDERS" :
                               hot.part == PanelHot::BACK ? "CALL BACK" : hot.part == PanelHot::THEN ? "REMOVE" : "CALL ALL";
            pad_foot(p, edge, m.h - (PAD_FOOT / 2 + 4) * u, m.w - 2 * edge, u, {{PAD_CROSS, does, WHITE}, {PAD_CIRCLE, "EXIT", GREY}});
        }
        s_panel_piece.painted();
    }
    return s_panel_piece.at(s.panel_right - m.w, s.panel_top);
}

}  // namespace
}  // namespace order_hud

int order_pointer_overlays(int ww, int wh, const FpsOverlay** out) {
    using namespace order_hud;
    for (int i = 0; i < ORDER_OVERLAYS; i++) out[i] = nullptr;
    if (ww <= 0 || wh <= 0 || loading_screen_is_on()) return 0;
    const Shown s = shown_now();
    if (!(s.giving || s.menu || s.mate || s.panel)) return 0;
    const Window win = window_of(ww, wh);
    int n = 0;
    out[n++] = panel_piece(s, win);
    out[n++] = mark_piece(s, win.u);
    for (int i = 0; i < (int)s.tags.size() && i < (int)team::UNIT_PLACES; i++) out[n++] = tag_piece(s_tag[i], s.tags[i], win.u);
    out[n++] = word_piece(s, win);
    out[n++] = menu_piece(s, win);
    out[n++] = mate_piece(s, win);
    return n;
}
