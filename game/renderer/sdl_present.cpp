// sdl_present.cpp - SDL GPU presenter: the GPU device (Vulkan; on Windows Direct3D 12 before it), the window's swapchain and the last draw of a
// frame (present.hlsl: a region of the picture into the window's viewport). The renderer records into the frame's
// command buffer (sdl_cmd), which is submitted here. Hidden test runs have no window: the frame is then drawn
// only when a screenshot is due, into a texture that is read back.
#include "game/platform/sdl_platform.h"
#include "game/platform/platform_common.h"
#include "game/renderer/shaders/shaders_spirv.inc"
#ifdef _WIN32
#include "game/renderer/shaders/shaders_d3d12.inc"
#endif
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

// SDL before 3.4.4 can lose a picture that is copied while it tidies up the card's memory: an older one then stays on the screen
static_assert(SDL_VERSION_ATLEAST(3, 4, 4), "SDL 3.4.4 or newer is needed");

static SDL_GPUDevice* s_gpu;
static bool s_claimed;                 // the window's swapchain belongs to the device
static SDL_GPUCommandBuffer* s_cmd;    // the frame being built
static SDL_GPUGraphicsPipeline* s_pipe_window, * s_pipe_shot; // into the swapchain / into s_shot (RGBA)
static SDL_GPUSampler* s_point, * s_linear;
static int s_vsync = -1;               // the present mode set for g_settings.vsync (-1: not yet)
static SDL_GPUTexture* s_shot;         // screenshots: the frame drawn again at the window's size, read back
static SDL_GPUTransferBuffer* s_shot_dl;
static int s_shot_w, s_shot_h;
static SDL_GPUTexture* s_image;        // CPU-made pictures (24-bit movies)
static SDL_GPUTransferBuffer* s_image_up;
static int s_image_w, s_image_h;
static SDL_GPUGraphicsPipeline* s_pipe_ov_window, * s_pipe_ov_shot; // the FPS counter's chip (premultiplied alpha)
struct OverlayTex { SDL_GPUTexture* tex; SDL_GPUTransferBuffer* up; int w, h; unsigned version; };
static const int OV_N = SDL_OVERLAYS;
static OverlayTex s_ov[OV_N]; // over the picture
// the nicknames (6), the HUD (HUD_OVERLAYS), the FPS counter, the notices, the ping, the online pause menu, the build boxes
void sdl_overlays(int ww, int wh, const FpsOverlay** ov) {
    const FpsOverlay* hud[HUD_OVERLAYS] = {};
    hud_modern_overlays(ww, wh, hud);
    const FpsOverlay* tags[6] = {};
    nametag_overlays(ww, wh, tags);
    std::copy(tags, tags + 6, ov);
    std::copy(hud, hud + HUD_OVERLAYS, ov + 6);
    const FpsOverlay* rest[] = {fps_overlay(ww, wh), notice_overlay(ww, wh), ping_overlay(ww, wh), online_pause_overlay(ww, wh), build_hud_overlay(ww, wh)};
    std::copy(rest, rest + 5, ov + 6 + HUD_OVERLAYS);
}
// something each frame asks of the graphics card. One refusal passes (a window being resized, a driver that is busy); as many
// in a row as two seconds of frames mean that nothing is drawn any more, and the game must not go on behind a black window
struct FrameRequest {
    const char* what;
    int refused = 0; // in a row
    void answer(bool ok) {
        if (ok) { refused = 0; return; }
        log_once(what, "gpu: %s refused (%s)\n", what, SDL_GetError());
        if (++refused >= 120) graphics_end(EXIT_GRAPHICS_LOST, "%s refused %d times in a row (%s)", what, refused, SDL_GetError());
    }
};
static FrameRequest s_submit{"submit"}, s_acquire{"swapchain texture"};
static bool s_d3d12;                   // the device is Direct3D 12's, not Vulkan's (MoltenVK on a Mac)
const char* sdl_backend() { return s_d3d12 ? "DX12" : "VULKAN"; }
// movies with fmv_filter = sharp (present.hlsl ps_fmv_*): s_image deblocked at its own size (0), scaled to its size
// in the window (1), sharpened (2); each pass draws its whole RGBA target, and the last is shown 1:1
static SDL_GPUGraphicsPipeline* s_pipe_fmv[3];
static SDL_GPUTexture* s_fmv[3];
static int s_fmv_w[3], s_fmv_h[3];
static bool s_show_exact; // the picture is already at its size in the window: sampled 1:1 with the point sampler
// the submits still on their way to the GPU, oldest first. A frame with no swapchain to wait for (a minimised
// window, a held frame, hidden test runs) would otherwise be queued as fast as the game makes them, and on a GPU
// slower than that the queue and the memory behind it grow without end. Room for a few frames (two submits each
// on macOS), so a shown window never waits here: its swapchain holds it back first.
static SDL_GPUFence* s_flight[8];
static int s_flight_n;

static void flight_pop() {
    SDL_ReleaseGPUFence(s_gpu, s_flight[0]);
    s_flight_n--;
    memmove(s_flight, s_flight + 1, sizeof(s_flight[0]) * (size_t)s_flight_n);
}

SDL_GPUDevice* sdl_gpu() { return s_gpu; }

SDL_GPUCommandBuffer* sdl_cmd() {
    if (!s_cmd && s_gpu) {
        s_cmd = SDL_AcquireGPUCommandBuffer(s_gpu);
        if (!s_cmd) graphics_end(EXIT_GRAPHICS_LOST, "no command buffer (%s)", SDL_GetError());
    }
    return s_cmd;
}

void sdl_submit(bool wait) {
    if (!s_cmd) return;
    SDL_GPUCommandBuffer* cmd = s_cmd;
    s_cmd = nullptr;
    SDL_ClearError(); // so that a refusal is not explained with an error of long ago
    SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    // Direct3D 12 only refuses one when the device is gone (driver reset or update)
    if (!f && s_d3d12) graphics_end(EXIT_GRAPHICS_LOST, "the graphics device was lost (%s)", SDL_GetError());
    s_submit.answer(f != nullptr);
    if (!f) return;
    if (wait) {
        SDL_WaitForGPUFences(s_gpu, true, &f, 1);
        SDL_ReleaseGPUFence(s_gpu, f);
    } else {
        if (s_flight_n == (int)(sizeof(s_flight) / sizeof(s_flight[0]))) { // full: the oldest finishes first
            SDL_WaitForGPUFences(s_gpu, true, s_flight, 1);
            flight_pop();
        }
        s_flight[s_flight_n++] = f;
    }
    if (s_flight_n == 0 || !SDL_QueryGPUFence(s_gpu, s_flight[0])) return;
    // On Vulkan SDL takes back what a submit used (its command buffer, the memory of its uniforms and descriptors) when
    // a frame goes to the window or a fence is waited for, not when one is only asked about: a game that waits unseen
    // would grow by some 100 MB a second. This one is done, so there is nothing to wait for.
    SDL_WaitForGPUFences(s_gpu, true, s_flight, 1);
    while (s_flight_n > 0 && SDL_QueryGPUFence(s_gpu, s_flight[0])) flight_pop(); // the ones done
}

SDL_GPUShader* sdl_shader(const char* name) {
    for (const SpirvShader& s : k_spirv) {
        if (strcmp(s.name, name)) continue;
        SDL_GPUShaderCreateInfo ci = {};
        ci.code_size = s.size;
        ci.code = (const Uint8*)s.code;
        ci.entrypoint = s.entry;
        ci.format = SDL_GPU_SHADERFORMAT_SPIRV;
#ifdef _WIN32
        if (s_d3d12) {
            ci.code = nullptr;
            for (const D3d12Shader& d : k_d3d12)
                if (!strcmp(d.name, name)) { ci.code = d.code; ci.code_size = d.size; }
            if (!ci.code) break;
            ci.format = SDL_GPU_SHADERFORMAT_DXBC;
        }
#endif
        ci.stage = s.vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        ci.num_samplers = (Uint32)s.samplers;
        ci.num_uniform_buffers = (Uint32)s.uniforms;
        SDL_GPUShader* sh = SDL_CreateGPUShader(s_gpu, &ci);
        if (!sh) plog("gpu: shader %s: %s\n", name, SDL_GetError());
        return sh;
    }
    plog("gpu: no shader %s\n", name);
    return nullptr;
}

static SDL_GPUGraphicsPipeline* present_pipeline(SDL_GPUShader* vs, SDL_GPUShader* ps, SDL_GPUTextureFormat fmt, bool premul = false) {
    SDL_GPUColorTargetDescription ct = {};
    ct.format = fmt;
    if (premul) {
        ct.blend_state.enable_blend = true;
        ct.blend_state.src_color_blendfactor = ct.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        ct.blend_state.dst_color_blendfactor = ct.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        ct.blend_state.color_blend_op = ct.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    SDL_GPUGraphicsPipelineCreateInfo pi = {};
    pi.vertex_shader = vs;
    pi.fragment_shader = ps;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    pi.target_info.color_target_descriptions = &ct;
    pi.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(s_gpu, &pi);
    if (!p) plog("gpu: present pipeline: %s\n", SDL_GetError());
    return p;
}

static SDL_GPUSampler* make_sampler(SDL_GPUFilter filter) {
    SDL_GPUSamplerCreateInfo si = {};
    si.min_filter = si.mag_filter = filter;
    si.mipmap_mode = filter == SDL_GPU_FILTER_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.max_lod = 1000;
    return SDL_CreateGPUSampler(s_gpu, &si);
}

// vsync on: every frame shown, at a refresh. Off: the newest frame at each refresh without tearing (as DXGI's
// flip model in a window does), else right away; on Direct3D 12 right away first (a screen with a variable rate follows it).
static void apply_present_mode() {
    const int want = settings_vsync(g_settings) ? 1 : 0;
    if (!s_claimed || want == s_vsync) return;
    s_vsync = want;
    SDL_Window* w = sdl_window();
    SDL_GPUPresentMode m = SDL_GPU_PRESENTMODE_VSYNC;
    if (!want) {
        if (s_d3d12 && SDL_WindowSupportsGPUPresentMode(s_gpu, w, SDL_GPU_PRESENTMODE_IMMEDIATE)) m = SDL_GPU_PRESENTMODE_IMMEDIATE;
        else if (SDL_WindowSupportsGPUPresentMode(s_gpu, w, SDL_GPU_PRESENTMODE_MAILBOX)) m = SDL_GPU_PRESENTMODE_MAILBOX;
        else if (SDL_WindowSupportsGPUPresentMode(s_gpu, w, SDL_GPU_PRESENTMODE_IMMEDIATE)) m = SDL_GPU_PRESENTMODE_IMMEDIATE;
    }
    if (SDL_SetGPUSwapchainParameters(s_gpu, w, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, m))
        plog("display: present mode %s\n", m == SDL_GPU_PRESENTMODE_VSYNC ? "vsync" : m == SDL_GPU_PRESENTMODE_MAILBOX ? "mailbox" : "immediate");
    else
        plog("display: present mode not set (%s)\n", SDL_GetError());
}

void sdl_present_shutdown() {
    if (!s_gpu) return;
    sdl_submit(true);
    SDL_WaitForGPUIdle(s_gpu);
    while (s_flight_n > 0) flight_pop();
    if (s_shot) SDL_ReleaseGPUTexture(s_gpu, s_shot);
    if (s_shot_dl) SDL_ReleaseGPUTransferBuffer(s_gpu, s_shot_dl);
    if (s_image) SDL_ReleaseGPUTexture(s_gpu, s_image);
    if (s_image_up) SDL_ReleaseGPUTransferBuffer(s_gpu, s_image_up);
    for (int i = 0; i < 3; i++) {
        if (s_fmv[i]) SDL_ReleaseGPUTexture(s_gpu, s_fmv[i]);
        if (s_pipe_fmv[i]) SDL_ReleaseGPUGraphicsPipeline(s_gpu, s_pipe_fmv[i]);
        s_fmv[i] = nullptr;
        s_pipe_fmv[i] = nullptr;
        s_fmv_w[i] = s_fmv_h[i] = 0;
    }
    for (OverlayTex& t : s_ov) {
        if (t.tex) SDL_ReleaseGPUTexture(s_gpu, t.tex);
        if (t.up) SDL_ReleaseGPUTransferBuffer(s_gpu, t.up);
        t = {};
    }
    if (s_pipe_window) SDL_ReleaseGPUGraphicsPipeline(s_gpu, s_pipe_window);
    if (s_pipe_shot) SDL_ReleaseGPUGraphicsPipeline(s_gpu, s_pipe_shot);
    if (s_pipe_ov_window) SDL_ReleaseGPUGraphicsPipeline(s_gpu, s_pipe_ov_window);
    if (s_pipe_ov_shot) SDL_ReleaseGPUGraphicsPipeline(s_gpu, s_pipe_ov_shot);
    if (s_point) SDL_ReleaseGPUSampler(s_gpu, s_point);
    if (s_linear) SDL_ReleaseGPUSampler(s_gpu, s_linear);
    if (s_claimed) SDL_ReleaseWindowFromGPUDevice(s_gpu, sdl_window());
    SDL_DestroyGPUDevice(s_gpu);
    s_gpu = nullptr;
    s_claimed = false;
    s_shot = s_image = nullptr;
    s_shot_dl = s_image_up = nullptr;
    s_pipe_window = s_pipe_shot = s_pipe_ov_window = s_pipe_ov_shot = nullptr;
    s_point = s_linear = nullptr;
    s_shot_w = s_shot_h = s_image_w = s_image_h = 0;
    s_vsync = -1;
}

// the window's swapchain and the pipelines that draw to it
static bool claim_window() {
    SDL_Window* w = sdl_window();
    if (!SDL_ClaimWindowForGPUDevice(s_gpu, w)) {
        plog("gpu: the window has no swapchain (%s)\n", SDL_GetError());
        return false;
    }
    s_claimed = true;
#ifdef __APPLE__
    // SDL sizes the swapchain by the frames in flight (at least 2 images). In fullscreen macOS shows the
    // drawables straight on the display and holds both of 2 for ~2 vblanks, so with 1 in flight every
    // acquire waits 2 vblanks: 30 fps, half speed. 3 in flight = 3 images; the game's own timer still paces.
    SDL_SetGPUAllowedFramesInFlight(s_gpu, 3);
#else
    // one frame in flight, as with DXGI: the picture shown is the newest one drawn
    SDL_SetGPUAllowedFramesInFlight(s_gpu, 1);
#endif
    apply_present_mode();
    SDL_GPUShader* vs = sdl_shader("vs_present");
    SDL_GPUShader* ps = sdl_shader("ps_present");
    SDL_GPUShader* po = sdl_shader("ps_overlay");
    const SDL_GPUTextureFormat fmt = SDL_GetGPUSwapchainTextureFormat(s_gpu, w);
    if (vs && ps) s_pipe_window = present_pipeline(vs, ps, fmt);
    if (vs && po) s_pipe_ov_window = present_pipeline(vs, po, fmt, true);
    for (SDL_GPUShader* s : {vs, ps, po}) if (s) SDL_ReleaseGPUShader(s_gpu, s);
    return s_pipe_window != nullptr;
}

void sdl_present_window() {
    if (!s_gpu || s_claimed || !sdl_window()) return;
    if (!claim_window()) graphics_end(EXIT_NO_GRAPHICS, "the graphics card can't draw in the window (%s)", SDL_GetError());
}

void sdl_present_init(bool d3d12) {
    g_sync_interval_max = 1; // a swapchain presents at the next refresh at most: no "every Nth refresh"
    s_d3d12 = d3d12;
    if (d3d12) {
        const SDL_PropertiesID p = SDL_CreateProperties();
        SDL_SetStringProperty(p, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, "direct3d12");
        SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXBC_BOOLEAN, true);
        SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, false); // on unless told: slow, and its asserts stop the game
        // Intel's graphics of about 2013-2015 too: allowed with at most 8 storage resources, and there are none here
        SDL_SetBooleanProperty(p, SDL_PROP_GPU_DEVICE_CREATE_D3D12_ALLOW_FEWER_RESOURCE_SLOTS_BOOLEAN, true);
        s_gpu = SDL_CreateGPUDeviceWithProperties(p);
        SDL_DestroyProperties(p);
    } else s_gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, nullptr);
    if (!s_gpu) { plog("gpu: no SDL GPU device (%s)\n", SDL_GetError()); return; }
    SDL_PropertiesID props = SDL_GetGPUDeviceProperties(s_gpu);
    timing_gpu(SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"));
    plog("gpu: %s (%s, %s)\n", SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"), SDL_GetGPUDeviceDriver(s_gpu),
         SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING, SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, "?")));
    // --background: the window has nothing to show yet and gets its swapchain with sdl_present_window. On Windows at
    // once all the same: platform.cpp tries the next way of drawing when it does not work
#ifdef _WIN32
    const bool later = false;
#else
    const bool later = launcher_background();
#endif
    if (sdl_window() && !later && !claim_window()) {
        sdl_present_shutdown();
        return;
    }
    SDL_GPUShader* vs = sdl_shader("vs_present");
    SDL_GPUShader* ps = sdl_shader("ps_present");
    SDL_GPUShader* po = sdl_shader("ps_overlay");
    if (vs && ps) s_pipe_shot = present_pipeline(vs, ps, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    if (vs && po) s_pipe_ov_shot = present_pipeline(vs, po, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, true); // without it only the FPS counter is missing
    const char* const fmv_ps[3] = {"ps_fmv_deblock", "ps_fmv_scale", "ps_fmv_sharpen"};
    for (int i = 0; i < 3 && vs; i++) // without them movies are shown as with fmv_filter = off
        if (SDL_GPUShader* f = sdl_shader(fmv_ps[i])) {
            s_pipe_fmv[i] = present_pipeline(vs, f, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
            SDL_ReleaseGPUShader(s_gpu, f);
        }
    if (vs) SDL_ReleaseGPUShader(s_gpu, vs);
    if (ps) SDL_ReleaseGPUShader(s_gpu, ps);
    if (po) SDL_ReleaseGPUShader(s_gpu, po);
    s_point = make_sampler(SDL_GPU_FILTER_NEAREST);
    s_linear = make_sampler(SDL_GPU_FILTER_LINEAR);
    if (!s_pipe_shot || !s_point || !s_linear) {
        plog("gpu: presenter not available (%s)\n", SDL_GetError());
        sdl_present_shutdown();
    }
}

static bool shot_target(int w, int h) {
    if (s_shot && s_shot_w == w && s_shot_h == h) return true;
    if (s_shot) SDL_ReleaseGPUTexture(s_gpu, s_shot);
    if (s_shot_dl) SDL_ReleaseGPUTransferBuffer(s_gpu, s_shot_dl);
    SDL_GPUTextureCreateInfo ti = {};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    s_shot = SDL_CreateGPUTexture(s_gpu, &ti);
    SDL_GPUTransferBufferCreateInfo bi = {};
    bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    bi.size = (Uint32)w * (Uint32)h * 4;
    s_shot_dl = SDL_CreateGPUTransferBuffer(s_gpu, &bi);
    s_shot_w = w;
    s_shot_h = h;
    if (s_shot && s_shot_dl) return true;
    plog("gpu: no screenshot buffer %dx%d (%s)\n", w, h, SDL_GetError());
    if (s_shot) SDL_ReleaseGPUTexture(s_gpu, s_shot);
    if (s_shot_dl) SDL_ReleaseGPUTransferBuffer(s_gpu, s_shot_dl);
    s_shot = nullptr;
    s_shot_dl = nullptr;
    s_shot_w = s_shot_h = 0;
    return false;
}

// a chip into its texture (copied when it changed); false if there is nothing to draw
static bool overlay_upload(SDL_GPUCommandBuffer* cmd, const FpsOverlay* o, OverlayTex& t) {
    if (!o || !s_pipe_ov_shot) return false;
    if (!t.tex || t.w != o->w || t.h != o->h) {
        if (t.tex) SDL_ReleaseGPUTexture(s_gpu, t.tex);
        if (t.up) SDL_ReleaseGPUTransferBuffer(s_gpu, t.up);
        SDL_GPUTextureCreateInfo ti = {};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = (Uint32)o->w;
        ti.height = (Uint32)o->h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        t.tex = SDL_CreateGPUTexture(s_gpu, &ti);
        SDL_GPUTransferBufferCreateInfo bi = {};
        bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        bi.size = (Uint32)o->w * (Uint32)o->h * 4;
        t.up = SDL_CreateGPUTransferBuffer(s_gpu, &bi);
        t.w = o->w;
        t.h = o->h;
        t.version = o->version - 1; // copy it below
        if (!t.tex || !t.up) {
            log_once("gpu fps", "gpu: no overlay texture (%s)\n", SDL_GetError());
            if (t.tex) SDL_ReleaseGPUTexture(s_gpu, t.tex);
            if (t.up) SDL_ReleaseGPUTransferBuffer(s_gpu, t.up);
            t.tex = nullptr;
            t.up = nullptr;
            t.w = t.h = 0;
            return false;
        }
    }
    if (t.version == o->version) return true;
    u8* p = (u8*)SDL_MapGPUTransferBuffer(s_gpu, t.up, true);
    if (!p) return false;
    memcpy(p, o->rgba, (size_t)o->w * o->h * 4);
    SDL_UnmapGPUTransferBuffer(s_gpu, t.up);
    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo src = {};
    src.transfer_buffer = t.up;
    src.pixels_per_row = (Uint32)o->w;
    src.rows_per_layer = (Uint32)o->h;
    SDL_GPUTextureRegion dst = {};
    dst.texture = t.tex;
    dst.w = (Uint32)o->w;
    dst.h = (Uint32)o->h;
    dst.d = 1;
    SDL_UploadToGPUTexture(cp, &src, &dst, true);
    SDL_EndGPUCopyPass(cp);
    t.version = o->version;
    return true;
}

static void draw(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* target, int tw, int th, SDL_GPUGraphicsPipeline* pipe,
                 SDL_GPUTexture* tex, float u0, float v0, float u1, float v1, int native_h, bool enabled,
                 SDL_GPUGraphicsPipeline* ov_pipe, const FpsOverlay* const ovs[OV_N]) {
    SDL_GPUColorTargetInfo ct = {};
    ct.texture = target;
    ct.clear_color = {0, 0, 0, 1};
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!rp) return;
    if (enabled && tex) {
        double vw, vh;
        picture_size(tw, th, native_h, vw, vh);
        SDL_GPUViewport vp = {(float)std::floor((tw - vw) / 2), (float)std::floor((th - vh) / 2), (float)vw, (float)vh, 0, 1};
        SDL_SetGPUViewport(rp, &vp);
        SDL_BindGPUGraphicsPipeline(rp, pipe);
        const float rect[4] = {u0, v0, u1, v1};
        SDL_PushGPUVertexUniformData(cmd, 0, rect, sizeof rect);
        SDL_GPUTextureSamplerBinding b = {tex, g_settings.bilinear && !s_show_exact ? s_linear : s_point};
        SDL_BindGPUFragmentSamplers(rp, 0, &b, 1);
        SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
    }
    for (int i = 0; i < OV_N && ov_pipe; i++) {
        const FpsOverlay* ov = ovs[i];
        if (!ov) continue;
        SDL_GPUViewport vp = {(float)ov->x, (float)ov->y, (float)ov->w, (float)ov->h, 0, 1};
        SDL_SetGPUViewport(rp, &vp);
        SDL_BindGPUGraphicsPipeline(rp, ov_pipe);
        const float rect[4] = {0, 0, 1, 1};
        SDL_PushGPUVertexUniformData(cmd, 0, rect, sizeof rect);
        SDL_GPUTextureSamplerBinding b = {s_ov[i].tex, s_point};
        SDL_BindGPUFragmentSamplers(rp, 0, &b, 1);
        SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
    }
    SDL_EndGPURenderPass(rp);
}

// the last picture shown, for sdl_reshow (the texture keeps it while no frame runs)
static struct { SDL_GPUTexture* tex; int w, h; float u0, v0, u1, v1; int native_h; bool enabled, exact, set; } s_last;
static bool s_reshow, s_reshow_shot;

bool sdl_show(SDL_GPUTexture* tex, int tex_w, int tex_h, float u0, float v0, float u1, float v1, int native_h, bool enabled) {
    if (!s_gpu) return false;
    if (!s_reshow) s_last = {tex, tex_w, tex_h, u0, v0, u1, v1, native_h, enabled, s_show_exact, true};
    int ww, wh;
    platform_get_window_size(ww, wh);
    g_present_wait = 0;
    if (ww <= 0 || wh <= 0) { sdl_submit(false); return false; } // minimized: nothing to draw
    update_widescreen_factor(ww, wh);
    update_screen_scale(ww, wh);
    apply_present_mode();
    if (tex_w <= 0 || tex_h <= 0) tex = nullptr;
    SDL_GPUCommandBuffer* cmd = sdl_cmd();
    const FpsOverlay* ov[OV_N];
    sdl_overlays(ww, wh, ov);
    for (int i = 0; i < OV_N; i++)
        if (!overlay_upload(cmd, ov[i], s_ov[i])) ov[i] = nullptr;
    const bool shot = (s_reshow ? s_reshow_shot : shot_due()) && shot_target(ww, wh);
    if (shot) {
        draw(cmd, s_shot, ww, wh, s_pipe_shot, tex, u0, v0, u1, v1, native_h, enabled, s_pipe_ov_shot, ov);
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureRegion src = {};
        src.texture = s_shot;
        src.w = (Uint32)ww;
        src.h = (Uint32)wh;
        src.d = 1;
        SDL_GPUTextureTransferInfo dst = {};
        dst.transfer_buffer = s_shot_dl;
        dst.pixels_per_row = (Uint32)ww;
        dst.rows_per_layer = (Uint32)wh;
        SDL_DownloadFromGPUTexture(cp, &src, &dst);
        SDL_EndGPUCopyPass(cp);
    }
    bool shown = !s_claimed; // hidden runs show nothing, but the frame counts as presented
    // minimised or fully covered: the acquire could wait for a frame nobody takes, and online the others with it
    const bool unseen = s_claimed && (SDL_GetWindowFlags(sdl_window()) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED));
    if (s_claimed && !unseen) {
        SDL_GPUTexture* swap = nullptr;
        Uint32 sw = 0, sh = 0;
#ifdef __APPLE__
        const bool drawing_first = !shot;
#else
        const bool drawing_first = !shot && s_d3d12;
#endif
        // MoltenVK waits for a free drawable in the submit that draws to the swapchain. With the whole frame in that
        // submit the GPU idles meanwhile and macOS keeps its clock low, so the frame's drawing goes out first. On
        // Direct3D 12 the GPU itself waits there, for the back buffer to leave the screen: the same.
        if (drawing_first) {
            sdl_submit(false);
            cmd = sdl_cmd();
        }
        const long long t0 = plat_ticks();
        // waits while the frame before is still queued (vsync), as DXGI's Present does
        SDL_ClearError();
        s_acquire.answer(SDL_WaitAndAcquireGPUSwapchainTexture(cmd, sdl_window(), &swap, &sw, &sh));
        g_present_wait = plat_ticks() - t0;
        g_present_waited += g_present_wait;
        if (swap) {
            draw(cmd, swap, (int)sw, (int)sh, s_pipe_window, tex, u0, v0, u1, v1, native_h, enabled, s_pipe_ov_window, ov);
            shown = true;
        }
    }
    const long long t_sub = plat_ticks();
    sdl_submit(shot);
    // MoltenVK waits for a free drawable in the submit, not in the acquire
    if (s_claimed && !unseen && !shot) g_present_block = g_present_wait + (plat_ticks() - t_sub);
    static int present_log = getenv("TB_PRESENT_LOG") ? atoi(getenv("TB_PRESENT_LOG")) : 0; // debug: the first n presents
    if (present_log > 0 && s_claimed) {
        present_log--;
        static long long prev = 0;
        const long long now = plat_ticks();
        auto ms = [](long long t) { return (double)t * 1000.0 / (double)plat_tick_hz(); };
        plog("present: +%.2f ms since the last, acquire %.2f ms, submit %.2f ms\n", prev ? ms(now - prev) : 0.0,
             ms(g_present_wait), ms(now - t_sub));
        prev = now;
    }
    if (shown && !s_reshow) fps_frame_presented();
    if (shot) {
        if (const u8* p = (const u8*)SDL_MapGPUTransferBuffer(s_gpu, s_shot_dl, false)) {
            shot_save(p, ww, wh, ww * 4);
            SDL_UnmapGPUTransferBuffer(s_gpu, s_shot_dl);
        }
    }
    return shown;
}

void sdl_reshow(bool shot) {
    if (!s_gpu || !s_last.set) return;
    const long long wait = g_present_wait; // the pacing reads the real presents' only
    s_reshow = true;
    s_reshow_shot = shot;
    s_show_exact = s_last.exact;
    sdl_show(s_last.tex, s_last.w, s_last.h, s_last.u0, s_last.v0, s_last.u1, s_last.v1, s_last.native_h,
             s_last.enabled);
    s_show_exact = false;
    s_reshow = false;
    g_present_wait = wait;
}

void sdl_present_texture(SDL_GPUTexture* tex, int tex_w, int tex_h, float u0, float v0, float u1, float v1, int native_h, bool enabled) {
    g_sync_interval = 1;
    sdl_show(tex, tex_w, tex_h, u0, v0, u1, v1, native_h, enabled);
    platform_frame_pace();
    platform_pump();
}

static bool image_target(int w, int h) {
    if (s_image && s_image_w == w && s_image_h == h) return true;
    if (s_image) SDL_ReleaseGPUTexture(s_gpu, s_image);
    if (s_image_up) SDL_ReleaseGPUTransferBuffer(s_gpu, s_image_up);
    SDL_GPUTextureCreateInfo ti = {};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    s_image = SDL_CreateGPUTexture(s_gpu, &ti);
    SDL_GPUTransferBufferCreateInfo bi = {};
    bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    bi.size = (Uint32)w * (Uint32)h * 4;
    s_image_up = SDL_CreateGPUTransferBuffer(s_gpu, &bi);
    s_image_w = w;
    s_image_h = h;
    if (s_image && s_image_up) return true;
    plog("gpu: no picture texture %dx%d (%s)\n", w, h, SDL_GetError());
    if (s_image) SDL_ReleaseGPUTexture(s_gpu, s_image);
    if (s_image_up) SDL_ReleaseGPUTransferBuffer(s_gpu, s_image_up);
    s_image = nullptr;
    s_image_up = nullptr;
    s_image_w = s_image_h = 0;
    return false;
}

static bool fmv_target(int i, int w, int h) {
    if (s_fmv[i] && s_fmv_w[i] == w && s_fmv_h[i] == h) return true;
    if (s_fmv[i]) SDL_ReleaseGPUTexture(s_gpu, s_fmv[i]);
    SDL_GPUTextureCreateInfo ti = {};
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    s_fmv[i] = SDL_CreateGPUTexture(s_gpu, &ti);
    s_fmv_w[i] = s_fmv[i] ? w : 0;
    s_fmv_h[i] = s_fmv[i] ? h : 0;
    if (!s_fmv[i]) log_once("gpu fmv", "gpu: no movie filter texture %dx%d (%s)\n", w, h, SDL_GetError());
    return s_fmv[i] != nullptr;
}

static void fmv_pass(SDL_GPUCommandBuffer* cmd, int i, SDL_GPUTexture* src) {
    SDL_GPUColorTargetInfo ct = {};
    ct.texture = s_fmv[i];
    ct.load_op = SDL_GPU_LOADOP_DONT_CARE; // every pixel is drawn
    ct.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!rp) return;
    SDL_BindGPUGraphicsPipeline(rp, s_pipe_fmv[i]);
    const float rect[4] = {0, 0, 1, 1};
    SDL_PushGPUVertexUniformData(cmd, 0, rect, sizeof rect);
    SDL_GPUTextureSamplerBinding b = {src, s_point};
    SDL_BindGPUFragmentSamplers(rp, 0, &b, 1);
    SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
    SDL_EndGPURenderPass(rp);
}

// fmv_filter = sharp: s_image (w x h) through the three passes at the size the picture takes in the window; nullptr
// (shown as it is) when the filter is off, missing, or the picture is not drawn larger than the movie
static SDL_GPUTexture* fmv_filter(int w, int h, int& ow, int& oh) {
    if (!g_settings.fmv_sharp || !s_pipe_fmv[0] || !s_pipe_fmv[1] || !s_pipe_fmv[2] || !s_image) return nullptr;
    int ww, wh;
    platform_get_window_size(ww, wh);
    if (ww <= 0 || wh <= 0) return nullptr;
    double vw, vh;
    picture_size(ww, wh, h, vw, vh);
    ow = std::min((int)std::lround(vw), 16384);
    oh = std::min((int)std::lround(vh), 16384);
    if (ow <= w && oh <= h) return nullptr;
    if (!fmv_target(0, w, h) || !fmv_target(1, ow, oh) || !fmv_target(2, ow, oh)) return nullptr;
    SDL_GPUCommandBuffer* cmd = sdl_cmd();
    fmv_pass(cmd, 0, s_image);
    fmv_pass(cmd, 1, s_fmv[0]);
    fmv_pass(cmd, 2, s_fmv[1]);
    return s_fmv[2];
}

bool sdl_present_image(const u32* rgba, int w, int h, int stride, bool enabled, bool movie) {
    if (!s_gpu) return false;
    g_sync_interval = 1;
    if (w > 0 && h > 0 && image_target(w, h)) {
        // cycle: the previous picture's upload may still be in flight
        if (u8* p = (u8*)SDL_MapGPUTransferBuffer(s_gpu, s_image_up, true)) {
            for (int y = 0; y < h; y++) memcpy(p + (size_t)y * w * 4, rgba + (size_t)y * stride, (size_t)w * 4);
            SDL_UnmapGPUTransferBuffer(s_gpu, s_image_up);
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
            SDL_GPUTextureTransferInfo src = {};
            src.transfer_buffer = s_image_up;
            src.pixels_per_row = (Uint32)w;
            src.rows_per_layer = (Uint32)h;
            SDL_GPUTextureRegion dst = {};
            dst.texture = s_image;
            dst.w = (Uint32)w;
            dst.h = (Uint32)h;
            dst.d = 1;
            SDL_UploadToGPUTexture(cp, &src, &dst, true);
            SDL_EndGPUCopyPass(cp);
        }
    }
    int ow, oh;
    if (SDL_GPUTexture* f = movie && enabled && w > 0 && h > 0 ? fmv_filter(w, h, ow, oh) : nullptr) {
        s_show_exact = true;
        sdl_show(f, ow, oh, 0, 0, 1, 1, h, enabled);
        s_show_exact = false;
        return true;
    }
    sdl_show(s_image, s_image_w, s_image_h, 0, 0, 1, 1, h, enabled);
    return true;
}
