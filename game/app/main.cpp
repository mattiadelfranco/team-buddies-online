// main.cpp - Team Buddies native port entry point.
#include "shared/files.h"
#ifndef _WIN32
#include <signal.h>
#include <sys/resource.h>
#include "shared/platform_compat.h"
#include <SDL3/SDL_main.h> // on a phone SDL starts the program and calls main; elsewhere this changes nothing
#endif
#ifdef __ANDROID__
#include <SDL3/SDL_system.h>
#endif
#include "launcher_files.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/platform/platform_common.h"
#include "game/console/psx.h"
#include "game/data/animations.h"
#include "game/data/battle_maps.h"
#include "game/data/disc_files.h"
#include "game/data/disc_voices.h"
#include "game/battle/match/battle_program.h"
#include "game/battle/match/next_frame.h"
#include "game/app/story_options.h"
#include "game/battle/sounds/heard.h"
#include "game/battle/weapons/weapon_set.h"
#include "game/hd/buddies/buddy_pack.h"
#include "game/renderer/texpack.h"
#include <fstream>
#include <sstream>
#include <map>
#include <cstdlib>
#include <cstring>

#ifdef _WIN32
static std::string exe_dir() {
    char exe_path[MAX_PATH];
    GetModuleFileNameA(nullptr, exe_path, MAX_PATH);
    std::string d = exe_path;
    return d.substr(0, d.find_last_of("\\/") + 1);
}

// hybrid-graphics drivers (NVIDIA Optimus, AMD PowerXpress) run exes exporting these on the discrete GPU
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#else
#ifdef __ANDROID__
// the app's own folder, where android/'s GameFiles.java has put what comes with the game: the program is a library in the package
static std::string exe_dir() {
    if (!SDL_GetAndroidJNIEnv()) return "./"; // no Activity and no Java: the launcher starts that one in the folder (headless.cpp)
    const char* const own = SDL_GetAndroidInternalStoragePath();
    return own ? std::string(own) + "/" : "./";
}
#else
static std::string exe_dir() {
    char buf[4096];
    long n = tb_exe_path(buf, sizeof buf - 1);
    if (n <= 0) return "./";
    std::string d(buf, (size_t)n);
    return d.substr(0, d.find_last_of('/') + 1);
}
#endif

// the rules nest calls deeply (the Windows exe reserves a 32 MB stack); the main thread's stack
// grows up to this limit, which is 8 MB by default (Android: BattleActivity.java gives the game a thread as large)
static void raise_stack_limit() {
    const rlim_t want = (rlim_t)64 << 20;
    rlimit rl;
    if (getrlimit(RLIMIT_STACK, &rl) != 0 || rl.rlim_cur == RLIM_INFINITY || rl.rlim_cur >= want) return;
    rl.rlim_cur = rl.rlim_max != RLIM_INFINITY && rl.rlim_max < want ? rl.rlim_max : want;
    setrlimit(RLIMIT_STACK, &rl);
}
#endif

// The first time, the options that the player had chosen in the story's game (TB_CARD_DIR, test harness: where its saves are)
static void take_over_story_options() {
    if (g_settings.battle_chosen) return;
    const char* folder = getenv("TB_CARD_DIR");
    if (story_options(folder ? folder : g_base_dir + "savedata", g_settings.battle)) plog("the battles' options are taken from the story's save\n");
    g_settings.battle_chosen = true;
}

// The game starts again (an online session starting or ending): everything as at its start, in the same order, with the game's data,
// the window and the renderer kept
static void machine_reset() {
    mem_reset();
    cpu_reset();
    gpu_power_on();
    sounds_silence();
    music::stop();
    battle_maps::pick_none();   // a battle after it says its map again
    frames_start_again();
    interp_reset();
    online_view_reset();
    platform_common_reset();
    netplay_machine_reset(); // the session's settings, cards and input delay (or this machine's own again)
    plog("soft reset: game restarted\n");
}

// --check-graphics: can battles be drawn on this PC? The launcher asks before the player starts one, and the code that would
// draw it answers: a window nobody sees, the graphics card and the renderer. No disc is needed
[[noreturn]] static void check_graphics(int argc, char** argv) {
    gpu_init();
    launcher_link_start(argc, argv);
    if (!platform_init() || !renderer_create_hardware()) graphics_end(EXIT_NO_GRAPHICS, "no hardware renderer starts");
    plat_exit(0);
}

int main(int argc, char** argv) {
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN); // before any thread sends (sends use MSG_NOSIGNAL on Linux; macOS has no such flag)
    raise_stack_limit();
#endif
    g_base_dir = exe_dir();
    // what the launcher asks may come while a game runs: not in its log, and the settings are only read
    bool pictures = false, graphics = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--map-pictures")) pictures = true;
        if (!strcmp(argv[i], "--check-graphics")) graphics = true;
    }
    if (pictures) g_log_path = g_base_dir + "mappics.log";
    if (graphics) g_log_path = g_base_dir + "graphics.log";
    g_ini_path = getenv("TB_INI") ? std::string(getenv("TB_INI")) : g_base_dir + "teambuddies.ini";
    const std::string& ini = g_ini_path;
    settings_load(ini);
    if (graphics) check_graphics(argc, argv);
#ifdef _WIN32
    // release builds have no console; log_level >= 2 opens one for the live log
    if (g_settings.log_level >= 2 && !getenv("TB_HIDDEN") && AllocConsole()) { FILE* f; freopen_s(&f, "CONOUT$", "w", stdout); }
#endif
    mem_init();
    cpu_reset();
    gpu_init();
    take_over_story_options();
    texpack::init(g_base_dir);   // texture pictures: textures/ next to the game
    weapon_set_init();           // the weapon set of the settings, if any
    buddy_pack_init();           // and its Buddy pack

    disc_files_open();
    disc_voices::open();
    battle_maps::open();
    animations::open();
    if (!pictures) settings_save(ini);
    for (int i = 1; i + 1 < argc; i++) // --version 0.20.0-beta3: the launcher says which release this is
        if (!strcmp(argv[i], "--version")) netplay_version(argv[i + 1]);
    // --online-ids FILE: the launcher's ONLINE page asks the server for the rooms of this game build and data; their
    // fingerprints go to FILE ("build data", 16 hex digits each, then the online protocol's number) and the game ends
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--online-ids")) {
            u64 build, data;
            int proto;
            netplay_ids(build, data, proto);
            FILE* f = fopen(argv[i + 1], "w");
            if (!f) return 1;
            fprintf(f, "%016llx %016llx %d\n", (unsigned long long)build, (unsigned long long)data, proto);
            fclose(f);
            return 0;
        }
    // --map-pictures DIR: the launcher's map picker asks for each map from above; the game ends, no window
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--map-pictures")) return launcher_map_pictures(argv[i + 1]) > 0 ? 0 : 1;
    for (int i = 1; i + 1 < argc; i++) { // --editor-data DIR, --editor-data-ours DIR: the level editor's files, the disc's or ours
        if (!strcmp(argv[i], "--editor-data")) return launcher_editor_data(argv[i + 1]) > 0 ? 0 : 1;
        if (!strcmp(argv[i], "--editor-data-ours")) return launcher_editor_data_of_ours(argv[i + 1]) > 0 ? 0 : 1;
    }
    { void platform_start_watchdog(); platform_start_watchdog(); } // before the window and the graphics: a start that hangs there says where
    launcher_link_start(argc, argv); // before the window: --background creates it hidden
    if (!platform_init()) fatal("Cannot create the game window");
    g_renderer = nullptr;
    icon_atlas_build(); // keyboard / Xbox button glyphs
    if (undrawn_run()) g_renderer = renderer_create_undrawn();
    else {
        g_renderer = renderer_create_hardware();
        if (!g_renderer) graphics_end(EXIT_NO_GRAPHICS, "no hardware renderer starts");
        hd_buddy_ahead();
    }
    session_watch_start(argc, argv);
    netplay_start(argc, argv); // --host / --join ...: the waiting room opens while the game boots
    discord_start(argc, argv);

    pad_tape_args(argc, argv);
    quick_battle_args(argc, argv); // --battle-now: a battle on this PC (offline_battle.cpp)
    platform_restart_hide();
    plog("starting game\n");
    for (;;) {
        try {
            battle_program(&g_cpu);
        } catch (SoftReset&) {
            platform_restart_hide();
            machine_reset();
        }
    }
}
