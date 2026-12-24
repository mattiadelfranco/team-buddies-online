// online_pause.cpp - the battle's menu (START, or the MENU button above health and ammo).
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
// Offline it holds everything the game's menu had, on the game's own options (ra(0x8004A9C4): per player u32 +12
// control type, u32 +28 vibration, u8 +80 camera switching, u8 +84 camera; u16 +92 music, +94 effects, +96 speech,
// 0 to 2048), for the player whose pad opened it:
//   CONTINUE   closes it (so do START, CIRCLE and TRIANGLE)
//   CAMERA     NORMAL or OVERHEAD         AUTOSWITCH  ON or OFF
//   EFFECTS, MUSIC, SPEECH                the game's sound levels
//   CONTROLS   TYPE A, B or C             VIBRATION   ON or OFF
//   MOUSE AIM, AIM ASSIST, MOVE TOWARDS AIM   player 1's mouse (battle_mouse.cpp); online too
//   EXIT GAME  asks first, then ends the battle as the game's own EXIT GAME did (the battle's state 3)
// Its words are in the game's language where the disc has more than one (SCES-02986: English, Italian, Spanish).
// The game's SCREEN POSITION is not there: it moved the PlayStation's picture on a TV and does nothing in a window.
// Online the game's options are the match's, the same on every machine, so they stay as they are; the menu holds the
// sound this machine plays (effects_volume, music_volume: spu.cpp) and LEAVE MATCH, and the battle goes on under it:
// while it is open this machine's pad has nothing pressed (its buddies stand still). LEAVE MATCH asks first, then
// leaves the session (netplay_leave): this game restarts offline and the others play on (when the host leaves the
// session ends for everyone: the question says so). The launcher's battle against the computer goes on under the
// menu too. In the other battles (the story, the game's own BATTLE mode) the game waits while it is open, as with its
// own pause: no frame runs, the last picture is shown again with the menu over it. Buttons still held when the menu
// closes reach the game only once they were let go (the CROSS or the click that picked CONTINUE is no jump or shot).
// Once the battle has ended (battle_over: YOU WIN, YOU LOSE and the kills are on the screen, its state still 1) there is
// no menu and no MENU button. The game goes on from there by itself or with CROSS, once it shows that prompt; a click
// is that CROSS then. START still does nothing.
#include "hud_hd.h"
#include "platform_common.h"
#include "font5x7.h"
#include "region.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>
#include <vector>

namespace {

const u32 BATTLE_STATE = ra(0x800BDF8Cu); // the battle's state: 1 running, 2 paused (also CONTROLLER REMOVED), 3 left
const u32 OPTIONS = ra(0x8004A9C4u);      // the game's options (six.cpp): see the top
// The end of the battle, the game's own words for it (it takes its radar, timer and pause off by them): the flags at
// 800BDF7C, 2000 once somebody won or lost or the time ran out (ENG 800A3178, GAME 800EDE38, 800EEB2C, 800EED14), and
// 80117364, 1 once the level's rules decided it (GAME 800EE79C). Both are cleared when the next battle starts.
const u32 END_FLAGS = ra(0x800BDF7Cu), END_FRAMES = ra(0x800BDF86u), RULES_DONE = ra(0x80117364u);
const int END_PROMPT = 176;               // END_FRAMES (u16, since the end) from which CROSS goes on (USA: 211)
const int LEVEL_MAX = 2048, CAMERA_OVERHEAD = 4, CONTROL_TYPES = 3;

enum Mode { M_NONE = -1, M_ONLINE, M_SOLO, M_WAIT }; // M_WAIT: the game waits while the menu is open
enum Row { R_CONTINUE, R_CAMERA, R_AUTOSWITCH, R_EFFECTS, R_MUSIC, R_SPEECH, R_CONTROLS, R_VIBRATION, R_AIM, R_ASSIST, R_AIM_MOVE,
           R_EXIT, R_LEAVE,
           R_NO, R_YES, R_COUNT };

// what the menu shows: the game thread writes it, the presenter draws it
struct View {
    bool open = false, ask = false, host = false, button_hot = false, mouse = true; // mouse: with the mouse's rows
    int lang = 0;
    int mode = M_NONE, row = 0;
    std::array<int, R_COUNT> value{}; // each row's setting as shown (sliders 0-100)
    bool operator==(const View& o) const {
        return open == o.open && ask == o.ask && host == o.host && button_hot == o.button_hot && mouse == o.mouse && lang == o.lang && mode == o.mode &&
               row == o.row && value == o.value;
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
int s_mouse_x = -1, s_mouse_y = -1;
u16 s_prev;   // the pads' buttons last time
u16 s_held;   // buttons down when the menu closed: kept from the game until let go

std::vector<int> rows_of(int mode, bool ask, bool mouse) {
    if (ask) return {R_NO, R_YES};
    std::vector<int> r = mode == M_ONLINE ? std::vector<int>{R_CONTINUE, R_EFFECTS, R_MUSIC}
                         : std::vector<int>{R_CONTINUE, R_CAMERA, R_AUTOSWITCH, R_EFFECTS, R_MUSIC, R_SPEECH, R_CONTROLS, R_VIBRATION};
    if (mouse) r.insert(r.end(), {R_AIM, R_ASSIST, R_AIM_MOVE});
    r.push_back(mode == M_ONLINE ? R_LEAVE : R_EXIT);
    return r;
}
bool mouse_rows() { return s_mode == M_ONLINE || s_player == 0; } // the mouse is player 1's
bool slider(int r) { return r == R_EFFECTS || r == R_MUSIC || r == R_SPEECH; }
bool choice(int r) { return r == R_CAMERA || r == R_AUTOSWITCH || r == R_CONTROLS || r == R_VIBRATION || r == R_AIM || r == R_ASSIST || r == R_AIM_MOVE; }
// the language of the menu's words, by the disc's own order: 0 English, 1 Italian, 2 Spanish (the launcher's setting; in
// English when the disc's own screen asks, and online, as the game is there)
int language() { return strcmp(game_code(), "SCES-02986") ? 0 : std::max(0, rt_language()); }
// (the font has no accents)
const char* in(int lang, const char* en, const char* it, const char* es) { return lang == 1 ? it : lang == 2 ? es : en; }
const char* row_text(int r, const View& v) {
    const int l = v.lang;
    switch (r) {
    case R_CONTINUE: return in(l, "CONTINUE", "CONTINUA", "CONTINUAR");
    case R_CAMERA: return in(l, "CAMERA", "VISUALE", "CAMARA");
    case R_AUTOSWITCH: return in(l, "AUTOSWITCH", "CAMBIO AUTOMATICO", "CAMBIO AUTOMATICO");
    case R_EFFECTS: return in(l, "EFFECTS", "EFFETTI", "EFECTOS");
    case R_MUSIC: return in(l, "MUSIC", "MUSICA", "MUSICA");
    case R_SPEECH: return in(l, "SPEECH", "VOCI", "VOCES");
    case R_CONTROLS: return in(l, "CONTROLS", "COMANDI", "CONTROLES");
    case R_VIBRATION: return in(l, "VIBRATION", "VIBRAZIONE", "VIBRACION");
    case R_AIM: return in(l, "MOUSE AIM", "MIRA COL MOUSE", "APUNTAR CON RATON");
    case R_ASSIST: return in(l, "AIM ASSIST", "MIRA ASSISTITA", "AYUDA AL APUNTAR");
    case R_AIM_MOVE: return in(l, "MOVE TOWARDS AIM", "MUOVI VERSO MIRA", "MOVER HACIA LA MIRA");
    case R_EXIT: return in(l, "EXIT GAME", "ESCI DAL GIOCO", "SALIR DEL JUEGO");
    case R_LEAVE: return "LEAVE MATCH"; // online only
    case R_NO: return "NO";
    default: return in(l, "YES", "SI", "SI");
    }
}
const char* value_text(int r, int v, int l) {
    static const char* const types[3][3] = {{"TYPE A", "TYPE B", "TYPE C"}, {"TIPO A", "TIPO B", "TIPO C"}, {"TIPO A", "TIPO B", "TIPO C"}};
    switch (r) {
    case R_CAMERA: return v ? in(l, "OVERHEAD", "DALL'ALTO", "ELEVADA") : in(l, "NORMAL", "NORMALE", "NORMAL");
    case R_AUTOSWITCH: case R_VIBRATION: case R_AIM: case R_ASSIST: case R_AIM_MOVE: return v ? in(l, "ON", "SI", "SI") : in(l, "OFF", "NO", "NO");
    case R_CONTROLS: return types[l][std::clamp(v, 0, CONTROL_TYPES - 1)];
    default: return "";
    }
}
void titles(const View& v, const char*& title, const char*& sub) {
    const int l = v.lang;
    if (!v.ask) {
        title = "MENU";
        sub = v.mode == M_ONLINE ? "THE MATCH GOES ON"
              : v.mode == M_SOLO ? in(l, "THE BATTLE GOES ON", "LA BATTAGLIA CONTINUA", "LA BATALLA CONTINUA")
                                 : in(l, "THE GAME WAITS", "IL GIOCO ASPETTA", "EL JUEGO ESPERA");
    } else if (v.mode != M_ONLINE) {
        title = in(l, "EXIT GAME?", "ESCI DAL GIOCO?", "SALIR DEL JUEGO?");
        sub = v.mode == M_SOLO ? in(l, "BACK TO THE LAUNCHER", "SI TORNA AL LAUNCHER", "VUELVES AL LAUNCHER")
                               : in(l, "THE BATTLE ENDS HERE", "LA BATTAGLIA FINISCE QUI", "LA BATALLA ACABA AQUI");
    } else {
        title = v.host ? "END THE MATCH?" : "LEAVE THE MATCH?";
        sub = v.host ? "YOU HOST: IT ENDS FOR EVERYONE" : "THE OTHERS PLAY ON";
    }
}

// ---------------------------------------------------------------- the settings
// a row's setting now: the game's options offline (player s_player), this machine's sound online
int get_value(int r, int mode) {
    if (r == R_AIM) return g_settings.mouse_aim;
    if (r == R_ASSIST) return g_settings.aim_assist;
    if (r == R_AIM_MOVE) return g_settings.move_to_aim;
    if (mode == M_ONLINE) return r == R_EFFECTS ? g_settings.effects_volume : r == R_MUSIC ? g_settings.music_volume : 0;
    const u32 p = (u32)s_player;
    switch (r) {
    case R_CAMERA: return mem_read8(OPTIONS + 84 + p) != 0;
    case R_AUTOSWITCH: return mem_read8(OPTIONS + 80 + p) != 0;
    case R_CONTROLS: return (int)mem_read32(OPTIONS + 12 + 4 * p);
    case R_VIBRATION: return mem_read32(OPTIONS + 28 + 4 * p) != 0;
    case R_EFFECTS: case R_MUSIC: case R_SPEECH: {
        const int at = r == R_MUSIC ? 92 : r == R_EFFECTS ? 94 : 96;
        return (int)std::lround(std::clamp<int>((s16)mem_read16(OPTIONS + at), 0, LEVEL_MAX) * 100.0 / LEVEL_MAX);
    }
    default: return 0;
    }
}
void set_value(int r, int v) {
    if (r == R_AIM) g_settings.mouse_aim = v != 0;
    if (r == R_ASSIST) g_settings.aim_assist = v != 0;
    if (r == R_AIM_MOVE) g_settings.move_to_aim = v != 0;
    if (s_mode == M_ONLINE) {
        if (r == R_EFFECTS) g_settings.effects_volume = std::clamp(v, 0, 100);
        if (r == R_MUSIC) g_settings.music_volume = std::clamp(v, 0, 100);
        return;
    }
    const u32 p = (u32)s_player;
    switch (r) {
    case R_CAMERA: mem_write8(OPTIONS + 84 + p, (u8)(v ? CAMERA_OVERHEAD : 0)); break;
    case R_AUTOSWITCH: mem_write8(OPTIONS + 80 + p, (u8)(v ? 1 : 0)); break;
    case R_CONTROLS: mem_write32(OPTIONS + 12 + 4 * p, (u32)((v % CONTROL_TYPES + CONTROL_TYPES) % CONTROL_TYPES)); break;
    case R_VIBRATION: mem_write32(OPTIONS + 28 + 4 * p, v ? 1 : 0); break;
    case R_EFFECTS: case R_MUSIC: case R_SPEECH: {
        const int at = r == R_MUSIC ? 92 : r == R_EFFECTS ? 94 : 96;
        mem_write16(OPTIONS + at, (u16)(std::clamp(v, 0, 100) * LEVEL_MAX / 100));
        break;
    }
    default: break;
    }
}
// a choice row one step on (dir +1 or -1)
void step_choice(int r, int dir) {
    const int v = get_value(r, s_mode);
    set_value(r, r == R_CONTROLS ? v + dir : !v);
}

// ---------------------------------------------------------------- layout, in window pixels
// font pixels: the notices' chip, larger
const int ADV = 6, GLYPH_H = 7, PAD_X = 10, PAD_Y = 8, ROW_H = 13, GAP = 6, RADIUS = 4, LABEL_W = 10 * ADV,
          TRACK_W = 64, VALUE_W = 3 * ADV;
int text_w(const char* s) { return std::max(0, (int)strlen(s) * ADV - 1); }

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool in(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};
struct Layout {
    int unit = 1, w = 0, h = 0; // w, h in font pixels
    Rect box;                   // the menu, in the window
    std::vector<int> rows;
    std::vector<Rect> row;      // each row's bar, in the window
    Rect track;                 // the sliders' track (x and w; y is the row's)
};

Layout layout(const View& v, int ww, int wh) {
    Layout L;
    L.rows = rows_of(v.mode, v.ask, v.mouse);
    const char *title, *sub;
    titles(v, title, sub);
    int wide = std::max({text_w(title), text_w(sub), LABEL_W + 6 + TRACK_W + 6 + VALUE_W});
    for (int r : L.rows) {
        wide = std::max(wide, text_w(row_text(r, v)) + 2 * PAD_X);
        if (choice(r)) wide = std::max(wide, text_w(row_text(r, v)) + 2 * ADV + 8 + std::max(text_w(value_text(r, 0, v.lang)), text_w(value_text(r, 1, v.lang))));
    }
    L.w = wide + 2 * PAD_X;
    L.h = 2 * PAD_Y + 2 * GLYPH_H + 3 + GAP + (int)L.rows.size() * ROW_H;
    int unit = std::max(2, (wh + 120) / 240); // 3 screen pixels a font pixel at 720 lines, 4 at 1080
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
std::vector<u32> s_pixels;
FpsOverlay s_overlay;
View s_drawn;
int s_drawn_w = -1, s_drawn_h = -1;

u32 premul(int r, int g, int b, int a) {
    return (u32)(r * a / 255) | (u32)(g * a / 255) << 8 | (u32)(b * a / 255) << 16 | (u32)a << 24;
}

void draw_text(const char* s, int x, int y, int unit, u32 color) {
    for (; *s; s++, x += ADV * unit)
        if (const u8* rows = glyph5x7(*s))
            for (int gy = 0; gy < GLYPH_H; gy++)
                for (int gx = 0; gx < 5; gx++) {
                    if (!(rows[gy] & (0x10 >> gx))) continue;
                    for (int py = 0; py < unit; py++) {
                        u32* row = &s_pixels[(size_t)(y + gy * unit + py) * s_overlay.w + x + gx * unit];
                        std::fill(row, row + unit, color);
                    }
                }
}

// a rounded box, `cover`-blended over what is there (overlay pixels)
void box(int x0, int y0, int w, int h, float r, u32 color) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const float cx = x + 0.5f, cy = y + 0.5f;
            const float dx = std::max({r - cx, cx - (w - r), 0.0f}), dy = std::max({r - cy, cy - (h - r), 0.0f});
            const float cover = std::clamp(r - std::sqrt(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f);
            if (cover <= 0) continue;
            u32& p = s_pixels[(size_t)(y0 + y) * s_overlay.w + x0 + x];
            const u32 a = (u32)std::lround(cover * 255);
            u32 out = 0;
            for (int k = 0; k < 32; k += 8) {
                const u32 src = (color >> k & 255) * a / 255, dst = p >> k & 255;
                out |= std::min<u32>(255, src + dst * (255 - (color >> 24) * a / 255) / 255) << k;
            }
            p = out;
        }
}

// the words above with their accents, which the port's letters have and the pixel font does not
std::string accented(const char* s, int lang) {
    static const char* const k_words[][3] = {{"SI", "S\xCC", "S\xCD"}, {"CAMARA", nullptr, "C\xC1MARA"}, {"MUSICA", nullptr, "M\xDASICA"},
                                             {"VIBRACION", nullptr, "VIBRACI\xD3N"}, {"APUNTAR CON RATON", nullptr, "APUNTAR CON RAT\xD3N"},
                                             {"CAMBIO AUTOMATICO", nullptr, "CAMBIO AUTOM\xC1TICO"},
                                             {"LA BATALLA ACABA AQUI", nullptr, "LA BATALLA ACABA AQU\xCD"}, {"SALIR DEL JUEGO?", nullptr, "\xBFSALIR DEL JUEGO?"}};
    if (lang > 0)
        for (const auto& w : k_words) if (!strcmp(s, w[0]) && w[lang]) return w[lang];
    return s;
}

// the same menu in the HD look (hud_hd.h): the same places, which the pointer's rows are, on plates and in the port's letters
void draw_menu_hd(const View& v, const Layout& L) {
    const float u = L.unit / 4.5f, k = (float)L.unit; // u: the plates' unit
    const int w = L.box.w, h = L.box.h;
    static VecPic p;
    p.size(w, h);
    hd_plate(p, 0, 0, (float)w, (float)h, 26 * u, u, PLATE_NIGHT, 0.95f);
    const char *title, *sub;
    titles(v, title, sub);
    hd_line(p, accented(title, v.lang), w / 2.f, (PAD_Y + 3.5f) * k, 9 * k, w - 2 * PAD_X * k, 0, 0xFFD84A);
    hd_line(p, accented(sub, v.lang), w / 2.f, (PAD_Y + GLYPH_H + 3 + 4.5f) * k, 5.5f * k, w - 2 * PAD_X * k, 0, 0xB9C8BC);
    for (size_t i = 0; i < L.rows.size(); i++) {
        const int r = L.rows[i];
        const Rect& bar = L.row[i];
        const float bx = (float)(bar.x - L.box.x), by = (float)(bar.y - L.box.y), my = by + bar.h / 2.f, bw = (float)bar.w;
        const bool sel = v.row == (int)i;
        if (sel) hd_plate(p, bx, by, bw, (float)bar.h, 14 * u, u, PLATE_GOLD);
        const std::string t = accented(row_text(r, v), v.lang);
        if (!slider(r) && !choice(r)) { hd_line(p, t, w / 2.f, my, 7 * k, bw - 8 * k); continue; }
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
    s_pixels = p.px;
}

void draw_menu(const View& v, int ww, int wh) {
    const Layout L = layout(v, ww, wh);
    const int unit = L.unit;
    s_overlay.x = L.box.x;
    s_overlay.y = L.box.y;
    s_overlay.w = L.box.w;
    s_overlay.h = L.box.h;
    if (hud_hd_on()) { draw_menu_hd(v, L); return; }
    s_pixels.assign((size_t)s_overlay.w * s_overlay.h, 0);
    box(0, 0, s_overlay.w, s_overlay.h, (float)(RADIUS * unit), premul(16, 16, 16, 220));
    const char *title, *sub;
    titles(v, title, sub);
    int y = PAD_Y * unit;
    draw_text(title, (s_overlay.w - text_w(title) * unit) / 2, y, unit, premul(255, 255, 255, 255));
    y += (GLYPH_H + 3) * unit;
    draw_text(sub, (s_overlay.w - text_w(sub) * unit) / 2, y, unit, premul(150, 150, 150, 255));
    for (size_t i = 0; i < L.rows.size(); i++) {
        const int r = L.rows[i];
        const Rect& bar = L.row[i];
        const int bx = bar.x - L.box.x, by = bar.y - L.box.y, ty = by + (ROW_H - 2 - GLYPH_H) * unit / 2;
        const bool sel = v.row == (int)i;
        if (sel) box(bx, by, bar.w, bar.h, 2.0f * unit, premul(255, 210, 60, 230));
        const int c = sel ? 20 : 235;
        const char* t = row_text(r, v);
        if (!slider(r) && !choice(r)) {
            draw_text(t, (s_overlay.w - text_w(t) * unit) / 2, ty, unit, premul(c, c, c, 255));
            continue;
        }
        draw_text(t, bx + 4 * unit, ty, unit, premul(c, c, c, 255));
        if (choice(r)) { // its value at the right
            const char* val = value_text(r, v.value[r], v.lang);
            draw_text(val, bx + bar.w - 4 * unit - text_w(val) * unit, ty, unit, premul(c, c, c, 255));
            continue;
        }
        const int level = v.value[r];
        const int tx = L.track.x - L.box.x, th = 3 * unit, tw = L.track.w, ty2 = by + (bar.h - th) / 2;
        box(tx, ty2, tw, th, th * 0.5f, sel ? premul(20, 20, 20, 110) : premul(255, 255, 255, 60));
        const int fill = tw * level / 100;
        if (fill > 0) box(tx, ty2, fill, th, th * 0.5f, sel ? premul(20, 20, 20, 255) : premul(255, 210, 60, 255));
        const int knob = 7 * unit, kx = std::clamp(tx + fill - knob / 2, tx - knob / 2, tx + tw - knob / 2);
        box(kx, by + (bar.h - knob) / 2, knob, knob, knob * 0.5f, sel ? premul(20, 20, 20, 255) : premul(255, 255, 255, 255));
        char num[8];
        snprintf(num, sizeof num, "%d", level);
        draw_text(num, bx + bar.w - 4 * unit - text_w(num) * unit, ty, unit, premul(c, c, c, 255));
    }
}

// ---------------------------------------------------------------- input
int current_mode() {
    if (mem_read32(BATTLE_STATE) != 1 || rec_loaded_overlays().find("GAME") == std::string::npos) return M_NONE;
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

void close_menu(u16 now) {
    s_open = s_ask = s_dragging = false;
    s_held = now;
    plog("pause menu: closed\n");
}

// a row was picked (CROSS, a click): false when the menu went away for good this frame (leaving)
bool pick(int r, u16 now) {
    switch (r) {
    case R_CONTINUE: close_menu(now); break;
    case R_CAMERA: case R_AUTOSWITCH: case R_CONTROLS: case R_VIBRATION: case R_AIM: case R_ASSIST: case R_AIM_MOVE: step_choice(r, 1); break;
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
    if (choice(rows[s_sel]) && (edge & (PAD_LEFT | PAD_RIGHT))) step_choice(rows[s_sel], edge & PAD_LEFT ? -1 : 1);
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
        if (over >= 0 && (moved || click)) s_sel = over;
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

} // namespace

bool online_pause_open() { return s_open; }

bool battle_over() {
    return rec_loaded_overlays().find("GAME") != std::string::npos &&
           ((mem_read32(END_FLAGS) & 0x2000) != 0 || mem_read32(RULES_DONE) != 0);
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
bool hud_mouse(int& x, int& y, bool& left) { return scripted_mouse(x, y, left) || plat_mouse(x, y, left); }

// the battle runs online (from the game's own state: the same on every machine at the same frame)
bool online_battle_running() {
    return netplay_active() && !netplay_warping() && mem_read32(BATTLE_STATE) == 1 &&
           rec_loaded_overlays().find("GAME") != std::string::npos;
}

// every pump, before netplay_sync: this machine's pads go through the menu
void online_pause_input() {
    if (s_holding) return; // the waiting menu's own look at the pads (below)
    const int mode = current_mode();
    // offline every pad here is a player of this machine: any of them opens and steers the menu
    const int npads = mode == M_ONLINE ? 1 : 8;
    u16 now = 0;
    for (int p = 0; p < npads; p++) now |= g_pads[p].buttons;
    u16 edge = now & ~s_prev;
    s_prev = now;
    int mx = -1, my = -1;
    bool down = false;
    const bool have_mouse = scripted_mouse(mx, my, down) || plat_mouse(mx, my, down);
    if (!have_mouse) down = false;
    bool click = down && !s_mouse_prev;
    s_mouse_prev = down;
    if (mode == M_NONE) {
        if (s_open) plog("pause menu: closed (the battle is over)\n");
        s_open = s_ask = s_dragging = s_hot = false;
        s_mode = M_NONE;
        s_held = 0;
        publish();
        // the battle's last screen: no pause of the game's own, and a click goes on like CROSS
        static bool next = false;
        const bool ended = battle_over() && mem_read32(BATTLE_STATE) == 1;
        next = ended && down && (next || (click && mem_read16(END_FRAMES) >= END_PROMPT));
        if (ended) for (PadState& p : g_pads) p.buttons &= (u16)~PAD_START;
        if (next) g_pads[0].buttons |= PAD_CROSS;
        return;
    }
    s_mode = mode;
    s_held &= now;
    const Rect btn = button_rect();
    s_hot = !s_open && have_mouse && btn.w > 0 && btn.in(mx, my);
    if (!s_open) {
        if ((edge & PAD_START) || (click && s_hot)) {
            s_player = 0; // the keyboard and the mouse are player 1's; else the first pad whose START it was
            if (!(click && s_hot))
                for (int p = 0; p < 4; p++)
                    if (g_pads[p].buttons & PAD_START) { s_player = p; break; }
            s_open = true;
            s_ask = false;
            s_sel = 0;
            s_hot = false;
            plog("pause menu: open (%s)\n", mode == M_WAIT ? "the game waits" : "the battle goes on");
        } else {
            for (int p = 0; p < npads; p++) g_pads[p].buttons &= (u16)~(s_held | PAD_START);
            publish();
            return;
        }
    } else {
        menu_step(now, edge, have_mouse, mx, my, click, down);
    }
    publish();
    if (s_open && s_mode == M_WAIT) { // the game waits: no frame runs until the menu closes
        s_holding = true;
        while (s_open && !platform_quit_requested()) {
            platform_watchdog_alive();
            if (!platform_pump_messages()) { platform_request_quit(); break; }
            poll_input(); // the pads (and the test script) as at a frame; this function itself returns at once
            u16 n = 0;
            for (int p = 0; p < npads; p++) n |= g_pads[p].buttons;
            const u16 e = n & ~s_prev;
            s_prev = n;
            int x = -1, y = -1;
            bool d = false;
            const bool m = scripted_mouse(x, y, d) || plat_mouse(x, y, d);
            if (!m) d = false;
            const bool c = d && !s_mouse_prev;
            s_mouse_prev = d;
            menu_step(n, e, m, x, y, c, d);
            publish();
            platform_reshow(shot_due());
            plat_sleep_ms(15);
        }
        s_holding = false;
        now = 0;
        for (int p = 0; p < npads; p++) now |= g_pads[p].buttons;
        s_held = now;
    }
    for (int p = 0; p < npads; p++) {
        PadState& pd = g_pads[p];
        pd.buttons = s_open ? 0 : pd.buttons & (u16)~(s_held | PAD_START);
        if (s_open) pd.lx = pd.ly = pd.rx = pd.ry = 0x80;
    }
}

const FpsOverlay* online_pause_overlay(int window_w, int window_h) {
    if (window_w <= 0 || window_h <= 0) return nullptr;
    s_win_w = window_w;
    s_win_h = window_h;
    const View v = view_now();
    if (v.mode == M_NONE) return nullptr;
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
    s_overlay.rgba = s_pixels.data();
    s_overlay.version++;
    return &s_overlay;
}
