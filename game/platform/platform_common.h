// platform_common.h - what the two platform layers (Win32: platform.cpp, SDL3: platform_sdl.cpp) share.
// The shared part is platform_common.cpp: logging, screenshots, the picture's aspect, frame pacing, input
// (keyboard map, controllers, scripted test input) and the hotkeys.
#pragma once
#include "game/console/psx.h"
#include "shared/game_exit.h"

namespace maths { struct Vector; }

// ---------------------------------------------------------------- provided by each platform layer
long long plat_ticks();               // monotonic clock
long long plat_tick_hz();
void plat_sleep_ms(int ms);           // about ms (with a 1 ms timer resolution)
void plat_sleep_us(long long us);     // about us, as precise as the OS's timer allows (Windows: a high-resolution timer)
int plat_sleep_slack_us();            // how late plat_sleep_us may wake: the frame waits spin only for that last part
void plat_yield();                    // a spin-wait hint
void plat_debug_out(const char* s);   // to an attached debugger, if any
void plat_error_box(const char* s);   // a message box (never in hidden test runs)
[[noreturn]] void plat_exit(int code);
bool plat_focused();                  // the game window has the keyboard
bool plat_key(int k);                 // key k (key_info(), keys.h) held right now; a mouse button only over the picture
bool plat_mouse(int& x, int& y, bool& left); // the pointer over the focused window, in its pixels (the overlays'), and
                                      // the primary button; false when it is elsewhere
u16 bind_bit(int a);                  // the pad button of BindAction a (0 for fast-forward)
bool bind_key_held(int a);            // one of BindAction a's keys is held
bool bind_mouse_held(int a);          // the same, of its mouse buttons alone (not the wheel)
extern bool g_pad_fast;               // a controller holds the fast-forward button (gamepad_poll)

// ---------------------------------------------------------------- shared (platform_common.cpp)
[[noreturn]] void graphics_end(GameExit code, const char* fmt, ...); // the game can't be drawn: why goes to the log, the launcher tells the player (on a phone, a box)
bool hidden_run();                    // TB_HIDDEN: no window, sound or message boxes (test harness)
bool undrawn_run();                   // TB_RENDERER=software: nothing is drawn (tests on a machine without a graphics card)
// What is typed while the online chat is being written (game/hud/chat_box.cpp), as the window gets it. key: key_info(), keys.h, -1
// one that is not there; true: it was the chat's. letter: what the keyboard's layout made of the keys, accents included
bool chat_key_down(int key, bool is_repeat);
void chat_letter(char32_t letter);
void plat_text_input(bool is_on);     // the window is told letters, not only keys
void hotkey(int f, bool shift = false); // F1..F12 pressed (f = 1..12), with Shift held or not
// the wheel turned: > 0 up (away from the player), < 0 down; with Ctrl (on a Mac also Cmd) it sets from how far the battle is seen
void platform_mouse_wheel(int notches, bool with_ctrl);
void poll_input();                    // keyboard, controllers and scripted input -> g_pads, at every pump
void platform_request_quit();
bool platform_quit_requested();
void platform_quit_if_requested();    // after a pump: saves and exits once the window was closed (or TB_FRAMES)
bool platform_fast();                 // fast-forward (Tab) or a turbo test run: no pacing
bool platform_audio_take(int queued, int most); // may a block of sound be queued to the device
// the sound output (audio_output.cpp): blocks of AUDIO_CHUNK frames, the device's queue held near AUDIO_TARGET
const int AUDIO_CHUNK = 256, AUDIO_TARGET = 7 * AUDIO_CHUNK, AUDIO_MOST = 3 * AUDIO_TARGET; // 6, 41, 122 ms
struct AudioStep { bool take; int silence; double ratio; }; // queue the block? silence first (frames); speed
AudioStep platform_audio_step(int queued); // once per block; queued = frames waiting at the device
void audio_output_open();                 // a hidden run has none
bool shot_due();                      // a screenshot of the frame being presented is wanted (F12, TB_SHOT_*)
void shot_save(const u8* rgba, int w, int h, int pitch); // RGBA rows, to screenshots/ (or TB_SHOT_DIR)
void picture_size(int ww, int wh, int native_h, double& vw, double& vh); // size inside the window (aspect)
// How much of each side of the window a phone's rounded corners and its camera cover, in pixels (none on a PC): the picture goes under
// them, what is read or pressed does not. The platform tells it, from any thread; TB_EDGES="left,top,right,bottom" in its place (test harness)
struct ScreenEdges { int left = 0, top = 0, right = 0, bottom = 0; };
void screen_edges_are(const ScreenEdges& edges);
ScreenEdges screen_edges();
void update_widescreen_factor(int ww, int wh);
void update_screen_scale(int ww, int wh);     // resolution_scale = screen: every frame, with the window's size
void write_png(const std::string& path, const u8* rgba, int w, int h, int pitch);
extern int g_sync_interval;           // refreshes per present with vsync, chosen by the pacing
extern int g_sync_interval_max;       // what the swapchain can do (SDL GPU 1)
extern long long g_present_wait;      // ticks the last present call took (it waits while the frame before is queued)
extern long long g_present_block;     // all the time the last present waited for the screen (0: the platform does not say)
extern long long g_present_waited;    // the same, summed (platform_idle_us reads and clears it)
// the FPS counter (fps_counter.cpp, show_fps): the presenters count every frame they show and draw its chip
struct FpsOverlay { const u32* rgba = nullptr; int x = 0, y = 0, w = 0, h = 0; unsigned version = 0; }; // premultiplied RGBA, 1:1
void fps_frame_presented();
const FpsOverlay* fps_overlay(int window_w, int window_h); // nullptr while the counter is off
const FpsOverlay* ping_overlay(int window_w, int window_h); // the ping chip (show_ping): nullptr outside a session
const int HUD_OVERLAYS = 91; // 1 of hud_modern.cpp, 26 of hud_views.cpp, 64 of hd_words.cpp
int hud_modern_overlays(int ww, int wh, const FpsOverlay** out); // HUD_OVERLAYS places, some of them nullptr
int nametag_overlays(int ww, int wh, const FpsOverlay** out); // online: the nicknames over the buddies, up to 6
const FpsOverlay* hud_modern_menu_button(int ww, int wh, bool hot); // the battle's MENU button, above health and ammo
bool hud_modern_panel(); // the list of who plays is shown, online with the pings: the ping chip is not
const char* present_backend();               // what draws the window, for the FPS counter: "DX12", "VULKAN"
int graphics_memory_mb();                    // the graphics card's own memory, MB; 0: cannot say
int present_vram_mb();                       // video memory this process uses, MB; -1: cannot say

// --- notice.cpp: short messages over the picture (a chip at the top of the window, a few seconds) ---
// The text before the first '\n' is the message, the rest its explanation. Any thread.
void notice_show(const char* text, int seconds = 6);
// one chip that changes in place (a wait's countdown), text as in notice_show: shown while it is set again (it goes
// by itself 2 s after the last time); nullptr or "" takes it away (it fades out)
void notice_status(const char* text);
// words of the port's own over the picture in the launcher's language, as Latin-1 (notice_words.inc); English when it has none
std::string in_players_language(const std::string& english);
const FpsOverlay* notice_overlay(int window_w, int window_h); // nullptr while there is none

// --- online_pause.cpp: the battle's pause menu (START or the menu button over the picture, keys, pad or mouse) ---
// Online and in the launcher's battle against the computer it is this player's alone and the battle goes on; in the
// other battles the game waits while it is open.
void online_pause_input();                                       // every frame, before netplay_sync: the local pad
void online_pause_pads();                                        // every frame, after it: the menu opens when a player's pad is missing
const FpsOverlay* online_pause_overlay(int window_w, int window_h); // the menu, or the menu button; nullptr: neither
bool online_pause_open();                                        // the menu is open
bool player_is_busy();                                           // with the menu or the chat: the battle gets none of the keys

// --- game/hud/chat_box.cpp: the online conversation in a battle ---
void chat_box_input();                                           // every frame, before online_pause_input: the local pad
bool chat_box_is_open();                                         // this player is writing
void chat_box_open(bool by_pad);                                 // from the battle's menu; by_pad: the first phrase is chosen
const FpsOverlay* chat_overlay(int window_w, int window_h);      // nullptr while there is nothing to show
bool battle_over();                                              // the battle has ended, its last screen is up
bool hud_mouse(int& x, int& y, bool& left);                      // plat_mouse, a finger on a touch screen, or the test harness's TB_MOUSE
bool menu_button_under(int x, int y);                            // the MENU button is under window pixel x, y

// What the pads of all players carry besides the game's own buttons, online the same on every machine: where each mouse
// aims, a click on a Buddy's pod, an order in the build boxes. It is done for that player and taken off the pad, before the
// game sees the pad. Every frame, after netplay_sync; in an online battle that guesses the others' pads (online_battle.h)
// for every step instead, also when it is played again. frames: how many have passed since the last time.
void player_commands_apply(AllPads& pads, int frames);

// --- battle_mouse.cpp: what the mouse does in a battle besides the pad buttons it is bound to ---
void battle_mouse_input();                                       // every frame, before netplay_sync: the local pad
void battle_mouse_apply(AllPads& pads);                          // the players' aims (player_commands_apply)
u16 mouse_aim_at(int angle);                                     // the word that says so in the pad's right stick (online_bot.cpp)
bool platform_pad_used();                                        // a controller was used last, not the keyboard
// the pointer and the world, in the view of this machine's player as it was last drawn; false: there is no such thing
bool mouse_in_view(int mx, int my);                              // window pixel mx, my is on that view's picture
bool mouse_ground_at(int mx, int my, maths::Vector& place);      // the place of the ground under it
bool mouse_window_at(const maths::Vector& place, int& wx, int& wy); // the window pixel that shows a place of the world
bool mouse_view_middle(int& wx, int& wy, double& dot_wide);      // the window pixel in the picture's middle, where binoculars look, and
                                                                 // how many window pixels a dot of the battle's picture is wide
bool hud_window(int& w, int& h);                                 // the window's size at the last draw

// --- buddy_pick.cpp: a click on a buddy's pod, at the top right of the battle's HUD, steers him ---
struct BuddyPods { // the pods as last drawn, in window pixels; place: the buddy's in his team's list, -1 nobody to click
    static const int MOST = 16;
    int n = 0, x[MOST], y[MOST], w[MOST], h[MOST], place[MOST];
};
void buddy_pick_input();                                         // every frame, before netplay_sync: the local pad
void buddy_pick_apply(AllPads& pads, int frames);                // the players' picks (player_commands_apply)
void buddy_pick_pods(const BuddyPods& pods);                     // from hud_views.cpp
bool buddy_pick_under(int x, int y);                             // a pod is under window pixel x, y
int buddy_pick_hot();                                            // the place of the one under the pointer, -1 none
void buddy_pick_ask(int place);                                  // as a click on that one's pod (order_pointer.cpp)

// --- order_pointer.cpp: orders with the mouse: the orders button is about what the pointer is on ---
void order_pointer_input();                                      // every frame, before the pause's: the local pad
void order_pointer_send();                                       // after the picks: an order goes out as this machine's pad input
bool order_pointer_takes_mouse();                                // an order is being given: the mouse's buttons are its own
bool order_pointer_took_click();                                 // this frame's click was an order's: it picks no pod
bool order_pointer_under(int x, int y);                          // its panel or its open menu is under window pixel x, y
bool order_pointer_on_menu();                                    // the pointer is on one of them: the Buddy does not turn to it
struct OrderPods { bool numbered = false; u32 gold = 0; };       // the pods wear numbers; whose are on gold, a bit for each place
OrderPods order_pointer_pods();                                  // for hud_views.cpp
bool order_pointer_marks(u32 viewer, u32 buddy);                 // in that unit's view the Buddy whose pod is on gold is pointed out (HdBuddy::pointed)
bool hud_view_orders_place(int& right, int& top);                // hud_views.cpp: the panel's top right corner, under the pods
const int ORDER_OVERLAYS = 17;                                   // the panel, corners, 12 numbers over the Buddies, the word, two menus
int order_pointer_overlays(int ww, int wh, const FpsOverlay** out); // ORDER_OVERLAYS places, some of them nullptr

// --- build_hud.cpp: the build boxes at the top right of the battle's HUD (the L2 build instructions, by mouse) ---
void build_hud_input();                                          // every frame, after online_pause_input: the local pad
void build_hud_apply(AllPads& pads);                             // the players' orders (player_commands_apply)
const FpsOverlay* build_hud_overlay(int window_w, int window_h); // nullptr: not shown
u32 view_link_of_player(int p);                                  // its view's entry in the game's links (view, camera, player)
u32 unit_of_player(int p);                                       // the unit player p steers (its address), 0 if none
bool build_hud_under(int x, int y);                              // a build box (or the open row) is under x, y
// what hud_modern_build_box draws: the item's row (-1 not known; 0 NONE, then the chain's items), free build on, the
// row of pictures open, the part under the pointer (-1 none, 0 the item box, 1 the globe box, 2 + i the row's item i)
struct BuildBoxView {
    int row = -1, hot = -1, team = 0; // team: its colour
    bool auto_on = false, list = false;
    bool operator==(const BuildBoxView& o) const { return row == o.row && hot == o.hot && team == o.team && auto_on == o.auto_on && list == o.list; }
};
const int BUILD_ROWS = 7;
// the picture that the battle has for a toy
int build_hud_rising(int sprite, int x, int z, int& team); // the toy of the item that goes up from the pad near (x, z), and its team
int build_hud_item_toy(int item);                         // of the item a team builds (1 to 11); -1 none
struct BuildIcons { int row[BUILD_ROWS] = {-1, -1, -1, -1, -1, -1, -1}; unsigned version = 0; }; // the toys of the rows' items, -1 none
struct BuildBoxRects { int x[2 + BUILD_ROWS], y[2 + BUILD_ROWS], w[2 + BUILD_ROWS], h[2 + BUILD_ROWS]; int n = 0; }; // window pixels
// hud_modern.cpp: the boxes ending at anchor[0] (x), centred on anchor[1]..anchor[2] (y), fractions of the picture
const FpsOverlay* hud_modern_build_box(int ww, int wh, const BuildBoxView& v, const BuildIcons& icons, const float anchor[3],
                                       BuildBoxRects& r);
int platform_input_frame();           // frames counted by the scripted test input (TB_INPUT)
