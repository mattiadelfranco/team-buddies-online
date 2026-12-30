// pad_presses.cpp - see pad_presses.h
#include "pad_presses.h"
#include <SDL3/SDL.h>

namespace {
std::vector<SDL_Gamepad*> s_pads;
std::vector<SDL_JoystickID> s_ids; // the controllers there were at the last look
bool s_looked;
unsigned s_held = ~0u;       // PadPress bits held then
Uint64 s_since[PAD_PRESSES]; // when each went down, or last repeated
bool s_repeating[PAD_PRESSES];
PadLook s_look = PAD_LOOK_XBOX;

const Uint64 kFirstRepeat = 380, kRepeat = 110; // ms
const int kStick = 18000;                       // of 32767: how far a stick is a direction

bool repeats(int press) { return press <= PAD_DOWN || press == PAD_SCROLL_UP || press == PAD_SCROLL_DOWN || press == PAD_ERASE; }

void forget() {
    for (SDL_Gamepad* g : s_pads) SDL_CloseGamepad(g);
    s_pads.clear();
    s_ids.clear();
    s_looked = false;
    s_held = ~0u;
}

unsigned held_on(SDL_Gamepad* g) {
    const auto button = [g](SDL_GamepadButton b) { return SDL_GetGamepadButton(g, b); };
    const int x = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
    const int scroll = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHTY);
    const bool across = (x < 0 ? -x : x) > (y < 0 ? -y : y); // one direction at a time from the stick
    unsigned held = 0;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || (across && x < -kStick)) held |= 1u << PAD_LEFT;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || (across && x > kStick)) held |= 1u << PAD_RIGHT;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_UP) || (!across && y < -kStick)) held |= 1u << PAD_UP;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || (!across && y > kStick)) held |= 1u << PAD_DOWN;
    if (button(SDL_GAMEPAD_BUTTON_SOUTH)) held |= 1u << PAD_CHOOSE;
    if (button(SDL_GAMEPAD_BUTTON_EAST)) held |= 1u << PAD_BACK;
    if (button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) held |= 1u << PAD_SECTION_BEFORE;
    if (button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) held |= 1u << PAD_SECTION_AFTER;
    if (button(SDL_GAMEPAD_BUTTON_START)) held |= 1u << PAD_MAIN;
    if (button(SDL_GAMEPAD_BUTTON_WEST)) held |= 1u << PAD_ERASE;
    if (button(SDL_GAMEPAD_BUTTON_NORTH)) held |= 1u << PAD_SPACE;
    if (scroll < -kStick) held |= 1u << PAD_SCROLL_UP;
    if (scroll > kStick) held |= 1u << PAD_SCROLL_DOWN;
    return held;
}

PadLook look_of(SDL_Gamepad* g) {
    switch (SDL_GetGamepadType(g)) {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
    case SDL_GAMEPAD_TYPE_PS5: return PAD_LOOK_PLAYSTATION;
    default: return PAD_LOOK_XBOX;
    }
}
} // namespace

bool pads_here() { return SDL_WasInit(SDL_INIT_GAMEPAD) != 0; }

void pads_have(bool here) {
    if (here == pads_here()) return;
    if (here) {
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    } else {
        forget(); // before SDL closes them itself: what is kept here would be of no controller
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    }
}

void pad_presses(std::vector<PadPress>& out) {
    if (!pads_here()) return; // the game has them
    SDL_UpdateGamepads();
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids) return;
    const std::vector<SDL_JoystickID> now_ids(ids, ids + count);
    if (!s_looked || now_ids != s_ids) { // the first look, or one came or went: open them (again)
        forget();
        for (int i = 0; i < count; i++)
            if (SDL_Gamepad* g = SDL_OpenGamepad(ids[i])) s_pads.push_back(g);
        s_ids = now_ids;
        s_looked = true;
    }
    SDL_free(ids);
    unsigned held = 0;
    for (SDL_Gamepad* g : s_pads) {
        const unsigned on = held_on(g);
        if (on & ~s_held) s_look = look_of(g);
        held |= on;
    }
    const Uint64 now = SDL_GetTicks();
    for (int p = 0; p < PAD_PRESSES; p++) {
        const unsigned bit = 1u << p;
        if (!(held & bit)) continue;
        if (!(s_held & bit)) {
            out.push_back((PadPress)p);
            s_since[p] = now;
            s_repeating[p] = false;
        } else if (repeats(p) && s_held != ~0u && now - s_since[p] >= (s_repeating[p] ? kRepeat : kFirstRepeat)) {
            out.push_back((PadPress)p);
            s_since[p] = now;
            s_repeating[p] = true;
        }
    }
    s_held = held;
}

PadLook pad_look() { return s_look; }
