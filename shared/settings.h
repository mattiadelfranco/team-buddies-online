// settings.h - teambuddies.ini, shared by the game and the launcher (no other runtime dependencies).
#pragma once
#include "keys.h"
#include <cstdint>
#include <string>

enum DisplayMode { DISPLAY_WINDOW = 0, DISPLAY_BORDERLESS, DISPLAY_FULLSCREEN };
enum AspectMode { ASPECT_4_3 = 0, ASPECT_16_9, ASPECT_STRETCH, ASPECT_WIDE, ASPECT_PIXELS, ASPECT_COUNT };
const int FRAME_RATE_MONITOR = -1;
const int SCALE_SCREEN = 0; // resolution_scale = screen
// anti-aliasing (hardware renderer; SSAA the story's alone): FXAA filters the picture; MSAA smooths polygon edges; SSAA also shades
// every sample, so textures are smoothed too
enum TouchControls { TOUCH_AUTO = 0, TOUCH_ALWAYS = 1, TOUCH_NEVER = 2, TOUCH_COUNT }; // TOUCH_AUTO: while no controller is connected
enum AntiAlias { AA_OFF = 0, AA_FXAA, AA_MSAA2, AA_MSAA4, AA_SSAA2, AA_SSAA4, AA_COUNT };
extern const char* const k_aa_names[AA_COUNT]; // ini values
inline int aa_samples(int m) {
    return m == AA_MSAA2 || m == AA_SSAA2 ? 2 : m == AA_MSAA4 || m == AA_SSAA4 ? 4 : 1;
}
inline bool aa_per_sample(int m) { return m == AA_SSAA2 || m == AA_SSAA4; }
// texture filtering (hardware renderer): the original's nearest texels, bilinear blending, xBR, which redraws
// the pixel art's edges smooth at any size (letters, sprites, textures), or AI: xBR, and 2D art (sprites, the
// menus' pictures) redrawn at 4x by a small neural network on the CPU. The last two are the story's alone
enum TexFilter { TEX_NEAREST = 0, TEX_BILINEAR, TEX_XBR, TEX_AI, TEX_COUNT };
extern const char* const k_tex_filter_names[TEX_COUNT]; // ini values

// From how far a battle is seen, in percent of the game's own distance; the wheel and the menus go by steps. How far the farthest is
// is part of the rules (game/battle/camera/view_distance.h): another number needs another PROTO
const int VIEW_NEAREST = 100, VIEW_FARTHEST = 175, VIEW_STEP = 25;
int view_distance_kept(int percent);        // the nearest of the distances there are

// problem_reports: reports of crashes and slow battles go to the project's server only once the player has said yes
enum ReportsChoice { REPORTS_ASK = 0, REPORTS_YES, REPORTS_NO };

// the keys and the controller button of each PlayStation button and fast-forward (key_* / pad_* in the ini)
struct Bindings {
    int key[BA_COUNT][BIND_KEYS]; // key_info() index, -1 = none
    int pad[BA_COUNT];            // PadInput, -1 = none
    Bindings() { bind_defaults(key, pad); }
};

// How battles are played, as the battle's menu sets it. Online the host's are everybody's, and go to them as they are here:
// bytes alone, the same in every build
struct BattleOptions {
    static constexpr int PLAYERS = 6;
    struct Player {
        uint8_t vibration = 1;      // the pads shake; with Settings::vibration, which is this PC's
        uint8_t autoswitch = 1;     // in a vehicle the camera follows from behind
    } player[PLAYERS];
    uint8_t music = 50, effects = 100, speech = 100;   // percent
};
// the same with what is out of range brought back into it: they come from a file or from another PC
BattleOptions battle_options_kept(BattleOptions options);

enum LauncherSize { LAUNCHER_SIZE_AUTO = 0, LAUNCHER_SIZE_NORMAL, LAUNCHER_SIZE_LARGE, LAUNCHER_SIZE_LARGER }; // launcher/ui/window_size.h
enum TouchControls { TOUCH_AUTO, TOUCH_ALWAYS, TOUCH_NEVER }; // automatic: gone while a real controller is connected
enum MapsOrder { MAPS_BY_CREATION, MAPS_BY_CHANGE, MAPS_BY_PLAY, MAPS_BY_NAME }; // the latest first; the last by name

struct Settings {
    std::string disc;          // path to the .cue (or .bin)
    bool disc_asked = false;   // the launcher has asked whether to play with the disc or without
    // Story Mode's game (branch stable-0.19) reads the same file. How it draws, which only the launcher sets here
    int story_renderer = 1;    // renderer: 0 = software, 1 = hardware
    double story_cpi = 1.0;    // cpu_cycles_per_instruction: lower = faster CPU, 2.0 = the original
    bool story_hd = false;     // hd_graphics: the new look (BETA), with the hardware renderer only
    int scale = SCALE_SCREEN;  // internal resolution multiplier for the hardware renderer (1-8), or SCALE_SCREEN:
                               // the smallest that fills the picture on screen (sharp HUD at any window size)
    int window_w = 1600, window_h = 900; // 16:9; a window larger than the screen opens smaller, same shape
    int display = DISPLAY_WINDOW;
    int fullscreen_w = 0, fullscreen_h = 0; // display = fullscreen: the screen's mode; 0 = the desktop's own
    bool vsync = true;
    bool show_fps = false;     // FPS counter in the window's top-left corner (Shift+F10)
    bool timing_log = false;   // a line a second in timing.txt: where the time goes (timing_log.cpp)
    bool online_chat = true;   // online: what the players write shows in a battle too, and can be written there (chat_box.cpp)
    bool show_ping = true;     // online: the other players' ping in the window's top-right corner
    int frame_rate = 0;        // 0 = the game's own (30 in gameplay); 60..500 = in-between frames drawn up to that rate;
                               // FRAME_RATE_MONITOR = the monitor's refresh rate (hardware renderer)
    bool frame_low_latency = false; // with in-between frames: one vblank less behind (interp.cpp pick); ini only
    int anti_aliasing = AA_OFF;
    bool aa_chosen = false;    // the player picked an anti-aliasing, or the launcher turned it on for the HD look: it does not do so again
    bool widescreen = true;    // GTE widescreen hack (16:9 out of the box; the HUD stays in the corners: widescreen_2d)
    bool widescreen_2d = true; // with it: frames without 3D at 4:3, the HUD at its proper width (the story's game)
    int hud_scale = 75;        // the HUD's size in percent (50-100), each piece shrunk towards its corner (hud_hd.cpp)
    int view_distance = 125;   // from how far a battle is seen (VIEW_NEAREST..VIEW_FARTHEST), and on the maps larger than the game's
    int view_distance_large = 150;
    bool pgxp = true;          // steadier 3D: sub-pixel vertices, perspective-correct textures (the story's game)
    int aspect = ASPECT_16_9;  // 16:9 stretches; wide fills the window's shape; pixels = whole-number scaling
    bool bilinear = false;     // smooth output when upscaling the final image
    int texture_filter = TEX_NEAREST; // the story's game: a TexFilter
    bool fmv_sharp = true;     // fmv_filter = sharp: movies deblocked and scaled with sharp edges (the story's game)
    int xbr_cache_mb = 64;     // video memory for textures xBR redrew, kept instead of redrawn every frame; 0 = off
    int ai_disk_cache_mb = -1;        // disk for pictures texture_filtering = ai redrew (aicache/): MB,
                                      // -1 = no limit, 0 = off
    bool ai_disk_cache_clear = false; // true: aicache/ emptied once at start (then saved as false)
    bool true_color = true;    // skip 15-bit dithering in the hardware renderer
    int volume = 100;          // percent, up to 200: above 100 is louder than the original (peaks softened)
    int music_volume = 100;    // online, percent, 0-100: the music under volume (battle menu)
    int effects_volume = 100;  // online, percent, 0-100: the sound effects under volume
    bool smooth_sound = true;  // cubic instead of linear sample interpolation, for the speakers only (battle_voices.cpp)
    bool multitap = false;     // emulate a multitap in port 1 (4 players)
    bool vibration = true;     // controller rumble
    BattleOptions battle;
    bool battle_chosen = false; // `battle` is this player's: false until the game has looked for the story's save, whose options
                               // it takes over once (game/app/story_options.h); not in the ini until then
    bool analog_stick = true;  // the pad is a DualShock in analog mode: the left stick steers in any direction
    int touch_controls = TOUCH_AUTO; // a phone: when the controller drawn on the screen is there
    bool mouse_aim = false;    // battle: player 1's buddy looks where the mouse points (battle_mouse.cpp); once it is moved
    bool aim_assist = true;    // the buddy finds a target by himself, as in the original; false: he fires where he looks
    bool move_to_aim = false;  // with mouse_aim: up walks to the pointer, left and right sidestep; false: the screen's ways
    bool skip_intro = true;    // the story opens at the main menu, its logos and intro movies unseen (battles always do)
    int language = 0;          // the European disc's language: 0 English, 1 Italian, 2 Spanish
    bool fast_loading = true;  // while the game reads the disc it runs unpaced (the loading screens go by quickly)
    bool check_updates = true; // the launcher looks for a newer release on GitHub when it opens
    int launcher_width = 0, launcher_height = 0; // the launcher's window as it was left, 0: its own size
    bool launcher_maximized = false;
    int launcher_size = LAUNCHER_SIZE_AUTO; // how large the launcher is drawn: automatic grows when it fills a large screen (a TV)
    bool launcher_fullscreen = false;       // the launcher over the whole screen (F11)
    int maps_order = MAPS_BY_CREATION; // how the launcher lists the player's maps
    bool launcher_music = true; // the launcher plays its song (its title bar's button)
    int launcher_sounds = 60;   // percent, 0-100: the sounds of moving through the launcher, 0 none (Settings > Game)
    int launcher_music_volume = 50; // percent, 0-100: how loud, whatever the game's volume (its title bar's slider)
    std::string weapon_set;    // the weapon sets that are on (.tbweapons files, separated by ;: weapon_set.h); empty: the game's own
    std::string buddy_pack;    // a Buddy pack's file (.tbbuddy, buddy_pack.h): animations for the HD look; empty: the port's own Buddies
    int problem_reports = REPORTS_ASK; // whether the launcher sends what went wrong in the game (ReportsChoice)
    std::string update_skip;   // a release's tag the launcher's update pop-up was told to skip ("v0.3.0")
    bool discord = true;       // Discord Rich Presence: what you're playing shows on your Discord profile
    int log_level = 1;
    int button_icons = 0;      // 0 = follow the input device, 1 = PlayStation, 2 = Xbox, 3 = keyboard
    int touch_controls = TOUCH_AUTO; // the controller drawn on a phone's screen (TouchControls)
    std::string online_address;  // last host joined (F9 dialog)
    int online_port = 7845;
    // the name the other players of an online session see (the HUD's player list); empty = "Player N". Up to
    // NICKNAME_MAX printable ASCII characters (settings_nickname cleans it)
    std::string nickname;
    bool guest = false;        // the player chose to play online without an account, as [GUEST]nickname (the launcher asks once)
    // the rules of a room this machine hosts (netplay.cpp MatchRules, picked in the launcher's waiting room): the radar
    // (0 = none, 1 = the map and every team's base without the other players' units, 2 = everything) and whether the
    // player list shows the other players' health and buddies
    int online_radar = 1;
    bool online_stats = false;
    // a room this machine hosts through the match server: the server decides every frame's inputs (the input referee).
    // On by default, and needed for battles that do not wait for the others' pads (online_battle.h)
    bool online_referee = true;
    // and whether its players can give orders with the pointer (MatchRules.orders; the game's order_pointer.cpp)
    bool online_orders = true;
    // matchmaking server for Quick Match and room codes (host[:port], port 7847 by default; empty = none):
    // the project's public tbmatch (server/)
    std::string match_server = "server.tbonline.it";
    Bindings bind;
};
extern Settings g_settings;
// Battles are always drawn in the HD look: shapes in plain colours, not textures, where the options made for the original's
// pixels do nothing or harm. These give what counts there; the settings keep the player's choice for the story.
// SSAA smooths textures too: over plain colours it is MSAA at a higher price
inline int settings_aa(const Settings& s) {
    return s.anti_aliasing == AA_SSAA2 ? (int)AA_MSAA2 : s.anti_aliasing == AA_SSAA4 ? (int)AA_MSAA4 : s.anti_aliasing;
}
// whole-number zoom keeps the original's pixels all one size
inline int settings_aspect(const Settings& s) { return s.aspect == ASPECT_PIXELS ? (int)ASPECT_16_9 : s.aspect; }
const int NICKNAME_MAX = 15;
// a nickname as the settings and the online session keep it: printable ASCII (space to ~), spaces at either end
// and doubled inside dropped, at most NICKNAME_MAX characters
std::string settings_nickname(const std::string& in);
// The vsync in effect. macOS shows every window at the monitor's rate and MoltenVK has no mailbox: without vsync
// a present only runs out of drawables and stalls for a refresh or two (stutter), so there it is always on.
inline bool settings_vsync(const Settings& s) {
#ifdef __APPLE__
    (void)s;
    return true;
#else
    return s.vsync;
#endif
}
// unknown keys are ignored, missing keys keep their defaults, out-of-range values are clamped
void settings_load(const std::string& path);
bool settings_save(const std::string& path); // atomic: temp file + rename; settings it does not know stay in the file
// size of the picture inside a ww x wh window for the aspect settings; native_h = the game's own line count;
// online: "wide" stays 16:9 (the 3D view is fixed there)
void fit_picture(const Settings& s, int ww, int wh, int native_h, bool online, double& vw, double& vh);
// resolution_scale = screen: the smallest multiple of the original 320 x 240 that covers the picture in a ww x wh
// window (1920 x 1080 at 4:3: 1440 x 1080 -> 5x), 8x at most
int screen_scale(const Settings& s, int ww, int wh, bool online);
