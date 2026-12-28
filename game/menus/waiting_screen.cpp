// waiting_screen.cpp - what the window shows while the game waits for a battle: the online room, why a session ended, or, with
// neither, where battles are chosen. A game that the launcher runs unseen shows and asks nothing: its launcher does.
//
// The room is this machine's own view of it (netplay_lobby): the game runs offline meanwhile, so nothing here has to match the
// other machines. The words are English in the code; notice_words.inc has the other languages.
#include "waiting_screen.h"
#include "hd_front.h"
#include "hd_sheet.h"
#include "game/platform/platform_common.h"
#include <algorithm>
#include <cstdio>

namespace {

// ---------------------------------------------------------------- what is shown
struct Player {
    std::string name, tag, ping, state;
    bool here = false, me = false, ready = false;
};
struct Action {            // a button and what it does
    u16 button;
    std::string words;
};
struct Screen {
    std::string title, code;            // code: the room's, to give to friends
    std::vector<Player> players;
    std::string text, detail;           // detail: smaller, below the text
    int percent = -1;                   // of what is on its way from the host, -1: nothing is
    std::vector<Action> actions, chat;
};

bool s_shown = false;
Screen s_screen;
std::string s_session_ended;            // why, empty: none did
u16 s_held = 0xFFFF;                    // the buttons down at the last frame: only one that goes down now counts

constexpr u16 YES = PAD_CROSS, BACK = PAD_TRIANGLE;
constexpr u16 CHAT_BUTTONS[4] = {PAD_L1, PAD_R1, PAD_L2, PAD_R2};
constexpr const char* CHAT_WORDS[4] = {"GG", "WAIT", "GO", "THANKS"};   // netplay_emote's 1 to 4

std::string words(const std::string& english) { return in_players_language(english); }

// ---------------------------------------------------------------- the room
std::string room_title(const LobbyInfo& room) {
    if (room.quick) return words("Quick Match");
    return words(room.host ? "Your online room" : "Online room");
}

std::string room_text(const LobbyInfo& room) {
    switch (room.stage) {
    case LOBBY_SEARCHING: return room.quick ? "Looking for players..." : room.host ? "Opening the room..." : "Looking for the room...";
    case LOBBY_CONNECTING: return room.host ? "Opening the room..." : "Connecting to the host...";
    case LOBBY_CARDS: return "Getting the host's data...";
    case LOBBY_MAP: return "Getting the host's level...";
    case LOBBY_WAITING:
        if (!room.host) return "Waiting for the host to start";
        if (room.count < 2) return room.code.empty() || room.quick ? "Waiting for players..." : "Give your friends the room code";
        return room.can_start ? "Everyone is in: you can start" : "Players are coming in...";
    case LOBBY_STARTING: return "The match is starting...";
    case LOBBY_LEAVING: return "Leaving the room...";
    default: return "";
    }
}

std::string room_detail(const LobbyInfo& room) {
    if (!room.host) return room.address.empty() ? "" : words("Host") + ": " + room.address;
    std::string detail;
    if (!room.note.empty()) detail = words("No room code") + ": " + words(room.note) + "\n";
    if (!room.address.empty()) detail += words("Your address") + ": " + room.address + "\n";
    return detail + words("Death Match on the first map with room for everyone. To choose the battle, open the room from the launcher.");
}

std::string ping_words(int ms) { return ms < 0 ? "" : std::to_string(std::min(ms, 999)) + " ms"; }

std::string name_or_number(const std::string& name, bool registered, int place) {
    return name.empty() ? words("Player") + " " + std::to_string(place + 1) : latin1(name_shown(name.c_str(), registered).c_str());
}

std::string tag_of(bool host, bool me) { return host ? words("Host") : me ? words("You") : ""; }

std::vector<Player> players_of(const LobbyInfo& room) {
    static const char* const STATES[] = {"Free place", "Coming in...", "In the room", "Ready"};   // LobbySlot
    std::vector<Player> players;
    for (int i = 0; i < std::clamp(room.slots, 2, 6); i++) {
        const int slot = std::clamp(room.slot[i], (int)LOBBY_SLOT_EMPTY, (int)LOBBY_SLOT_READY);
        Player p;
        p.here = slot != LOBBY_SLOT_EMPTY;
        p.me = p.here && i == room.me;
        p.ready = slot == LOBBY_SLOT_READY;
        p.state = words(STATES[slot]);
        if (p.here) {
            p.name = name_or_number(room.name[i], room.reg[i], i);
            p.tag = tag_of(i == 0, p.me);
            p.ping = ping_words(room.ping[i]);
        }
        players.push_back(p);
    }
    return players;
}

Screen room_screen(const LobbyInfo& room) {
    Screen s;
    if (room.stage == LOBBY_FAILED) {
        s.title = words("You can't play in this room");
        s.text = words(room.error);
        s.actions = {{YES, words("OK")}};
        return s;
    }
    s.title = room_title(room);
    s.code = room.code;
    s.players = players_of(room);
    s.text = words(room_text(room));
    if (room.stage == LOBBY_CARDS || room.stage == LOBBY_MAP) s.percent = std::clamp(room.percent, 0, 100);
    if (room.stage == LOBBY_WAITING) {
        s.detail = room_detail(room);
        if (room.host && room.can_start) s.actions.push_back({YES, words("Start the match")});
        for (int i = 0; i < 4; i++) s.chat.push_back({CHAT_BUTTONS[i], words(CHAT_WORDS[i])});
    }
    if (room.stage != LOBBY_LEAVING) s.actions.push_back({BACK, words("Leave the room")});
    return s;
}

void room_buttons(const LobbyInfo& room, u16 pressed) {
    if (room.stage == LOBBY_FAILED) {
        if (pressed & (YES | BACK)) netplay_lobby_leave();   // it was read
        return;
    }
    if (room.stage == LOBBY_LEAVING) return;
    if (pressed & BACK) { netplay_lobby_leave(); return; }
    if (room.stage != LOBBY_WAITING) return;
    for (int i = 0; i < 4; i++)
        if (pressed & CHAT_BUTTONS[i]) netplay_emote(i + 1);
    if ((pressed & YES) && room.host && room.can_start) netplay_lobby_start();
}

// ---------------------------------------------------------------- a session between two battles, and no room at all
Screen session_screen() {
    Screen s;
    s.title = words("Next battle");
    const NetPlayers session = netplay_players();
    for (int i = 0; i < session.count; i++) {
        const NetPlayer& from = session.p[i];
        Player p;
        p.here = !from.out;
        p.me = from.me;
        p.ready = p.here;
        p.name = name_or_number(from.named ? from.name : "", from.reg, i);
        p.tag = tag_of(from.host, from.me);
        p.ping = from.out ? "" : ping_words(from.ms);
        p.state = words(from.out ? "Left" : "In the room");
        s.players.push_back(p);
    }
    s.text = words("The host is choosing the next battle");
    return s;
}

Screen no_room_screen() {
    Screen s;
    if (!s_session_ended.empty()) {
        s.title = words("The online session is over");
        s.text = s_session_ended;
        s.detail = words("To play again, open or join a room in the launcher.");
    } else {
        s.title = words("Battles start in the launcher");
        s.text = words("Open the Team Buddies launcher and choose Online or Offline Battle.");
        s.detail = words("Your story and its saves are there too, in Story Mode.");
    }
    s.actions = {{BACK, words("Close the game")}};
    return s;
}

// ---------------------------------------------------------------- the drawing, in units (hd_sheet.h)
constexpr float MIDDLE = 720;                               // of the 1440
constexpr float PANEL_X = 240, PANEL_WIDE = 960, PANEL_Y = 176, PANEL_HIGH = 700;
constexpr float ROOM = PANEL_WIDE - 100;                    // for a line in the panel
constexpr float ROW = 62;                                   // a player's
constexpr u32 GREEN = 0x7CF06A, PALE = 0xB9C8BC, FAINT = 0x7F9184;

Sheet sheet_on(VecPic& p) {
    const float u = std::min(p.h / 1080.f, p.w / 1440.f);
    return {p, u, (p.w - 1440 * u) / 2};
}

void backdrop(VecPic& p, int w, int h) {
    constexpr u32 GRASS = 0x7DAB3E;
    p.size(w, h);
    vec_rect(p, 0, 0, (float)w, (float)h, 0, GRASS);
    Sheet s = sheet_on(p);
    const float left = -s.ox / s.u, right = (w - s.ox) / s.u;
    s.plate(left - 60, -60, 560, 420, 70, PLATE_GRASS);
    s.plate(right - 500, 620, 620, 560, 70, PLATE_GRASS);
    s.plate(right - 420, -80, 420, 250, 70, PLATE_GRASS);
    s.plate(left - 80, 800, 470, 380, 70, PLATE_GRASS);
    tree(s, 20, 250, 1.9f);
    tree(s, 1240, 230, 2.0f);
    s.plate(PANEL_X, PANEL_Y, PANEL_WIDE, PANEL_HIGH, 30, PLATE_NIGHT, 0.95f);
    hd_buddy(p, s.X(24), 610 * s.u, 1.5f * s.u, 7);
    hd_buddy(p, s.X(1206), 610 * s.u, 1.5f * s.u, 0);
}

// a paragraph's lines at that size, broken between words
std::vector<std::string> lines_that_fit(const std::string& text, float size, float room) {
    std::vector<std::string> lines;
    for (const std::string& paragraph : lines_of(text)) {
        std::string line;
        for (size_t at = 0; at < paragraph.size();) {
            const size_t end = std::min(paragraph.find(' ', at), paragraph.size());
            const std::string longer = (line.empty() ? "" : line + " ") + paragraph.substr(at, end - at);
            if (!line.empty() && vec_text_width(longer, size) > room) {
                lines.push_back(line);
                line = paragraph.substr(at, end - at);
            } else line = longer;
            at = end + 1;
        }
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

// text round the middle from y down; the y below it
float paragraph(Sheet& s, const std::string& text, float y, float size, u32 colour) {
    const float step = size * 1.25f;
    for (const std::string& line : lines_that_fit(text, size, ROOM)) {
        s.text(line, MIDDLE, y + step / 2, size, ROOM, colour);
        y += step;
    }
    return y;
}

void text_from(Sheet& s, const std::string& text, float left, float y, float size, float room, u32 colour) {
    s.text(text, left + std::min(vec_text_width(text, size), room) / 2, y, size, room, colour);
}

float draw_code(Sheet& s, const std::string& code, float y) {
    constexpr float WIDE = 420, HIGH = 104;
    s.plate(MIDDLE - WIDE / 2, y, WIDE, HIGH, 20, PLATE_GOLD);
    s.text(words("Room code"), MIDDLE, y + 24, 28, WIDE - 40, INK, 0);
    s.text(code, MIDDLE, y + 66, 64, WIDE - 40);
    return y + HIGH + 20;
}

float draw_players(Sheet& s, const std::vector<Player>& players, float y) {
    constexpr float NAME = PANEL_X + 50, NAME_ROOM = 380, TAG = 690, TAG_ROOM = 110, PING = 860, PING_ROOM = 100, STATE = 940, STATE_ROOM = 215;
    for (const Player& p : players) {
        const float middle = y + ROW / 2;
        vec_rect(s.p, s.X(NAME - 20), (y + ROW - 2) * s.u, (PANEL_WIDE - 60) * s.u, 2 * s.u, 0, 0x2F5A3C);
        const u32 colour = p.me ? YELLOW : p.here ? WHITE : FAINT;
        if (!p.name.empty()) text_from(s, p.name, NAME, middle, 36, NAME_ROOM, colour);
        if (!p.tag.empty()) text_from(s, p.tag, TAG, middle, 28, TAG_ROOM, p.me ? YELLOW : PALE);
        if (!p.ping.empty()) s.text(p.ping, PING, middle, 28, PING_ROOM, PALE);
        text_from(s, p.state, STATE, middle, 32, STATE_ROOM, p.ready ? GREEN : p.here ? PALE : FAINT);
        y += ROW;
    }
    return y + 14;
}

float draw_progress(Sheet& s, int percent, float y) {
    constexpr float WIDE = 480, HIGH = 26;
    vec_rect(s.p, s.X(MIDDLE - WIDE / 2 - 4), (y - 4) * s.u, (WIDE + 8) * s.u, (HIGH + 8) * s.u, 12 * s.u, INK);
    vec_rect(s.p, s.X(MIDDLE - WIDE / 2), y * s.u, WIDE * s.u, HIGH * s.u, 9 * s.u, 0x2C3A30);
    if (percent > 2) vec_rect(s.p, s.X(MIDDLE - WIDE / 2), y * s.u, WIDE * percent / 100 * s.u, HIGH * s.u, 9 * s.u, GOLD);
    return y + HIGH + 20;
}

// the game's number of a button's picture (hd_front_button)
int picture_of(u16 button) {
    switch (button) {
    case PAD_CROSS: return 246;
    case PAD_TRIANGLE: return 249;
    case PAD_L1: return 280;
    case PAD_R1: return 281;
    case PAD_L2: return 282;
    default: return 283;
    }
}

// buttons with their words, side by side round the middle
void draw_actions(Sheet& s, const std::vector<Action>& actions, float y, float size, u32 colour) {
    constexpr float NEAR = 12, APART = 56;
    std::vector<float> buttons;
    float wide = -APART;
    for (const Action& a : actions) {
        HdMenuPic measure{picture_of(a.button), 0, 0, 0, 0};
        hd_front_button(measure);
        buttons.push_back(hd_button(s.p, s.u, measure, 0, 0) / s.u);
        wide += buttons.back() + NEAR + vec_text_width(a.words, size) + APART;
    }
    float x = MIDDLE - wide / 2;
    for (size_t i = 0; i < actions.size(); i++) {
        HdMenuPic button{picture_of(actions[i].button), 0, 0, 64, 64};
        hd_front_button(button);
        hd_button(s.p, s.u, button, s.X(x + buttons[i] / 2), y * s.u);
        x += buttons[i] + NEAR;
        const float width = vec_text_width(actions[i].words, size);
        s.text(actions[i].words, x + width / 2, y, size, width + 1, colour);
        x += width + APART;
    }
}

void draw(VecPic& p, const Screen& screen) {
    Sheet s = sheet_on(p);
    s.text(screen.title, MIDDLE, 100, 84, 1300, YELLOW);
    float y = PANEL_Y + 26;
    if (!screen.code.empty()) y = draw_code(s, screen.code, y);
    if (!screen.players.empty()) {
        y = draw_players(s, screen.players, y);
        y = paragraph(s, screen.text, y, 44, WHITE);
        if (screen.percent >= 0) y = draw_progress(s, screen.percent, y + 14);
        paragraph(s, screen.detail, y + 10, 30, PALE);
    } else {
        y = paragraph(s, screen.text, PANEL_Y + 200, 56, WHITE);
        paragraph(s, screen.detail, y + 40, 38, PALE);
    }
    draw_actions(s, screen.chat, 834, 28, PALE);
    draw_actions(s, screen.actions, 960, 46, WHITE);
}

// all that a picture depends on, to tell when it must be drawn again
std::string key_of(const Screen& s, int w, int h) {
    std::string key = std::to_string(w) + "x" + std::to_string(h) + "/" + std::to_string((int)g_input_device) + "/" + std::to_string(s.percent);
    const auto add = [&](const std::string& t) { key += '\n'; key += t; };
    for (const std::string* t : {&s.title, &s.code, &s.text, &s.detail}) add(*t);
    for (const Player& p : s.players) {
        for (const std::string* t : {&p.name, &p.tag, &p.ping, &p.state}) add(*t);
        key += p.me ? '*' : ' ';
    }
    for (const std::vector<Action>* list : {&s.actions, &s.chat})
        for (const Action& a : *list) add(a.words);
    return key;
}

}  // namespace

void waiting_screen_session_ended(const std::string& why) { s_session_ended = words(why); }

bool waiting_screen_shown() { return s_shown; }

void waiting_screen_gone() {
    s_shown = false;
    s_held = 0xFFFF;
}

void waiting_screen_frame(WaitingFor what) {
    if (launcher_background()) { waiting_screen_gone(); return; }
    s_shown = true;
    if (what == THE_HOSTS_NEXT_BATTLE) { s_screen = session_screen(); return; }   // the pads are the session's: online_pause.cpp's menu leaves it
    const u16 down = g_pads[0].buttons, pressed = down & ~s_held;
    s_held = down;
    const LobbyInfo room = netplay_lobby();
    if (room.stage != LOBBY_OFF) {
        s_session_ended.clear();
        s_screen = room_screen(room);
        room_buttons(room, pressed);
        return;
    }
    s_screen = no_room_screen();
    if (pressed & BACK) platform_request_quit();
}

const FpsOverlay* waiting_screen_overlay(int ww, int wh) {
    // The window shows this in the place of the loading screen's picture, whose versions start at 1 << 31
    static FpsOverlay overlay{nullptr, 0, 0, 0, 0, 1u << 30};
    static VecPic ground, shown;
    static std::string key;
    if (!s_shown) return nullptr;
    const std::string now = key_of(s_screen, ww, wh);
    if (now != key) {
        key = now;
        if (ground.w != ww || ground.h != wh) backdrop(ground, ww, wh);
        shown = ground;
        draw(shown, s_screen);
        overlay.rgba = shown.px.data();
        overlay.w = shown.w;
        overlay.h = shown.h;
        overlay.version++;
    }
    return &overlay;
}
