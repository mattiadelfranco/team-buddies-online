// sdl_plain.cpp - the software renderer's picture into the window on a PC that SDL GPU has nothing to draw with (no Direct3D 12
// and no Vulkan driver: old graphics cards, virtual machines), through SDL's 2D renderer, which brings its own ways and shaders.
#include "game/platform/sdl_platform.h"
#include "game/platform/platform_common.h"
#include <cmath>

static SDL_Renderer* s_r;
namespace {
struct Pic { SDL_Texture* tex; int w, h; unsigned version; };
}
static Pic s_image, s_ov[SDL_OVERLAYS];
static int s_native_h;
static bool s_enabled;

bool sdl_plain_init() {
    g_sync_interval_max = 1;
    if (!s_r) s_r = SDL_CreateRenderer(sdl_window(), "direct3d11,direct3d,software");
    if (!s_r) return false;
    plog("gpu: plain picture (%s)\n", SDL_GetRendererName(s_r));
    timing_gpu("none");
    return true;
}

void sdl_plain_shutdown() {
    if (s_r) SDL_DestroyRenderer(s_r); // its textures too
    s_r = nullptr;
    s_image = {};
    for (Pic& p : s_ov) p = {};
}

static bool sized(Pic& p, int w, int h, SDL_BlendMode blend) {
    if (p.tex && p.w == w && p.h == h) return true;
    if (p.tex) SDL_DestroyTexture(p.tex);
    p = {SDL_CreateTexture(s_r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h), w, h, 0};
    if (!p.tex) return false;
    SDL_SetTextureBlendMode(p.tex, blend);
    return true;
}

static void show(bool shot) {
    int ww, wh;
    platform_get_window_size(ww, wh);
    g_present_wait = 0;
    if (ww <= 0 || wh <= 0) return; // minimized: nothing to draw
    update_widescreen_factor(ww, wh);
    update_screen_scale(ww, wh);
    static int vsync = -1;
    const int want = settings_vsync(g_settings) && !hidden_run() ? 1 : 0;
    if (want != vsync) SDL_SetRenderVSync(s_r, vsync = want);
    SDL_SetRenderDrawColor(s_r, 0, 0, 0, 255);
    SDL_RenderClear(s_r);
    if (s_enabled && s_image.tex) {
        double vw, vh;
        picture_size(ww, wh, s_native_h, vw, vh);
        const SDL_FRect to = {(float)std::floor((ww - vw) / 2), (float)std::floor((wh - vh) / 2), (float)vw, (float)vh};
        SDL_SetTextureScaleMode(s_image.tex, g_settings.bilinear ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(s_r, s_image.tex, nullptr, &to);
    }
    const FpsOverlay* ov[SDL_OVERLAYS];
    sdl_overlays(ww, wh, ov);
    for (int i = 0; i < SDL_OVERLAYS; i++) {
        const FpsOverlay* o = ov[i];
        if (!o) continue;
        const bool made = s_ov[i].tex && s_ov[i].w == o->w && s_ov[i].h == o->h;
        if (!sized(s_ov[i], o->w, o->h, SDL_BLENDMODE_BLEND_PREMULTIPLIED)) continue;
        if (!made || s_ov[i].version != o->version) SDL_UpdateTexture(s_ov[i].tex, nullptr, o->rgba, o->w * 4);
        s_ov[i].version = o->version;
        const SDL_FRect to = {(float)o->x, (float)o->y, (float)o->w, (float)o->h};
        SDL_SetTextureScaleMode(s_ov[i].tex, SDL_SCALEMODE_NEAREST);
        SDL_RenderTexture(s_r, s_ov[i].tex, nullptr, &to);
    }
    if (shot)
        if (SDL_Surface* s = SDL_RenderReadPixels(s_r, nullptr)) {
            if (SDL_Surface* c = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32)) {
                shot_save((const u8*)c->pixels, c->w, c->h, c->pitch);
                SDL_DestroySurface(c);
            }
            SDL_DestroySurface(s);
        }
    const long long t0 = plat_ticks();
    SDL_RenderPresent(s_r);
    g_present_wait = plat_ticks() - t0;
    g_present_waited += g_present_wait;
}

bool sdl_plain_image(const u32* rgba, int w, int h, int stride, bool enabled) {
    if (!s_r) return false;
    g_sync_interval = 1;
    if (w > 0 && h > 0 && sized(s_image, w, h, SDL_BLENDMODE_NONE)) SDL_UpdateTexture(s_image.tex, nullptr, rgba, stride * 4);
    s_native_h = h;
    s_enabled = enabled;
    show(shot_due());
    fps_frame_presented();
    return true;
}

void sdl_plain_reshow(bool shot) { // as sdl_reshow
    if (!s_r) return;
    const long long wait = g_present_wait; // the pacing reads the real presents' only
    show(shot);
    g_present_wait = wait;
}
