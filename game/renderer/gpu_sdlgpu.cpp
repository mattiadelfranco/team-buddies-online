// gpu_sdlgpu.cpp - hardware renderer on the SDL GPU API (Vulkan, Direct3D 12 on Windows): the backend
// of gpu_hw.h, with the shaders of gpu.hlsl. SDL GPU works in passes: each draw or copy here
// records a pass of its own into the frame's command buffer (sdl_cmd). A multisampled target cannot be sampled or
// copied, so it is resolved into its single-sample copy by an empty render pass.
#include "game/platform/sdl_platform.h"
#include "gpu_hw.h"
#include "game/hd/models/hd_textured.h"
#include <initializer_list>
#include <map>
#include <string>
#include <utility>

namespace {

enum Prog { P_MAIN, P_TAKE_OVER, P_FILL, P_FXAA, P_COPY_FULL, P_PICTURE,
            P_GROUND, P_MODEL, P_BODY, P_SOLID, // as HdCard::How
            P_DEEP_GROUND, P_DEEP_MODEL, P_DEEP_BODY, P_DEEP_SOLID, P_DEEP_WHOLE, P_TEXTURED, P_BARE, P_COUNT }; // pipe() has five bits for them
static_assert(P_COUNT <= 32, "pipe()'s key");
struct ProgDesc { const char* vs; const char* ps; SDL_GPUPrimitiveType prim; bool vertices; };
const ProgDesc k_progs[P_COUNT] = {
    {"vs_main", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_full", "ps_scale", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false}, // a whole target from an older one of another size
    {"vs_rect", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, false},
    {"vs_full", "ps_fxaa", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false},
    {"vs_full", "ps_copy", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false},  // a whole target from copy (in-between frames)
    {"vs_main", "ps_picture", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // triangles with a picture (HdPictured)
    {"vs_ground", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the HD ground from the card's memory (hd_card.h)
    {"vs_model", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},  // HD models worked out on the processor
    {"vs_body", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},   // the HD buddies' bodies from the card's memory
    {"vs_solid", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},  // things of flat faces from the card's memory (hd_kept.h)
    {"vs_ground", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the same into the depth buffer alone
    {"vs_model", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_body", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_solid", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_ground_deep", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the ground's triangles, not their shapes
    {"vs_solid", "ps_textured", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},   // solids with a picture of their own (hd_textured.h)
    {"vs_main", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},        // where P_MAIN's triangles are, for draw_half_seen()
};
// what a pass and its pipelines do with the depth buffer: there is none; what is drawn is hidden by what is nearer; or it is
// drawn into that buffer alone; or into both at once, for a model whose faces come in no order
enum Deep { NO_DEPTH, DEPTH_TEST, DEPTH_ONLY, DEPTH_BOTH };
// which faces a pipeline leaves out, by the way their corners go around on the screen
enum Faces { ALL_FACES, CLOCKWISE_FACES, COUNTER_CLOCKWISE_FACES };
// the ground counts as this much farther away: feet, wheels and marks lie on it, some of them a little in it
const float GROUND_BACK = 0.98f;
const Uint32 RING = 8u << 20;            // bytes in each upload ring
const int VB_CHUNK = (1 << 17) / 6 * 6;  // vertices per draw: whole triangles
const SDL_GPUTextureFormat RGBA8 = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;

SDL_GPUSampleCount sample_count(int ms) {
    return ms >= 8 ? SDL_GPU_SAMPLECOUNT_8 : ms >= 4 ? SDL_GPU_SAMPLECOUNT_4 : ms >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}

// the part of a rectangle (x1 / y1 exclusive) inside a tw x th target; false if none
bool clip(int x0, int y0, int x1, int y1, int tw, int th, SDL_Rect& r) {
    x0 = std::max(x0, 0); y0 = std::max(y0, 0); x1 = std::min(x1, tw); y1 = std::min(y1, th);
    if (x1 <= x0 || y1 <= y0) return false;
    r = {x0, y0, x1 - x0, y1 - y0};
    return true;
}

} // namespace

struct SdlGpuRenderer : HwRenderer {
    SDL_GPUDevice* dev;
    bool ok = false;                     // everything a frame needs was made (else battles can't be drawn here)
    std::map<std::string, SDL_GPUShader*> shaders;
    std::map<u32, SDL_GPUGraphicsPipeline*> pipes; // made when first needed, per target format and sample count
    SDL_GPUSampler* lin = nullptr;
    // rt: what the game's two pictures are drawn in (multisampled with MSAA); copy: as large, with one sample: of a multisampled
    // rt what it shows (shown()), null without MSAA
    SDL_GPUTexture* rt = nullptr, * copy = nullptr;
    bool copy_is_old = true;             // something was drawn into rt since it was resolved into copy
    SDL_GPUTexture* dummy = nullptr;     // for a draw without a picture
    SDL_GPUTexture* back_tex = nullptr;  // the backdrop's picture, with a mip chain
    SDL_GPUSampler* back_smp = nullptr;  // it repeats sideways, seen at a slant
    SDL_GPUSampler* repeat_smp = nullptr, * edge_smp = nullptr; // of the HD look's pictures: those that go on beyond their edges, the others
    SDL_GPUTexture* post = nullptr;      // FXAA output: the displayed area at the internal resolution
    int post_w = 0, post_h = 0;
    // in-between frames (interp.cpp) are drawn into irt, multisampled like rt; irt_res is then its resolved picture
    SDL_GPUTexture* irt = nullptr, * irt_res = nullptr;
    int irt_w = 0, irt_h = 0, irt_ms = 0;
    // uploads: rings of transfer buffers, written at increasing offsets, cycled (a fresh buffer while the GPU may
    // still read the old one) when full; the vertex buffer follows its ring offset for offset
    struct Ring { SDL_GPUTransferBuffer* tb = nullptr; Uint32 cur = 0, size = RING; };
    Ring vring, uring;
    SDL_GPUBuffer* vbuf = nullptr;
    SDL_GPUBuffer* card_points[HdCard::PAGES] = {}, * card_corners[HdCard::PAGES] = {}; // the HD ground (hd_card.h): its points, the
    SDL_GPUBuffer* card_tris = nullptr;  // corners of their triangles, and the game's triangles in this batch
    Ring card_ring;
    SDL_GPUBuffer* model_buf = nullptr;  // card.models, following its ring like vbuf
    Ring model_ring;
    struct Body { SDL_GPUBuffer* points, * corners; u32 line, first, n; };
    std::map<u32, Body> card_bodies;     // by hd_buddy_pic(); n 0: no memory for it
    struct Solid { SDL_GPUBuffer* points = nullptr, * order = nullptr; size_t room = 0, order_room = 0; u32 made = 0; SDL_GPUTexture* picture = nullptr; bool repeats = false; u64 bytes = 0; u32 batch = 0; }; // bytes: counted in solid_bytes; batch: the last one that asked for it
    std::map<u32, Solid> card_solids;    // by HdSolid::id
    std::map<Picture, SDL_GPUTexture*> card_pictures; // of hd_pictured(), as long as somebody else has them too; null: no memory for it
    SDL_GPUBuffer* order_buf = nullptr;  // card.order, following its ring like vbuf
    Ring order_ring;
    // The depth buffer of the HD look, as large and with as many samples as the target it goes with: [0] rt's, [1] irt's. Things
    // are drawn in the game's order as before, but each only where nothing nearer is; what is one thing (GpuDrawState::hd_thing)
    // goes into the buffer when all of it is drawn, so its own faces and the layers painted on them cover one another as before.
    // TB_HD_DEPTH=0 (test aid): none, everything is drawn over what is there.
    SDL_GPUTexture* depth[2] = {};
    bool depth_new[2] = {};              // to be emptied by the next pass
    bool depth_tried = false;            // for rt: not again at every view when there is none
    SDL_GPUTextureFormat depth_fmt = SDL_GPU_TEXTUREFORMAT_INVALID;

    SdlGpuRenderer() : dev(sdl_gpu()) {
        for (const ProgDesc& p : k_progs)
            for (const char* name : {p.vs, p.ps})
                if (!shaders.count(name) && !(shaders[name] = sdl_shader(name))) return;
        SDL_GPUSamplerCreateInfo si = {};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.max_lod = 1000;
        lin = SDL_CreateGPUSampler(dev, &si);
        SDL_GPUTransferBufferCreateInfo ti = {};
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = RING;
        vring.tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        uring.tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        SDL_GPUBufferCreateInfo bi = {};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = RING;
        vbuf = SDL_CreateGPUBuffer(dev, &bi);
        dummy = make_texture(1, 1, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
        if (!lin || !vring.tb || !uring.tb || !vbuf || !dummy) {
            plog("gpu: renderer resources: %s\n", SDL_GetError());
            return;
        }
        clear(dummy);
        // the pipelines of every frame now, so a driver that cannot make them is caught before the game starts
        if (!pipe(P_MAIN, 0, RGBA8, 1) || !pipe(P_FILL, 0, RGBA8, 1)) return;
        create_targets(render_scale(), aa_samples(settings_aa(g_settings)));
        ok = true;
    }

    ~SdlGpuRenderer() override {
        for (auto& p : pipes) if (p.second) SDL_ReleaseGPUGraphicsPipeline(dev, p.second);
        for (auto& s : shaders) if (s.second) SDL_ReleaseGPUShader(dev, s.second);
        for (SDL_GPUTexture* t : {rt, copy, dummy, post, irt, irt_res, back_tex, depth[0], depth[1]})
            if (t) SDL_ReleaseGPUTexture(dev, t);
        for (u32 k = 0; k < HdCard::PAGES; k++) for (SDL_GPUBuffer* b : {card_points[k], card_corners[k]}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (const auto& b : card_bodies) for (SDL_GPUBuffer* x : {b.second.points, b.second.corners}) if (x) SDL_ReleaseGPUBuffer(dev, x);
        for (const auto& b : card_solids) for (SDL_GPUBuffer* x : {b.second.points, b.second.order}) if (x) SDL_ReleaseGPUBuffer(dev, x);
        for (const auto& b : card_solids) if (b.second.picture) SDL_ReleaseGPUTexture(dev, b.second.picture);
        for (const auto& p : card_pictures) if (p.second) SDL_ReleaseGPUTexture(dev, p.second);
        for (SDL_GPUBuffer* b : {card_tris, model_buf, order_buf}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (SDL_GPUTransferBuffer* b : {vring.tb, uring.tb, card_ring.tb, model_ring.tb, order_ring.tb}) if (b) SDL_ReleaseGPUTransferBuffer(dev, b);
        if (vbuf) SDL_ReleaseGPUBuffer(dev, vbuf);
        for (SDL_GPUSampler* m : {lin, back_smp, repeat_smp, edge_smp}) if (m) SDL_ReleaseGPUSampler(dev, m);
    }

    // ------------------------------------------------------------ SDL GPU helpers
    SDL_GPUTexture* make_texture(int w, int h, SDL_GPUTextureFormat fmt, int ms, SDL_GPUTextureUsageFlags usage, int levels = 1) {
        SDL_GPUTextureCreateInfo ti = {};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = fmt;
        ti.usage = usage;
        ti.width = (Uint32)w;
        ti.height = (Uint32)h;
        ti.layer_count_or_depth = 1;
        ti.num_levels = (Uint32)levels;
        ti.sample_count = sample_count(ms);
        return SDL_CreateGPUTexture(dev, &ti);
    }

    static void release(SDL_GPUDevice* d, SDL_GPUTexture*& t) { if (t) SDL_ReleaseGPUTexture(d, t); t = nullptr; }

    // pipe()'s blends beyond gpu_hw.h's, for what is half seen through (draw_half_seen)
    static constexpr int MARKED = BLEND_TIMES + 2, HALF_SEEN = BLEND_TIMES + 3;
    SDL_GPUGraphicsPipeline* pipe(int prog, int blend, SDL_GPUTextureFormat fmt, int ms, Deep deep = NO_DEPTH, Faces faces = ALL_FACES) {
        const u32 key = (u32)prog | (u32)blend << 5 | (u32)fmt << 9 | (u32)ms << 24 | (u32)deep << 28 | (u32)faces << 30;
        auto it = pipes.find(key);
        if (it != pipes.end()) return it->second;
        const ProgDesc& p = k_progs[prog];
        SDL_GPUColorTargetDescription ct = {};
        ct.format = fmt;
        if (blend == MARKED) {
            ct.blend_state.enable_color_write_mask = true;
            ct.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_A;
        } else if (blend > 0) { // blend - 1: an HdMix (the shader scales what is drawn), or BLEND_TIMES
            ct.blend_state.enable_blend = true;
            const bool times = blend - 1 == BLEND_TIMES, half = blend == HALF_SEEN;
            ct.blend_state.src_color_blendfactor = half ? SDL_GPU_BLENDFACTOR_DST_ALPHA : times ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_ONE;
            ct.blend_state.dst_color_blendfactor = half ? SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA : times ? SDL_GPU_BLENDFACTOR_SRC_COLOR : SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
            ct.blend_state.color_blend_op = blend - 1 == MIX_TAKE_AWAY ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT : SDL_GPU_BLENDOP_ADD;
            ct.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            ct.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            ct.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        if (deep == DEPTH_ONLY) ct.blend_state.enable_color_write_mask = true; // color_write_mask: 0
        const SDL_GPUVertexBufferDescription vbd = {0, sizeof(HwVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        const SDL_GPUVertexAttribute va[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0},       // POSITION
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 12}, // COLOR
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 16},      // TEXCOORD
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, 24},        // CELL
        };
        const SDL_GPUVertexBufferDescription gbd[] = {{0, sizeof(HdPoint), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0},
                                                      {1, sizeof(HdCard::Tri), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
        const SDL_GPUVertexElementFormat f3 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        const SDL_GPUVertexAttribute ga[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0},       // POSITION
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, 8},       // COLOR
            {2, 1, f3, 0}, {3, 1, f3, 12}, {4, 1, f3, 24},       // CORNER
            {5, 1, f3, 36}, {6, 1, f3, 48}, {7, 1, f3, 60},      // BURNT
            {8, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, 72},        // HOW
        };
        const SDL_GPUVertexBufferDescription tbd = {0, sizeof(HdCard::Tri), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0};
        const SDL_GPUVertexAttribute ta[] = {{0, 0, f3, 0}, {1, 0, f3, 12}, {2, 0, f3, 24}}; // CORNER
        const SDL_GPUVertexBufferDescription mbd = {0, sizeof(HdVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, bbd = {0, sizeof(HdBodyPoint), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        const SDL_GPUVertexAttribute ma[] = {{0, 0, f3, 0}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 12}}; // POSITION, COLOR
        const SDL_GPUVertexAttribute ba[] = {
            {0, 0, f3, 0},                                       // POSITION
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 12}, // NORMAL
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 20}, // FACE
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, 28},      // COLOR
        };
        SDL_GPUGraphicsPipelineCreateInfo pi = {};
        pi.vertex_shader = shaders[p.vs];
        pi.fragment_shader = shaders[p.ps];
        if (p.vertices) {
            pi.vertex_input_state.vertex_buffer_descriptions = &vbd;
            pi.vertex_input_state.num_vertex_buffers = 1;
            pi.vertex_input_state.vertex_attributes = va;
            pi.vertex_input_state.num_vertex_attributes = 4;
        }
        if (prog == P_DEEP_WHOLE) {
            pi.vertex_input_state.vertex_buffer_descriptions = &tbd;
            pi.vertex_input_state.vertex_attributes = ta;
            pi.vertex_input_state.num_vertex_attributes = 3;
        } else if (prog == P_GROUND || prog == P_DEEP_GROUND) {
            pi.vertex_input_state.vertex_buffer_descriptions = gbd;
            pi.vertex_input_state.num_vertex_buffers = 2;
            pi.vertex_input_state.vertex_attributes = ga;
            pi.vertex_input_state.num_vertex_attributes = 9;
        } else if (prog >= P_MODEL && prog != P_BARE) {
            const bool body = prog >= P_BODY && prog != P_DEEP_MODEL; // a body's or a solid's points
            pi.vertex_input_state.vertex_buffer_descriptions = body ? &bbd : &mbd;
            pi.vertex_input_state.vertex_attributes = body ? ba : ma;
            pi.vertex_input_state.num_vertex_attributes = body ? 4 : 2;
        }
        pi.primitive_type = p.prim;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.cull_mode = faces == ALL_FACES ? SDL_GPU_CULLMODE_NONE : faces == CLOCKWISE_FACES ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_BACK;
        pi.rasterizer_state.enable_depth_clip = !sdl_card_abilities().depth_clamp;
        pi.multisample_state.sample_count = sample_count(ms);
        pi.target_info.color_target_descriptions = &ct;
        pi.target_info.num_color_targets = 1;
        if (deep) {
            pi.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER_OR_EQUAL; // nearer is more (gpu.hlsl's DEEP)
            pi.depth_stencil_state.enable_depth_test = true;
            pi.depth_stencil_state.enable_depth_write = deep != DEPTH_TEST;
            pi.target_info.depth_stencil_format = depth_fmt;
            pi.target_info.has_depth_stencil_target = true;
        }
        SDL_GPUGraphicsPipeline* g = SDL_CreateGPUGraphicsPipeline(dev, &pi);
        if (!g) plog("gpu: pipeline %s + %s, %d samples: %s\n", p.vs, p.ps, ms, SDL_GetError());
        pipes[key] = g; // a failure too: not tried again at every draw
        return g;
    }

    SDL_GPURenderPass* begin(SDL_GPUTexture* target, SDL_GPULoadOp load = SDL_GPU_LOADOP_LOAD) {
        copy_is_old = copy_is_old || target == rt;
        SDL_GPUColorTargetInfo ct = {};
        ct.texture = target;
        ct.load_op = load;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        return SDL_BeginGPURenderPass(sdl_cmd(), &ct, 1, nullptr);
    }

    // into target() with its depth buffer
    SDL_GPURenderPass* begin_deep() {
        copy_is_old = copy_is_old || !redirect;
        SDL_GPUColorTargetInfo ct = {};
        ct.texture = target();
        ct.load_op = SDL_GPU_LOADOP_LOAD;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPUDepthStencilTargetInfo dt = {};
        dt.texture = depth[redirect]; // clear_depth: 0, as far as can be
        dt.load_op = depth_new[redirect] ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
        dt.store_op = SDL_GPU_STOREOP_STORE;
        dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
        dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        depth_new[redirect] = false;
        return SDL_BeginGPURenderPass(sdl_cmd(), &ct, 1, &dt);
    }

    void clear(SDL_GPUTexture* t) {
        if (SDL_GPURenderPass* rp = begin(t, SDL_GPU_LOADOP_CLEAR)) SDL_EndGPURenderPass(rp); // clear_color 0, 0, 0, 0
    }

    // a multisampled texture's average per pixel into a single-sample one (all of it)
    void resolve(SDL_GPUTexture* ms_tex, SDL_GPUTexture* into) {
        SDL_GPUColorTargetInfo ct = {};
        ct.texture = ms_tex;
        ct.load_op = SDL_GPU_LOADOP_LOAD;
        ct.store_op = SDL_GPU_STOREOP_RESOLVE_AND_STORE;
        ct.resolve_texture = into;
        if (SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(sdl_cmd(), &ct, 1, nullptr)) SDL_EndGPURenderPass(rp);
    }

    // the texture that the shader reads (it has one place for it), and how; null: none
    void bind(SDL_GPURenderPass* rp, SDL_GPUTexture* texture, SDL_GPUSampler* sampler = nullptr) {
        const SDL_GPUTextureSamplerBinding b = {texture ? texture : dummy, texture && sampler ? sampler : lin};
        SDL_BindGPUFragmentSamplers(rp, 0, &b, 1);
    }

    void push(const DrawCB& c) {
        SDL_GPUCommandBuffer* cmd = sdl_cmd();
        SDL_PushGPUVertexUniformData(cmd, 0, &c, sizeof c);
        SDL_PushGPUFragmentUniformData(cmd, 0, &c, sizeof c);
    }

    // n bytes into a ring, 16-byte aligned; cycled = it started over in a fresh buffer
    bool stage(Ring& r, const void* data, Uint32 n, Uint32& off, bool& cycled) {
        if (n == 0 || n > r.size) return false;
        cycled = r.cur + n > r.size;
        if (cycled) r.cur = 0;
        u8* p = (u8*)SDL_MapGPUTransferBuffer(dev, r.tb, cycled);
        if (!p) { log_once("gpu map", "gpu: transfer buffer not mapped (%s)\n", SDL_GetError()); return false; }
        memcpy(p + r.cur, data, n);
        SDL_UnmapGPUTransferBuffer(dev, r.tb);
        off = r.cur;
        r.cur = (r.cur + n + 15) & ~15u;
        return true;
    }

    // native pixels (pixels_per_row wide in memory) into a region of a texture
    void upload(SDL_GPUTexture* t, int x, int y, int w, int h, const void* px, int pixels_per_row, int bpp) {
        Uint32 off;
        bool cycled;
        if (!stage(uring, px, (Uint32)(pixels_per_row * (h - 1) + w) * bpp, off, cycled)) return;
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        SDL_GPUTextureTransferInfo src = {};
        src.transfer_buffer = uring.tb;
        src.offset = off;
        src.pixels_per_row = (Uint32)pixels_per_row;
        src.rows_per_layer = (Uint32)h;
        SDL_GPUTextureRegion dst = {};
        dst.texture = t;
        dst.x = (Uint32)x;
        dst.y = (Uint32)y;
        dst.w = (Uint32)w;
        dst.h = (Uint32)h;
        dst.d = 1;
        SDL_UploadToGPUTexture(cp, &src, &dst, false);
        SDL_EndGPUCopyPass(cp);
    }

    SDL_GPUTexture* target() const { return redirect ? irt : rt; }
    void target_size(int& w, int& h) const { w = redirect ? irt_w : TARGET_WIDE * S; h = redirect ? irt_h : TARGET_HIGH * S; }

    // into rt (or irt): the game's dots through the shifted viewport, the scissor in target pixels. from, to: what of
    // the depth buffer's range is used
    bool target_view(SDL_GPURenderPass* rp, int x0, int y0, int x1, int y1, float from = 0, float to = 1) {
        int tw, th;
        target_size(tw, th);
        SDL_Rect sc;
        if (!clip(x0, y0, x1, y1, tw, th, sc)) return false;
        const SDL_GPUViewport vp = {(float)-tox, (float)-toy, (float)(SHADERS_WIDE * S), (float)(SHADERS_HIGH * S), from, to};
        SDL_SetGPUViewport(rp, &vp);
        SDL_SetGPUScissor(rp, &sc);
        return true;
    }

    // ------------------------------------------------------------ the HD look's depth buffer
    static float deep_from(HdDeep d) { return d ? 0.f : 1.f; }  // DEEP_OFF: before everything
    // ... a little less while it is tested: its own squares and what is painted on them never hide one another
    static bool is_ground(int thing) { return thing == DEEP_GROUND || thing == DEEP_ON_GROUND; }
    static float deep_to(HdDeep d, int thing, Deep how) { return !d || !is_ground(thing) ? 1.f : how == DEPTH_ONLY ? GROUND_BACK : GROUND_BACK * 1.003f; }

    bool depth_wanted() { // and this card can: sets depth_fmt
        static const bool on = [] { const char* e = getenv("TB_HD_DEPTH"); return !e || *e != '0'; }();
        if (!on) return false;
        depth_fmt = SDL_GPU_TEXTUREFORMAT_INVALID;
        for (SDL_GPUTextureFormat f : {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM})
            if (!depth_fmt && SDL_GPUTextureSupportsFormat(dev, f, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) &&
                SDL_GPUTextureSupportsSampleCount(dev, f, sample_count(MS))) depth_fmt = f;
        return depth_fmt != SDL_GPU_TEXTUREFORMAT_INVALID;
    }

    bool hd_textured() override { return HdCard::on() && (depth[0] || (!depth_tried && depth_wanted())); }
    bool hd_painted() override { return HdCard::on(); }
    bool hd_view() override {
        flush();
        SDL_GPUTexture*& t = depth[redirect];
        if (!t) {
            if (!redirect && depth_tried) return false;
            if (!redirect) depth_tried = true;
            int w, h;
            target_size(w, h);
            if (!depth_wanted() || !(t = make_texture(w, h, depth_fmt, MS, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))) {
                log_once("gpu depth", "hardware renderer: no depth buffer for the HD look\n");
                return false;
            }
        }
        depth_new[redirect] = true;
        return true;
    }

    // ------------------------------------------------------------ targets
    // The video memory this process may use, in bytes; 0: not known. TB_GPU_BUDGET_MB (test aid): what a small card gets
    static double memory_budget() {
        const char* forced = getenv("TB_GPU_BUDGET_MB");
        return forced && atoi(forced) > 0 ? atoi(forced) * 1048576.0 : sdl_vram_budget();
    }
    u64 hd_memory() override {
        const double MB = 1048576, SHARE = 0.3, LEAST = 192 * MB, MOST = 1536 * MB, NOT_KNOWN = 640 * MB;
        static const u64 bytes = [&] {
            if (const char* forced = getenv("TB_HD_MEMORY_MB")) return (u64)(atof(forced) * MB); // test aid
            const double budget = memory_budget();
            return (u64)(budget > 0 ? std::clamp(budget * SHARE, LEAST, MOST) : NOT_KNOWN);
        }();
        return bytes;
    }

    void create_targets(int scale, int samples) override {
        release(dev, rt); release(dev, copy); release(dev, irt); release(dev, irt_res); release(dev, depth[0]); release(dev, depth[1]);
        depth_tried = false;
        irt_w = irt_h = irt_ms = 0;
        S = want_s = scale;
        want_ms = samples;
        // samples: as many as asked that the GPU supports, keeping the render target within 512 MB (8x
        // resolution: 4 samples at most)
        const double per_sample = (double)TARGET_WIDE * S * TARGET_HIGH * S * 4;
        MS = samples;
        while (MS > 1 && (per_sample * MS > 512.0 * 1024 * 1024 || !SDL_GPUTextureSupportsSampleCount(dev, RGBA8, sample_count(MS)))) MS /= 2;
        // and all of them within 40% of the video memory this process may use (the rest: the game's other textures, the
        // screen, other programs): fewer samples first, then a lower resolution
        const double budget = memory_budget(), most = budget * 0.4;
        // rt, copy and the HD look's depth buffer, and later the same for irt, a picture of 640 x 256
        auto bytes = [&] { return (double)TARGET_WIDE * S * TARGET_HIGH * S * 4 * (MS + (MS > 1 ? 1 : 0) + (depth_wanted() ? MS : 0)) * 1.3125; };
        if (budget > 0) {
            while (MS > 1 && bytes() > most) MS /= 2;
            while (S > 1 && bytes() > most) S--;
            plog("hardware renderer: video memory budget %.0f MB, render targets up to %.0f MB\n", budget / 1048576, most / 1048576);
        }
        // multisampled: SDL samples only its resolved copy
        auto make_rt = [&] { return make_texture(TARGET_WIDE * S, TARGET_HIGH * S, RGBA8, MS, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (MS == 1 ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0)); };
        auto make_copy = [&] { return make_texture(TARGET_WIDE * S, TARGET_HIGH * S, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER); };
        while (!(rt = make_rt()) || (MS > 1 && !(copy = make_copy()))) { // out of video memory: fewer samples, then a lower resolution
            release(dev, rt);
            if (MS > 1) MS /= 2;
            else if (S > 1) S--;
            else graphics_end(EXIT_NO_GRAPHICS, "no video memory for even the smallest picture (%s)", SDL_GetError());
        }
        clear(rt);
        copy_is_old = true;
        char asked[40] = "";
        if (S < scale) snprintf(asked, sizeof asked, " (%dx asked: video memory)", scale);
        if (MS > 1) plog("hardware renderer: %dx internal resolution%s (%dx%d), %d samples%s\n", S, asked, TARGET_WIDE * S, TARGET_HIGH * S, MS,
                         MS < samples ? " (fewer than asked: GPU or memory)" : "");
        else plog("hardware renderer: %dx internal resolution%s (%dx%d)\n", S, asked, TARGET_WIDE * S, TARGET_HIGH * S);
        make_pipes();
    }

    // The resolution or the samples have changed: the old picture stays on the screen until a new one is drawn
    void move_targets(int scale, int samples) override {
        SDL_GPUTexture* const old = shown();
        (old == rt ? rt : copy) = nullptr;       // create_targets() lets go of the others
        create_targets(scale, samples);
        SDL_GPUGraphicsPipeline* p = pipe(P_TAKE_OVER, 0, RGBA8, MS);
        if (SDL_GPURenderPass* rp = p ? begin(rt) : nullptr) {
            SDL_BindGPUGraphicsPipeline(rp, p);
            push(make_cb(1.0f));
            bind(rp, old);
            SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
            SDL_EndGPURenderPass(rp);
        }
        SDL_ReleaseGPUTexture(dev, old);         // SDL keeps it as long as it is in use
    }

    // Every pipeline a battle can need with these samples, now: a driver takes up to a tenth of a second for one, which was a
    // picture late in the middle of a battle when the first thing of its kind came (a shot, an explosion, smoke)
    void make_pipes() {
        const Uint64 t0 = SDL_GetTicksNS();
        const size_t had = pipes.size();
        const int blends = 2 + BLEND_TIMES;
        for (int b = 0; b < blends; b++) pipe(P_MAIN, b, RGBA8, MS); // opaque, HdMix's, BLEND_TIMES
        pipe(P_FILL, 0, RGBA8, MS);
        if (MS > 1) pipe(P_COPY_FULL, 0, RGBA8, MS);
        for (int b = 0; b < blends; b++) pipe(P_MODEL, b, RGBA8, MS);
        for (int b = 0; b <= BLEND_TIMES; b++) pipe(P_PICTURE, b, RGBA8, MS); // opaque and HdMix's
        for (int p : {P_GROUND, P_BODY, P_SOLID}) pipe(p, 0, RGBA8, MS);
        if (depth_wanted()) {
            for (int b = 0; b < blends; b++) for (int p : {P_MAIN, P_MODEL}) pipe(p, b, RGBA8, MS, DEPTH_TEST);
            for (int b = 0; b <= BLEND_TIMES; b++) pipe(P_PICTURE, b, RGBA8, MS, DEPTH_TEST);
            for (int p : {P_GROUND, P_BODY, P_SOLID}) pipe(p, 0, RGBA8, MS, DEPTH_TEST);
            for (int p : {(int)P_MAIN, (int)P_PICTURE, (int)P_DEEP_GROUND, (int)P_DEEP_MODEL, (int)P_DEEP_BODY, (int)P_DEEP_SOLID, (int)P_DEEP_WHOLE}) pipe(p, 0, RGBA8, MS, DEPTH_ONLY);
            pipe(P_TEXTURED, 0, RGBA8, MS, DEPTH_BOTH);
            pipe(P_SOLID, 0, RGBA8, MS, DEPTH_BOTH, CLOCKWISE_FACES);
            for (int p : {P_DEEP_MODEL, P_DEEP_BODY, P_DEEP_SOLID}) pipe(p, MARKED, RGBA8, MS, DEPTH_TEST);
            for (int p : {P_MODEL, P_BODY, P_SOLID, P_TEXTURED}) pipe(p, HALF_SEEN, RGBA8, MS, DEPTH_TEST);
            pipe(P_SOLID, HALF_SEEN, RGBA8, MS, DEPTH_TEST, CLOCKWISE_FACES);
            pipe(P_SOLID, 0, RGBA8, MS, DEPTH_ONLY, CLOCKWISE_FACES);
            pipe(P_TEXTURED, 0, RGBA8, MS, DEPTH_ONLY);
        }
        if (settings_aa(g_settings) == AA_FXAA) pipe(P_FXAA, 0, RGBA8, 1);
        if (pipes.size() != had) plog("gpu: %d pipelines in %d ms\n", (int)(pipes.size() - had), (int)((SDL_GetTicksNS() - t0) / 1000000));
    }

    // what rt shows, with one sample
    SDL_GPUTexture* shown() {
        if (MS == 1) return rt;
        if (copy_is_old) resolve(rt, copy); // the whole target: SDL resolves render passes, not regions
        copy_is_old = false;
        return copy;
    }

    // ------------------------------------------------------------ pictures
    bool hd_back_picture(const u32* rgba, int w, int h) override {
        static int had_w, had_h; // another map's picture goes into the same texture
        if (back_tex && (w != had_w || h != had_h)) { flush(); SDL_ReleaseGPUTexture(dev, back_tex); back_tex = nullptr; } // SDL keeps it as long as it is in use
        had_w = w; had_h = h;
        if (!back_smp) back_smp = picture_sampler(SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
        if (!back_tex) back_tex = make_picture(w, h);
        if (!back_smp || !back_tex) { plog("hd backdrop: %s\n", SDL_GetError()); return false; }
        fill_picture(back_tex, rgba, w, h);
        return true;
    }

    // a picture of the HD look's own, with a mip chain: its texture, what is in it, and how it is read
    SDL_GPUTexture* make_picture(int w, int h) {
        int levels = 1;
        while ((std::max(w, h) >> levels) > 0) levels++;
        return make_texture(w, h, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, levels);
    }
    void fill_picture(SDL_GPUTexture* t, const u32* rgba, int w, int h) {
        const int rows = std::max(1, (int)(RING / 2 / ((Uint32)w * 4))); // in pieces that fit the upload ring
        for (int r = 0; r < h; r += rows) upload(t, 0, r, w, std::min(rows, h - r), rgba + (size_t)r * w, w, 4);
        SDL_GenerateMipmapsForGPUTexture(sdl_cmd(), t);
    }
    SDL_GPUSampler* picture_sampler(SDL_GPUSamplerAddressMode across, SDL_GPUSamplerAddressMode down) {
        SDL_GPUSamplerCreateInfo si = {};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.address_mode_u = across;
        si.address_mode_v = si.address_mode_w = down;
        si.enable_anisotropy = sdl_card_abilities().anisotropy;
        si.max_anisotropy = 8;
        si.max_lod = 1000;
        return SDL_CreateGPUSampler(dev, &si);
    }

    // a picture of the HD look's (hd_textured.h) put on the card, when what shows it is first drawn. null: no memory for it
    SDL_GPUTexture* picture_on_card(const HdPicture& picture) {
        if (!repeat_smp) repeat_smp = picture_sampler(SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
        if (!edge_smp) edge_smp = picture_sampler(SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
        SDL_GPUTexture* t = repeat_smp && edge_smp ? make_picture(picture.w, picture.h) : nullptr;
        if (t) fill_picture(t, picture.rgba.data(), picture.w, picture.h);
        else log_once("gpu picture", "hardware renderer: no memory for a picture\n");
        return t;
    }

    void card_picture(const Picture& picture) override {
        const auto [there, is_new] = card_pictures.insert({picture, nullptr});
        if (is_new) there->second = picture_on_card(*picture);
    }
    // Those that nobody but the card has any more: the battle they are of is over
    void forget_pictures() {
        for (auto its = card_pictures.begin(); its != card_pictures.end();) {
            if (its->first.use_count() > 1) { ++its; continue; }
            if (its->second) SDL_ReleaseGPUTexture(dev, its->second); // SDL keeps it as long as it is in use
            its = card_pictures.erase(its);
        }
    }
    void next_frame() override {
        HwRenderer::next_frame();
        forget_pictures();
    }

    // ------------------------------------------------------------ batching
    bool joins() const override { return true; } // a pass of its own for every change of blending costs more than what it draws
    void draw_run(SDL_GPURenderPass* rp, const Run& run, Uint32 off, Uint32 from, Uint32 n, Deep deep, int half = 0) {
        if (!target_view(rp, run.scissor.x0, run.scissor.y0, run.scissor.x1, run.scissor.y1, deep_from(run.deep), deep_to(run.deep, run.thing, deep))) return;
        const float source = blend_source(run.mode, run.over), to = blend_target(run.mode, run.over);
        const Prog prog = half == MARKED ? P_BARE : run.picture ? P_PICTURE : P_MAIN;
        if (deep == DEPTH_ONLY && run.mixed) return;
        SDL_GPUGraphicsPipeline* p = pipe(prog, half ? half : run.mixed ? 1 + run.mode : 0, RGBA8, MS, deep);
        if (!p) return;
        SDL_BindGPUGraphicsPipeline(rp, p);
        const SDL_GPUBufferBinding vb = {vbuf, off};
        SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
        if (run.picture) bind(rp, card_pictures[run.picture], run.picture->repeats ? repeat_smp : edge_smp);
        else bind(rp, batch_back ? back_tex : nullptr, back_smp);
        if (run.mixed) SDL_SetGPUBlendConstants(rp, SDL_FColor{to, to, to, 1.0f});
        push(half == MARKED ? mark() : make_cb(run.mixed ? source : 1.0f));
        SDL_DrawGPUPrimitives(rp, n, 1, from, 0);
    }

    // ------------------------------------------------------------ the HD ground from the card's memory (hd_card.h)
    bool card_make(bool) override {
        SDL_GPUBuffer*& points = card_points[card.count()], *& corners = card_corners[card.count()];
        SDL_GPUBufferCreateInfo bi = {};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        if (!card_tris) {
            bi.size = card_ring.size = (Uint32)(HdCard::TRIS * sizeof(HdCard::Tri) * 2);
            SDL_GPUTransferBufferCreateInfo ti = {};
            ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            ti.size = bi.size;
            card_tris = SDL_CreateGPUBuffer(dev, &bi);
            card_ring.tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        }
        bi.size = HdCard::POINTS * (Uint32)sizeof(HdPoint);
        points = SDL_CreateGPUBuffer(dev, &bi);
        bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
        bi.size = HdCard::POINTS * 3 * (Uint32)sizeof(u16);
        corners = SDL_CreateGPUBuffer(dev, &bi);
        return card_tris && card_ring.tb && points && corners && pipe(P_GROUND, 0, RGBA8, MS);
    }

    void to_buffer(SDL_GPUBuffer* b, Uint32 at, const void* data, size_t n) { // after what was drawn so far, which may still read what is there
        for (size_t done = 0; done < n;) {
            const Uint32 part = (Uint32)std::min(n - done, (size_t)RING / 2);
            Uint32 off;
            bool cycled;
            if (!stage(uring, (const u8*)data + done, part, off, cycled)) return;
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
            const SDL_GPUTransferBufferLocation src = {uring.tb, off};
            const SDL_GPUBufferRegion dst = {b, at + (Uint32)done, part};
            SDL_UploadToGPUBuffer(cp, &src, &dst, false);
            SDL_EndGPUCopyPass(cp);
            done += part;
        }
    }

    bool card_models() override {
        return ring_made(model_ring, model_buf, SDL_GPU_BUFFERUSAGE_VERTEX, HdCard::MODELS * sizeof(HdVertex) * 2);
    }

    bool ring_made(Ring& r, SDL_GPUBuffer*& b, SDL_GPUBufferUsageFlags use, size_t bytes) { // a ring and the buffer that follows it, made once
        if (r.tb || b) return r.tb && b; // or tried before
        SDL_GPUBufferCreateInfo bi = {};
        bi.usage = use;
        bi.size = r.size = (Uint32)bytes;
        SDL_GPUTransferBufferCreateInfo ti = {};
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        ti.size = bi.size;
        b = SDL_CreateGPUBuffer(dev, &bi);
        r.tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        return r.tb && b;
    }

    bool card_solid(const HdSolid& s) override {
        Solid& b = card_solids[s.id];
        b.batch = card.now();
        if (b.made == s.made && s.changed.empty()) return b.points && (!s.picture || b.picture);
        if (!ring_made(order_ring, order_buf, SDL_GPU_BUFFERUSAGE_INDEX, HdCard::ORDER * sizeof(u16) * 2) || !pipe(P_SOLID, 0, RGBA8, MS)) return false;
        if (b.made != s.made) {
            b.made = s.made;
            if (s.picture && !b.picture) { b.picture = picture_on_card(*s.picture); b.repeats = s.picture->repeats; }
            s.changed.assign(1, {0, (u32)s.points.size()});
            SDL_GPUBufferCreateInfo bi = {};
            if (!b.points || b.room < s.points.size()) {
                if (b.points) SDL_ReleaseGPUBuffer(dev, b.points); // SDL keeps it as long as it is in use
                b.room = s.points.size();
                bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
                bi.size = (Uint32)(b.room * sizeof(HdBodyPoint));
                b.points = SDL_CreateGPUBuffer(dev, &bi);
            }
            if (!s.order.empty()) {
                if (!b.order || b.order_room < s.order.size()) {
                    if (b.order) SDL_ReleaseGPUBuffer(dev, b.order);
                    b.order_room = s.order.size();
                    bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
                    bi.size = (Uint32)(b.order_room * sizeof(u32));
                    b.order = SDL_CreateGPUBuffer(dev, &bi);
                }
                if (!b.order && b.points) { SDL_ReleaseGPUBuffer(dev, b.points); b.points = nullptr; }
                if (b.order) to_buffer(b.order, 0, s.order.data(), s.order.size() * sizeof(u32));
            }
        }
        if (b.points) for (const HdSolid::Part& p : s.changed) to_buffer(b.points, p.from * (Uint32)sizeof(HdBodyPoint), s.points.data() + p.from, p.n * sizeof(HdBodyPoint));
        s.changed.clear();
        if (s.picture) {
            solid_bytes -= b.bytes;
            b.bytes = hd_textured_picture_bytes(s) + b.room * sizeof(HdBodyPoint) + b.order_room * sizeof(u32);
            solid_bytes += b.bytes;
            forget_solids();
        }
        return b.points && (!s.picture || b.picture);
    }

    // Too much memory taken: the models with a picture that were not drawn for longest go. They are put there again when they are next seen.
    void forget_solids() {
        while (card.count() * HdCard::PAGE_BYTES + solid_bytes > hd_memory()) {
            auto oldest = card_solids.end();
            for (auto it = card_solids.begin(); it != card_solids.end(); ++it)
                if (it->second.bytes && it->second.batch != card.now() && (oldest == card_solids.end() || it->second.batch < oldest->second.batch)) oldest = it;
            if (oldest == card_solids.end()) return; // this batch draws them all
            const Solid& b = oldest->second;
            for (SDL_GPUBuffer* x : {b.points, b.order}) if (x) SDL_ReleaseGPUBuffer(dev, x); // SDL keeps it as long as it is in use
            if (b.picture) SDL_ReleaseGPUTexture(dev, b.picture);
            solid_bytes -= b.bytes;
            card_solids.erase(oldest);
        }
    }

    bool card_body(int pic) override {
        const auto it = card_bodies.find((u32)pic);
        if (it != card_bodies.end()) return it->second.n;
        const HdBodyShape& s = hd_buddy_shape(pic);
        Body& b = card_bodies[(u32)pic];
        b = {nullptr, nullptr, s.line, s.first, 0};
        if (s.points.empty()) return false;
        SDL_GPUBufferCreateInfo bi = {};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = (Uint32)(s.points.size() * sizeof(HdBodyPoint));
        b.points = SDL_CreateGPUBuffer(dev, &bi);
        bi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
        std::vector<u16> both = s.corners, back = s.corners; // the other way round behind them, for draw_half_seen()
        turn_round(back.data(), back.size());
        both.insert(both.end(), back.begin(), back.end());
        bi.size = (Uint32)(both.size() * sizeof(u16)); // twice as many: whole pairs
        b.corners = SDL_CreateGPUBuffer(dev, &bi);
        if (!b.points || !b.corners || !pipe(P_BODY, 0, RGBA8, MS)) return false;
        to_buffer(b.points, 0, s.points.data(), s.points.size() * sizeof(HdBodyPoint));
        to_buffer(b.corners, 0, both.data(), both.size() * sizeof(u16));
        b.n = (u32)s.corners.size();
        return true;
    }

    // one batch's part of a buffer that follows its ring; where it is, or ~0u
    Uint32 to_ring(Ring& r, SDL_GPUBuffer* b, const void* data, size_t bytes) {
        Uint32 off;
        bool cycled;
        if (!stage(r, data, (Uint32)bytes, off, cycled)) return ~0u;
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        const SDL_GPUTransferBufferLocation src = {r.tb, off};
        const SDL_GPUBufferRegion dst = {b, off, (Uint32)bytes};
        SDL_UploadToGPUBuffer(cp, &src, &dst, cycled);
        SDL_EndGPUCopyPass(cp);
        return off;
    }

    struct Sent { Uint32 tris = ~0u, models = ~0u, order = ~0u; };
    Sent card_send() { // what this batch's ground and models need, and where they are
        Sent at;
        const HdPoint* p = card.new_points.data();
        const u16* c = card.new_corners.data();
        for (const HdCard::Part& to : card.to_points) { to_buffer(card_points[to.page], to.to * (Uint32)sizeof(HdPoint), p, to.n * sizeof(HdPoint)); p += to.n; }
        for (const HdCard::Part& to : card.to_corners) { to_buffer(card_corners[to.page], to.to * (Uint32)sizeof(u16), c, to.n * sizeof(u16)); c += to.n; }
        card.uploaded();
        if (!card.tris.empty()) at.tris = to_ring(card_ring, card_tris, card.tris.data(), card.tris.size() * sizeof(HdCard::Tri));
        if (!card.models.empty()) at.models = to_ring(model_ring, model_buf, card.models.data(), card.models.size() * sizeof(HdVertex));
        if (!card.order.empty()) {
            card.order.resize((card.order.size() + 1) & ~(size_t)1); // whole pairs: some cards copy no less than 4 bytes
            at.order = to_ring(order_ring, order_buf, card.order.data(), card.order.size() * sizeof(u16));
        }
        return at;
    }

    // A solid with a picture of its own, or the outline of one: by the distance of every point of it, which it leaves in the depth
    // buffer as it is drawn. The outline is its far side, grown. Paint (HdSolid::painted) shows its near side, and leaves the
    // distance to what it is painted on.
    void draw_textured(SDL_GPURenderPass* rp, const HdCard::Draw& d, Deep deep, int half) {
        const Solid& solid = card_solids[d.pic];
        const HdBodySeen& seen = card.bodies[d.body];
        const bool outline = d.own == HdCard::Draw::OWN_OUTLINE, paint = d.own == HdCard::Draw::OWN_PAINT;
        const Faces far_side = mirrored(seen) ? COUNTER_CLOCKWISE_FACES : CLOCKWISE_FACES;
        const Faces near_side = mirrored(seen) ? CLOCKWISE_FACES : COUNTER_CLOCKWISE_FACES;
        const Faces faces = outline ? far_side : paint || d.own == HdCard::Draw::OWN_NEAR_FACES ? near_side : ALL_FACES;
        const Deep how = deep == DEPTH_TEST && d.deep && !paint && !half ? DEPTH_BOTH : deep;
        SDL_GPUGraphicsPipeline* p = half == MARKED ? pipe(P_DEEP_SOLID, MARKED, RGBA8, MS, how) : pipe(outline ? P_SOLID : P_TEXTURED, half, RGBA8, MS, how, faces);
        if (!p || !target_view(rp, d.x0, d.y0, d.x1, d.y1, deep_from(d.deep), deep_to(d.deep, d.thing, how))) return;
        SDL_BindGPUGraphicsPipeline(rp, p);
        bind(rp, solid.picture, solid.repeats ? repeat_smp : edge_smp);
        push(half == MARKED ? mark() : make_cb(1.0f));
        SDL_PushGPUVertexUniformData(sdl_cmd(), 0, &seen, sizeof seen);
        const SDL_GPUBufferBinding points = {solid.points, 0}, order = {solid.order, 0};
        SDL_BindGPUVertexBuffers(rp, 0, &points, 1);
        SDL_BindGPUIndexBuffer(rp, &order, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_DrawGPUIndexedPrimitives(rp, d.n, 1, d.first, 0, 0);
    }
    static bool mirrored(const HdBodySeen& seen) { // the game drew it turned inside out
        const float (&m)[3][4] = seen.m;
        return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]) < 0;
    }

    // some of what the card has of its own
    void card_draw(SDL_GPURenderPass* rp, const Sent& sent, size_t next, size_t until, Deep deep, int half = 0) {
        const HdCard::Draw* was = nullptr;
        bool seen = false, can = false;
        for (; next < until; next++) {
            const HdCard::Draw& d = card.draws[next];
            if (deep == DEPTH_ONLY && (d.deep != DEEP_SOLID || d.mixed || d.own)) continue;
            if (d.own) {
                if (d.fixed) draw_textured(rp, d, deep, half);
                was = nullptr; // what follows sets everything anew
                continue;
            }
            const bool other = !was || was->how != d.how || was->whole != d.whole;
            if (other || was->picture != d.picture || was->mixed != d.mixed || (d.mixed && (was->mode != d.mode || was->over != d.over))) {
                const int prog = deep != DEPTH_ONLY && half != MARKED ? P_GROUND + d.how : d.whole ? P_DEEP_WHOLE : P_DEEP_GROUND + d.how;
                SDL_GPUGraphicsPipeline* p = pipe(prog, half ? half : d.mixed ? 1 + d.mode : 0, RGBA8, MS, deep);
                can = p && (d.how != HdCard::GROUND || sent.tris != ~0u) && (d.how != HdCard::MODEL || sent.models != ~0u);
                if (can) {
                    SDL_BindGPUGraphicsPipeline(rp, p);
                    bind(rp, d.picture ? back_tex : nullptr, back_smp);
                    if (d.mixed) { const float to = blend_target(d.mode, d.over); SDL_SetGPUBlendConstants(rp, SDL_FColor{to, to, to, 1.0f}); }
                    push(half == MARKED ? mark() : make_cb(d.mixed ? blend_source(d.mode, d.over) : 1.0f));
                    if (d.how == HdCard::GROUND || d.how == HdCard::MODEL) {
                        const bool ground = d.how == HdCard::GROUND;
                        const SDL_GPUBufferBinding vb = {ground ? card_tris : model_buf, ground ? sent.tris : sent.models};
                        SDL_BindGPUVertexBuffers(rp, ground && prog != P_DEEP_WHOLE ? 1 : 0, &vb, 1);
                    }
                }
            }
            const HdCard::Draw* const like = other || was->picture != d.picture || was->mixed != d.mixed || was->mode != d.mode || was->over != d.over ? nullptr : was; // push() took the place of its constants
            if (!was || was->x0 != d.x0 || was->y0 != d.y0 || was->x1 != d.x1 || was->y1 != d.y1 || was->deep != d.deep || was->thing != d.thing)
                seen = target_view(rp, d.x0, d.y0, d.x1, d.y1, deep_from(d.deep), deep_to(d.deep, d.thing, deep));
            was = &d;
            if (!can) continue;
            if (deep == DEPTH_ONLY && d.whole) { // the triangles that follow one another at once
                const auto next_to = [&](const HdCard::Draw& e, u32 k) {
                    return e.how == d.how && e.whole && e.deep == d.deep && e.thing == d.thing && e.first == d.first + k && e.x0 == d.x0 && e.y0 == d.y0 && e.x1 == d.x1 && e.y1 == d.y1;
                };
                u32 k = 1;
                while (next + 1 < until && next_to(card.draws[next + 1], k)) { next++; k++; }
                if (seen) SDL_DrawGPUPrimitives(rp, 3, k, 0, d.first);
                continue;
            }
            if (d.how == HdCard::GROUND) {
                if (!like || like->net != d.net) {
                    const HdCard::Shared s = HdCard::shared(d.net);
                    SDL_PushGPUVertexUniformData(sdl_cmd(), 0, &s, sizeof s);
                }
                if (!like || like->what.page != d.what.page) {
                    const SDL_GPUBufferBinding vb = {card_points[d.what.page], 0}, ib = {card_corners[d.what.page], 0};
                    SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
                    SDL_BindGPUIndexBuffer(rp, &ib, SDL_GPU_INDEXELEMENTSIZE_16BIT);
                }
                if (seen) SDL_DrawGPUIndexedPrimitives(rp, d.what.n, 1, d.what.first, (Sint32)d.what.points, d.first);
            } else if (d.how == HdCard::MODEL) {
                if (!like || memcmp(&like->moved, &d.moved, sizeof d.moved)) SDL_PushGPUVertexUniformData(sdl_cmd(), 0, &d.moved, sizeof d.moved);
                if (seen) SDL_DrawGPUPrimitives(rp, d.n, 1, d.first, 0);
            } else if (d.how == HdCard::SOLID) {
                if (!like || like->body != d.body) SDL_PushGPUVertexUniformData(sdl_cmd(), 0, &card.bodies[d.body], sizeof(HdBodySeen));
                if (!d.fixed && sent.order == ~0u) continue;
                const Solid& b = card_solids[d.pic];
                if (!like || like->pic != d.pic || like->fixed != d.fixed) {
                    const SDL_GPUBufferBinding vb = {b.points, 0}, ib = {d.fixed ? b.order : order_buf, d.fixed ? 0 : sent.order};
                    SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
                    SDL_BindGPUIndexBuffer(rp, &ib, d.fixed ? SDL_GPU_INDEXELEMENTSIZE_32BIT : SDL_GPU_INDEXELEMENTSIZE_16BIT);
                }
                if (seen) SDL_DrawGPUIndexedPrimitives(rp, d.n, 1, d.first, 0, 0);
            } else if (seen) {
                const Body& b = card_bodies[d.pic];
                const HdBodySeen& s = card.bodies[d.body];
                const SDL_GPUBufferBinding vb = {b.points, 0}, ib = {b.corners, 0};
                SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
                SDL_BindGPUIndexBuffer(rp, &ib, SDL_GPU_INDEXELEMENTSIZE_16BIT);
                SDL_PushGPUVertexUniformData(sdl_cmd(), 0, &s, sizeof s);
                const u32 from = s.row[3] > 0 ? 0 : b.line, end = s.light[3] > 0 ? b.line + b.first : b.n;
                SDL_DrawGPUIndexedPrimitives(rp, end - from, 1, half == HALF_SEEN ? 2 * b.n - end : from, 0, 0);
            }
        }
    }

    // The batch in its order: vertices of a run, or some of the card's own
    struct Op { bool card; size_t at; Uint32 from, n; HdDeep deep; int thing, half; };
    std::vector<Op> ops;
    size_t card_ops(size_t next, size_t until) { // what of the card's own comes before that vertex of the batch
        for (; next < card.draws.size() && card.draws[next].before <= until; next++) {
            const HdCard::Draw& d = card.draws[next];
            if (!ops.empty() && ops.back().card && ops.back().deep == d.deep && ops.back().thing == d.thing && ops.back().half == d.half) ops.back().n++;
            else ops.push_back({true, next, 0, 1, d.deep, d.thing, d.half});
        }
        return next;
    }

    // What is half seen through, as one (GpuDrawState::hd_half): half of it and half of what is there, but nothing of what is
    // behind its own faces. The target's alpha, which nothing else looks at, says where it is still to be drawn: first a half
    // is put there wherever it will be, then its faces are drawn from the last to the first, each only where no other of them
    // was before (they leave 0). So the target need be neither copied nor read, which would be all of it for every thing.
    DrawCB mark() const {
        static const float half[4] = {0, 0, 0, 0.5f};
        return make_cb(1.0f, nullptr, half);
    }
    template <class Any> static void turn_round(Any* corners, size_t n) { // the last triangle first
        for (size_t a = 0, b = n; a + 6 <= b; a += 3, b -= 3) std::swap_ranges(corners + a, corners + a + 3, corners + b - 3);
    }
    void nearest_first() { // the triangles of all that is half seen in this batch, which come farthest first
        for (const HdCard::Draw& d : card.draws) {
            if (!d.half || d.own) continue;      // own: its faces come in no order
            if (d.how == HdCard::MODEL) turn_round(card.models.data() + d.first, d.n);
            if (d.how == HdCard::SOLID && !d.fixed) turn_round(card.order.data() + d.first, d.n);
        }
        size_t next = 0;
        for (size_t r = 0; r < runs.size(); r++) {
            const size_t end = r + 1 < runs.size() ? runs[r + 1].from : batch.size();
            for (size_t from = runs[r].from, to; from < end; from = to) { // up to the next of the card's own, which is drawn between
                while (next < card.draws.size() && card.draws[next].before <= from) next++;
                to = next < card.draws.size() ? std::min(end, card.draws[next].before) : end;
                if (runs[r].half) turn_round(batch.data() + from, to - from);
            }
        }
    }
    void draw_half_seen(SDL_GPURenderPass* rp, const Sent& sent, Uint32 off, size_t from, size_t until, Deep how) {
        const auto each = [&](const Op& o, auto draw) { if (o.card) for (size_t k = o.at + o.n; k-- > o.at;) draw(k); };
        if (how == DEPTH_TEST) for (size_t i = from; i < until; i++) each(ops[i], [&](size_t k) { // what comes in no order: which of its faces are the nearest
            const HdCard::Draw& d = card.draws[k];
            if (d.own && d.own != HdCard::Draw::OWN_PAINT && d.deep == DEEP_SOLID) draw_textured(rp, d, DEPTH_ONLY, 0);
        });
        for (const int half : {MARKED, HALF_SEEN}) for (size_t i = until; i-- > from;) {
            each(ops[i], [&](size_t k) { card_draw(rp, sent, k, k + 1, how, half); });
            if (!ops[i].card) draw_run(rp, runs[ops[i].at], off, ops[i].from, ops[i].n, how, half);
        }
    }

    void draw_ops(SDL_GPURenderPass* rp, const Sent& sent, Uint32 off, bool deep) {
        auto draw = [&](size_t i, size_t end, Deep how) {
            for (; i < end; i++) {
                const Op& o = ops[i];
                if (o.card) {
                    size_t n = o.n;
                    while (i + 1 < end && ops[i + 1].card && ops[i + 1].at == o.at + n) n += ops[++i].n; // they follow one another
                    card_draw(rp, sent, o.at, o.at + n, how);
                } else if (how != DEPTH_ONLY || (o.deep == DEEP_SOLID && !runs[o.at].mixed)) draw_run(rp, runs[o.at], off, o.from, o.n, how);
            }
        };
        const auto end_of = [&](size_t i, int Op::* same) {
            size_t end = i;
            while (end < ops.size() && ops[end].*same == ops[i].*same) end++;
            return end;
        };
        const Deep how = deep ? DEPTH_TEST : NO_DEPTH;
        for (size_t i = 0, end; i < ops.size(); i = end) { // one thing, then its distance
            if (ops[i].half) {
                end = end_of(i, &Op::half);
                draw_half_seen(rp, sent, off, i, end, how);
                if (deep) draw(i, end, DEPTH_ONLY);
                continue;
            }
            if (!deep) {
                for (end = i; end < ops.size() && !ops[end].half; end++) {}
                draw(i, end, NO_DEPTH);
                continue;
            }
            if (ops[i].thing >= DEEP_BUDDY) { // the game has other things between its parts: all of them where the first is
                const int who = ops[i].thing;
                std::stable_partition(ops.begin() + (std::ptrdiff_t)i, ops.end(), [&](const Op& o) { return o.thing == who; });
            }
            bool solid = false;
            for (end = i; end < ops.size() && ops[end].thing == ops[i].thing; end++) solid = solid || ops[end].deep == DEEP_SOLID;
            draw(i, end, DEPTH_TEST);
            if (solid) draw(i, end, DEPTH_ONLY);
        }
        ops.clear();
    }

    void flush() override {
        hd_wait(); // the ground's shapes still being worked out
        if (batch.empty() && card.draws.empty()) return;
        if (batch.size() > run_from) end_run();
        nearest_first();
        const Sent sent = card_send();
        bool deep = false;
        if (depth[redirect]) {
            for (const Run& r : runs) deep = deep || r.deep;
            for (const HdCard::Draw& d : card.draws) deep = deep || d.deep;
        }
        size_t ground = 0;
        timing_batch(runs.size() + card.draws.size(), batch.size() + card.models.size());
        for (size_t done = 0, first = 0; done < batch.size();) {
            const size_t n = std::min(batch.size() - done, (size_t)VB_CHUNK), start = done;
            Uint32 off;
            bool cycled;
            if (!stage(vring, batch.data() + done, (Uint32)(n * sizeof(HwVertex)), off, cycled)) break;
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
            const SDL_GPUTransferBufferLocation src = {vring.tb, off};
            const SDL_GPUBufferRegion dst = {vbuf, off, (Uint32)(n * sizeof(HwVertex))};
            SDL_UploadToGPUBuffer(cp, &src, &dst, cycled);
            SDL_EndGPUCopyPass(cp);
            done += n;
            SDL_GPURenderPass* rp = deep ? begin_deep() : begin(target());
            if (!rp) continue;
            for (size_t r = first; r < runs.size() && runs[r].from < done; r++) {
                const size_t end = r + 1 < runs.size() ? runs[r + 1].from : batch.size(), a = std::max(start, runs[r].from), b = std::min(done, end);
                if (end <= done) first = r + 1;
                for (size_t c = a; c < b;) { // the ground lies between them, as the game has ordered it
                    ground = card_ops(ground, c);
                    const size_t e = ground < card.draws.size() ? std::min(b, card.draws[ground].before) : b;
                    ops.push_back({false, r, (Uint32)(c - start), (Uint32)(e - c), runs[r].deep, runs[r].thing, runs[r].half});
                    c = e;
                }
            }
            if (done == batch.size()) ground = card_ops(ground, done); // and what comes after them, a buddy's other parts perhaps
            draw_ops(rp, sent, off, deep);
            SDL_EndGPURenderPass(rp);
        }
        if (ground < card.draws.size())
            if (SDL_GPURenderPass* rp = deep ? begin_deep() : begin(target())) {
                card_ops(ground, batch.size());
                draw_ops(rp, sent, 0, deep);
                SDL_EndGPURenderPass(rp);
            }
        card.sent();
        runs.clear();
        run_from = 0;
        batch.clear();
    }

    // ------------------------------------------------------------ a part of the target, all in one colour: w x h of the game's dots at (x, y)
    void fill_rect(int x, int y, int w, int h, const float* col) override {
        SDL_GPUGraphicsPipeline* p = pipe(P_FILL, 0, RGBA8, MS);
        SDL_GPURenderPass* rp = p ? begin(target()) : nullptr;
        if (!rp) return;
        if (target_view(rp, x * S - tox, y * S - toy, (x + w) * S - tox, (y + h) * S - toy)) {
            SDL_BindGPUGraphicsPipeline(rp, p);
            const float r[4] = {(float)(x * S), (float)(y * S), (float)((x + w) * S), (float)((y + h) * S)};
            push(make_cb(1.0f, r, col));
            bind(rp, nullptr);
            SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
        }
        SDL_EndGPURenderPass(rp);
    }

    // ------------------------------------------------------------ in-between frames (interp.cpp)
    bool interp_ready(const DisplayInfo& d) override {
        flush();
        if (targets_stale()) rescale(); // F1/F2/F3: the new resolution or sample count first
        int w = std::min(d.w, TARGET_WIDE - d.x) * S, h = std::min(d.h, TARGET_HIGH - d.y) * S;
        if (w <= 0 || h <= 0) return false;
        if (w != irt_w || h != irt_h || MS != irt_ms) {
            release(dev, irt); release(dev, irt_res); release(dev, depth[1]);
            irt_w = irt_h = irt_ms = 0;
            irt = make_texture(w, h, RGBA8, MS, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (MS == 1 ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0));
            if (!irt) return false;
            if (MS > 1 && !(irt_res = make_texture(w, h, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))) {
                release(dev, irt);
                return false;
            }
            irt_w = w;
            irt_h = h;
            irt_ms = MS;
        }
        return true;
    }

    bool interp_begin(const DisplayInfo& d) override {
        if (!interp_ready(d)) return false;
        // start from the buffer on screen: whatever the frame does not redraw stays as it is
        if (MS > 1) {
            // SDL reads no multisampled texture: from the resolved picture instead (every sample of a pixel its
            // average, which resolves to the same picture)
            SDL_GPUTexture* const on_screen = shown();
            SDL_GPUGraphicsPipeline* p = pipe(P_COPY_FULL, 0, RGBA8, MS);
            if (SDL_GPURenderPass* rp = p ? begin(irt) : nullptr) {
                const SDL_GPUViewport vp = {0, 0, (float)irt_w, (float)irt_h, 0, 1};
                SDL_SetGPUViewport(rp, &vp);
                const SDL_Rect sc = {0, 0, irt_w, irt_h};
                SDL_SetGPUScissor(rp, &sc);
                SDL_BindGPUGraphicsPipeline(rp, p);
                copy_off[0] = d.x * S;
                copy_off[1] = d.y * S;
                push(make_cb(1.0f));
                copy_off[0] = copy_off[1] = 0;
                bind(rp, on_screen);
                SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
                SDL_EndGPURenderPass(rp);
            }
        } else {
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
            const SDL_GPUTextureLocation src = {rt, 0, 0, (Uint32)(d.x * S), (Uint32)(d.y * S), 0}, dst = {irt, 0, 0, 0, 0, 0};
            SDL_CopyGPUTextureToTexture(cp, &src, &dst, (Uint32)irt_w, (Uint32)irt_h, 1, false);
            SDL_EndGPUCopyPass(cp);
        }
        redirect = true;
        tox = d.x * S;
        toy = d.y * S;
        return true;
    }

    void interp_present(const DisplayInfo& d, bool pace) override {
        flush();
        redirect = false;
        tox = toy = 0;
        if (MS > 1) resolve(irt, irt_res);
        show(MS > 1 ? irt_res : irt, 0, 0, irt_w, irt_h, irt_w, irt_h, d, pace);
    }

    // ------------------------------------------------------------ the picture on screen
    // FXAA over w x h pixels at (x, y) of src (tw x th) into `post`; false if it could not
    bool fxaa(SDL_GPUTexture* src, int x, int y, int w, int h, int tw, int th) {
        w = std::min(w, tw - x);
        h = std::min(h, th - y);
        if (w <= 0 || h <= 0) return false;
        if (w != post_w || h != post_h) {
            release(dev, post);
            post_w = post_h = 0;
            if (!(post = make_texture(w, h, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))) return false;
            post_w = w;
            post_h = h;
        }
        SDL_GPUGraphicsPipeline* p = pipe(P_FXAA, 0, RGBA8, 1);
        SDL_GPURenderPass* rp = p ? begin(post, SDL_GPU_LOADOP_DONT_CARE) : nullptr;
        if (!rp) return false;
        const SDL_GPUViewport vp = {0, 0, (float)w, (float)h, 0, 1};
        SDL_SetGPUViewport(rp, &vp);
        const SDL_Rect sc = {0, 0, w, h};
        SDL_SetGPUScissor(rp, &sc);
        SDL_BindGPUGraphicsPipeline(rp, p);
        const float r[4] = {(float)x, (float)y, 1.0f / tw, 1.0f / th};
        const float lim[4] = {(x + 0.5f) / tw, (y + 0.5f) / th, (x + w - 0.5f) / tw, (y + h - 0.5f) / th};
        push(make_cb(1.0f, r, lim));
        bind(rp, src);
        SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
        SDL_EndGPURenderPass(rp);
        return true;
    }

    // show w x h pixels at (x, y) of src (tw x th), through FXAA when it is on; pace = wait for the next vblank
    void show(SDL_GPUTexture* src, int x, int y, int w, int h, int tw, int th, const DisplayInfo& d, bool pace) {
        SDL_GPUTexture* tex = src;
        float u0 = (float)x / tw, v0 = (float)y / th, u1 = (float)(x + w) / tw, v1 = (float)(y + h) / th;
        if (settings_aa(g_settings) == AA_FXAA && fxaa(src, x, y, w, h, tw, th)) {
            tex = post;
            u0 = v0 = 0;
            u1 = v1 = 1;
            w = post_w;
            h = post_h;
        }
        if (pace) sdl_present_texture(tex, w, h, u0, v0, u1, v1, d.h, d.enabled);
        else sdl_show(tex, w, h, u0, v0, u1, v1, d.h, d.enabled);
    }

    void present(const DisplayInfo& d) override {
        flush();
        if (targets_stale()) rescale();
        show(shown(), d.x * S, d.y * S, d.w * S, d.h * S, TARGET_WIDE * S, TARGET_HIGH * S, d, true);
    }
};

Renderer* renderer_create_sdlgpu() {
    if (!sdl_gpu()) return nullptr;
    SdlGpuRenderer* r = new SdlGpuRenderer;
    if (r->ok) return r;
    plog("gpu: no hardware renderer on this GPU\n");
    delete r;
    return nullptr;
}
