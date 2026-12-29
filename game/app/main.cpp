// main.cpp - Team Buddies native port entry point.
#include "shared/files.h"
#ifdef _WIN32
#include <commdlg.h>
#else
#include <signal.h>
#include <sys/resource.h>
#include "shared/platform_compat.h"
#endif
#include "launcher_files.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/platform/platform_common.h"
#include "game/console/psx.h"
#include "game/data/battle_maps.h"
#include "game/data/disc_files.h"
#include "game/data/disc_image.h"
#include "game/battle/match/battle_program.h"
#include "game/app/story_options.h"
#include "game/audio/battle_sound.h"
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
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "ole32.lib")
#endif

// ---------------------------------------------------------------- disc discovery
static std::string find_cue(std::string dir) {
    for (int up = 0; up < 3; up++) {
        std::vector<std::string> cues = list_files(dir.size() > 1 ? dir.substr(0, dir.size() - 1) : dir, ".cue");
        if (!cues.empty()) return dir + cues.front();
        if (dir.size() < 4) break;
        size_t s = dir.find_last_of("\\/", dir.size() - 2);
        if (s == std::string::npos) break;
        dir = dir.substr(0, s + 1);
    }
    return "";
}

#ifdef _WIN32
static std::string ask_cue() {
    char buf[MAX_PATH] = "";
    OPENFILENAMEA ofn = {sizeof ofn};
    ofn.lpstrFilter = "PlayStation disc image (*.cue)\0*.cue\0All files\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    static char title[96];
    snprintf(title, sizeof title, "Select your Team Buddies (Europe, %s) disc image", game_code());
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameA(&ofn)) return buf;
    return "";
}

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
std::string platform_ask_disc(); // the desktop's file chooser (platform_sdl.cpp)
static std::string ask_cue() { return getenv("TB_HIDDEN") ? "" : platform_ask_disc(); }

static std::string exe_dir() {
    char buf[4096];
    long n = tb_exe_path(buf, sizeof buf - 1);
    if (n <= 0) return "./";
    std::string d(buf, (size_t)n);
    return d.substr(0, d.find_last_of('/') + 1);
}

// the recompiled code nests calls deeply (the Windows exe reserves a 32 MB stack); the main thread's stack
// grows up to this limit, which is 8 MB by default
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

// The sound goes on with the console's clock, a few values at a time
constexpr int SOUND_VALUES = 32;
constexpr u64 SOUND_EVERY = CPU_HZ / SOUND_RATE * SOUND_VALUES;
static void ev_sound(int id) {
    sched_repeat(id, SOUND_EVERY, ev_sound);
    battle_sound_play(SOUND_VALUES);
}

// the console switched on: the disc's executable loaded and the clock running
static void power_on(const std::vector<u8>& exe) {
    bios_boot(exe);
    sched_start();
    sched_set(EV_SOUND, SOUND_EVERY, ev_sound);
}

// soft reset (an online session starting or ending): everything as at power-on, in the order of a fresh boot,
// with the disc, the window and the renderer kept
static void machine_reset(const std::vector<u8>& exe) {
    mem_reset();
    cpu_reset();
    sched_init();
    timers_init();
    dma_init();
    gte_init();
    gpu_power_on();
    sounds_silence();
    music::stop();
    battle_maps::pick_none();   // a battle after it says its map again
    bios_init();
    sio_reset();
    interp_reset();
    online_view_reset();
    platform_common_reset();
    netplay_machine_reset(); // the session's settings, cards and input delay (or this machine's own again)
    power_on(exe);
    plog("soft reset: game restarted\n");
}

// --check-graphics: can battles be drawn on this PC? The launcher asks before the player starts one, and the code that would
// draw it answers: a window nobody sees, the graphics card and the renderer. No disc is needed
[[noreturn]] static void check_graphics(int argc, char** argv) {
    gpu_init();
    launcher_link_start(argc, argv);
    if (!platform_init() || !renderer_create_hardware(gpu_vram())) graphics_end(EXIT_NO_GRAPHICS, "no hardware renderer starts");
    plat_exit(0);
}

int main(int argc, char** argv) {
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN); // before any thread sends (sends use MSG_NOSIGNAL on Linux; macOS has no such flag)
    raise_stack_limit();
#endif
    g_base_dir = exe_dir();
#ifdef TB_ENGINE
    module_load();
#endif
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
    if (argc > 1 && strncmp(argv[1], "--", 2) != 0) g_settings.disc = argv[1];
    if (g_settings.disc.empty() || !file_exists(g_settings.disc)) g_settings.disc = find_cue(g_base_dir);
    if (g_settings.disc.empty() || !file_exists(g_settings.disc)) g_settings.disc = ask_cue();
    if (g_settings.disc.empty()) return 0;

    mem_init();
    cpu_init();
    sched_init();
    timers_init();
    dma_init();
    gte_init();
    gpu_init();
    bios_init();
    take_over_story_options();
    texpack::init(g_base_dir);   // texture pictures: textures/ next to the game
    weapon_set_init();           // the weapon set of the settings, if any
    buddy_pack_init();           // and its Buddy pack

    if (!disc_files_open()) fatal("The game's files are not ready: open the launcher and choose your disc.\n(%s%s)", g_base_dir.c_str(), "game_data");
    if (!disc_image::open(g_settings.disc)) fatal("Cannot open the disc image:\n%s", g_settings.disc.c_str());
    battle_maps::open();
    if (strcmp(game_code(), "SCES-02986") != 0)   // a generated/ folder of another disc: region_pal.inc's addresses are not its
        fatal("This program was recompiled from %s: only SCES-02986 is supported.", game_code());
    // the disc must carry the executable this build was recompiled from (SYSTEM.CNF: BOOT=cdrom:\SCES_029.86;1)
    std::vector<u8> cnf = disc_image::read_file("SYSTEM.CNF");
    std::string cs(cnf.begin(), cnf.end());
    if (cs.find(game_exe()) == std::string::npos)
        fatal("This disc is not Team Buddies (Europe, %s).\nPlease select the correct disc image.", game_code());
    if (!pictures) settings_save(ini); // the disc path is remembered only once it is known to be the game
    std::vector<u8> exe = disc_image::read_file(game_exe());
    if (exe.size() < 0x800) fatal("Cannot read %s from the disc", game_exe());
    // the recompiled code must match the executable on the disc
    {
        const RecImage& im = g_rec_images[0];
        u32 base = *(u32*)&exe[0x18];
        int checked = 0, bad = 0;
        for (int i = 0; i < g_rec_func_count && checked < 64; i++) {
            const RecFunc& f = g_rec_funcs[i];
            if (f.img != 0 || f.addr < im.base || f.addr + 8 > im.end) continue;
            u32 off = f.addr - base + 0x800;
            if (off + 8 > exe.size()) continue;
            checked++;
            if (*(u32*)&exe[off] != f.sig0 || *(u32*)&exe[off + 4] != f.sig1) bad++;
        }
        if (bad) fatal("This disc image does not match the recompiled game (%d/%d functions differ).", bad, checked);
    }

    // --online-ids FILE: the launcher's ONLINE page asks the server for the rooms of this game build and disc; their
    // fingerprints go to FILE ("build disc", 16 hex digits each, then the online protocol's number) and the game ends
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--online-ids")) {
            u64 build, disc;
            int proto;
            netplay_ids(exe, build, disc, proto);
            FILE* f = fopen(argv[i + 1], "w");
            if (!f) return 1;
            fprintf(f, "%016llx %016llx %d\n", (unsigned long long)build, (unsigned long long)disc, proto);
            fclose(f);
            return 0;
        }
    // --map-pictures DIR: the launcher's map picker asks for each map from above; the game ends, no window
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--map-pictures")) return launcher_map_pictures(argv[i + 1]) > 0 ? 0 : 1;
    for (int i = 1; i + 1 < argc; i++) // --editor-data DIR: the level editor's files from the disc
        if (!strcmp(argv[i], "--editor-data")) return launcher_editor_data(argv[i + 1]) > 0 ? 0 : 1;
    { void platform_start_watchdog(); platform_start_watchdog(); } // before the window and the graphics: a start that hangs there says where
    launcher_link_start(argc, argv); // before the window: --background creates it hidden
    if (!platform_init()) fatal("Cannot create the game window");
    g_renderer = nullptr;
    icon_atlas_build(); // keyboard / Xbox button glyphs
    if (undrawn_run()) g_renderer = renderer_create_undrawn(gpu_vram());
    else {
        g_renderer = renderer_create_hardware(gpu_vram());
        if (!g_renderer) graphics_end(EXIT_NO_GRAPHICS, "no hardware renderer starts");
        hd_buddy_ahead();
    }
    netplay_start(argc, argv, exe); // --host / --join ...: the waiting room opens while the game boots
    discord_start(argc, argv);

    pad_tape_args(argc, argv);
    quick_battle_args(argc, argv); // --battle-now: a battle on this PC (offline_battle.cpp)
    platform_restart_hide();
    power_on(exe);
    plog("starting game\n");
    if (!ours_start()) return 2;
    for (;;) {
        try {
            battle_program(&g_cpu);
        } catch (SoftReset&) {
            platform_restart_hide();
            machine_reset(exe);
        }
    }
}
