// player_buttons.cpp - the console's buttons as a player has them in hand, for what is drawn with a button on it (hd_button)
#include "hud_hd.h"
#include "game/platform/platform_common.h"
#include "shared/keys.h"
#include "shared/settings.h"

namespace {

// Which device a player has in hand: the last one used, or the one chosen in the settings; when several play here, their own
int device_of(int player) {
    const bool follows_what_is_used = g_settings.button_icons == 0;
    if (!follows_what_is_used || g_quick.players <= 1 || netplay_active() || (player == 0 && g_pad_first == 0)) return g_input_device;
    const int own = gamepad_family_of(player, g_pad_first);
    return own >= 0 ? own : player == 0 ? (int)DEV_KEYBOARD : g_input_device;
}

}  // namespace

bool hd_button_of(int player, u16 pad_button, HdButton& button) {
    int action = 0;
    while (action < BA_FAST && bind_bit(action) != pad_button) action++;
    if (action == BA_FAST) return false;
    const int device = device_of(player);
    if (device == DEV_KEYBOARD) {
        const int* keys = g_settings.bind.key[action];
        const int key = keys[0] >= 0 ? keys[0] : keys[1];
        if (key < 0) return false;
        button.mouse = key_mouse(key);
        button.kind = button.mouse ? HdButton::MOUSE : HdButton::KEY;
        if (!button.mouse) button.cap = key_info(key).cap;
        return true;
    }
    constexpr int FACE_BUTTONS = 4;                // south, east, west, north: as HdButton has them
    const int input = g_settings.bind.pad[action];
    if (input < 0 || input >= PI_COUNT) return false;
    button.kind = device == DEV_XBOX ? HdButton::XBOX : HdButton::PLAYSTATION;
    button.id = input;
    if (input < FACE_BUTTONS) return true;
    // the others have no picture: a key with the name the pad has for it (PlayStation's, Xbox's), in PadInput's order
    static const char* const NAMES[PI_COUNT - FACE_BUTTONS][2] = {
        {"SELECT", "VIEW"}, {"PS", "GUIDE"}, {"START", "MENU"}, {"L3", "LS"}, {"R3", "RS"}, {"L1", "LB"}, {"R1", "RB"},
        {"UP", "UP"}, {"DOWN", "DOWN"}, {"LEFT", "LEFT"}, {"RIGHT", "RIGHT"}, {"L2", "LT"}, {"R2", "RT"}};
    button.cap = NAMES[input - FACE_BUTTONS][device == DEV_XBOX];
    button.kind = HdButton::KEY;
    return true;
}
