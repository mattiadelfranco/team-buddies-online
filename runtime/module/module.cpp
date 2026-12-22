// module.cpp - compiled with the recompiled code into the library that TB_ENGINE programs load (game_module.cpp). It
// must need nothing but rec.h and the compiler: players have no system headers (tools/build_module.sh).
#include "rec_funcs.h"
#include "rec_region.h"

#if !TB_REGION_PAL
#define MODULE_REGION ""
#elif defined TB_REGION_TABLE
#define MODULE_REGION TB_REGION_TABLE
#else
#define MODULE_REGION "region_pal.inc"
#endif

#ifdef _WIN32
#define MODULE_EXPORT __declspec(dllexport)
#else
#define MODULE_EXPORT __attribute__((visibility("default")))
#endif

extern "C" MODULE_EXPORT const RecModule tb_module;
// constexpr: filled in by the compiler. The Windows library has no start-up code that could fill it in at load time
constexpr RecModule tb_module = {MODULE_ABI, MODULE_REGION, g_rec_funcs, &g_rec_func_count, g_rec_images, &g_rec_image_count};
