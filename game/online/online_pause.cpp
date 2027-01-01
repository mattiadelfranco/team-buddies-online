// online_pause.cpp - the battle's menu (START, the MENU button above health and ammo, or a player's pad that is missing).
//
// Offline, START paused the battle with the game's own menu (CONTINUE, CAMERA, OPTIONS, EXIT GAME). Online every
// machine runs the same game in lockstep on everyone's pad, so that pause stopped the battle for every player. Online
// the game no longer sees START in a battle: netplay.cpp drops it from every player's pad (the rule follows from the
// game's own state, so every machine applies it alike).
//
// In every battle START, or a click on the MENU button (hud_modern.cpp, above health and ammo), opens this menu instead;
// it takes the game's own menu's place, which no longer opens. It is drawn by the presenters over the picture like
// the notices, and works with the keys, the pad and the mouse (the row under the pointer is the chosen one; a click
// picks it, turns its setting to the next value, or sets a slider where it lands; LEFT and RIGHT change a setting).
// Offline it holds everything the game's menu had, for the player whose pad opened it. What is chosen there is kept with the
// settings (BattleOptions), but for the camera, which every battle begins as NORMAL:
//   CONTINUE   closes it (so do START, CIRCLE and TRIANGLE)
//   CAMERA     NORMAL or OVERHEAD         AUTOSWITCH  ON or OFF
//   EFFECTS, MUSIC, SPEECH                the game's sound levels
//   VIBRATION  ON or OFF
//   MOUSE AIM, AIM ASSIST, MOVE TOWARDS AIM   player 1's mouse (battle_mouse.cpp); online too
//   TOUCH CONTROLS   on a phone, in place of the mouse's two: the controller on the screen (touch_pad.h)
//   EXIT GAME  asks first, then ends the battle as the game's own EXIT GAME did (the battle's state 3)
// Its words are in the game's language where the disc has more than one (SCES-02986: English, Italian, Spanish).
// The game's CONTROLS, TYPE A, B or C, is not there: it changed what the buttons do behind the launcher's Buttons page, which is where
// they are chosen. Nor is its SCREEN POSITION: it moved the PlayStation's picture on a TV and does nothing in a window.
// Online the game's options are the match's, the same on every machine, so they stay as they are; the menu holds the
// sound this machine plays (effects_volume, music_volume: battle_sound.cpp), the chat (chat_box.cpp) and LEAVE MATCH, and the battle goes on under it:
// while it is open this machine's pad has nothing pressed (its buddies stand still). LEAVE MATCH asks first, then
// leaves the session (netplay_leave): this game restarts offline and the others play on (when the host leaves the
// session ends for everyone: the question says so). The launcher's battle against the computer goes on under the
// menu too. In the other battles (the story, the game's own BATTLE mode) the game waits while it is open, as with its
// own pause: no frame runs, the last picture is shown again with the menu over it. Offline it opens by itself, and the
// game waits, when the pad of one of the battle's players is not connected: the menu says whose, CONTINUE can be picked
// once they are all back, and EXIT GAME always. Buttons still held when the menu closes reach the game only
// once they were let go (the CROSS or the click that picked CONTINUE is no jump or shot).
// Once the battle has ended (battle_over: YOU WIN, YOU LOSE and the kills are on the screen, its state still 1) there is
// no menu and no MENU button. The game goes on from there by itself or with CROSS, once it shows that prompt; a click
// is that CROSS then. START still does nothing.
#include "game/data/the_disc.h"
#include "game/hd/scene/drawn_distance.h"
#include "game/hud/hud_hd.h"
#include "game/menus/loading_screen.h"
#include "game/platform/platform_common.h"
#include "game/platform/touch_pad.h"
#include "game/battle/input/battle_pads.h"
#include "game/battle/match/battle_options.h"
#include "game/battle/match/battle_program.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // the battle's state: 1 running, 3 left
const u32 OPTIONS = ra(0x8004A9C4u);      // the game's options (six.cpp): see the top
// The end of the battle, the game's own words for it (it takes its radar, timer and pause off by them): the flags at
// 800BDF7C, 2000 once somebody won or lost or the time ran out (ENG 800A3178, GAME 800EDE38, 800EEB2C, 800EED14), and
// 80117364, 1 once the level's rules decided it (GAME 800EE79C). Both are cleared when the next battle starts.
const u32 END_FLAGS = ra(0x800BDF7Cu), END_FRAMES = ra(0x800BDF86u), RULES_DONE = ra(0x80117364u);
const int END_PROMPT = 176;               // END_FRAMES (u16, since the end) from which CROSS goes on (USA: 211)
const int CAMERA_OVERHEAD = 4, PLAYERS_WITH_MENU = 4;

enum Mode { M_NONE = -1, M_ONLINE, M_SOLO, M_WAIT }; // M_WAIT: the game waits while the menu is open
enum Row { R_CONTINUE, R_CAMERA, R_DISTANCE, R_AUTOSWITCH, R_EFFECTS, R_MUSIC, R_SPEECH, R_VIBRATION, R_AIM, R_ASSIST, R_AIM_MOVE, R_TOUCH,
           R_WRITE, R_CHAT, R_EXIT, R_LEAVE,
           R_NO, R_YES, R_COUNT };

// what the menu shows: the game thread writes it, the presenter draws it
struct View {
    bool open = false, ask = false, host = false, button_hot = false, mouse = true; // mouse: with the mouse's rows
    int lang = 0;
    int mode = M_NONE, row = 0;
    int without_pad = NO_PLAYER;  // the player whose pad is missing: no CONTINUE until it is back
    bool pads_are_back = false;   // one was missing since the menu opened, and none is now
    std::array<int, R_COUNT> value{}; // each row's setting as shown (sliders 0-100)
    bool operator==(const View& o) const {
        return open == o.open && ask == o.ask && host == o.host && button_hot == o.button_hot && mouse == o.mouse && lang == o.lang && mode == o.mode &&
               row == o.row && without_pad == o.without_pad && pads_are_back == o.pads_are_back && value == o.value;
    }
};
std::mutex s_view_mx;
View s_view;               // published (under s_view_mx)
std::atomic<int> s_win_w{0}, s_win_h{0}; // the window's size at the last draw, for the pointer
std::atomic<int> s_btn_x{0}, s_btn_y{0}, s_btn_w{0}, s_btn_h{0}; // the MENU button as last drawn

// the game thread's own state
bool s_open, s_ask, s_dragging, s_mouse_prev, s_holding, s_hot;
int s_mode = M_NONE, s_sel;     // s_sel: index into the shown rows
int s_player;                   // offline: the player whose options the menu changes (the pad that opened it)
int s_without_pad = NO_PLAYER;  // as in View
bool s_pads_are_back;
int s_mouse_x = -1, s_mouse_y = -1;
u16 s_prev;   // the pads' buttons last time
u16 s_held;   // buttons down when the menu closed: kept from the game until let go

std::vector<int> rows_of(int mode, bool ask, bool mouse) {
    if (ask) return {R_NO, R_YES};
    std::vector<int> r = mode == M_ONLINE ? std::vector<int>{R_CONTINUE, R_WRITE, R_CHAT, R_DISTANCE, R_EFFECTS, R_MUSIC}
                         : std::vector<int>{R_CONTINUE, R_CAMERA, R_DISTANCE, R_AUTOSWITCH, R_EFFECTS, R_MUSIC, R_SPEECH, R_VIBRATION};
    const bool on_touch_screen = touch_pad::has_screen(); // the fingers are player 1's too, and no mouse is there to aim with
    if (mouse) r.insert(r.end(), on_touch_screen ? std::initializer_list<int>{R_ASSIST, R_TOUCH} : std::initializer_list<int>{R_AIM, R_ASSIST, R_AIM_MOVE});
    r.push_back(mode == M_ONLINE ? R_LEAVE : R_EXIT);
    return r;
}
bool mouse_rows() { return s_mode == M_ONLINE || s_player == 0; } // the mouse is player 1's
bool slider(int r) { return r == R_EFFECTS || r == R_MUSIC || r == R_SPEECH; }
bool choice(int r) { return r == R_CHAT || r == R_CAMERA || r == R_DISTANCE || r == R_AUTOSWITCH || r == R_VIBRATION || r == R_AIM || r == R_ASSIST || r == R_AIM_MOVE || r == R_TOUCH; }
// the language of the menu's words, by the disc's own order: 0 English, 1 Italian, 2 Spanish (the launcher's setting, also online,
// where the game itself runs in English; in English when the disc's own screen asks)
int language() { return std::max(0, g_settings.language); }
// (accented() puts the accents)
const char* in(int lang, const char* en, const char* it, const char* es) { return lang == 1 ? it : lang == 2 ? es : en; }
const char* row_text(int r, const View& v) {
    const int l = v.lang;
    switch (r) {
    case R_CONTINUE: return in(l, "CONTINUE", "CONTINUA", "CONTINUAR");
    case R_CAMERA: return in(l, "CAMERA", "VISUALE", "CAMARA");
    case R_DISTANCE: return in(l, "VIEW DISTANCE", "DISTANZA VISUALE", "DISTANCIA DE VISTA");
    case R_AUTOSWITCH: return in(l, "AUTOSWITCH", "CAMBIO AUTOMATICO", "CAMBIO AUTOMATICO");
    case R_EFFECTS: return in(l, "EFFECTS", "EFFETTI", "EFECTOS");
    case R_MUSIC: return in(l, "MUSIC", "MUSICA", "MUSICA");
    case R_SPEECH: return in(l, "SPEECH", "VOCI", "VOCES");
    case R_VIBRATION: return in(l, "VIBRATION", "VIBRAZIONE", "VIBRACION");
    case R_AIM: return in(l, "MOUSE AIM", "MIRA COL MOUSE", "APUNTAR CON RATON");
    case R_ASSIST: return in(l, "AIM ASSIST", "MIRA ASSISTITA", "AYUDA AL APUNTAR");
    case R_AIM_MOVE: return in(l, "MOVE TOWARDS AIM", "MUOVI VERSO MIRA", "MOVER HACIA LA MIRA");
    case R_TOUCH: return in(l, "TOUCH CONTROLS", "COMANDI A SCHERMO", "CONTROLES TACTILES");
    case R_WRITE: return in(l, "WRITE IN THE CHAT", "SCRIVI IN CHAT", "ESCRIBIR EN EL CHAT"); // online only, as the next
    case R_CHAT: return in(l, "SHOW THE CHAT", "MOSTRA LA CHAT", "MOSTRAR EL CHAT");
    case R_EXIT: return in(l, "EXIT GAME", "ESCI DAL GIOCO", "SALIR DEL JUEGO");
    case R_LEAVE: return in(l, "LEAVE MATCH", "LASCIA LA PARTITA", "DEJAR LA PARTIDA"); // online only
    case R_NO: return "NO";
    default: return in(l, "YES", "SI", "SI");
    }
}
const char* value_text(int r, int v, int l) {
    switch (r) {
    case R_CAMERA: return v ? in(l, "OVERHEAD", "DALL'ALTO", "ELEVADA") : in(l, "NORMAL", "NORMALE", "NORMAL");
    case R_DISTANCE: return v <= 100 ? "100%" : v <= 125 ? "125%" : v <= 150 ? "150%" : "175%";
    case R_TOUCH: return v == TOUCH_ALWAYS ? in(l, "ALWAYS", "SEMPRE", "SIEMPRE") : v == TOUCH_NEVER ? in(l, "NEVER", "MAI", "NUNCA") : "AUTO";
    case R_CHAT: case R_AUTOSWITCH: case R_VIBRATION: case R_AIM: case R_ASSIST: case R_AIM_MOVE: return v ? in(l, "ON", "SI", "SI") : in(l, "OFF", "NO", "NO");
    default: return "";
    }
}

// the words above with their accents
std::string accented(const char* s, int lang) {
    static const char* const k_words[][3] = {{"SI", "S\xCC", "S\xCD"}, {"CAMARA", nullptr, "C\xC1MARA"}, {"MUSICA", nullptr, "M\xDASICA"},
                                             {"VIBRACION", nullptr, "VIBRACI\xD3N"}, {"APUNTAR CON RATON", nullptr, "APUNTAR CON RAT\xD3N"},
                                             {"CAMBIO AUTOMATICO", nullptr, "CAMBIO AUTOM\xC1TICO"},
                                             {"LA BATALLA ACABA AQUI", nullptr, "LA BATALLA ACABA AQU\xCD"}, {"SALIR DEL JUEGO?", nullptr, "\xBFSALIR DEL JUEGO?"},
                                             {"ACABAR LA PARTIDA?", nullptr, "\xBF""ACABAR LA PARTIDA?"}, {"DEJAR LA PARTIDA?", nullptr, "\xBF""DEJAR LA PARTIDA?"},
                                             {"ERES EL ANFITRION: ACABA PARA TODOS", nullptr, "ERES EL ANFITRI\xD3N: ACABA PARA TODOS"}, {"LOS DEMAS SIGUEN", nullptr, "LOS DEM\xC1S SIGUEN"}};
    if (lang > 0)
        for (const auto& w : k_words) if (!strcmp(s, w[0]) && w[lang]) return w[lang];
    return s;
}

struct Titles { std::string title, sub; };

Titles titles_of_pads(const View& v) {
    const int l = v.lang;
    if (v.without_pad == NO_PLAYER)
        return {"MENU", in(l, "THE CONTROLLERS ARE ALL BACK", "I CONTROLLER CI SONO TUTTI", "YA EST\xC1N TODOS LOS MANDOS")};
    return {in(l, "CONTROLLER MISSING", "MANCA UN CONTROLLER", "FALTA UN MANDO"),
            in(l, "PLAYER ", "GIOCATORE ", "JUGADOR ") + std::to_string(v.without_pad + 1) +
                in(l, ": CONNECT IT TO GO ON", ": COLLEGALO PER CONTINUARE", ": CON\xC9""CTALO PARA SEGUIR")};
}

Titles titles(const View& v) {
    const int l = v.lang;
    const auto words = [l](const char* title, const char* sub) { return Titles{accented(title, l), accented(sub, l)}; };
    if (!v.ask) {
        if (v.without_pad != NO_PLAYER || v.pads_are_back) return titles_of_pads(v);
        return words("MENU", v.mode == M_ONLINE ? in(l, "THE MATCH GOES ON", "LA PARTITA CONTINUA", "LA PARTIDA CONTINUA")
                             : v.mode == M_SOLO ? in(l, "THE BATTLE GOES ON", "LA BATTAGLIA CONTINUA", "LA BATALLA CONTINUA")
                                                : in(l, "THE GAME WAITS", "IL GIOCO ASPETTA", "EL JUEGO ESPERA"));
    }
    if (v.mode != M_ONLINE)
        return words(in(l, "EXIT GAME?", "ESCI DAL GIOCO?", "SALIR DEL JUEGO?"),
                     v.mode == M_SOLO ? in(l, "BACK TO THE LAUNCHER", "SI TORNA AL LAUNCHER", "VUELVES AL LAUNCHER")
                                      : in(l, "THE BATTLE ENDS HERE", "LA BATTAGLIA FINISCE QUI", "LA BATALLA ACABA AQUI"));
    if (v.host)
        return words(in(l, "END THE MATCH?", "CHIUDI LA PARTITA?", "ACABAR LA PARTIDA?"),
                     in(l, "YOU HOST: IT ENDS FOR EVERYONE", "OSPITI TU: FINISCE PER TUTTI", "ERES EL ANFITRION: ACABA PARA TODOS"));
    return words(in(l, "LEAVE THE MATCH?", "LASCI LA PARTITA?", "DEJAR LA PARTIDA?"),
                 in(l, "THE OTHERS PLAY ON", "GLI ALTRI CONTINUANO", "LOS DEMAS SIGUEN"));
}

// ---------------------------------------------------------------- the settings
// a row's setting now: the game's options offline (player s_player), this machine's sound online
int get_value(int r, int mode) {
    if (r == R_CHAT) return g_settings.online_chat;
    if (r == R_DISTANCE) return drawn_distance::chosen();
    if (r == R_AIM) return g_settings.mouse_aim;
    if (r == R_ASSIST) return g_settings.aim_assist;
    if (r == R_AIM_MOVE) return g_settings.move_to_aim;
    if (r == R_TOUCH) return g_settings.touch_controls;
    if (mode == M_ONLINE) return r == R_EFFECTS ? g_settings.effects_volume : r == R_MUSIC ? g_settings.music_volume : 0;
    const u32 p = (u32)s_player;
    switch (r) {
    case R_CAMERA: return mem_read8(OPTIONS + 84 + p) != 0;
    case R_AUTOSWITCH: return g_settings.battle.player[p].autoswitch;
    case R_VIBRATION: return g_settings.battle.player[p].vibration;
    case R_EFFECTS: return g_settings.battle.effects;
    case R_MUSIC: return g_settings.battle.music;
    case R_SPEECH: return g_settings.battle.speech;
    default: return 0;
    }
}
void set_value(int r, int v) {
    if (r == R_CHAT) g_settings.online_chat = v != 0;
    if (r == R_AIM) g_settings.mouse_aim = v != 0;
    if (r == R_ASSIST) g_settings.aim_assist = v != 0;
    if (r == R_AIM_MOVE) g_settings.move_to_aim = v != 0;
    if (r == R_TOUCH) g_settings.touch_controls = v;
    if (s_mode == M_ONLINE) {
        if (r == R_EFFECTS) g_settings.effects_volume = std::clamp(v, 0, 100);
        if (r == R_MUSIC) g_settings.music_volume = std::clamp(v, 0, 100);
        return;
    }
    if (r == R_CAMERA) mem_write8(OPTIONS + 84 + (u32)s_player, (u8)(v ? CAMERA_OVERHEAD : 0));   // for this battle alone
    BattleOptions& options = g_settings.battle;
    BattleOptions::Player& player = options.player[s_player];
    const u8 level = (u8)std::clamp(v, 0, 100);
    switch (r) {
    case R_AUTOSWITCH: player.autoswitch = v != 0; break;
    case R_VIBRATION: player.vibration = v != 0; break;
    case R_EFFECTS: options.effects = level; break;
    case R_MUSIC: options.music = level; break;
    case R_SPEECH: options.speech = level; break;
    default: return;
    }
    put_options_in_memory(options);
}
// a choice row goes to its other value; of the view's distances and of the touch controls to the next one
void step_choice(int r) {
    if (r == R_DISTANCE) drawn_distance::next();
    else if (r == R_TOUCH) set_value(r, (get_value(r, s_mode) + 1) % TOUCH_COUNT);
    else set_value(r, !get_value(r, s_mode));
}

// ---------------------------------------------------------------- layout, in window pixels
// in units of the window's height; a letter takes 6 at most
const int ADV = 6, GLYPH_H = 7, PAD_X = 10, PAD_Y = 8, ROW_H = 13, GAP = 6, LABEL_W = 10 * ADV,
          TRACK_W = 64, VALUE_W = 3 * ADV;
int text_w(const char* s) { return std::max(0, (int)strlen(s) * ADV - 1); }

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool in(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
struct Layout {
    int unit = 1, w = 0, h = 0; // w, h in units
    Rect box;                   // the menu, in the window
    std::vector<int> rows;
    std::vector<Rect> row;      // each row's bar, in the window
    Rect track;                 // the sliders' track (x and w; y is the row's)
};

Layout layout(const View& v, int ww, int wh) {
    Layout L;
    L.rows = rows_of(v.mode, v.ask, v.mouse);
    const Titles above = titles(v);
    int wide = std::max({text_w(above.title.c_str()), text_w(above.sub.c_str()), LABEL_W + 6 + TRACK_W + 6 + VALUE_W});
    for (int r : L.rows) {
        wide = std::max(wide, text_w(row_text(r, v)) + 2 * PAD_X);
        if (choice(r)) wide = std::max(wide, text_w(row_text(r, v)) + 2 * ADV + 8 + std::max(text_w(value_text(r, 0, v.lang)), text_w(value_text(r, 1, v.lang))));
    }
    L.w = wide + 2 * PAD_X;
    L.h = 2 * PAD_Y + 2 * GLYPH_H + 3 + GAP + (int)L.rows.size() * ROW_H;
    int unit = std::max(2, (wh + 120) / 240); // 3 screen pixels a unit at 720 lines, 4 at 1080
    while (unit > 1 && (L.w * unit > ww * 9 / 10 || L.h * unit > wh * 9 / 10)) unit--;
    L.unit = unit;
    L.box = {(ww - L.w * unit) / 2, (wh - L.h * unit) / 2, L.w * unit, L.h * unit};
    int y = (PAD_Y + 2 * GLYPH_H + 3 + GAP) * unit;
    for (size_t i = 0; i < L.rows.size(); i++, y += ROW_H * unit)
        L.row.push_back({L.box.x + PAD_X * unit, L.box.y + y, (L.w - 2 * PAD_X) * unit, (ROW_H - 2) * unit});
    const int tx = L.w - PAD_X - 4 - VALUE_W - 6 - TRACK_W;
    L.track = {L.box.x + tx * unit, 0, TRACK_W * unit, 0};
    return L;
}

// the MENU button where hud_modern.cpp last drew it
Rect button_rect() { return {s_btn_x, s_btn_y, s_btn_w, s_btn_h}; }

// ---------------------------------------------------------------- drawing
VecPic s_pic;
FpsOverlay s_overlay;
View s_drawn;
int s_drawn_w = -1, s_drawn_h = -1;

// the rows are where the pointer finds them (layout), on plates and in the port's letters (hud_hd.h)
void draw_menu(const View& v, int ww, int wh) {
    const Layout L = layout(v, ww, wh);
    s_overlay.x = L.box.x;
    s_overlay.y = L.box.y;
    s_overlay.w = L.box.w;
    s_overlay.h = L.box.h;
    const float u = L.unit / 4.5f, k = (float)L.unit; // u: the plates' unit
    const int w = L.box.w, h = L.box.h;
    VecPic& p = s_pic;
    // the panel under the rows is most of the menu's pixels and the same whatever is chosen: painted once for a size
    static VecPic panel;
    static float panel_u = 0;
    if (panel.w != w || panel.h != h || panel_u != u) {
        panel.size(w, h);
        hd_plate(panel, 0, 0, (float)w, (float)h, 26 * u, u, PLATE_NIGHT, 0.95f);
        panel_u = u;
    }
    p = panel;
    const Titles above = titles(v);
    hd_line(p, above.title, w / 2.f, (PAD_Y + 3.5f) * k, 9 * k, w - 2 * PAD_X * k, 0, 0xFFD84A);
    hd_line(p, above.sub, w / 2.f, (PAD_Y + GLYPH_H + 3 + 4.5f) * k, 5.5f * k, w - 2 * PAD_X * k, 0, 0xB9C8BC);
    for (size_t i = 0; i < L.rows.size(); i++) {
        const int r = L.rows[i];
        const Rect& bar = L.row[i];
        const float bx = (float)(bar.x - L.box.x), by = (float)(bar.y - L.box.y), my = by + bar.h / 2.f, bw = (float)bar.w;
        const bool sel = v.row == (int)i;
        const bool can_be_picked = r != R_CONTINUE || v.without_pad == NO_PLAYER;
        if (sel) hd_plate(p, bx, by, bw, (float)bar.h, 14 * u, u, can_be_picked ? PLATE_GOLD : PLATE_NIGHT);
        const std::string t = accented(row_text(r, v), v.lang);
        if (!slider(r) && !choice(r)) {
            hd_line(p, t, w / 2.f, my, 7 * k, bw - 8 * k, 0, can_be_picked ? 0xFFFFFF : 0x7C877F);
            continue;
        }
        if (choice(r)) { // its value at the right
            const float vw = hd_line(p, accented(value_text(r, v.value[r], v.lang), v.lang), bx + bw - 4 * k, my, 7 * k, bw * 0.45f, 1);
            hd_line(p, t, bx + 4 * k, my, 7 * k, bw - vw - 14 * k, -1);
            continue;
        }
        const float tx = (float)(L.track.x - L.box.x), tw = (float)L.track.w, on = tw * v.value[r] / 100;
        hd_line(p, t, bx + 4 * k, my, 7 * k, tx - bx - 9 * k, -1);
        vec_rect(p, tx - k, my - 3 * k, tw + 2 * k, 6 * k, 3 * k, 0x0D0D0E);
        vec_rect(p, tx, my - 2 * k, tw, 4 * k, 2 * k, 0x2C3A30);
        if (on >= 1) vec_rect(p, tx, my - 2 * k, on, 4 * k, std::min(2 * k, on / 2), sel ? 0xDE3E20 : 0xF2B90F);
        vec_circle(p, tx + on, my, 3.6f * k, 0xFFFFFF, 0x0D0D0E, k);
        hd_line(p, std::to_string(v.value[r]), bx + bw - 4 * k, my, 7 * k, VALUE_W * k, 1);
    }
}

// ---------------------------------------------------------------- input
int current_mode() {
    if (mem_read32(BATTLE_STATE) != 1 || !battle_is_loaded()) return M_NONE;
    if (battle_over()) return M_NONE;
    if (netplay_active()) return netplay_warping() ? M_NONE : M_ONLINE;
    return launcher_solo_battle() ? M_SOLO : M_WAIT;
}

void publish() {
    View v;
    v.open = s_open;
    v.ask = s_ask;
    v.host = netplay_local_slot() == 0;
    v.mode = s_mode;
    v.row = s_sel;
    v.button_hot = s_hot;
    v.mouse = mouse_rows();
    v.without_pad = s_without_pad;
    v.pads_are_back = s_pads_are_back;
    v.lang = language();
    if (s_mode != M_NONE)
        for (int r = 0; r < R_COUNT; r++) v.value[r] = get_value(r, s_mode);
    std::lock_guard<std::mutex> g(s_view_mx);
    s_view = v;
}

View view_now() {
    std::lock_guard<std::mutex> g(s_view_mx);
    return s_view;
}

// TB_MOUSE="frame=x,y;frame=x,y,down": the pointer from that input frame on, in the window's pixels (test harness)
bool scripted_mouse(int& x, int& y, bool& left) {
    struct Step { int frame, x, y; bool down; };
    static std::vector<Step> steps;
    static bool parsed = false;
    if (!parsed) {
        parsed = true;
        if (const char* e = getenv("TB_MOUSE"))
            for (const char* p = e; *p;) {
                Step s = {0, 0, 0, false};
                char word[8] = "";
                const int n = sscanf(p, "%d=%d,%d,%7[a-z]", &s.frame, &s.x, &s.y, word);
                if (n >= 3) { s.down = strcmp(word, "down") == 0; steps.push_back(s); }
                p = strchr(p, ';');
                if (!p) break;
                p++;
            }
    }
    const Step* cur = nullptr;
    for (const Step& s : steps) if (platform_input_frame() >= s.frame) cur = &s;
    if (!cur) return false;
    x = cur->x;
    y = cur->y;
    left = cur->down;
    return true;
}

void open_menu(int player) {
    s_player = player;
    s_open = true;
    s_ask = s_hot = s_pads_are_back = false;
    s_sel = 0;
    plog("pause menu: open (%s)\n", s_mode == M_WAIT ? "the game waits" : "the battle goes on");
}

// Not while a player's pad is missing
void close_menu(u16 now) {
    if (s_without_pad != NO_PLAYER) return;
    s_open = s_ask = s_dragging = false;
    s_held = now;
    plog("pause menu: closed\n");
    if (touch_pad::A_PHONE) settings_save(g_ini_path); // a phone ends a game without telling it: what was chosen here would be lost
}

// a row was picked (CROSS, a click): false when the menu went away for good this frame (leaving)
bool pick(int r, u16 now) {
    switch (r) {
    case R_CONTINUE: close_menu(now); break;
    case R_WRITE:
        close_menu(now);
        g_settings.online_chat = true; // who hid it and writes wants to see it
        chat_box_open(platform_pad_used());
        break;
    case R_CHAT: case R_CAMERA: case R_DISTANCE: case R_AUTOSWITCH: case R_VIBRATION: case R_AIM: case R_ASSIST: case R_AIM_MOVE: case R_TOUCH: step_choice(r); break;
    case R_EXIT: case R_LEAVE: s_ask = true; s_sel = 0; break; // asked first (NO chosen)
    case R_NO: s_ask = false; s_sel = (int)rows_of(s_mode, false, mouse_rows()).size() - 1; break;
    case R_YES:
        s_open = s_ask = false;
        if (s_mode != M_ONLINE) { // as the game's own EXIT GAME (the launcher's battle: back to the launcher)
            plog("pause menu: exit game\n");
            mem_write32(BATTLE_STATE, 3);
        } else {
            plog("pause menu: leaving the match\n");
            notice_show("You left the match");
            netplay_leave();
        }
        return false;
    default: break;
    }
    return true;
}

// one look at the pads and the pointer while the menu is open
void menu_step(u16 now, u16 edge, bool have_mouse, int mx, int my, bool click, bool down) {
    std::vector<int> rows = rows_of(s_mode, s_ask, mouse_rows());
    s_sel = std::clamp(s_sel, 0, (int)rows.size() - 1);
    if (edge & PAD_UP) s_sel = (s_sel + (int)rows.size() - 1) % (int)rows.size();
    if (edge & PAD_DOWN) s_sel = (s_sel + 1) % (int)rows.size();
    if (slider(rows[s_sel]) && (edge & (PAD_LEFT | PAD_RIGHT))) {
        const int r = rows[s_sel], cur = get_value(r, s_mode);
        set_value(r, edge & PAD_LEFT ? (cur + 9) / 10 * 10 - 10 : cur / 10 * 10 + 10);
    }
    if (choice(rows[s_sel]) && (edge & (PAD_LEFT | PAD_RIGHT))) {
        if (rows[s_sel] == R_DISTANCE) drawn_distance::go_farther(edge & PAD_LEFT ? -1 : 1);
        else step_choice(rows[s_sel]);
    }
    if (have_mouse) {
        View v = view_now();
        v.mode = s_mode;
        v.ask = s_ask;
        const Layout L = layout(v, s_win_w, s_win_h);
        const bool moved = mx != s_mouse_x || my != s_mouse_y;
        s_mouse_x = mx;
        s_mouse_y = my;
        int over = -1;
        for (size_t i = 0; i < L.row.size(); i++) {
            Rect r = L.row[i];
            r.y -= L.unit; // a row's bar is a little shorter than the row: its gap counts too
            r.h += 2 * L.unit;
            if (r.in(mx, my)) over = (int)i;
        }
        if (over >= 0 && !(s_dragging && down) && (moved || click)) s_sel = over;   // a slider that is dragged stays the chosen row
        if (click && over >= 0 && slider(rows[over])) s_dragging = true;
        if (!down) s_dragging = false;
        if (s_dragging && slider(rows[s_sel]))
            set_value(rows[s_sel], (int)std::lround((mx - L.track.x) * 100.0 / std::max(1, L.track.w)));
        else if (click && over >= 0) {
            if (!pick(rows[over], now)) return;
            if (!s_open) return;
        } else if (click && !L.box.in(mx, my) && !s_ask) { // a click beside the menu: back to the battle
            close_menu(now);
            return;
        }
    }
    if (edge & PAD_CROSS) {
        if (!pick(rows[s_sel], now)) return;
    } else if (edge & (PAD_START | PAD_CIRCLE | PAD_TRIANGLE)) {
        if (s_ask && !(edge & PAD_START)) pick(R_NO, now); // back to the menu
        else close_menu(now);
    }
}

// Offline every pad here is a player of this machine: any of them opens and steers the menu
int pads_that_steer() { return s_mode == M_ONLINE ? 1 : 8; }

u16 buttons_of_all() {
    u16 buttons = 0;
    for (int p = 0; p < pads_that_steer(); p++) buttons |= g_pads[p].buttons;
    return buttons;
}

// What was pressed and clicked since the last look
struct Presses {
    u16 now, edge;
    int x = -1, y = -1;           // the pointer
    bool has_mouse, down, click;
};

Presses look_at_input() {
    Presses in;
    in.now = buttons_of_all();
    in.edge = in.now & ~s_prev;
    s_prev = in.now;
    in.down = false;
    in.has_mouse = hud_mouse(in.x, in.y, in.down);
    if (!in.has_mouse) in.down = false;
    in.click = in.down && !s_mouse_prev;
    s_mouse_prev = in.down;
    return in;
}

// Whose pad is missing, by the pads that the battle gets
void look_for_pads() {
    const int before = s_without_pad, mode = current_mode();
    const bool is_offline = mode == M_WAIT || mode == M_SOLO;
    s_without_pad = is_offline ? player_without_pad() : NO_PLAYER;
    if (s_without_pad != NO_PLAYER) s_pads_are_back = false;
    else if (before != NO_PLAYER) s_pads_are_back = true;
    if (s_without_pad != before && s_without_pad != NO_PLAYER) plog("pause menu: the pad of player %d is missing\n", s_without_pad + 1);
}

// The battle sets the motors again with its next turn (battle_pads.h)
void stop_shaking() {
    for (PadState& pad : g_pads) pad.motor_small = pad.motor_big = 0;
}

// The game waits: no frame runs until the menu closes
void hold_until_closed() {
    s_holding = true;
    stop_shaking();
    long long next_show = plat_ticks();
    while (s_open && !platform_quit_requested()) {
        platform_watchdog_alive();
        if (!platform_pump_messages()) { platform_request_quit(); break; }
        poll_input(); // the pads (and the test script) as at a frame; the menu's own part of that does nothing while it holds
        look_for_pads();
        const Presses in = look_at_input();
        menu_step(in.now, in.edge, in.has_mouse, in.x, in.y, in.click, in.down);
        publish();
        platform_reshow(shot_due());
        // as often as the screen shows a picture, like the game: with vsync the present has waited for it, else the rest
        // of a refresh is slept here (a fixed sleep on top of that wait showed the menu at half the screen's rate)
        const long long now_t = plat_ticks(), period = plat_tick_hz() / std::clamp(platform_refresh_hz(), 50, 240);
        next_show = std::max(next_show + period, now_t - period);
        if (next_show > now_t) plat_sleep_us((next_show - now_t) * 1000000 / plat_tick_hz());
    }
    s_holding = false;
    s_held = buttons_of_all();
}

// The battle gets nothing of what the menu is steered with
void keep_from_battle() {
    for (int p = 0; p < pads_that_steer(); p++) {
        PadState& pd = g_pads[p];
        pd.buttons = s_open ? 0 : pd.buttons & (u16)~(s_held | PAD_START);
        if (s_open) pd.lx = pd.ly = pd.rx = pd.ry = 0x80;
    }
}

} // namespace

bool online_pause_open() { return s_open; }

bool battle_over() {
    return battle_is_loaded() && ((mem_read32(END_FLAGS) & 0x2000) != 0 || mem_read32(RULES_DONE) != 0);
}

// the MENU button is drawn and the pointer is on it (window pixels)
bool menu_button_under(int x, int y) {
    const Rect b = button_rect();
    return current_mode() != M_NONE && !s_open && b.w > 0 && b.in(x, y);
}
bool hud_window(int& w, int& h) {
    w = s_win_w;
    h = s_win_h;
    return w > 0 && h > 0;
}
bool hud_mouse(int& x, int& y, bool& left) {
    if (touch_pad::pointer(x, y)) return left = true;
    return scripted_mouse(x, y, left) || plat_mouse(x, y, left);
}

// the battle runs online (from the game's own state: the same on every machine at the same frame)
bool online_battle_running() {
    return netplay_active() && !netplay_warping() && mem_read32(BATTLE_STATE) == 1 && battle_is_loaded();
}

// every pump, before netplay_sync: this machine's pads go through the menu
void online_pause_input() {
    if (s_holding) return; // the waiting menu looks at the pads itself
    s_mode = current_mode();
    const Presses in = look_at_input();
    if (s_mode == M_NONE) {
        if (s_open) plog("pause menu: closed (the battle is over)\n");
        s_open = s_ask = s_dragging = s_hot = false;
        s_held = 0;
        publish();
        // the battle's last screen: no pause, and a click goes on like CROSS
        static bool next = false;
        const bool ended = battle_over() && mem_read32(BATTLE_STATE) == 1;
        next = ended && in.down && (next || (in.click && mem_read16(END_FRAMES) >= END_PROMPT));
        if (ended) for (PadState& p : g_pads) p.buttons &= (u16)~PAD_START;
        if (next) g_pads[0].buttons |= PAD_CROSS;
        return;
    }
    s_held &= in.now;
    const Rect btn = button_rect();
    s_hot = !s_open && in.has_mouse && btn.w > 0 && btn.in(in.x, in.y);
    if (s_open) menu_step(in.now, in.edge, in.has_mouse, in.x, in.y, in.click, in.down);
    else if (in.click && s_hot) open_menu(0); // the keyboard and the mouse are player 1's
    else if (in.edge & PAD_START) {
        const auto pressed = [](const PadState& pad) { return (pad.buttons & PAD_START) != 0; };
        const auto first = std::find_if(g_pads, g_pads + PLAYERS_WITH_MENU, pressed);
        open_menu(first < g_pads + PLAYERS_WITH_MENU ? (int)(first - g_pads) : 0);
    }
    publish();
    if (s_open && s_mode == M_WAIT) hold_until_closed();
    keep_from_battle();
}

// every pump, after netplay_sync: the pads are the ones that the battle gets
void online_pause_pads() {
    if (s_holding) return;
    look_for_pads();
    if (s_without_pad == NO_PLAYER) return;
    if (!s_open) open_menu(0);
    publish();
    hold_until_closed();
    keep_from_battle();
}

const FpsOverlay* online_pause_overlay(int window_w, int window_h) {
    if (window_w <= 0 || window_h <= 0) return nullptr;
    s_win_w = window_w;
    s_win_h = window_h;
    const View v = view_now();
    if (v.mode == M_NONE || (!v.open && loading_screen_is_on())) return nullptr;
    if (v == s_drawn && window_w == s_drawn_w && window_h == s_drawn_h) return &s_overlay;
    s_drawn = v;
    s_drawn_w = window_w;
    s_drawn_h = window_h;
    if (!v.open) { // the MENU button (hud_modern.cpp), where the pointer finds it
        const FpsOverlay* b = hud_modern_menu_button(window_w, window_h, v.button_hot);
        if (b) { s_btn_x = b->x; s_btn_y = b->y; s_btn_w = b->w; s_btn_h = b->h; }
        s_drawn_w = -1; // the button is its own overlay: the menu is drawn again when it opens
        return b;
    }
    draw_menu(v, window_w, window_h);
    s_overlay.rgba = s_pic.px.data();
    s_overlay.version++;
    return &s_overlay;
}
