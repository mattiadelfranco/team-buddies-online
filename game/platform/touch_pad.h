// touch_pad.h - a controller on the screen of a phone or a tablet: a stick for the left thumb and buttons for the right one.
// touch_pad.cpp has the fingers and what they press, game/hud/touch_pad_drawing.cpp how it looks. It is player 1's pad, like the keyboard,
// and is there as Settings::touch_controls says: at first, while no real controller is connected.
#pragma once
#include "game/console/psx.h"
#include "platform_common.h"
#include <SDL3/SDL_platform_defines.h>

namespace touch_pad {

#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS)
const bool A_PHONE = true;  // elsewhere a touch screen is a mouse, as SDL makes it
#else
const bool A_PHONE = false;
#endif

enum class Finger { DOWN, MOVED, UP };
void finger(long long id, Finger what, int x, int y);   // from the platform's events, in window pixels
void back();                                            // the phone's own Back: as Start, which opens the battle's menu and closes it
void input(PadState& pad);                              // every frame: what the fingers do goes on this pad
bool has_screen();                                      // there are fingers here, so a controller for them too
bool is_on();                                           // it is there now
bool pointer(int& x, int& y);                           // a finger is on something of the HUD or of a menu, as a mouse held down there

// Places are parts of the window's height: x from an edge (where the screen's own corners end) or from the middle, y from the top
enum class From { LEFT, MIDDLE, RIGHT };
struct Place { From from; float x, y, radius; };
struct Button { u16 bit; Place place; const char* word; };
const int BUTTONS = 10;
extern const Button BUTTON[BUTTONS];
extern const Place STICK;                               // where it rests: a thumb that lands elsewhere at the left brings it there
const float STICK_REACH = 0.11f;                        // from its middle to all the way
struct Point { float x, y; };
Point middle_of(const Place& place, int window_w, int window_h);

struct View {                                           // what is drawn
    bool shown = false, steering = false;
    u16 held = 0;
    Point stick{0, 0}, knob{0, 0};                      // window pixels, while a thumb steers
};
View view();
const int OVERLAYS = BUTTONS + 2;                       // the buttons, the stick and its knob
void overlays(int window_w, int window_h, const FpsOverlay** out); // OVERLAYS places, some of them nullptr

} // namespace touch_pad
