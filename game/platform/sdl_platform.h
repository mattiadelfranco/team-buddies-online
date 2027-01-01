// sdl_platform.h - between the SDL3 platform layer (platform_sdl.cpp), its GPU presenter (sdl_present.cpp)
// and the SDL GPU renderer (gpu_sdlgpu.cpp). The Windows game (platform.cpp) has the last two as well.
#pragma once
#include <SDL3/SDL.h>
#include "game/console/psx.h"
#include "platform_common.h"
#include "touch_pad.h"

SDL_Window* sdl_window();   // nullptr in hidden test runs (not on Windows: there the game's own window, wrapped)
SDL_GPUDevice* sdl_gpu();   // nullptr when no GPU device could be made (tests without a card)
void sdl_present_init(bool d3d12 = false); // else Vulkan; sdl_gpu() is nullptr after it when that did not work
void sdl_present_window();  // the window shows for the first time (--background): from here on it is drawn to
// What a graphics card may lack (the Vulkan of some phones); known once sdl_gpu() is there
struct CardAbilities {
    bool anisotropy = true;  // pictures seen at a slant are read sharper
    bool depth_clamp = true; // what is nearer than the nearest depth is still drawn, instead of being cut there
};
const CardAbilities& sdl_card_abilities();
const char* sdl_backend();  // "VULKAN", "DX12"
double sdl_vram_budget();   // the video memory this process may use, in bytes; 0: not known (each platform layer)
Renderer* renderer_create_sdlgpu();
void sdl_present_shutdown();
// a picture that the processor made to the window; false without a GPU device
bool sdl_present_image(const u32* rgba, int w, int h, int stride, bool enabled);
// draw a region of a texture to the window with the configured aspect ratio and filtering, take a screenshot
// if one is due and present; false when minimized. sdl_present_texture also waits for the next vblank (frame
// pacing, input).
bool sdl_show(SDL_GPUTexture* tex, int tex_w, int tex_h, float u0, float v0, float u1, float v1, int native_h, bool enabled);
void sdl_reshow(bool shot); // the last sdl_show again (platform_reshow)
void sdl_present_texture(SDL_GPUTexture* tex, int tex_w, int tex_h, float u0, float v0, float u1, float v1, int native_h, bool enabled);
// the command buffer of the frame being built (acquired on first use): the renderer records into it, the
// presenter submits it. sdl_submit submits it early, wait = until the GPU has run it (readbacks).
SDL_GPUCommandBuffer* sdl_cmd();
void sdl_submit(bool wait);
// a shader from shaders_spirv.inc by name (nullptr, logged, if it cannot be made); the caller releases it
SDL_GPUShader* sdl_shader(const char* name);
// what is drawn over the picture, in its order; places may be nullptr
const int SDL_OVERLAYS = 12 + HUD_OVERLAYS + ORDER_OVERLAYS + touch_pad::OVERLAYS;
void sdl_overlays(int ww, int wh, const FpsOverlay** out);
