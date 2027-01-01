// chat_box.cpp - the online conversation (game/online/chat.h) while a match runs: what is said shows for some seconds at the
// left, between the radar and the MENU button, where the HUD has nothing; and a key (BA_CHAT) opens it to write.
//
// While it is open this machine's player writes: the letters come from the window (chat_key_down, chat_letter), ENTER sends and
// ESC closes, and the battle, which goes on, gets nothing from this machine's keys and pad, so that a letter moves nobody (the HUD's
// own buttons still take clicks). It has the last
// lines said, the fixed phrases for who has only a pad (LEFT and RIGHT choose, CROSS sends) and the names of the others, which
// one press mutes. What was being written stays there when it closes.
//
// Presentation and this machine's pad only: no rule of the battle reads any of this. The presenter draws what the game's thread
// says (s_mutex).
//
// TB_CHAT="300=2 Luca:ciao;400=open;420=type hello;440=key Enter" (tests, offline too): from those input frames on player 2, called
// Luca, says so, the chat opens, and those letters and keys are pressed.
#include "game/online/chat.h"
#include "game/platform/platform_common.h"
#include "hud_hd.h"
#include "hud_players.h"
#include "hud_views.h"
#include "shared/keys.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- the state, which the game's thread writes
struct Choice { // what can be pressed in the open box
    enum Kind { PHRASE, MUTE } kind;
    int number;             // of the phrase, or of the player
    std::string words;      // Latin-1
    std::string who;        // MUTE: the name that chat.h knows
    bool is_muted = false;
    bool operator==(const Choice& o) const { return kind == o.kind && number == o.number && words == o.words && is_muted == o.is_muted; }
};
struct Place { int x = 0, y = 0, w = 0, h = 0; bool has(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; } };

constexpr int NOTHING = -1;
constexpr int WAIT_SHOWN_MS = 1500, HINT_MS = 12000;

std::mutex s_mutex;                 // of all of these
bool s_open = false;
std::string s_draft;                // UTF-8
std::vector<Choice> s_choices;
int s_chosen = NOTHING;             // of s_choices
long long s_wait_until = 0;         // the last line could not go yet: says so until then
long long s_hint_until = 0;         // which key opens it
std::vector<Place> s_places;        // of s_choices as last drawn, in the window

// the game's thread alone
u16 s_held = 0;                     // buttons down when it closed: kept from the battle until let go
u16 s_pad_before = 0;
bool s_key_before = false, s_click_before = false, s_match_before = false;
bool s_skip_letter = false;         // the key pressed last is the one that opened it, or repeats that
std::string s_test_names[FLOW_PLAYERS];

long long ms_from_now(int ms) { return plat_ticks() + plat_tick_hz() * ms / 1000; }

bool is_test() {
    static const bool test = getenv("TB_CHAT") != nullptr;
    return test;
}
bool match_runs() { return netplay_active() ? !netplay_warping() : is_test() && netplay_lobby().stage == LOBBY_OFF; }

// ---------------------------------------------------------------- opening, writing, sending
std::vector<Choice> choices_now() {
    std::vector<Choice> all;
    for (int i = 0; i < chat::PHRASES; i++) all.push_back({Choice::PHRASE, i, in_players_language(chat::PHRASE[i]), ""});
    const auto add_player = [&](int number, const std::string& who) {
        if (!who.empty()) all.push_back({Choice::MUTE, number, latin1(who.c_str()), who, chat::is_muted(who)});
    };
    const NetPlayers session = netplay_players();
    for (int i = 0; i < session.count; i++) {
        const NetPlayer& player = session.p[i];
        if (!player.me && !player.out && player.named) add_player(i, name_shown(player.name, player.reg));
    }
    if (is_test() && !session.count)
        for (int i = 1; i < FLOW_PLAYERS; i++) add_player(i, s_test_names[i]);
    return all;
}

void open_box(bool by_pad) {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_open = true;
    s_choices = choices_now();
    s_chosen = by_pad ? 0 : NOTHING;
    s_wait_until = 0;
    s_skip_letter = true;
    plat_text_input(true);
}

void close_box() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (!s_open) return;
    s_open = false;
    s_held = 0xFFFF;
    plat_text_input(false);
}

void say_wait() {
    std::lock_guard<std::mutex> lock(s_mutex);
    s_wait_until = ms_from_now(WAIT_SHOWN_MS);
}

bool send_line(const std::string& text) {
    if (netplay_active() || !is_test()) return netplay_chat(text.c_str());
    chat::hear({0, true, chat::TYPED, g_settings.nickname, text});
    return true;
}

// An empty line closes it, as in every game with a chat
void send_draft() {
    std::string text;
    { std::lock_guard<std::mutex> lock(s_mutex); text = chat_text::clean(s_draft.c_str(), s_draft.size()); }
    if (!text.empty() && !send_line(text)) { say_wait(); return; }
    { std::lock_guard<std::mutex> lock(s_mutex); s_draft.clear(); }
    close_box();
}

void press(const Choice& choice) {
    if (choice.kind == Choice::PHRASE) {
        netplay_emote(choice.number + 1);
        close_box();
        return;
    }
    chat::mute(choice.who, !choice.is_muted);
    std::lock_guard<std::mutex> lock(s_mutex);
    s_choices = choices_now();
}

// ---------------------------------------------------------------- the pad and the pointer while it is open
void steer_by_pad(u16 pressed) {
    Choice choice{};
    int chosen;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        const int last = (int)s_choices.size() - 1;
        chosen = std::min(s_chosen, last); // a player who left took their name away
        if (pressed & (PAD_RIGHT | PAD_DOWN)) chosen = chosen >= last ? 0 : chosen + 1;
        if (pressed & (PAD_LEFT | PAD_UP)) chosen = chosen <= 0 ? last : chosen - 1;
        s_chosen = chosen;
        if (chosen != NOTHING) choice = s_choices[(size_t)chosen];
    }
    if (pressed & (PAD_CIRCLE | PAD_TRIANGLE | PAD_START)) close_box();
    else if ((pressed & PAD_CROSS) && chosen != NOTHING) press(choice);
}

// asked at every turn, open or not: a mouse that lies still when the box opens does not take the choice from the pad
bool pointer_moved(int x, int y) {
    static int last_x = -1, last_y = -1;
    const bool moved = x != last_x || y != last_y;
    last_x = x, last_y = y;
    return moved;
}

void steer_by_pointer(bool has_pointer, bool moved, int x, int y, bool click) {
    if (!has_pointer || (!moved && !click)) return;
    Choice choice{};
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        int under = NOTHING;
        for (size_t i = 0; i < s_places.size() && i < s_choices.size(); i++) if (s_places[i].has(x, y)) under = (int)i;
        s_chosen = under;
        if (under == NOTHING) return;
        choice = s_choices[(size_t)under];
    }
    if (click) press(choice);
}

// A game with nobody else in it has nobody to talk to; and once a match begins the key is told for a while
bool can_open() { return match_runs() && g_settings.online_chat && !online_pause_open(); }

void run_test_script() {
    if (!is_test()) return;
    static std::istringstream items(getenv("TB_CHAT"));
    static std::string item;
    static bool has_item = (bool)std::getline(items, item, ';');
    while (has_item && atoi(item.c_str()) <= platform_input_frame()) {
        const std::string what = item.substr(item.find('=') + 1);
        if (what == "open") open_box(false);
        else if (what == "pad") open_box(true);
        else if (what.compare(0, 5, "type ") == 0) {
            s_skip_letter = false;
            for (const char letter : latin1(what.c_str() + 5)) chat_letter((u8)letter);
        } else if (what.compare(0, 4, "key ") == 0) chat_key_down(key_by_name(what.c_str() + 4), false);
        else if (const size_t space = what.find(' '), colon = what.find(':'); colon != std::string::npos && space < colon) {
            const int player = std::clamp(atoi(what.c_str()) - 1, 0, FLOW_PLAYERS - 1);
            s_test_names[player] = what.substr(space + 1, colon - space - 1);
            chat::hear({player, player == 0, chat::TYPED, s_test_names[player], what.substr(colon + 1)});
        }
        has_item = (bool)std::getline(items, item, ';');
    }
}

} // namespace

bool chat_box_is_open() {
    std::lock_guard<std::mutex> lock(s_mutex);
    return s_open;
}
void chat_box_open(bool by_pad) { if (match_runs() && g_settings.online_chat) open_box(by_pad); }

bool player_is_busy() { return online_pause_open() || chat_box_is_open(); }

bool chat_key_down(int key, bool is_repeat) {
    static const int enter = key_by_name("Enter"), escape = key_by_name("Escape"), backspace = key_by_name("Backspace");
    if (!chat_box_is_open()) return false;
    const auto& opens = g_settings.bind.key[BA_CHAT];
    s_skip_letter = is_repeat && key >= 0 && std::find(std::begin(opens), std::end(opens), key) != std::end(opens);
    if (key == backspace) {
        std::lock_guard<std::mutex> lock(s_mutex);
        chat_text::drop_last(s_draft);
    } else if (key == enter && !is_repeat) send_draft();
    else if (key == escape && !is_repeat) close_box();
    return key >= 0; // F1 to F12 are none of keys.h's: they do what they always do
}

void chat_letter(char32_t letter) {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (s_open && !s_skip_letter) chat_text::add(s_draft, letter);
}

void chat_box_input() {
    run_test_script();
    const bool match = match_runs();
    if (match && !s_match_before) {
        std::lock_guard<std::mutex> lock(s_mutex);
        s_draft.clear();
        s_hint_until = ms_from_now(HINT_MS);
    }
    s_match_before = match;

    PadState& pad = g_pads[0];
    const u16 pressed = pad.buttons & (u16)~s_pad_before;
    s_pad_before = pad.buttons;
    int x = -1, y = -1;
    bool down = false;
    const bool has_pointer = hud_mouse(x, y, down), click = has_pointer && down && !s_click_before;
    const bool moved = pointer_moved(x, y);
    s_click_before = has_pointer && down;
    const bool key = plat_focused() && bind_key_held(BA_CHAT), key_pressed = key && !s_key_before;
    s_key_before = key;

    if (chat_box_is_open()) {
        if (!can_open()) close_box();
        else {
            steer_by_pad(pressed);
            steer_by_pointer(has_pointer, moved, x, y, click);
        }
        pad.buttons = 0;
        pad.lx = pad.ly = 0x80;
        return;
    }
    if (key_pressed && can_open()) open_box(false);
    s_held &= pad.buttons;
    pad.buttons &= (u16)~s_held;
}

// ---------------------------------------------------------------- the drawing
namespace {

constexpr u32 OURS = 0xFFD84A, PLAIN = 0xFFFFFF, SOFT = 0xB9C8BC;
constexpr int ALPHA_STEPS = 16;
constexpr float WIDE = 660, PAD = 16, ROW = 34, LETTER_H = 20, GAP = 10; // in units of the HUD's drawings (hud_hd_unit)
constexpr float CHIP_H = 42, FIELD_H = 50, BUTTON_H = 32;
constexpr size_t MOST_SHOWN = 4, MOST_IN_BOX = 7;                    // lines said: that show by themselves, that the open box has

struct Row { // a line said, or a part of a long one
    std::string who, text;           // Latin-1; who: in the first alone
    u32 colour = PLAIN;
    float indent = 0;                // the name's room, in units
    int alpha = ALPHA_STEPS;
    bool begins = false;
};

float wide_of(const std::string& text) { return vec_text_width(text, LETTER_H / 0.71f); }

// The words of a text in rows no wider than the box; the first begins after the name
std::vector<Row> rows_of(const chat::Line& line, int alpha) {
    Row row;
    row.who = (line.who.empty() ? in_players_language("Player") + " " + std::to_string(line.player + 1) : latin1(line.who.c_str())) + ":";
    row.colour = line.mine ? OURS : colour_of_player(line.player);
    row.indent = wide_of(row.who) + 10;
    row.alpha = alpha;
    row.begins = true;
    const float room = WIDE - 2 * PAD;
    const std::string text = line.kind == chat::QUICK ? in_players_language(line.text) : latin1(line.text.c_str());
    std::vector<Row> rows;
    const auto next_row = [&] {
        rows.push_back(row);
        row.who.clear();
        row.text.clear();
        row.indent = 0;
        row.begins = false;
    };
    std::istringstream words(text);
    for (std::string word; words >> word;) {
        const std::string longer = row.text.empty() ? word : row.text + " " + word;
        if (row.indent + wide_of(longer) <= room) { row.text = longer; continue; }
        if (!row.text.empty() || row.indent > 0) next_row();
        while (wide_of(word) > room) { // longer than a row
            size_t fits = word.size();
            while (fits > 1 && wide_of(word.substr(0, fits)) > room) fits--;
            row.text = word.substr(0, fits);
            word.erase(0, fits);
            next_row();
        }
        row.text = word;
    }
    next_row();
    return rows;
}

// How much of a line is still there when the box is closed: a longer one stays longer
int alpha_of(const chat::Line& line, long long now) {
    constexpr int LEAST_MS = 6000, MS_A_LETTER = 60, FADE_IN_MS = 120, FADE_OUT_MS = 500;
    const double age = (double)(now - line.at) * 1000 / (double)plat_tick_hz(), stays = LEAST_MS + MS_A_LETTER * (double)line.text.size();
    return (int)std::lround(std::clamp(std::min(age / FADE_IN_MS, (stays - age) / FADE_OUT_MS), 0.0, 1.0) * ALPHA_STEPS);
}

// What there is to draw, as the state is now
struct Look {
    bool open = false, waits = false, by_pad = false, caret = false;
    std::vector<Row> rows;
    std::string draft;               // Latin-1
    std::vector<Choice> choices;
    int chosen = NOTHING;
    std::string key;                 // that opens it, when it is time to say so
    bool is_empty() const { return !open && rows.empty() && key.empty(); }
    std::string signature() const {
        std::ostringstream all;
        all << open << waits << by_pad << caret << chosen << '|' << draft << '|' << key;
        for (const Row& row : rows) all << '|' << row.who << row.text << row.colour << '.' << row.alpha;
        for (const Choice& choice : choices) all << '|' << choice.words << choice.is_muted;
        return all.str();
    }
};

Look look_now() {
    Look look;
    if (!match_runs() || !g_settings.online_chat) return look;
    const long long now = plat_ticks();
    bool tells_key;
    {
        std::lock_guard<std::mutex> lock(s_mutex);
        look.open = s_open;
        look.waits = now < s_wait_until;
        look.draft = latin1(s_draft.c_str());
        look.choices = s_choices;
        look.chosen = s_chosen;
        tells_key = now < s_hint_until;
    }
    look.by_pad = platform_pad_used();
    look.caret = now * 2 / plat_tick_hz() % 2 == 0;
    std::vector<chat::Line> lines = chat::said();
    if (!look.open) lines.erase(std::remove_if(lines.begin(), lines.end(), [now](const chat::Line& line) { return !alpha_of(line, now); }), lines.end());
    const size_t most = look.open ? MOST_IN_BOX : MOST_SHOWN;
    if (lines.size() > most) lines.erase(lines.begin(), lines.end() - (std::ptrdiff_t)most);
    for (const chat::Line& line : lines) {
        const std::vector<Row> its = rows_of(line, look.open ? ALPHA_STEPS : alpha_of(line, now));
        look.rows.insert(look.rows.end(), its.begin(), its.end());
        tells_key |= !line.mine;
    }
    const auto& keys = g_settings.bind.key[BA_CHAT];
    const int key = keys[0] >= 0 ? keys[0] : keys[1];
    if (!look.open && tells_key && !look.by_pad && key >= 0) look.key = key_info(key).cap;
    return look;
}

class Painter {
public:
    Painter(VecPic& picture, float unit) : p(picture), u(unit) {}
    void plate(float x, float y, float w, float h, HdPlate kind, float alpha) { hd_plate(p, x * u, y * u, w * u, h * u, 14 * u, u, kind, alpha); }
    float words(const std::string& text, float x, float middle, u32 colour, float alpha = 1, int align = -1, float room = WIDE) {
        return hd_line(p, text, x * u, middle * u, LETTER_H * u, room * u, align, colour, alpha) / u;
    }
    void row(const Row& row, float x, float middle) {
        const float alpha = (float)row.alpha / ALPHA_STEPS;
        if (!row.who.empty()) words(row.who, x, middle, row.colour, alpha);
        words(row.text, x + row.indent, middle, PLAIN, alpha);
    }
    // a button and what it does; returns where the next one goes
    float prompt(const HdButton& button, const std::string& does, float x, float middle) {
        const float wide = hd_button_width(button, BUTTON_H * u) / u;
        hd_button(p, button, (x + wide / 2) * u, middle * u, BUTTON_H * u);
        return x + wide + 8 + words(does, x + wide + 8, middle, SOFT) + 22;
    }
private:
    VecPic& p;
    float u;
};

HdButton key_button(const std::string& cap) {
    HdButton button;
    button.kind = HdButton::KEY;
    button.cap = cap;
    return button;
}
HdButton pad_button(int id) {
    HdButton button;
    button.kind = g_input_device == DEV_XBOX ? HdButton::XBOX : HdButton::PLAYSTATION;
    button.id = id;
    return button;
}

// Closed: each line said on a plate as wide as it, the newest at the bottom, and under them the key that answers
void draw_closed(VecPic& picture, float u, const Look& look) {
    float high = look.key.empty() ? 0 : BUTTON_H + GAP;
    for (const Row& row : look.rows) high += ROW + (row.begins ? GAP : 0);
    picture.size((int)std::ceil(WIDE * u), (int)std::ceil(high * u));
    Painter painter(picture, u);
    float y = 0;
    for (size_t i = 0; i < look.rows.size();) {
        size_t end = i + 1;
        while (end < look.rows.size() && !look.rows[end].begins) end++;
        float wide = 0;
        for (size_t k = i; k < end; k++) wide = std::max(wide, look.rows[k].indent + wide_of(look.rows[k].text));
        const float tall = ROW * (float)(end - i) + 4;
        painter.plate(0, y, std::min(WIDE, wide + 2 * PAD), tall, PLATE_NIGHT, 0.72f * (float)look.rows[i].alpha / ALPHA_STEPS);
        for (; i < end; i++, y += ROW) painter.row(look.rows[i], PAD, y + ROW / 2 + 2);
        y += GAP;
    }
    if (!look.key.empty()) painter.prompt(key_button(look.key), in_players_language("CHAT"), 0, high - BUTTON_H / 2 - 1);
}

// Open: the last lines, the phrases, whom to mute, the line being written and what the buttons do, on one plate. The places
// of the choices, in the picture
std::vector<Place> draw_open(VecPic& picture, float u, float room, const Look& look) {
    // the choices in rows: the phrases, then the names after their word
    struct Chip { float x, y, w; };
    std::vector<Chip> chips;
    const std::string mute = in_players_language("MUTE");
    float x = PAD, y = 0;
    bool names = false;
    for (const Choice& choice : look.choices) {
        const float wide = wide_of(choice.words) + 28;
        if (choice.kind == Choice::MUTE && !names) {
            names = true;
            x = PAD + wide_of(mute) + 12;
            y += CHIP_H + 8;
        } else if (x + wide > WIDE - PAD) {
            x = PAD;
            y += CHIP_H + 8;
        }
        chips.push_back({x, y, wide});
        x += wide + 8;
    }
    const float chips_high = y + CHIP_H, below = GAP + chips_high + GAP + FIELD_H + GAP + BUTTON_H + PAD;
    const size_t fits = (size_t)std::max(1.f, (room - PAD - below) / ROW), rows = std::min(look.rows.size(), fits);
    const float high = PAD + (float)rows * ROW + below;
    picture.size((int)std::ceil(WIDE * u), (int)std::ceil(high * u));
    Painter painter(picture, u);
    painter.plate(0, 0, WIDE, high, PLATE_NIGHT, 0.9f);
    y = PAD;
    for (size_t i = look.rows.size() - rows; i < look.rows.size(); i++, y += ROW) painter.row(look.rows[i], PAD, y + ROW / 2);

    y += GAP;
    std::vector<Place> places;
    for (size_t i = 0; i < chips.size(); i++) {
        const Choice& choice = look.choices[i];
        const Chip& chip = chips[i];
        const bool chosen = (int)i == look.chosen;
        const float middle = y + chip.y + CHIP_H / 2;
        if (choice.kind == Choice::MUTE && (!i || look.choices[i - 1].kind != Choice::MUTE)) painter.words(mute, PAD, middle, SOFT);
        painter.plate(chip.x, y + chip.y, chip.w, CHIP_H, chosen ? PLATE_GOLD : choice.is_muted ? PLATE_RED : PLATE_GRASS, 1);
        painter.words(choice.words, chip.x + chip.w / 2, middle, PLAIN, 1, 0);
        if (choice.is_muted) vec_rect(picture, (chip.x + 10) * u, (middle - 1.5f) * u, (chip.w - 20) * u, 3 * u, 1.5f * u, PLAIN);
        places.push_back({(int)(chip.x * u), (int)((y + chip.y) * u), (int)(chip.w * u), (int)(CHIP_H * u)});
    }

    y += chips_high + GAP;
    vec_rect(picture, PAD * u, y * u, (WIDE - 2 * PAD) * u, FIELD_H * u, 12 * u, 0xF6F1DC);
    vec_rect(picture, (PAD + 3) * u, (y + 3) * u, (WIDE - 2 * PAD - 6) * u, (FIELD_H - 6) * u, 9 * u, 0x0B1E12);
    std::string line = look.draft;
    while (line.size() > 1 && wide_of(line) > WIDE - 2 * PAD - 34) line.erase(0, 1); // its end shows
    const float written = line.empty() ? 0 : painter.words(line, PAD + 14, y + FIELD_H / 2, PLAIN);
    if (line.empty()) painter.words(in_players_language("Say something"), PAD + 22, y + FIELD_H / 2, 0x7F9486);
    if (look.caret) vec_rect(picture, (PAD + 16 + written) * u, (y + 11) * u, 3 * u, (FIELD_H - 22) * u, 1.5f * u, OURS);

    y += FIELD_H + GAP + BUTTON_H / 2;
    const std::string send = in_players_language("SEND"), close = in_players_language("CLOSE");
    float next = painter.prompt(look.by_pad ? pad_button(0) : key_button("ENTER"), send, PAD, y);
    next = painter.prompt(look.by_pad ? pad_button(1) : key_button("ESC"), close, next, y);
    constexpr size_t TELL_ROOM_FROM = chat_text::LETTERS - 20;
    if (look.waits) painter.words(in_players_language("WAIT A MOMENT"), WIDE - PAD, y, 0xFF9A76, 1, 1);
    else if (look.draft.size() >= TELL_ROOM_FROM)
        painter.words(std::to_string(look.draft.size()) + "/" + std::to_string(chat_text::LETTERS), WIDE - PAD, y, SOFT, 1, 1);
    return places;
}

} // namespace

const FpsOverlay* chat_overlay(int window_w, int window_h) {
    static FpsOverlay overlay;
    static VecPic picture;
    static std::string drawn;
    static std::vector<Place> places;
    const Look look = window_w > 0 && window_h > 0 ? look_now() : Look();
    if (look.is_empty()) { drawn.clear(); return nullptr; }

    double picture_w, picture_h;
    picture_size(window_w, window_h, 240, picture_w, picture_h);
    const float u = hud_hd_unit(picture_h);
    const ChatPlace place = hud_view_chat_place();
    const ScreenEdges edges = screen_edges();
    const float left = std::max((float)((window_w - picture_w) / 2), (float)edges.left) + place.left * u;
    const float top = std::max((float)((window_h - picture_h) / 2), (float)edges.top);
    const float bottom = std::min((float)((window_h + picture_h) / 2), (float)(window_h - edges.bottom)) - place.bottom * u;
    const std::string signature = look.signature() + std::to_string(u);
    if (signature != drawn) {
        drawn = signature;
        places.clear();
        if (look.open) places = draw_open(picture, u, (bottom - top) / u - place.top, look);
        else draw_closed(picture, u, look);
        overlay.rgba = picture.px.data();
        overlay.w = picture.w;
        overlay.h = picture.h;
        overlay.version++;
    }
    overlay.x = (int)std::lround(left);
    overlay.y = (int)std::lround(bottom) - picture.h;
    std::lock_guard<std::mutex> lock(s_mutex);
    s_places = places;
    for (Place& its : s_places) its.x += overlay.x, its.y += overlay.y;
    return &overlay;
}
