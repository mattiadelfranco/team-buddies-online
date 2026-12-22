// game_module.cpp - a TB_ENGINE program holds none of the game's code: it loads it from the library next to it that was
// made from the player's own disc (TeamBuddies.code for TeamBuddies). Other builds have the code linked in.
#ifdef TB_ENGINE
#include "psx.h"
#include "region.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

const RecFunc* g_rec_funcs;
int g_rec_func_count;
const RecImage* g_rec_images;
int g_rec_image_count;

#if TB_REGION_PAL
static const char k_region[] = TB_REGION_TABLE;
#else
static const char k_region[] = "";
#endif

void module_load() {
    // named after the game of the disc (docs/BUILDING.md: GAME), whatever this program's file is called
    const char* game = !k_region[0] ? "TeamBuddies" : !strcmp(k_region, "region_pal.inc") ? "TeamBuddiesEU" : "TeamBuddiesEU2";
    const std::string path = g_base_dir + game + ".code";
    const RecModule* m = nullptr;
#ifdef _WIN32
    if (HMODULE h = LoadLibraryA(path.c_str())) m = (const RecModule*)GetProcAddress(h, "tb_module");
#else
    if (void* h = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL)) m = (const RecModule*)dlsym(h, "tb_module");
    else plog("game code: %s\n", dlerror());
#endif
    if (!m) fatal("The game is not ready yet: open the launcher and choose your disc.\n(%s)", path.c_str());
    if (m->abi != MODULE_ABI || strcmp(m->region, k_region) != 0)
        fatal("The game made from your disc belongs to another version: open the launcher to make it again.\n(%s)", path.c_str());
    g_rec_funcs = m->funcs;
    g_rec_func_count = *m->func_count;
    g_rec_images = m->images;
    g_rec_image_count = *m->image_count;
}
#endif
