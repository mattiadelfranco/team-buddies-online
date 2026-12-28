// sdl_platform.h - between the SDL3 platform layer (platform_sdl.cpp), its GPU presenter (sdl_present.cpp)
// and the SDL GPU renderer (gpu_sdlgpu.cpp). The Windows game (platform.cpp) has the last two as well.
#pragma once
#include <SDL3/SDL.h>
#include "game/console/psx.h"
#include "platform_common.h"

SDL_Window* sdl_window();   // nullptr in hidden test runs (not on Windows: there the game's own window, wrapped)
SDL_GPUDevice* sdl_gpu();   // nullptr when no GPU device could be made (frames are then sdl_plain's, or only screenshots)
void sdl_present_init(bool d3d12 = false); // else Vulkan; sdl_gpu() is nullptr after it when that did not work
void sdl_present_window();  // the window shows for the first time (--background): from here on it is drawn to
const char* sdl_backend();  // "VULKAN", "DX12"
bool sdl_lost();            // the game ends because the GPU device went away
double sdl_vram_budget();   // the video memory this process may use, in bytes; 0: not known (each platform layer)
Renderer* renderer_create_sdlgpu(u16* vram);
void sdl_present_shutdown();
// a CPU-made picture to the window (software renderer, 24-bit movies); false without a GPU device. movie: a
// hardware renderer movie frame, filtered first with fmv_filter = sharp
bool sdl_present_image(const u32* rgba, int w, int h, int stride, bool enabled, bool movie = false);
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
const int SDL_OVERLAYS = 11 + HUD_OVERLAYS;
void sdl_overlays(int ww, int wh, const FpsOverlay** out);
// sdl_plain.cpp: a CPU-made picture to the window without a GPU device (Windows); false: that does not work either
bool sdl_plain_init();
void sdl_plain_shutdown();
bool sdl_plain_image(const u32* rgba, int w, int h, int stride, bool enabled);
void sdl_plain_reshow(bool shot);
