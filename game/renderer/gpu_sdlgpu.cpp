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

enum Prog { P_MAIN, P_SAMPLE, P_UPLOAD, P_FILL, P_COPY, P_DOWN, P_GLYPH, P_FXAA, P_COPY_FULL, P_BAKE, P_GROUND, P_GROUND_SAMPLE,
            P_MODEL, P_MODEL_SAMPLE, P_BODY, P_BODY_SAMPLE, P_SOLID, P_SOLID_SAMPLE, // from P_GROUND: as HdCard::How
            P_DEEP_GROUND, P_DEEP_MODEL, P_DEEP_BODY, P_DEEP_SOLID, P_DEEP_WHOLE, P_TEXTURED, P_TEXTURED_SAMPLE, P_COUNT }; // pipe() has five bits for them
static_assert(P_COUNT <= 32, "pipe()'s key");
struct ProgDesc { const char* vs; const char* ps; SDL_GPUPrimitiveType prim; bool vertices; };
const ProgDesc k_progs[P_COUNT] = {
    {"vs_main", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_main", "ps_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // ps_main shaded per sample (SSAA)
    {"vs_rect", "ps_upload", SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, false},
    {"vs_rect", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, false},
    {"vs_rect", "ps_copy", SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, false},
    {"vs_rect", "ps_down", SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, false},
    {"vs_full", "ps_glyph", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false},
    {"vs_full", "ps_fxaa", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false},
    {"vs_full", "ps_copy", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, false},  // a whole target from copy (in-between frames)
    {"vs_bake", "ps_bake", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},   // xBR cache cells (gpu_hw.h)
    {"vs_ground", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the HD ground from the card's memory (hd_card.h)
    {"vs_ground", "ps_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_model", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},  // HD models worked out on the processor
    {"vs_model", "ps_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_body", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},   // the HD buddies' bodies from the card's memory
    {"vs_body", "ps_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_solid", "ps_main", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},  // things of flat faces from the card's memory (hd_kept.h)
    {"vs_solid", "ps_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_ground", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the same into the depth buffer alone
    {"vs_model", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_body", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_solid", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
    {"vs_ground_deep", "ps_fill", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true}, // the ground's triangles, not their shapes
    {"vs_solid", "ps_textured", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},   // solids with a picture of their own (hd_textured.h)
    {"vs_solid", "ps_textured_sample", SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, true},
};
// what a pass and its pipelines do with the depth buffer: there is none; what is drawn is hidden by what is nearer; or it is
// drawn into that buffer alone; or into both at once, for a model whose faces come in no order
enum Deep { NO_DEPTH, DEPTH_TEST, DEPTH_ONLY, DEPTH_BOTH };
// which faces a pipeline leaves out, by the way their corners go around on the screen
enum Faces { ALL_FACES, CLOCKWISE_FACES, COUNTER_CLOCKWISE_FACES };
// the ground counts as this much farther away: feet, wheels and marks lie on it, some of them a little in it
const float GROUND_BACK = 0.98f;
const int SLOTS = 8;                     // gpu.hlsl's texture slots: every one a shader declares must be bound
const Uint32 RING = 8u << 20;            // bytes in each upload ring
const int VB_CHUNK = (1 << 17) / 6 * 6;  // vertices per draw: whole triangles (and rectangles)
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
    bool ok = false;                     // everything a frame needs was made (else: the software renderer)
    std::map<std::string, SDL_GPUShader*> shaders;
    std::map<u32, SDL_GPUGraphicsPipeline*> pipes; // made when first needed, per target format and sample count
    SDL_GPUSampler* lin = nullptr;
    // rt: the upscaled VRAM the game draws into (multisampled with MSAA / SSAA); copy: its single-sample copy,
    // kept current per tile (multisampled: resolved whole), that textures, readbacks and the screen read from
    SDL_GPUTexture* rt = nullptr, * copy = nullptr;
    SDL_GPUTexture* up = nullptr;        // native pixels on their way into rt (ps_upload)
    SDL_GPUTexture* down_rt = nullptr;   // rt downsampled to native size for readbacks (ps_down)
    SDL_GPUTexture* dummy = nullptr;     // for the texture slots a draw does not use
    SDL_GPUTexture* icon = nullptr;      // button glyph atlas (icon_atlas.cpp), with a mip chain
    SDL_GPUTexture* glyph_tex = nullptr; // HD letters: the atlas (mip chain) and one letter's texels (ps_glyph's input)
    SDL_GPUTexture* glyph_src = nullptr;
    SDL_GPUTexture* xc_tex = nullptr;    // the xBR cache's atlas (gpu_hw.h), drawn by ps_bake
    SDL_GPUTexture* back_tex = nullptr;  // the HD trial's backdrop, with a mip chain
    SDL_GPUSampler* back_smp = nullptr;  // it repeats sideways, seen at a slant
    SDL_GPUSampler* repeat_smp = nullptr, * edge_smp = nullptr; // of solids' own pictures: those that go on beyond their edges, the others
    SDL_GPUSampler* solid_smp = nullptr; // the one of them bind() takes; null: what it binds is no such picture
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
    SDL_GPUTransferBuffer* dl = nullptr; // readbacks
    SDL_GPUBuffer* card_points[HdCard::PAGES] = {}, * card_corners[HdCard::PAGES] = {}; // the HD ground (hd_card.h): its points, the
    SDL_GPUBuffer* card_tris = nullptr;  // corners of their triangles, and the game's triangles in this batch
    Ring card_ring;
    SDL_GPUBuffer* model_buf = nullptr;  // card.models, following its ring like vbuf
    Ring model_ring;
    struct Body { SDL_GPUBuffer* points, * corners; u32 line, first, n; };
    std::map<u32, Body> card_bodies;     // by hd_buddy_pic(); n 0: no memory for it
    struct Solid { SDL_GPUBuffer* points = nullptr, * order = nullptr; size_t room = 0, order_room = 0; u32 made = 0; SDL_GPUTexture* picture = nullptr; bool repeats = false; u64 bytes = 0; u32 batch = 0; }; // bytes: counted in solid_bytes; batch: the last one that asked for it
    std::map<u32, Solid> card_solids;    // by HdSolid::id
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

    explicit SdlGpuRenderer(u16* v) : HwRenderer(v), dev(sdl_gpu()) {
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
        ti.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        ti.size = 1024 * 512 * 4;
        dl = SDL_CreateGPUTransferBuffer(dev, &ti);
        SDL_GPUBufferCreateInfo bi = {};
        bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        bi.size = RING;
        vbuf = SDL_CreateGPUBuffer(dev, &bi);
        up = make_texture(1024, 512, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        down_rt = make_texture(1024, 512, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
        dummy = make_texture(1, 1, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
        if (!lin || !vring.tb || !uring.tb || !dl || !vbuf || !up || !down_rt || !dummy) {
            plog("gpu: renderer resources: %s\n", SDL_GetError());
            return;
        }
        clear(dummy);
        // the pipelines of every frame now, so a driver that cannot make them is caught before the game starts
        if (!pipe(P_MAIN, 0, RGBA8, 1) || !pipe(P_UPLOAD, 0, RGBA8, 1) || !pipe(P_FILL, 0, RGBA8, 1) || !pipe(P_DOWN, 0, RGBA8, 1)) return;
        create_icon_atlas();
        create_glyph_atlas();
        create_targets(render_scale(), aa_samples(settings_aa(g_settings)));
        upload_rect(0, 0, 1024, 512);
        ok = true;
    }

    ~SdlGpuRenderer() override {
        for (auto& p : pipes) if (p.second) SDL_ReleaseGPUGraphicsPipeline(dev, p.second);
        for (auto& s : shaders) if (s.second) SDL_ReleaseGPUShader(dev, s.second);
        for (SDL_GPUTexture* t : {rt, copy, up, down_rt, dummy, icon, glyph_tex, glyph_src, post, irt, irt_res, xc_tex, back_tex, depth[0], depth[1]})
            if (t) SDL_ReleaseGPUTexture(dev, t);
        for (u32 k = 0; k < HdCard::PAGES; k++) for (SDL_GPUBuffer* b : {card_points[k], card_corners[k]}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (const auto& b : card_bodies) for (SDL_GPUBuffer* x : {b.second.points, b.second.corners}) if (x) SDL_ReleaseGPUBuffer(dev, x);
        for (const auto& b : card_solids) for (SDL_GPUBuffer* x : {b.second.points, b.second.order}) if (x) SDL_ReleaseGPUBuffer(dev, x);
        for (const auto& b : card_solids) if (b.second.picture) SDL_ReleaseGPUTexture(dev, b.second.picture);
        for (SDL_GPUBuffer* b : {card_tris, model_buf, order_buf}) if (b) SDL_ReleaseGPUBuffer(dev, b);
        for (SDL_GPUTransferBuffer* b : {vring.tb, uring.tb, dl, card_ring.tb, model_ring.tb, order_ring.tb}) if (b) SDL_ReleaseGPUTransferBuffer(dev, b);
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

    static constexpr int VEIL = BLEND_TIMES + 2; // pipe()'s blend: half of both (veil_mix)
    SDL_GPUGraphicsPipeline* pipe(int prog, int blend, SDL_GPUTextureFormat fmt, int ms, Deep deep = NO_DEPTH, Faces faces = ALL_FACES) {
        const u32 key = (u32)prog | (u32)blend << 5 | (u32)fmt << 9 | (u32)ms << 24 | (u32)deep << 28 | (u32)faces << 30;
        auto it = pipes.find(key);
        if (it != pipes.end()) return it->second;
        const ProgDesc& p = k_progs[prog];
        SDL_GPUColorTargetDescription ct = {};
        ct.format = fmt;
        if (blend > 0) { // blend - 1 = the PS1 mode: B/2 + F/2, B + F, B - F, B + F/4 (the shader scales F)
            ct.blend_state.enable_blend = true;
            const bool times = blend - 1 == BLEND_TIMES;
            ct.blend_state.src_color_blendfactor = blend == VEIL ? SDL_GPU_BLENDFACTOR_CONSTANT_COLOR : times ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_ONE;
            ct.blend_state.dst_color_blendfactor = times ? SDL_GPU_BLENDFACTOR_SRC_COLOR : SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
            ct.blend_state.color_blend_op = blend - 1 == 2 ? SDL_GPU_BLENDOP_REVERSE_SUBTRACT : SDL_GPU_BLENDOP_ADD;
            ct.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
            ct.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
            ct.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        }
        if (deep == DEPTH_ONLY) ct.blend_state.enable_color_write_mask = true; // color_write_mask: 0
        const SDL_GPUVertexBufferDescription vbd = {0, sizeof(HwVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        const SDL_GPUVertexAttribute va[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0},       // POSITION
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 8},  // COLOR
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 12},      // TEXCOORD
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT2, 20},       // ATTR
            {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, 28},      // BOX
            {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, 32},        // XC
            {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, 36},       // PW
        };
        const SDL_GPUVertexBufferDescription gbd[] = {{0, sizeof(HdPoint), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0},
                                                      {1, sizeof(HdCard::Tri), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
        const SDL_GPUVertexElementFormat f3 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
        const SDL_GPUVertexAttribute ga[] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0},       // POSITION
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, 8},       // COLOR
            {2, 1, f3, 0}, {3, 1, f3, 12}, {4, 1, f3, 24},       // CORNER
            {5, 1, f3, 36}, {6, 1, f3, 48}, {7, 1, f3, 60},      // BURNT
            {8, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT2, 72},       // HOW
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
            pi.vertex_input_state.num_vertex_attributes = 7;
        }
        if (prog == P_DEEP_WHOLE) {
            pi.vertex_input_state.vertex_buffer_descriptions = &tbd;
            pi.vertex_input_state.vertex_attributes = ta;
            pi.vertex_input_state.num_vertex_attributes = 3;
        } else if (prog == P_GROUND || prog == P_GROUND_SAMPLE || prog == P_DEEP_GROUND) {
            pi.vertex_input_state.vertex_buffer_descriptions = gbd;
            pi.vertex_input_state.num_vertex_buffers = 2;
            pi.vertex_input_state.vertex_attributes = ga;
            pi.vertex_input_state.num_vertex_attributes = 9;
        } else if (prog >= P_MODEL) {
            const bool body = prog >= P_BODY && prog != P_DEEP_MODEL; // a body's or a solid's points
            pi.vertex_input_state.vertex_buffer_descriptions = body ? &bbd : &mbd;
            pi.vertex_input_state.vertex_attributes = body ? ba : ma;
            pi.vertex_input_state.num_vertex_attributes = body ? 4 : 2;
        }
        pi.primitive_type = p.prim;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.cull_mode = faces == ALL_FACES ? SDL_GPU_CULLMODE_NONE : faces == CLOCKWISE_FACES ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_BACK;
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
        SDL_GPUColorTargetInfo ct = {};
        ct.texture = target;
        ct.load_op = load;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        return SDL_BeginGPURenderPass(sdl_cmd(), &ct, 1, nullptr);
    }

    // into target() with its depth buffer
    SDL_GPURenderPass* begin_deep() {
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

    // texture slots: the given ones, the others a dummy (a target being drawn into is never bound)
    void bind(SDL_GPURenderPass* rp, std::initializer_list<std::pair<int, SDL_GPUTexture*>> set) {
        SDL_GPUTextureSamplerBinding b[SLOTS];
        for (SDL_GPUTextureSamplerBinding& x : b) x = {dummy, lin};
        for (const auto& s : set) if (s.second) b[s.first].texture = s.second;
        if (batch_back && b[2].texture == back_tex) b[2].sampler = back_smp;
        if (solid_smp) b[2].sampler = solid_smp;
        SDL_BindGPUFragmentSamplers(rp, 0, b, SLOTS);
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
    void target_size(int& w, int& h) const { w = redirect ? irt_w : 1024 * S; h = redirect ? irt_h : 512 * S; }

    // into rt (or irt): native VRAM coordinates through the shifted viewport, the scissor in target pixels. from, to: what of
    // the depth buffer's range is used
    bool target_view(SDL_GPURenderPass* rp, int x0, int y0, int x1, int y1, float from = 0, float to = 1) {
        int tw, th;
        target_size(tw, th);
        SDL_Rect sc;
        if (!clip(x0, y0, x1, y1, tw, th, sc)) return false;
        const SDL_GPUViewport vp = {(float)-tox, (float)-toy, 1024.0f * S, 512.0f * S, from, to};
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
        if (!on || !settings_hd(g_settings)) return false;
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
        const double per_sample = 1024.0 * S * 512.0 * S * 4;
        MS = samples;
        while (MS > 1 && (per_sample * MS > 512.0 * 1024 * 1024 || !SDL_GPUTextureSupportsSampleCount(dev, RGBA8, sample_count(MS)))) MS /= 2;
        // and all of them within 40% of the video memory this process may use (the rest: the game's other textures, the
        // screen, other programs): fewer samples first, then a lower resolution
        const double budget = memory_budget(), most = budget * 0.4;
        // rt, copy and the HD look's depth buffer, and later the same for irt, a picture of 640 x 256
        auto bytes = [&] { return 1024.0 * S * 512.0 * S * 4 * (MS + 1 + (depth_wanted() ? MS : 0)) * 1.3125; };
        if (budget > 0) {
            while (MS > 1 && bytes() > most) MS /= 2;
            while (S > 1 && bytes() > most) S--;
            plog("hardware renderer: video memory budget %.0f MB, render targets up to %.0f MB\n", budget / 1048576, most / 1048576);
        }
        // multisampled: SDL samples only its resolved copy
        auto make_rt = [&] { return make_texture(1024 * S, 512 * S, RGBA8, MS, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (MS == 1 ? SDL_GPU_TEXTUREUSAGE_SAMPLER : 0)); };
        auto make_copy = [&] { return make_texture(1024 * S, 512 * S, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER); };
        while (!(rt = make_rt()) || !(copy = make_copy())) { // out of video memory: fewer samples, then a lower resolution
            release(dev, rt);
            if (MS > 1) MS /= 2;
            else if (S > 1) S--;
            else graphics_end(EXIT_NO_GRAPHICS, "no video memory for even the smallest picture (%s)", SDL_GetError());
        }
        clear(rt);
        char asked[40] = "";
        if (S < scale) snprintf(asked, sizeof asked, " (%dx asked: video memory)", scale);
        if (MS > 1) plog("hardware renderer: %dx internal resolution%s (%dx%d VRAM), %d samples%s\n", S, asked, 1024 * S, 512 * S, MS,
                         MS < samples ? " (fewer than asked: GPU or memory)" : "");
        else plog("hardware renderer: %dx internal resolution%s (%dx%d VRAM)\n", S, asked, 1024 * S, 512 * S);
        make_pipes();
    }

    // Every pipeline a battle can need with these samples, now: a driver takes up to a tenth of a second for one, which was a
    // picture late in the middle of a battle when the first thing of its kind came (a shot, an explosion, smoke)
    void make_pipes() {
        const Uint64 t0 = SDL_GetTicksNS();
        const size_t had = pipes.size();
        const int main = MS > 1 && aa_per_sample(settings_aa(g_settings)) && pipe(P_SAMPLE, 0, RGBA8, MS) ? P_SAMPLE : P_MAIN, per_sample = main == P_SAMPLE;
        const int blends = 2 + BLEND_TIMES;
        for (int b = 0; b < blends - !settings_hd(g_settings); b++) pipe(main, b, RGBA8, MS); // opaque, the PlayStation's four, the HD look's
        for (int p : {P_UPLOAD, P_FILL}) pipe(p, 0, RGBA8, MS);
        if (MS > 1) for (int p : {P_COPY, P_COPY_FULL}) pipe(p, 0, RGBA8, MS);
        if (settings_hd(g_settings)) {
            for (int b = 0; b < blends; b++) pipe(P_MODEL + per_sample, b, RGBA8, MS);
            pipe(P_COPY, VEIL, RGBA8, MS);
            for (int p : {P_GROUND, P_BODY, P_SOLID}) pipe(p + per_sample, 0, RGBA8, MS);
            if (depth_wanted()) {
                for (int b = 0; b < blends; b++) for (int p : {main, P_MODEL + per_sample}) pipe(p, b, RGBA8, MS, DEPTH_TEST);
                for (int p : {P_GROUND, P_BODY, P_SOLID}) pipe(p + per_sample, 0, RGBA8, MS, DEPTH_TEST);
                for (int p : {(int)P_MAIN, (int)P_DEEP_GROUND, (int)P_DEEP_MODEL, (int)P_DEEP_BODY, (int)P_DEEP_SOLID, (int)P_DEEP_WHOLE}) pipe(p, 0, RGBA8, MS, DEPTH_ONLY);
                pipe(P_TEXTURED + per_sample, 0, RGBA8, MS, DEPTH_BOTH);
                pipe(P_SOLID + per_sample, 0, RGBA8, MS, DEPTH_BOTH, CLOCKWISE_FACES);
            }
        }
        pipe(P_GLYPH, 0, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1);
        if (settings_aa(g_settings) == AA_FXAA) pipe(P_FXAA, 0, RGBA8, 1);
        if (pipes.size() != had) plog("gpu: %d pipelines in %d ms\n", (int)(pipes.size() - had), (int)((SDL_GetTicksNS() - t0) / 1000000));
    }

    void sync_copy() override {
        if (!any_dirty) return;
        if (MS > 1) { // the whole target: SDL resolves render passes, not regions
            resolve(rt, copy);
            memset(dirty, 0, sizeof dirty);
            any_dirty = false;
            return;
        }
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        for (int ty = 0; ty < 16; ty++)
            for (int tx = 0; tx < 32;) {
                if (!dirty[ty][tx]) { tx++; continue; }
                int t0 = tx;
                while (tx < 32 && dirty[ty][tx]) { dirty[ty][tx] = false; tx++; }
                const Uint32 x = (Uint32)(t0 * 32 * S), y = (Uint32)(ty * 32 * S);
                const SDL_GPUTextureLocation src = {rt, 0, 0, x, y, 0}, dst = {copy, 0, 0, x, y, 0};
                SDL_CopyGPUTextureToTexture(cp, &src, &dst, (Uint32)((tx - t0) * 32 * S), (Uint32)(32 * S), 1, false);
            }
        SDL_EndGPUCopyPass(cp);
        any_dirty = false;
    }

    // ------------------------------------------------------------ atlases
    // button glyph atlas with a mip chain, so the glyphs stay clean at every internal resolution
    void create_icon_atlas() {
        int aw, ah;
        const u32* px = icon_atlas_pixels(aw, ah);
        if (!px) return;
        int levels = 1;
        while ((std::max(aw, ah) >> levels) > 0) levels++;
        icon = make_texture(aw, ah, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, levels);
        if (!icon) { plog("icons: cannot create glyph atlas\n"); return; }
        upload(icon, 0, 0, aw, ah, px, aw, 4);
        SDL_GenerateMipmapsForGPUTexture(sdl_cmd(), icon);
    }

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
        si.enable_anisotropy = true;
        si.max_anisotropy = 8;
        si.max_lod = 1000;
        return SDL_CreateGPUSampler(dev, &si);
    }

    // the picture of a solid (hd_textured.h), put on the card when the solid is first drawn. null: no memory for it
    SDL_GPUTexture* solid_picture(const HdPicture& picture) {
        if (!repeat_smp) repeat_smp = picture_sampler(SDL_GPU_SAMPLERADDRESSMODE_REPEAT, SDL_GPU_SAMPLERADDRESSMODE_REPEAT);
        if (!edge_smp) edge_smp = picture_sampler(SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE);
        SDL_GPUTexture* t = repeat_smp && edge_smp ? make_picture(picture.w, picture.h) : nullptr;
        if (t) fill_picture(t, picture.rgba.data(), picture.w, picture.h);
        else log_once("gpu picture", "hardware renderer: no memory for a model's picture\n");
        return t;
    }

    void create_glyph_atlas() {
        const SDL_GPUTextureFormat f = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        if (!SDL_GPUTextureSupportsFormat(dev, f, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)) {
            plog("hd text: the GPU cannot draw into RGBA8 textures\n");
            return;
        }
        int levels = 1;
        while ((GLYPH_ATLAS >> levels) > 0) levels++;
        const SDL_GPUTextureUsageFlags use = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        glyph_tex = make_texture(GLYPH_ATLAS, GLYPH_FIRST, f, 1, use, levels);
        if (!glyph_tex) { plog("hd text: cannot create the glyph atlas\n"); return; }
        glyph_h = GLYPH_FIRST;
        glyph_src = make_texture(GLYPH_SRC_W, GLYPH_SRC_H, f, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
        if (!glyph_src) {
            plog("hd text: cannot create the glyph source texture\n");
            release(dev, glyph_tex); // glyph_place then always declines
            return;
        }
        glyph_ok = true;
        glyph_reset();
    }

    // reconstruct letter g into the atlas cell at x, y (w x h pixels) on the GPU
    void glyph_draw(const HdGlyph& g, int x, int y, int w, int h) override {
        static std::vector<u32> cell; // the port's font: the cell made on the CPU
        cell.resize((size_t)w * h);
        if (hd_text_letter(g, cell.data(), w, h)) {
            const int rows = std::max(1, (int)(RING / 2 / ((Uint32)w * 4))); // in pieces that fit the upload ring
            for (int r = 0; r < h; r += rows) upload(glyph_tex, x, y + r, w, std::min(rows, h - r), cell.data() + (size_t)r * w, w, 4);
            return;
        }
        u8 src[GLYPH_SRC_W * GLYPH_SRC_H * 4];
        int fw, fh;
        hd_text_source(g, src, GLYPH_SRC_W, fw, fh);
        if (fw > 0 && fh > 0) upload(glyph_src, 0, 0, fw, fh, src, GLYPH_SRC_W, 4);
        SDL_GPUGraphicsPipeline* p = pipe(P_GLYPH, 0, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1);
        SDL_GPURenderPass* rp = p ? begin(glyph_tex) : nullptr;
        if (!rp) return;
        const SDL_GPUViewport vp = {(float)x, (float)y, (float)w, (float)h, 0, 1};
        SDL_SetGPUViewport(rp, &vp);
        const SDL_Rect sc = {x, y, w, h};
        SDL_SetGPUScissor(rp, &sc);
        SDL_BindGPUGraphicsPipeline(rp, p);
        const float r[4] = {(float)x, (float)y, (float)g.style, 0};
        push(make_cb(0, 1.0f, r));
        bind(rp, {{6, glyph_src}}); // slot 5 (the atlas) stays a dummy: it is the target
        SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
        SDL_EndGPURenderPass(rp);
    }

    void glyph_clear() override { if (glyph_tex) clear(glyph_tex); }

    // a taller atlas: cleared, the old top level copied to the same place (the mip chain is made again)
    bool glyph_grow(int h) override {
        int levels = 1;
        while ((GLYPH_ATLAS >> levels) > 0) levels++;
        SDL_GPUTexture* t = make_texture(GLYPH_ATLAS, h, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1,
                                         SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, levels);
        if (!t) {
            plog("hd text: no memory for a %dx%d glyph atlas, it stays %d high\n", GLYPH_ATLAS, h, glyph_h);
            return false;
        }
        clear(t);
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        SDL_GPUTextureLocation from = {}, to = {};
        from.texture = glyph_tex;
        to.texture = t;
        SDL_CopyGPUTextureToTexture(cp, &from, &to, GLYPH_ATLAS, (Uint32)glyph_h, 1, false);
        SDL_EndGPUCopyPass(cp);
        release(dev, glyph_tex); // SDL frees it once the work queued with it is done
        glyph_tex = t;
        glyph_h = h;
        glyph_mips = true;
        plog("hd text: glyph atlas now %dx%d\n", GLYPH_ATLAS, h);
        return true;
    }

    void xc_upload(int x, int y, int w, int h, const u32* rgba) override {
        if (!xc_tex || w <= 0) return;
        const int rows = std::max(1, (int)(RING / 2 / ((Uint32)w * 4))); // in pieces that fit the upload ring
        for (int r = 0; r < h; r += rows) upload(xc_tex, x, y + r, w, std::min(rows, h - r), rgba + (size_t)r * w, w, 4);
    }

    bool xc_create(int side) override {
        release(dev, xc_tex);
        if (side <= 0 || !pipe(P_BAKE, 0, RGBA8, 1)) return false;
        xc_tex = make_texture(side, side, RGBA8, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
        if (!xc_tex) plog("xbr cache: %s\n", SDL_GetError());
        return xc_tex != nullptr;
    }

    // the queued xBR cache cells, drawn from copy before the batch that samples them
    void bake_cells() {
        SDL_GPUGraphicsPipeline* p = xc_tex ? pipe(P_BAKE, 0, RGBA8, 1) : nullptr;
        for (size_t done = 0; p && done < xc_bakes.size();) {
            const size_t n = std::min(xc_bakes.size() - done, (size_t)VB_CHUNK);
            Uint32 off;
            bool cycled;
            if (!stage(vring, xc_bakes.data() + done, (Uint32)(n * sizeof(HwVertex)), off, cycled)) break;
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
            const SDL_GPUTransferBufferLocation src = {vring.tb, off};
            const SDL_GPUBufferRegion dst = {vbuf, off, (Uint32)(n * sizeof(HwVertex))};
            SDL_UploadToGPUBuffer(cp, &src, &dst, cycled);
            SDL_EndGPUCopyPass(cp);
            done += n;
            SDL_GPURenderPass* rp = begin(xc_tex);
            if (!rp) continue;
            const SDL_GPUViewport vp = {0, 0, (float)xc_side, (float)xc_side, 0, 1};
            SDL_SetGPUViewport(rp, &vp);
            const SDL_Rect sc = {0, 0, xc_side, xc_side};
            SDL_SetGPUScissor(rp, &sc);
            SDL_BindGPUGraphicsPipeline(rp, p);
            const SDL_GPUBufferBinding vb = {vbuf, off};
            SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
            const float r[4] = {(float)xc_side, 0, 0, 0};
            push(make_cb(0, 1.0f, r));
            bind(rp, {{0, copy}}); // slot 7 (the atlas) stays a dummy: it is the target
            SDL_DrawGPUPrimitives(rp, (Uint32)n, 1, 0, 0);
            SDL_EndGPURenderPass(rp);
        }
        xc_bakes.clear();
    }

    // ------------------------------------------------------------ batching
    bool joins() const override { return true; } // a pass of its own for every change of blending costs more than what it draws
    void draw_run(SDL_GPURenderPass* rp, int prog, const Run& run, Uint32 off, Uint32 from, Uint32 n, Deep deep) {
        if (!target_view(rp, run.scissor.x0, run.scissor.y0, run.scissor.x1, run.scissor.y1, deep_from(run.deep), deep_to(run.deep, run.thing, deep))) return;
        batch_mode = run.mode; batch_over = run.over; // blend_source(), blend_target()
        SDL_GPUGraphicsPipeline* opaque = run.kind != 1 ? pipe(deep == DEPTH_ONLY ? P_MAIN : prog, 0, RGBA8, MS, deep) : nullptr;
        SDL_GPUGraphicsPipeline* blend = run.kind != 0 && deep != DEPTH_ONLY ? pipe(prog, 1 + run.mode, RGBA8, MS, deep) : nullptr;
        if (deep == DEPTH_ONLY ? !opaque : (run.kind != 1 && !opaque) || (run.kind != 0 && !blend)) return;
        const SDL_GPUBufferBinding vb = {vbuf, off};
        SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
        auto draw = [&](SDL_GPUGraphicsPipeline* p, int pass, float source) {
            SDL_BindGPUGraphicsPipeline(rp, p);
            bind(rp, {{0, copy}, {2, batch_back ? back_tex : icon}, {5, glyph_tex}, {7, xc_tex}});
            if (p == blend) {
                const float to = blend_target();
                SDL_SetGPUBlendConstants(rp, SDL_FColor{to, to, to, 1.0f});
            }
            push(make_cb(pass, source));
            SDL_DrawGPUPrimitives(rp, n, 1, from, 0);
        };
        if (deep == DEPTH_ONLY) draw(opaque, run.kind == 2, 1.0f); // of a see-through picture what is not
        else if (run.kind == 0) draw(opaque, 0, 1.0f);
        else if (run.kind == 1) draw(blend, 0, blend_source());
        else { draw(opaque, 1, 1.0f); draw(blend, 2, blend_source()); }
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
            if (s.picture && !b.picture) { b.picture = solid_picture(*s.picture); b.repeats = s.picture->repeats; }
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
        bi.size = (Uint32)(s.corners.size() * sizeof(u16) + 3) & ~3u;
        b.corners = SDL_CreateGPUBuffer(dev, &bi);
        if (!b.points || !b.corners || !pipe(P_BODY, 0, RGBA8, MS)) return false;
        to_buffer(b.points, 0, s.points.data(), s.points.size() * sizeof(HdBodyPoint));
        to_buffer(b.corners, 0, s.corners.data(), s.corners.size() * sizeof(u16));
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
    void draw_textured(SDL_GPURenderPass* rp, bool per_sample, const HdCard::Draw& d, Deep deep) {
        const Solid& solid = card_solids[d.pic];
        const HdBodySeen& seen = card.bodies[d.body];
        const bool outline = d.own == HdCard::Draw::OWN_OUTLINE, paint = d.own == HdCard::Draw::OWN_PAINT;
        const Faces far_side = mirrored(seen) ? COUNTER_CLOCKWISE_FACES : CLOCKWISE_FACES;
        const Faces near_side = mirrored(seen) ? CLOCKWISE_FACES : COUNTER_CLOCKWISE_FACES;
        const Faces faces = outline ? far_side : paint || d.own == HdCard::Draw::OWN_NEAR_FACES ? near_side : ALL_FACES;
        const Deep how = deep == DEPTH_TEST && d.deep && !paint ? DEPTH_BOTH : deep;
        SDL_GPUGraphicsPipeline* p = pipe((outline ? P_SOLID : P_TEXTURED) + per_sample, 0, RGBA8, MS, how, faces);
        if (!p || !target_view(rp, d.x0, d.y0, d.x1, d.y1, deep_from(d.deep), deep_to(d.deep, d.thing, how))) return;
        SDL_BindGPUGraphicsPipeline(rp, p);
        solid_smp = solid.repeats ? repeat_smp : edge_smp;
        bind(rp, {{0, copy}, {2, solid.picture}});
        solid_smp = nullptr;
        push(make_cb(0, 1.0f));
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
    void card_draw(SDL_GPURenderPass* rp, bool per_sample, const Sent& sent, size_t next, size_t until, Deep deep) {
        const HdCard::Draw* was = nullptr;
        bool seen = false, can = false;
        for (; next < until; next++) {
            const HdCard::Draw& d = card.draws[next];
            if (deep == DEPTH_ONLY && (d.deep != DEEP_SOLID || d.kind || d.own)) continue;
            if (d.own) {
                if (d.fixed) draw_textured(rp, per_sample, d, deep);
                was = nullptr; // what follows sets everything anew
                continue;
            }
            const bool other = !was || was->how != d.how || was->whole != d.whole;
            if (other || was->picture != d.picture || was->kind != d.kind || (d.kind && (was->mode != d.mode || was->over != d.over))) {
                static const int PROG[] = {P_GROUND, P_MODEL, P_BODY, P_SOLID};
                const int prog = deep != DEPTH_ONLY ? PROG[d.how] + per_sample : d.whole ? P_DEEP_WHOLE : P_DEEP_GROUND + d.how;
                SDL_GPUGraphicsPipeline* p = pipe(prog, d.kind ? 1 + d.mode : 0, RGBA8, MS, deep);
                can = p && (d.how != HdCard::GROUND || sent.tris != ~0u) && (d.how != HdCard::MODEL || sent.models != ~0u);
                if (can) {
                    SDL_BindGPUGraphicsPipeline(rp, p);
                    batch_back = d.picture; // bind()'s sampler
                    if (d.picture) bind(rp, {{0, copy}, {2, back_tex}}); else bind(rp, {{0, copy}});
                    batch_back = false;
                    batch_mode = d.mode; batch_over = d.over; // blend_source(), blend_target()
                    if (d.kind) { const float to = blend_target(); SDL_SetGPUBlendConstants(rp, SDL_FColor{to, to, to, 1.0f}); }
                    push(make_cb(0, d.kind ? blend_source() : 1.0f));
                    if (d.how == HdCard::GROUND || d.how == HdCard::MODEL) {
                        const bool ground = d.how == HdCard::GROUND;
                        const SDL_GPUBufferBinding vb = {ground ? card_tris : model_buf, ground ? sent.tris : sent.models};
                        SDL_BindGPUVertexBuffers(rp, ground && prog != P_DEEP_WHOLE ? 1 : 0, &vb, 1);
                    }
                }
            }
            const HdCard::Draw* const like = other || was->picture != d.picture || was->kind != d.kind || was->mode != d.mode || was->over != d.over ? nullptr : was; // push() took the place of its constants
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
                SDL_DrawGPUIndexedPrimitives(rp, end - from, 1, from, 0, 0);
            }
        }
    }

    // The batch in its order: vertices of a run, or some of the card's own
    struct Op { bool card; size_t at; Uint32 from, n; HdDeep deep; int thing; };
    std::vector<Op> ops;
    size_t card_ops(size_t next, size_t until) { // what of the card's own comes before that vertex of the batch
        for (; next < card.draws.size() && card.draws[next].before <= until; next++) {
            const HdCard::Draw& d = card.draws[next];
            if (!ops.empty() && ops.back().card && ops.back().deep == d.deep && ops.back().thing == d.thing) ops.back().n++;
            else ops.push_back({true, next, 0, 1, d.deep, d.thing});
        }
        return next;
    }
    void draw_ops(SDL_GPURenderPass* rp, int prog, const Sent& sent, Uint32 off, bool deep) {
        auto draw = [&](size_t i, size_t end, Deep how) {
            for (; i < end; i++) {
                const Op& o = ops[i];
                if (o.card) {
                    size_t n = o.n;
                    while (i + 1 < end && ops[i + 1].card && ops[i + 1].at == o.at + n) n += ops[++i].n; // they follow one another
                    card_draw(rp, prog == P_SAMPLE, sent, o.at, o.at + n, how);
                } else if (how != DEPTH_ONLY || (o.deep == DEEP_SOLID && runs[o.at].kind != 1)) draw_run(rp, prog, runs[o.at], off, o.from, o.n, how);
            }
        };
        if (!deep) draw(0, ops.size(), NO_DEPTH);
        else for (size_t i = 0, end; i < ops.size(); i = end) { // one thing, then its distance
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
        if (!xc_bakes.empty()) bake_cells();
        if (batch.empty() && card.draws.empty()) return;
        if (glyph_mips && glyph_ok) { SDL_GenerateMipmapsForGPUTexture(sdl_cmd(), glyph_tex); glyph_mips = false; }
        // SSAA shades every sample (a GPU without sample-rate shading gets MSAA instead)
        const int prog = MS > 1 && aa_per_sample(settings_aa(g_settings)) && pipe(P_SAMPLE, 0, RGBA8, MS) ? P_SAMPLE : P_MAIN;
        if (batch.size() > run_from) runs.push_back({run_from, batch_kind, batch_mode, batch_over, batch_scissor, batch_deep, batch_thing});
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
                    ops.push_back({false, r, (Uint32)(c - start), (Uint32)(e - c), runs[r].deep, runs[r].thing});
                    c = e;
                }
            }
            if (done == batch.size()) ground = card_ops(ground, done); // and what comes after them, a buddy's other parts perhaps
            draw_ops(rp, prog, sent, off, deep);
            SDL_EndGPURenderPass(rp);
        }
        if (ground < card.draws.size())
            if (SDL_GPURenderPass* rp = deep ? begin_deep() : begin(target())) {
                card_ops(ground, batch.size());
                draw_ops(rp, prog, sent, 0, deep);
                SDL_EndGPURenderPass(rp);
            }
        card.sent();
        runs.clear();
        run_from = 0;
        batch.clear();
    }

    // ------------------------------------------------------------ vram operations
    void draw_rect_pass(int prog, SDL_GPUTexture* tex, int x, int y, int w, int h, const float* col, int blend = 0) {
        SDL_GPUGraphicsPipeline* p = pipe(prog, blend, RGBA8, MS);
        if (SDL_GPURenderPass* rp = p ? begin(target()) : nullptr) {
            if (target_view(rp, x * S - tox, y * S - toy, (x + w) * S - tox, (y + h) * S - toy)) {
                SDL_BindGPUGraphicsPipeline(rp, p);
                const float r[4] = {(float)(x * S), (float)(y * S), (float)((x + w) * S), (float)((y + h) * S)};
                push(make_cb(0, 1.0f, r, col));
                if (blend) SDL_SetGPUBlendConstants(rp, SDL_FColor{0.5f, 0.5f, 0.5f, 1.0f});
                bind(rp, {{1, tex}});
                SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
            }
            SDL_EndGPURenderPass(rp);
        }
        if (!redirect) mark_dirty(x, y, x + w - 1, y + h - 1);
    }

    void upload_pixels(int x, int y, int w, int h, const u32* rgba) override {
        upload(up, x, y, w, h, rgba, w, 4);
        draw_rect_pass(P_UPLOAD, up, x, y, w, h, nullptr);
    }

    void fill_rect(int x, int y, int w, int h, const float* col) override { draw_rect_pass(P_FILL, nullptr, x, y, w, h, col); }

    void copy_rect(int sx, int sy, int dx, int dy, int w, int h) override {
        if (MS > 1) { // a multisampled texture takes no region copies: draw the source over the destination
            copy_off[0] = (sx - dx) * S;
            copy_off[1] = (sy - dy) * S;
            draw_rect_pass(P_COPY, copy, dx, dy, w, h, nullptr);
            copy_off[0] = copy_off[1] = 0;
            return;
        }
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        const SDL_GPUTextureLocation src = {copy, 0, 0, (Uint32)(sx * S), (Uint32)(sy * S), 0};
        const SDL_GPUTextureLocation dst = {rt, 0, 0, (Uint32)(dx * S), (Uint32)(dy * S), 0};
        SDL_CopyGPUTextureToTexture(cp, &src, &dst, (Uint32)(w * S), (Uint32)(h * S), 1, false);
        SDL_EndGPUCopyPass(cp);
        mark_dirty(dx, dy, dx + w - 1, dy + h - 1);
    }

    void veil_save(int x, int y, int w, int h) override {
        if (!redirect) { sync_copy(); return; }
        if (MS > 1) resolve(irt, irt_res);
        w = std::min(w * S, irt_w - (x * S - tox)); h = std::min(h * S, irt_h - (y * S - toy));
        if (w <= 0 || h <= 0) return;
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        const SDL_GPUTextureLocation src = {MS > 1 ? irt_res : irt, 0, 0, (Uint32)(x * S - tox), (Uint32)(y * S - toy), 0}, dst = {copy, 0, 0, (Uint32)(x * S), (Uint32)(y * S), 0};
        SDL_CopyGPUTextureToTexture(cp, &src, &dst, (Uint32)w, (Uint32)h, 1, false);
        SDL_EndGPUCopyPass(cp);
    }
    void veil_mix(int x, int y, int w, int h) override {
        copy_off[0] = tox; copy_off[1] = toy;
        draw_rect_pass(P_COPY, copy, x, y, w, h, nullptr, VEIL);
        copy_off[0] = copy_off[1] = 0;
    }

    void download(int x, int y, int w, int h) override {
        // downsample the upscaled VRAM (its single-sample copy, brought up to date), then read it back
        sync_copy();
        SDL_GPUGraphicsPipeline* p = pipe(P_DOWN, 0, RGBA8, 1);
        if (SDL_GPURenderPass* rp = p ? begin(down_rt) : nullptr) {
            const SDL_GPUViewport vp = {0, 0, 1024, 512, 0, 1};
            SDL_SetGPUViewport(rp, &vp);
            const SDL_Rect sc = {x, y, w, h};
            SDL_SetGPUScissor(rp, &sc);
            SDL_BindGPUGraphicsPipeline(rp, p);
            // vs_rect divides by the scale, so feed it native coordinates scaled by S on a 1024x512 target
            const float r[4] = {(float)(x * S), (float)(y * S), (float)((x + w) * S), (float)((y + h) * S)};
            push(make_cb(0, 1.0f, r));
            bind(rp, {{0, copy}});
            SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
            SDL_EndGPURenderPass(rp);
        }
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(sdl_cmd());
        SDL_GPUTextureRegion src = {};
        src.texture = down_rt;
        src.x = (Uint32)x;
        src.y = (Uint32)y;
        src.w = (Uint32)w;
        src.h = (Uint32)h;
        src.d = 1;
        SDL_GPUTextureTransferInfo dst = {};
        dst.transfer_buffer = dl;
        dst.pixels_per_row = (Uint32)w;
        dst.rows_per_layer = (Uint32)h;
        SDL_DownloadFromGPUTexture(cp, &src, &dst);
        SDL_EndGPUCopyPass(cp);
        sdl_submit(true);
        if (const u8* m = (const u8*)SDL_MapGPUTransferBuffer(dev, dl, false)) {
            for (int yy = 0; yy < h; yy++) {
                const u32* row = (const u32*)(m + (size_t)yy * w * 4);
                for (int xx = 0; xx < w; xx++) shadow[(y + yy) * 1024 + x + xx] = rgba_to_555(row[xx]);
            }
            SDL_UnmapGPUTransferBuffer(dev, dl);
        }
    }

    // ------------------------------------------------------------ in-between frames (interp.cpp)
    bool interp_ready(const DisplayInfo& d) override {
        if (d.depth24) return false;
        flush();
        if (targets_stale()) rescale(); // F1/F2/F3: the new resolution or sample count first
        int w = std::min(d.w, 1024 - d.x) * S, h = std::min(d.h, 512 - d.y) * S;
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
            sync_copy();
            SDL_GPUGraphicsPipeline* p = pipe(P_COPY_FULL, 0, RGBA8, MS);
            if (SDL_GPURenderPass* rp = p ? begin(irt) : nullptr) {
                const SDL_GPUViewport vp = {0, 0, (float)irt_w, (float)irt_h, 0, 1};
                SDL_SetGPUViewport(rp, &vp);
                const SDL_Rect sc = {0, 0, irt_w, irt_h};
                SDL_SetGPUScissor(rp, &sc);
                SDL_BindGPUGraphicsPipeline(rp, p);
                copy_off[0] = d.x * S;
                copy_off[1] = d.y * S;
                push(make_cb(0, 1.0f));
                copy_off[0] = copy_off[1] = 0;
                bind(rp, {{1, copy}});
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
        batch_kind = -1; // new batch: different target and scissor offset
        return true;
    }

    void interp_present(const DisplayInfo& d, bool pace) override {
        flush();
        redirect = false;
        tox = toy = 0;
        batch_kind = -1;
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
        push(make_cb(0, 1.0f, r, lim));
        bind(rp, {{4, src}});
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

    void show_vram(const DisplayInfo& d) override {
        if (MS > 1) sync_copy(); // the screen shows the resolved copy
        show(MS > 1 ? copy : rt, d.x * S, d.y * S, d.w * S, d.h * S, 1024 * S, 512 * S, d, true);
    }
};

Renderer* renderer_create_sdlgpu(u16* vram) {
    if (!sdl_gpu()) return nullptr;
    SdlGpuRenderer* r = new SdlGpuRenderer(vram);
    if (r->ok) return r;
    plog("gpu: no hardware renderer on this GPU\n");
    delete r;
    return nullptr;
}
