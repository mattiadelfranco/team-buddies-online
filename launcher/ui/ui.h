// ui.h - small immediate-mode UI for the launcher (its look: look.h). Drawing comes from a backend:
// ui_d2d.cpp (Direct2D/DirectWrite, Windows) or ui_soft.cpp (software, Linux); the widgets are in ui.cpp.
// Every repaint redraws the whole window; widgets draw themselves and read the mouse in the same call.
#pragma once
#include <string>
#include <vector>

typedef unsigned int u32;

struct Rc {
    float x = 0, y = 0, w = 0, h = 0;
    bool in(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rc inset(float dx, float dy) const { return {x + dx, y + dy, w - 2 * dx, h - 2 * dy}; }
    float r() const { return x + w; }
    float b() const { return y + h; }
};

// Color roles, 0xAARRGGBB, by Material 3's names. They follow what is being drawn on: look.h's use_ground(), use_night()
// and use_board() set them. Primary is the plate of what to press; on, the leaf green of what is switched on or chosen;
// link, words that can be pressed; tertiary the blue (news, the box being typed in).
namespace col {
extern u32 primary, on_primary, primary_side, primary_container, on_primary_container, secondary_container, on_secondary_container, tertiary, on_tertiary,
    tertiary_container, on_tertiary_container, surface, surface_low, surface_container, surface_high, surface_highest, on_surface, on_surface_variant,
    outline, outline_variant, error, error_container, on_error_container, success, link, on;
inline u32 alpha(u32 c, float a) { return (c & 0xFFFFFF) | ((u32)(a * ((c >> 24) & 255)) << 24); }
} // namespace col

// F_BODY to F_TITLE: Signika; F_BUTTON, F_HEAD (a board's heading) to F_DISPLAY: Lilita One
enum Font { F_BODY, F_BODY_SMALL, F_LABEL, F_LABEL_SMALL, F_TITLE, F_BUTTON, F_HEAD, F_TITLE_LARGE, F_HEADLINE, F_DISPLAY, F_ICON, F_ICON_LARGE, F_COUNT };
enum Align { A_LEFT, A_CENTER, A_RIGHT };

// icon glyphs, by Segoe Fluent Icons' numbers; drawn with Material Symbols (icon_glyph)
namespace ic {
const wchar_t play = 0xE768, settings = 0xE713, notes = 0xE8A5, disc = 0xE958, game = 0xE7FC, save = 0xE74E;
const wchar_t chevron = 0xE70D, check = 0xE73E, minimize = 0xE921, close = 0xE8BB, reset = 0xE72C, folder = 0xE8B7;
const wchar_t warning = 0xE7BA, keyboard = 0xE765, info = 0xE946, download = 0xE896, sync = 0xE895, chevron_up = 0xE70E;
const wchar_t edit = 0xE70F, sparkle = 0xE735; 
const wchar_t battle = 0xE7C1, rules = 0xE9E9, players = 0xE716, chat = 0xE8BD, map = 0xE707, timer = 0xE916, crate = 0xE7B8;
const wchar_t robot = 0xE99A, radar = 0xE81D, eye = 0xE890, referee = 0xEA18, copy = 0xE8C8, leave = 0xF3B1, bolt = 0xE945;
const wchar_t key = 0xE8D7, globe = 0xE774, lock = 0xE72E, send = 0xE724, group_add = 0xE8FA, maximize = 0xE922, restore = 0xE923;
const wchar_t person = 0xE77B, star = 0xE734, hourglass = 0xE823;
const wchar_t remove = 0xE74D, upload = 0xE898, image = 0xE8B9, add_file = 0xE8E5, search = 0xE721, code = 0xE943, external = 0xE8A7, back = 0x2190;
const wchar_t sound = 0xE767, sound_off = 0xE74F, computer = 0xE7F4, phone = 0xE8EA;
} // namespace ic

namespace ui {
struct Input {
    float mx = -1, my = -1;   // mouse in DIPs
    bool down = false;        // left button held
    bool pressed = false;     // went down this frame
    bool released = false;    // went up this frame
    float wheel = 0;          // notches this frame
    bool enter = false, escape = false;
    bool touch = false;       // the mouse is a finger on a screen (ui.cpp, Finger)
    bool cancelled = false;   // the system took this frame's finger for a gesture of its own, as Back from the edge: it touched nothing
};
extern Input in;
extern float W, H;            // window size in DIPs
const u32 kInk = 0xFF0D0D0E;  // the outlines
float pixel_scale();          // pixels per DIP

bool init(void* window);      // Windows: the HWND; Linux: the SDL_Window
void shutdown();
void on_resize();
void set_dpi(float dpi);
bool begin_frame();           // false if the device is gone (recreated on the next frame)
void end_frame();             // presents; schedules another frame while animations run
void request_frame();         // something changed mid-frame: draw again

// drawing
void fill(Rc r, u32 c, float radius = 0);
void stroke(Rc r, u32 c, float radius = 0, float width = 1);
void circle(float cx, float cy, float rad, u32 c);
void line(float x0, float y0, float x1, float y1, u32 c, float width = 1);
void text(const std::wstring& s, Rc r, Font f, u32 c, Align a = A_LEFT, bool wrap = false);
void icon(wchar_t g, Rc r, u32 c, Font f = F_ICON);
// a picture (the map picker's maps, the modern HUD's preview): RGBA8 with r in the low byte, straight alpha; scaled to r, corners rounded by
// radius. serial: bumped when the pixels change (the backend keeps its copy of each picture until then)
struct Picture { int w = 0, h = 0; std::vector<u32> rgba; u32 serial = 1; };
void image(const Picture& p, Rc r, float radius = 0);
float text_width(const std::wstring& s, Font f);
float text_height(const std::wstring& s, Font f, float width); // wrapped to width
void push_clip(Rc r);
void pop_clip();

// interaction (ids are any unique ints; a popup blocks everything else while open)
bool hovered(Rc r);
bool clicked(int id, Rc r);   // pressed and released over r
bool held(int id);            // pressed on id and still down
float anim(int id, float target, float rate = 16.0f); // eased value that follows target
void state_layer(Rc r, int id, u32 on_color, float radius); // M3 hover/press overlay

// The selection: what the keys and a controller act on. Everything that clicked() is asked about can be selected, so a page
// does nothing for it: a move takes the selection to the nearest thing that way, MV_CHOOSE is a click on it, MV_BACK is Esc.
// Whichever was used last shows: a move brings the ring, the mouse takes it away.
// MV_MAIN is a click on the page's main thing, its button_hero(), wherever the selection is; MV_SCROLL_* is the wheel's turn.
// MV_ERASE and MV_SPACE are a controller's, for the on-screen keyboard.
enum Move { MV_LEFT, MV_RIGHT, MV_UP, MV_DOWN, MV_NEXT, MV_PREV, MV_PAGE_UP, MV_PAGE_DOWN, MV_CHOOSE, MV_BACK, MV_MAIN, MV_SCROLL_UP, MV_SCROLL_DOWN,
            MV_ERASE, MV_SPACE };
void move(Move m);            // a key or a controller's button went down; acted on in the next frame
bool selection_shows();       // the keys or a controller were used last
// what happened since it was last asked that is worth a sound, with any device: the selection moved, a thing was chosen
// (a click too), or back was pressed. The strongest of them
enum Heard { HEARD_NOTHING, HEARD_MOVE, HEARD_BACK, HEARD_CHOSEN };
Heard heard();
void mouse_in_use();          // as if the mouse had moved: the selection shows no more (the snapshots)
bool selected(int id);        // and it shows
void select(int id);          // from the next frame on
void select_first(int id);    // say it each frame: where the selection goes when it is on nothing that is drawn
void selection_off(bool off); // what is drawn meanwhile cannot be selected (the title bar's buttons)
int adjusted(int id);         // say it each frame, for what left and right change: -1 or 1 when they were pressed on it
bool stray(Move& m);          // this frame's move, if it found nothing to select: what scrolls takes it
void selection_ring();        // call after popups()
// A view that scrolls, in one call: the wheel over it, a stray move, and the selection kept in sight. content: how tall
// all of it is. Returns the most it can scroll. Draw what is in it between push_clip(view) and pop_clip().
float scroll_area(Rc view, float content, float& scroll, float wheel_step = 60);

// widgets
bool button_filled(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true);
bool button_hero(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true); // larger: Play
bool button_tonal(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true);
bool button_tertiary(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true); // filled, on a tertiary container
bool button_outlined(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true);
bool button_text(int id, Rc r, const std::wstring& label, wchar_t glyph = 0, bool enabled = true);
bool icon_button(int id, Rc r, wchar_t glyph, u32 hover_bg = 0);
bool toggle(int id, Rc r, bool& v, bool enabled = true);                 // M3 switch, 52x32
bool segmented(int id, Rc r, const std::vector<std::wstring>& items, int& v, bool enabled = true);
bool dropdown(int id, Rc r, const std::vector<std::wstring>& items, int& v, bool enabled = true);
// one setting as a tile: its glyph, its name over its value; a press opens the menu. Without items it is a button (true:
// pressed) showing value; fixed: only to read
bool choice(int id, Rc r, wchar_t glyph, const std::wstring& name, const std::vector<std::wstring>& items, int& v, bool enabled = true, const std::wstring& shown = L"", const std::wstring& why = L"");   // shown: a shorter word for the one picked; why: a line under the menu, what its items depend on
bool choice_button(int id, Rc r, wchar_t glyph, const std::wstring& name, const std::wstring& value, bool enabled = true);
void choice_fixed(Rc r, wchar_t glyph, const std::wstring& name, const std::wstring& value);
bool slider(int id, Rc r, int& v, int lo, int hi, bool enabled = true);
float segmented_width(const std::vector<std::wstring>& items);

// Typing. One text_field() at a time is the one typed in: chosen with the mouse or the keys it takes what type_char() is
// given; chosen with a controller it opens the on-screen keyboard, a dialog of keys the selection stays in (A a key, B closes
// it, Menu is Done, X erases, Y is a space). Its text is UTF-8, ASCII if not `latin`.
struct Field {
    int most = 60;                      // letters
    const char* alphabet = nullptr;     // the only ones it takes; without, every one that ASCII prints
    bool upper = false;                 // small letters are typed as capitals
    bool latin = false;                 // the accented letters of Latin-1 too (shared/chat_text.h)
    bool always = false;                // it is typed in without being chosen, whenever no other is
    bool enabled = true;
    int cells = 0;                      // drawn as so many boxes with a letter in each (the room code)
    std::wstring hint;                  // shown while it is empty
    float left = 12, right = 12;        // the room beside its words
    u32 ink = 0, hint_ink = 0;          // 0: the surface's
    std::vector<std::wstring> phrases;  // on the on-screen keyboard, said at once (the chat)
};
enum { TYPED = 1, ENTERED = 2 };        // what text_field() returns: its text changed; Enter or Done on it
int text_field(int id, Rc r, std::string& value, const Field& how = {});
Rc typing_at();               // where the field typed in is
bool typing();                // a field is being typed in: the platform's text input follows this
void type_in(int id);         // this one from now on; 0: none
void type_char(wchar_t c);    // a typed character, for the field typed in; L'\b' erases
bool type_enter();            // Enter; false: no field takes it (the selection is on something else)
void pad_in_use(bool on);     // a controller was used last, not the keyboard (the mouse says so by itself)
Rc keyboard();                // call after the dialogs: draws the on-screen keyboard while it is open; its board, w 0 closed
bool keyboard_open();
bool keyboard_has(wchar_t c); // the field it is open for takes this character
void popups();                // call last: draws the open dropdown menu and handles its clicks
// a dialog is up (say so every frame, before drawing): no widget takes input but those drawn between
// modal_drawing(true) and modal_drawing(false)
void set_modal(bool open);
void modal_drawing(bool on);
bool popup_open();
bool dialog_open();           // set_modal's
void close_popup();

// test harness: draw frames into a PNG instead of the window (frame() runs begin/draw/end itself)
bool snapshot(const std::wstring& png, void (*frame)(), int frames = 1);
// of what the last frame offered to the selection, how many the arrows never reach (which: where they are; of: out of how many).
// With TB_LAUNCHER_REACH=1 every snapshot() asks, and says on stderr which screen has some: reach_failed() is true from then on
int unreachable(std::vector<Rc>* which = nullptr, int* of = nullptr);
bool reach_failed();
Rc last_rect(int id);         // where a widget was drawn in the previous frame
} // namespace ui
