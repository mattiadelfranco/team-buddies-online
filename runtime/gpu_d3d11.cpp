// gpu_d3d11.cpp - hardware renderer: draws PS1 primitives with Direct3D 11 into an upscaled VRAM (the batching
// and the CPU copy of VRAM: gpu_hw.h).
#include "platform_d3d.h"
#include "gpu_hw.h"
#include <dxgi1_4.h> // IDXGIAdapter3: the video memory budget

static const char* k_hlsl =
#include "shaders/gpu_hlsl.inc"
    ;
// the same shaders precompiled (tools/build_shaders.py, with the Windows SDK's fxc); without them, or when they were
// made from other HLSL, they are compiled at start (seconds)
#if __has_include("shaders/gpu_dxbc.inc")
#include "shaders/gpu_dxbc.inc"
static const DxbcSet* const k_gpu_dxbc = &k_dxbc_gpu;
#else
static const DxbcSet* const k_gpu_dxbc = nullptr;
#endif

struct D3DRenderer : HwRenderer {
    ID3D11Device* dev;
    ID3D11DeviceContext* ctx;
    // rt: the upscaled VRAM the game draws into (multisampled with MSAA / SSAA); copy: its single-sample copy,
    // kept current per tile, that textures, readbacks and (multisampled) the screen read from
    ID3D11Texture2D* rt = nullptr, * copy = nullptr;
    ID3D11RenderTargetView* rtv = nullptr, * copy_rtv = nullptr;
    ID3D11ShaderResourceView* rt_srv = nullptr, * copy_srv = nullptr;
    ID3D11Texture2D* up = nullptr;
    ID3D11ShaderResourceView* up_srv = nullptr;
    ID3D11ShaderResourceView* icon_srv = nullptr;
    ID3D11SamplerState* icon_smp = nullptr;
    ID3D11ShaderResourceView* back_srv = nullptr; // the HD backdrop's picture (hd_back.cpp), drawn in the icons' place
    ID3D11SamplerState* back_smp = nullptr;       // repeats sideways
    ID3D11Texture2D* glyph_tex = nullptr;
    ID3D11ShaderResourceView* glyph_srv = nullptr;
    ID3D11RenderTargetView* glyph_rtv = nullptr; // its top mip level, drawn into by ps_glyph
    ID3D11Texture2D* glyph_src = nullptr;        // ps_glyph's input: one letter's texels (hd_text_source)
    ID3D11ShaderResourceView* glyph_src_srv = nullptr;
    ID3D11PixelShader* ps_glyph = nullptr;
    ID3D11VertexShader* vs_bake = nullptr;       // xBR cache cells (gpu_hw.h), drawn into xc_tex
    ID3D11PixelShader* ps_bake = nullptr;
    ID3D11Texture2D* xc_tex = nullptr;
    ID3D11ShaderResourceView* xc_srv = nullptr;
    ID3D11RenderTargetView* xc_rtv = nullptr;
    ID3D11Texture2D* down_rt = nullptr, * down_stage = nullptr;
    ID3D11RenderTargetView* down_rtv = nullptr;
    ID3D11VertexShader* vs = nullptr, * vs_rect = nullptr, * vs_full = nullptr;
    ID3D11PixelShader* ps = nullptr, * ps_upload = nullptr, * ps_fill = nullptr, * ps_down = nullptr;
    ID3D11PixelShader* ps_sample = nullptr; // ps_main shaded per sample (SSAA)
    ID3D11PixelShader* ps_copy = nullptr, * ps_resolve = nullptr, * ps_copy_ms = nullptr, * ps_fxaa = nullptr;
    ID3D11SamplerState* lin_smp = nullptr;
    // FXAA output: the displayed area at the internal resolution
    ID3D11Texture2D* post = nullptr;
    ID3D11RenderTargetView* post_rtv = nullptr;
    ID3D11ShaderResourceView* post_srv = nullptr;
    int post_w = 0, post_h = 0;
    ID3D11InputLayout* layout = nullptr;
    ID3D11Buffer* vb = nullptr, * cb = nullptr;
    ID3D11BlendState* bs_opaque = nullptr, * bs_mode[BLEND_TIMES + 1] = {}, * bs_veil = nullptr; // bs_veil: half of both (veil_mix)
    ID3D11RasterizerState* rs = nullptr;
    static const int VB_SIZE = 1 << 17;
    // vb is filled from its start to its end, each batch after the one before, and only begun again (a new buffer from the
    // driver: D3D11_MAP_WRITE_DISCARD) when the next does not fit. A new one for every batch was 5 MB each time, and the HD
    // look with much on the screen makes hundreds of batches a picture.
    UINT vb_at = 0; // its vertices written since it was begun

    // n vertices into vb; `first`: where they are, for Draw. False: device lost (Present says so)
    bool vb_write(const HwVertex* v, size_t n, UINT& first) {
        if (vb_at + n > (size_t)VB_SIZE) vb_at = 0;
        D3D11_MAPPED_SUBRESOURCE m;
        if (FAILED(ctx->Map(vb, 0, vb_at ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD, 0, &m))) return false;
        memcpy((u8*)m.pData + (size_t)vb_at * sizeof(HwVertex), v, n * sizeof(HwVertex));
        ctx->Unmap(vb, 0);
        first = vb_at;
        vb_at += (UINT)n;
        return true;
    }
    // the HD ground in the card's memory (hd_card.h): its points, the corners of their triangles, and the game's triangles,
    // written one batch after the other like vb
    ID3D11Buffer* card_points[HdCard::PAGES] = {}, * card_corners[HdCard::PAGES] = {}, * card_tris = nullptr, * card_cb = nullptr;
    ID3D11VertexShader* vs_ground = nullptr;
    ID3D11InputLayout* card_layout = nullptr;
    UINT card_at = 0;
    // card.models, written like vb; the buddies' bodies, by hd_buddy_pic() (n 0: no memory for it); what a draw of either shares
    ID3D11Buffer* model_vb = nullptr, * model_cb = nullptr, * body_cb = nullptr;
    ID3D11VertexShader* vs_model = nullptr, * vs_body = nullptr, * vs_solid = nullptr;
    ID3D11InputLayout* model_layout = nullptr, * body_layout = nullptr;
    UINT model_at = 0;
    bool no_models = false;
    struct Body { ID3D11Buffer* points, * corners; u32 line, first, n; };
    std::unordered_map<u32, Body> card_bodies;
    struct Solid { ID3D11Buffer* points = nullptr, * order = nullptr; u32 made = 0; };
    std::unordered_map<u32, Solid> card_solids; // by HdSolid::id
    ID3D11Buffer* order_ib = nullptr;
    UINT order_at = 0;
    // in-between frames (interp.cpp) are drawn into irt, multisampled like rt; irt_res is then its resolved picture
    ID3D11Texture2D* irt = nullptr, * irt_res = nullptr;
    ID3D11RenderTargetView* irtv = nullptr;
    ID3D11ShaderResourceView* irt_srv = nullptr, * irt_res_srv = nullptr;
    int irt_w = 0, irt_h = 0, irt_ms = 0;

    explicit D3DRenderer(u16* v) : HwRenderer(v) {
        dev = d3d_device();
        ctx = d3d_context();
        const DxbcSet* pre = d3d_dxbc(k_gpu_dxbc, k_hlsl, "renderer");
        ID3DBlob* b;
        b = d3d_shader(pre, k_hlsl, "vs_main", "vs_5_0");
        dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs);
        D3D11_INPUT_ELEMENT_DESC il[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"ATTR", 0, DXGI_FORMAT_R32G32_UINT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"BOX", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"XC", 0, DXGI_FORMAT_R32_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"PW", 0, DXGI_FORMAT_R32_FLOAT, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        dev->CreateInputLayout(il, 7, b->GetBufferPointer(), b->GetBufferSize(), &layout);
        b->Release();
        b = d3d_shader(pre, k_hlsl, "vs_rect", "vs_5_0");
        dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_rect);
        b->Release();
        b = d3d_shader(pre, k_hlsl, "vs_full", "vs_5_0");
        dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_full);
        b->Release();
        if ((b = d3d_shader(pre, k_hlsl, "vs_bake", "vs_5_0"))) {
            dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_bake);
            b->Release();
        }
        if ((b = d3d_shader(pre, k_hlsl, "vs_ground", "vs_5_0"))) {
            const DXGI_FORMAT f3 = DXGI_FORMAT_R32G32B32_FLOAT;
            const D3D11_INPUT_ELEMENT_DESC gl[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"CORNER", 0, f3, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"CORNER", 1, f3, 1, 12, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"CORNER", 2, f3, 1, 24, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"BURNT", 0, f3, 1, 36, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"BURNT", 1, f3, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"BURNT", 2, f3, 1, 60, D3D11_INPUT_PER_INSTANCE_DATA, 1},
                {"HOW", 0, DXGI_FORMAT_R32G32_UINT, 1, 72, D3D11_INPUT_PER_INSTANCE_DATA, 1},
            };
            dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_ground);
            dev->CreateInputLayout(gl, 9, b->GetBufferPointer(), b->GetBufferSize(), &card_layout);
            b->Release();
        }
        if ((b = d3d_shader(pre, k_hlsl, "vs_model", "vs_5_0"))) {
            const D3D11_INPUT_ELEMENT_DESC ml[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            };
            dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_model);
            dev->CreateInputLayout(ml, 2, b->GetBufferPointer(), b->GetBufferSize(), &model_layout);
            b->Release();
        }
        if ((b = d3d_shader(pre, k_hlsl, "vs_body", "vs_5_0"))) {
            const D3D11_INPUT_ELEMENT_DESC bl[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"NORMAL", 0, DXGI_FORMAT_R16G16B16A16_SNORM, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"FACE", 0, DXGI_FORMAT_R16G16B16A16_SNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
            };
            dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_body);
            dev->CreateInputLayout(bl, 4, b->GetBufferPointer(), b->GetBufferSize(), &body_layout);
            b->Release();
        }
        if ((b = d3d_shader(pre, k_hlsl, "vs_solid", "vs_5_0"))) { // body_layout too
            dev->CreateVertexShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &vs_solid);
            b->Release();
        }
        // prefix: text before the HLSL; the precompiled shaders were made with the same (tools/build_shaders.py)
        auto mkps = [&](const char* prefix, const char* e, ID3D11PixelShader** out) {
            ID3DBlob* x = d3d_shader(pre, k_hlsl, e, "ps_5_0", prefix);
            dev->CreatePixelShader(x->GetBufferPointer(), x->GetBufferSize(), nullptr, out);
            x->Release();
        };
        mkps("", "ps_main", &ps);
        mkps("", "ps_upload", &ps_upload);
        mkps("", "ps_fill", &ps_fill);
        mkps("", "ps_down", &ps_down);
        mkps("", "ps_copy", &ps_copy);
        mkps("", "ps_resolve", &ps_resolve);
        mkps("", "ps_copy_ms", &ps_copy_ms);
        mkps("", "ps_fxaa", &ps_fxaa);
        mkps("", "ps_glyph", &ps_glyph);
        mkps("", "ps_bake", &ps_bake);
        mkps("#define PER_SAMPLE 1\n", "ps_main", &ps_sample);
        D3D11_SAMPLER_DESC sd = {};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&sd, &lin_smp);

        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = VB_SIZE * sizeof(HwVertex);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        dev->CreateBuffer(&bd, nullptr, &vb);
        bd.ByteWidth = sizeof(DrawCB);
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = 0;
        dev->CreateBuffer(&bd, nullptr, &cb);

        D3D11_BLEND_DESC bl = {};
        bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        dev->CreateBlendState(&bl, &bs_opaque);
        for (int m = 0; m <= BLEND_TIMES; m++) {
            D3D11_RENDER_TARGET_BLEND_DESC& r = bl.RenderTarget[0];
            r.BlendEnable = TRUE;
            r.SrcBlend = m == BLEND_TIMES ? D3D11_BLEND_ZERO : D3D11_BLEND_ONE;
            r.DestBlend = m == BLEND_TIMES ? D3D11_BLEND_SRC_COLOR : D3D11_BLEND_BLEND_FACTOR;
            r.BlendOp = m == 2 ? D3D11_BLEND_OP_REV_SUBTRACT : D3D11_BLEND_OP_ADD;
            r.SrcBlendAlpha = D3D11_BLEND_ONE;
            r.DestBlendAlpha = D3D11_BLEND_ZERO;
            r.BlendOpAlpha = D3D11_BLEND_OP_ADD;
            dev->CreateBlendState(&bl, &bs_mode[m]);
            if (m) continue;
            r.SrcBlend = D3D11_BLEND_BLEND_FACTOR;
            dev->CreateBlendState(&bl, &bs_veil);
        }
        D3D11_RASTERIZER_DESC rd = {};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.ScissorEnable = TRUE;
        rd.MultisampleEnable = TRUE; // per-sample coverage on multisampled targets (no effect on the others)
        dev->CreateRasterizerState(&rd, &rs);

        // native-resolution helpers
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = 1024;
        td.Height = 512;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        dev->CreateTexture2D(&td, nullptr, &up);
        dev->CreateShaderResourceView(up, nullptr, &up_srv);
        create_icon_atlas();
        create_glyph_atlas();
        td.BindFlags = D3D11_BIND_RENDER_TARGET;
        dev->CreateTexture2D(&td, nullptr, &down_rt);
        dev->CreateRenderTargetView(down_rt, nullptr, &down_rtv);
        td.BindFlags = 0;
        td.Usage = D3D11_USAGE_STAGING;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        dev->CreateTexture2D(&td, nullptr, &down_stage);

        create_targets(render_scale(), aa_samples(settings_aa(g_settings)));
        upload_rect(0, 0, 1024, 512);
    }

    template <typename T> static void release(T*& p) { if (p) p->Release(); p = nullptr; }

    void create_targets(int scale, int samples) override {
        release(rtv); release(rt_srv); release(rt);
        release(copy_rtv); release(copy_srv); release(copy);
        release(irtv); release(irt_srv); release(irt); release(irt_res_srv); release(irt_res);
        irt_w = irt_h = irt_ms = 0;
        S = scale;
        want_s = scale;
        want_ms = samples;
        // samples: as many as asked that the GPU supports, keeping the render target within 512 MB (8x
        // resolution: 4 samples at most)
        const double per_sample = 1024.0 * S * 512.0 * S * 4;
        MS = samples;
        while (MS > 1) {
            UINT q = 0;
            if (per_sample * MS <= 512.0 * 1024 * 1024 &&
                SUCCEEDED(dev->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, MS, &q)) && q > 0) break;
            MS /= 2;
        }
        // and all of them within 40% of the video memory budget (the rest: the game's other textures, the
        // screen, other programs): fewer samples first, then a lower resolution
        bool forced = false;
        const double budget = vram_budget(forced), most = budget * 0.4;
        if (budget > 0) {
            while (MS > 1 && targets_bytes(S, MS) > most) MS /= 2;
            while (S > 1 && targets_bytes(S, MS) > most) S--;
            plog("hardware renderer: video memory budget %.0f MB%s, render targets up to %.0f MB\n",
                 budget / 1048576, forced ? " (TB_GPU_BUDGET_MB)" : "", most / 1048576);
        }
        D3D11_TEXTURE2D_DESC td = {};
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        for (;;) { // out of video memory: fewer samples, then a lower resolution
            td.Width = 1024 * S;
            td.Height = 512 * S;
            td.SampleDesc.Count = MS;
            if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &rt))) {
                td.SampleDesc.Count = 1;
                if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &copy))) break;
                release(rt);
            }
            if (MS > 1) MS /= 2;
            else if (S > 1) S--;
            else fatal("cannot create the VRAM render target");
        }
        dev->CreateRenderTargetView(rt, nullptr, &rtv);
        dev->CreateShaderResourceView(rt, nullptr, &rt_srv);
        dev->CreateRenderTargetView(copy, nullptr, &copy_rtv);
        dev->CreateShaderResourceView(copy, nullptr, &copy_srv);
        float black[4] = {0, 0, 0, 0};
        ctx->ClearRenderTargetView(rtv, black);
        char asked[40] = "";
        if (S < scale) snprintf(asked, sizeof asked, " (%dx asked: video memory)", scale);
        if (MS > 1) plog("hardware renderer: %dx internal resolution%s (%dx%d VRAM), %d samples%s\n", S, asked,
                         1024 * S, 512 * S, MS, MS < samples ? " (fewer than asked: GPU or memory)" : "");
        else plog("hardware renderer: %dx internal resolution%s (%dx%d VRAM)%s\n", S, asked, 1024 * S, 512 * S,
                  samples > 1 ? ", no anti-aliasing samples (GPU or memory)" : "");
        draw_ahead();
    }

    // Every pair of shaders and blending a battle can need, drawn once with nothing in the scissor: many drivers finish a shader at
    // its first draw only, which was a picture late in the middle of a battle when the first thing of its kind came
    void draw_ahead() {
        const bool hd = settings_hd(g_settings);
        bind_target();
        const D3D11_RECT none = {0, 0, 0, 0};
        ctx->RSSetScissorRects(1, &none);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->PSSetShader(batch_shader(), nullptr, 0);
        set_cb(0, 1.0f);
        ID3D11Buffer* const no_buffers[2] = {};
        const UINT zero[2] = {};
        ctx->IASetVertexBuffers(0, 2, no_buffers, zero, zero);
        struct { ID3D11VertexShader* v; ID3D11InputLayout* in; bool blends; } const all[] = {{vs, layout, true}, {vs_model, model_layout, true}, {vs_ground, card_layout, false}, {vs_body, body_layout, false}, {vs_solid, body_layout, false}};
        for (const auto& a : all) {
            if (a.v != vs && !hd) break;
            if (!a.v || !a.in) continue;
            ctx->IASetInputLayout(a.in);
            ctx->VSSetShader(a.v, nullptr, 0);
            for (int m = -1; m < (a.blends ? BLEND_TIMES + hd : 0); m++) {
                const float half[4] = {.5f, .5f, .5f, 1};
                ctx->OMSetBlendState(m < 0 ? bs_opaque : bs_mode[m], m < 0 ? nullptr : half, 0xFFFFFFFF);
                if (a.v == vs_ground) ctx->DrawInstanced(3, 1, 0, 0); else ctx->Draw(3, 0);
            }
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }
    ID3D11PixelShader* batch_shader() const { return MS > 1 && aa_per_sample(settings_aa(g_settings)) ? ps_sample : ps; }

    // what the render target (ms samples), its copy and the in-between frame targets (at most as big again)
    // take at resolution multiple s, in bytes
    static double targets_bytes(int s, int ms) { return 1024.0 * s * 512.0 * s * 4 * (ms + 1) * 2; }

    // the video memory this process may use (DXGI's budget for the adapter's local memory: Windows 10 and
    // later), in bytes; 0 = not known (then only the 512 MB cap above). TB_GPU_BUDGET_MB sets it (forced),
    // to try what a small graphics card gets
    double vram_budget(bool& forced) {
        const char* e = getenv("TB_GPU_BUDGET_MB");
        forced = e && atoi(e) > 0;
        if (forced) return atoi(e) * 1048576.0;
        double b = 0;
        IDXGIDevice* dd = nullptr;
        IDXGIAdapter* ad = nullptr;
        IDXGIAdapter3* a3 = nullptr;
        DXGI_QUERY_VIDEO_MEMORY_INFO mi = {};
        if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice), (void**)&dd)) && SUCCEEDED(dd->GetAdapter(&ad)) &&
            SUCCEEDED(ad->QueryInterface(__uuidof(IDXGIAdapter3), (void**)&a3)) &&
            SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &mi)))
            b = (double)mi.Budget;
        release(a3);
        release(ad);
        release(dd);
        return b;
    }

    void set_cb(int pass, float factor, const float* rect = nullptr, const float* fillc = nullptr) {
        DrawCB c = make_cb(pass, factor, rect, fillc);
        ctx->UpdateSubresource(cb, 0, nullptr, &c, 0, 0);
    }

    void bind_target() {
        ctx->OMSetRenderTargets(1, redirect ? &irtv : &rtv, nullptr);
        D3D11_VIEWPORT vp = {(float)-tox, (float)-toy, 1024.0f * S, 512.0f * S, 0, 1};
        ctx->RSSetViewports(1, &vp);
        ctx->RSSetState(rs);
        ctx->OMSetDepthStencilState(nullptr, 0);
        ctx->VSSetConstantBuffers(0, 1, &cb);
        ctx->PSSetConstantBuffers(0, 1, &cb);
    }

    void sync_copy() override {
        if (!any_dirty) return;
        if (MS > 1) { // multisampled: average each pixel's samples into the copy, a draw per run of tiles
            ctx->OMSetRenderTargets(1, &copy_rtv, nullptr);
            D3D11_VIEWPORT vp = {0, 0, 1024.0f * S, 512.0f * S, 0, 1};
            ctx->RSSetViewports(1, &vp);
            ctx->RSSetState(rs);
            ctx->OMSetDepthStencilState(nullptr, 0);
            ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
            ctx->VSSetConstantBuffers(0, 1, &cb);
            ctx->PSSetConstantBuffers(0, 1, &cb);
            ctx->IASetInputLayout(nullptr);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            ctx->VSSetShader(vs_rect, nullptr, 0);
            ctx->PSSetShader(ps_resolve, nullptr, 0);
            ctx->PSSetShaderResources(3, 1, &rt_srv);
        }
        for (int ty = 0; ty < 16; ty++)
            for (int tx = 0; tx < 32;) {
                if (!dirty[ty][tx]) { tx++; continue; }
                int t0 = tx;
                while (tx < 32 && dirty[ty][tx]) { dirty[ty][tx] = false; tx++; }
                D3D11_BOX box = {(UINT)(t0 * 32 * S), (UINT)(ty * 32 * S), 0, (UINT)(tx * 32 * S), (UINT)((ty + 1) * 32 * S), 1};
                if (MS > 1) {
                    float r[4] = {(float)box.left, (float)box.top, (float)box.right, (float)box.bottom};
                    set_cb(0, 1.0f, r);
                    D3D11_RECT sc = {(LONG)box.left, (LONG)box.top, (LONG)box.right, (LONG)box.bottom};
                    ctx->RSSetScissorRects(1, &sc);
                    ctx->Draw(4, 0);
                } else {
                    ctx->CopySubresourceRegion(copy, 0, box.left, box.top, 0, rt, 0, &box);
                }
            }
        if (MS > 1) {
            ID3D11ShaderResourceView* none = nullptr;
            ctx->PSSetShaderResources(3, 1, &none);
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
        }
        any_dirty = false;
    }

    // ------------------------------------------------------------ batching
    // button glyph atlas with a mip chain, so the glyphs stay clean at every internal resolution
    void create_icon_atlas() {
        int aw, ah;
        const u32* px = icon_atlas_pixels(aw, ah);
        if (!px) return;
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = aw;
        td.Height = ah;
        td.MipLevels = 0;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ID3D11Texture2D* tex = nullptr;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &tex))) { plog("icons: cannot create glyph atlas\n"); return; }
        ctx->UpdateSubresource(tex, 0, nullptr, px, aw * 4, 0);
        dev->CreateShaderResourceView(tex, nullptr, &icon_srv);
        ctx->GenerateMips(icon_srv);
        tex->Release();
        D3D11_SAMPLER_DESC sd = {};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        dev->CreateSamplerState(&sd, &icon_smp);
    }

    bool hd_back_picture(const u32* rgba, int w, int h) override {
        flush(); // what is waiting was drawn with the picture before
        release(back_srv);
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = w;
        td.Height = h;
        td.MipLevels = 0;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ID3D11Texture2D* tex = nullptr;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &tex))) { plog("hd backdrop: cannot create its texture\n"); return false; }
        ctx->UpdateSubresource(tex, 0, nullptr, rgba, w * 4, 0);
        const HRESULT hr = dev->CreateShaderResourceView(tex, nullptr, &back_srv);
        tex->Release();
        if (FAILED(hr)) { back_srv = nullptr; return false; }
        ctx->GenerateMips(back_srv);
        if (!back_smp) {
            D3D11_SAMPLER_DESC sd = {};
            sd.Filter = D3D11_FILTER_ANISOTROPIC;
            sd.MaxAnisotropy = 8;
            sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
            sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
            sd.MaxLOD = D3D11_FLOAT32_MAX;
            if (FAILED(dev->CreateSamplerState(&sd, &back_smp))) { back_smp = nullptr; release(back_srv); return false; }
        }
        return true;
    }

    // the atlas, h high: a mip chain, its top level drawn into (ps_glyph); false = no memory for it
    bool make_glyph_tex(int h, ID3D11Texture2D*& tex, ID3D11ShaderResourceView*& srv,
                        ID3D11RenderTargetView*& rtv) {
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = GLYPH_ATLAS;
        td.Height = h;
        td.MipLevels = 0;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        D3D11_RENDER_TARGET_VIEW_DESC rd = {};
        rd.Format = td.Format;
        rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        if (SUCCEEDED(dev->CreateTexture2D(&td, nullptr, &tex)) &&
            SUCCEEDED(dev->CreateShaderResourceView(tex, nullptr, &srv)) &&
            SUCCEEDED(dev->CreateRenderTargetView(tex, &rd, &rtv))) return true;
        release(rtv);
        release(srv);
        release(tex);
        return false;
    }

    void create_glyph_atlas() {
        if (!make_glyph_tex(GLYPH_FIRST, glyph_tex, glyph_srv, glyph_rtv)) {
            plog("hd text: cannot create the glyph atlas\n");
            return;
        }
        glyph_h = GLYPH_FIRST;
        D3D11_TEXTURE2D_DESC td = {};
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.Width = GLYPH_SRC_W;
        td.Height = GLYPH_SRC_H;
        td.MipLevels = 1;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        td.MiscFlags = 0;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &glyph_src))) {
            plog("hd text: cannot create the glyph source texture\n");
            glyph_srv->Release();
            glyph_srv = nullptr; // glyph_place then always declines
            return;
        }
        dev->CreateShaderResourceView(glyph_src, nullptr, &glyph_src_srv);
        glyph_ok = true;
        glyph_reset();
    }

    // reconstruct letter g into the atlas cell at x, y (w x h pixels) on the GPU
    void glyph_draw(const HdGlyph& g, int x, int y, int w, int h) override {
        static std::vector<u32> cell; // the port's font: the cell made on the CPU
        cell.resize((size_t)w * h);
        if (hd_text_letter(g, cell.data(), w, h)) {
            const D3D11_BOX b = {(UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1};
            ctx->UpdateSubresource(glyph_tex, 0, &b, cell.data(), (UINT)w * 4, 0);
            return;
        }
        u8 src[GLYPH_SRC_W * GLYPH_SRC_H * 4];
        int fw, fh;
        hd_text_source(g, src, GLYPH_SRC_W, fw, fh);
        const D3D11_BOX sb = {0, 0, 0, (UINT)fw, (UINT)fh, 1};
        ctx->UpdateSubresource(glyph_src, 0, &sb, src, GLYPH_SRC_W * 4, 0);
        const float r[4] = {(float)x, (float)y, (float)g.style, 0};
        set_cb(0, 1.0f, r);
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(5, 1, &none); // the atlas, about to be drawn into
        ctx->OMSetRenderTargets(1, &glyph_rtv, nullptr);
        const D3D11_VIEWPORT vp = {(float)x, (float)y, (float)w, (float)h, 0, 1};
        ctx->RSSetViewports(1, &vp);
        const D3D11_RECT sc = {x, y, x + w, y + h};
        ctx->RSSetScissorRects(1, &sc);
        ctx->RSSetState(rs);
        ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs_full, nullptr, 0);
        ctx->PSSetShader(ps_glyph, nullptr, 0);
        ctx->PSSetConstantBuffers(0, 1, &cb);
        ctx->PSSetShaderResources(6, 1, &glyph_src_srv);
        ctx->Draw(3, 0);
        ctx->PSSetShaderResources(6, 1, &none);
        ctx->OMSetRenderTargets(0, nullptr, nullptr); // the next pass binds its own target
    }

    void glyph_clear() override {
        static const float zero[4] = {};
        if (glyph_rtv) ctx->ClearRenderTargetView(glyph_rtv, zero);
    }

    // a taller atlas: cleared, the old top level copied to the same place (the mip chain is made again)
    bool glyph_grow(int h) override {
        ID3D11Texture2D* tex = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        if (!make_glyph_tex(h, tex, srv, rtv)) {
            plog("hd text: no memory for a %dx%d glyph atlas, it stays %d high\n", GLYPH_ATLAS, h, glyph_h);
            return false;
        }
        static const float zero[4] = {};
        ctx->ClearRenderTargetView(rtv, zero);
        const D3D11_BOX box = {0, 0, 0, (UINT)GLYPH_ATLAS, (UINT)glyph_h, 1};
        ctx->CopySubresourceRegion(tex, 0, 0, 0, 0, glyph_tex, 0, &box);
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(5, 1, &none);
        release(glyph_rtv);
        release(glyph_srv);
        release(glyph_tex);
        glyph_tex = tex;
        glyph_srv = srv;
        glyph_rtv = rtv;
        glyph_h = h;
        glyph_mips = true;
        plog("hd text: glyph atlas now %dx%d\n", GLYPH_ATLAS, h);
        return true;
    }

    void xc_upload(int x, int y, int w, int h, const u32* rgba) override {
        if (!xc_tex) return;
        const D3D11_BOX b = {(UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1};
        ctx->UpdateSubresource(xc_tex, 0, &b, rgba, (UINT)w * 4, 0);
    }

    bool xc_create(int side) override {
        release(xc_srv); release(xc_rtv); release(xc_tex);
        if (side <= 0 || !vs_bake || !ps_bake) return false;
        D3D11_TEXTURE2D_DESC td = {};
        td.Width = td.Height = (UINT)side;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        if (FAILED(dev->CreateTexture2D(&td, nullptr, &xc_tex)) || FAILED(dev->CreateShaderResourceView(xc_tex, nullptr, &xc_srv)) ||
            FAILED(dev->CreateRenderTargetView(xc_tex, nullptr, &xc_rtv))) {
            release(xc_srv); release(xc_rtv); release(xc_tex);
            return false;
        }
        return true;
    }

    // the queued xBR cache cells, drawn from copy before the batch that samples them
    void bake_cells() {
        if (xc_rtv) {
            ID3D11ShaderResourceView* none = nullptr;
            ctx->PSSetShaderResources(7, 1, &none); // the atlas, about to be drawn into
            ctx->OMSetRenderTargets(1, &xc_rtv, nullptr);
            const D3D11_VIEWPORT vp = {0, 0, (float)xc_side, (float)xc_side, 0, 1};
            ctx->RSSetViewports(1, &vp);
            const D3D11_RECT sc = {0, 0, xc_side, xc_side};
            ctx->RSSetScissorRects(1, &sc);
            ctx->RSSetState(rs);
            ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
            ctx->IASetInputLayout(layout);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->VSSetShader(vs_bake, nullptr, 0);
            ctx->PSSetShader(ps_bake, nullptr, 0);
            ctx->VSSetConstantBuffers(0, 1, &cb);
            ctx->PSSetConstantBuffers(0, 1, &cb);
            ctx->PSSetShaderResources(0, 1, &copy_srv);
            const float r[4] = {(float)xc_side, 0, 0, 0};
            set_cb(0, 1.0f, r);
            UINT stride = sizeof(HwVertex), offset = 0;
            ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
            for (size_t done = 0; done < xc_bakes.size();) {
                const size_t n = std::min(xc_bakes.size() - done, (size_t)(VB_SIZE / 6 * 6));
                UINT first;
                if (!vb_write(xc_bakes.data() + done, n, first)) break;
                ctx->Draw((UINT)n, first);
                done += n;
            }
            ctx->PSSetShaderResources(0, 1, &none);
            ctx->OMSetRenderTargets(0, nullptr, nullptr); // the batch binds its own target
        }
        xc_bakes.clear();
    }

    // Like the other renderer, a batch keeps the primitives of every blending and scissor that follow one another (runs):
    // its vertices go to the graphics card once, and a run is a Draw with its own state. One batch for each was hundreds of
    // them in an HD picture, each setting all of the state again.
    bool joins() const override { return true; }
    void draw_run(const Run& run, UINT first, UINT n) {
        const D3D11_RECT sc = {run.scissor.x0, run.scissor.y0, run.scissor.x1, run.scissor.y1};
        ctx->RSSetScissorRects(1, &sc);
        batch_mode = run.mode; batch_over = run.over; // blend_source(), blend_target()
        const float to = blend_target(), bf[4] = {to, to, to, 1.0f};
        if (run.kind == 0) {
            set_cb(0, 1.0f);
            ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
            ctx->Draw(n, first);
        } else if (run.kind == 1) {
            set_cb(0, blend_source());
            ctx->OMSetBlendState(bs_mode[batch_mode], bf, 0xFFFFFFFF);
            ctx->Draw(n, first);
        } else {
            set_cb(1, 1.0f);
            ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
            ctx->Draw(n, first);
            set_cb(2, blend_source());
            ctx->OMSetBlendState(bs_mode[batch_mode], bf, 0xFFFFFFFF);
            ctx->Draw(n, first);
        }
    }

    // ------------------------------------------------------------ the HD ground from the card's memory (hd_card.h)
    bool card_make(bool ahead) override {
        ID3D11Buffer*& points = card_points[card.count()], *& corners = card_corners[card.count()];
        if (!vs_ground || !card_layout) return false;
        D3D11_BUFFER_DESC bd = {};
        if (!card_tris) {
            bd.ByteWidth = (UINT)(HdCard::TRIS * sizeof(HdCard::Tri) * 2);
            bd.Usage = D3D11_USAGE_DYNAMIC;
            bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(dev->CreateBuffer(&bd, nullptr, &card_tris))) return false;
            card_at = 0;
        }
        bd = {};
        bd.Usage = D3D11_USAGE_DEFAULT;
        if (!card_cb) {
            bd.ByteWidth = sizeof(HdCard::Shared);
            bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            if (FAILED(dev->CreateBuffer(&bd, nullptr, &card_cb))) return false;
        }
        const std::vector<HdPoint> nothing(ahead ? HdCard::POINTS : 0); // written now: some drivers find the memory at the first write only
        const D3D11_SUBRESOURCE_DATA from = {nothing.data(), 0, 0}, * const first = ahead ? &from : nullptr;
        bd.ByteWidth = HdCard::POINTS * (UINT)sizeof(HdPoint);
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        if (FAILED(dev->CreateBuffer(&bd, first, &points))) return false;
        bd.ByteWidth = HdCard::POINTS * 3 * (UINT)sizeof(u16);
        bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        if (SUCCEEDED(dev->CreateBuffer(&bd, first, &corners))) return true;
        release(points);
        return false;
    }

    template <typename T> void card_upload(ID3D11Buffer* const* pages, const std::vector<HdCard::Part>& parts, const T* from) {
        for (const HdCard::Part& p : parts) {
            const D3D11_BOX box = {p.to * (UINT)sizeof(T), 0, 0, (p.to + p.n) * (UINT)sizeof(T), 1, 1};
            ctx->UpdateSubresource(pages[p.page], 0, &box, from, 0, 0);
            from += p.n;
        }
    }

    bool card_models() override {
        if (model_vb && model_cb) return true;
        if (no_models || !vs_model || !model_layout) return false;
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = (UINT)(HdCard::MODELS * sizeof(HdVertex) * 2);
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        no_models = FAILED(dev->CreateBuffer(&bd, nullptr, &model_vb));
        bd = {};
        bd.ByteWidth = sizeof(HdCard::Draw::Moved);
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        no_models = no_models || FAILED(dev->CreateBuffer(&bd, nullptr, &model_cb));
        return !no_models;
    }

    bool card_body(int pic) override {
        const auto it = card_bodies.find((u32)pic);
        if (it != card_bodies.end()) return it->second.n != 0;
        Body& b = card_bodies[(u32)pic];
        b = {};
        if (!vs_body || !body_layout || !body_cb_made()) return false;
        D3D11_BUFFER_DESC bd = {};
        const HdBodyShape& s = hd_buddy_shape(pic);
        if (s.points.empty()) return false;
        bd.Usage = D3D11_USAGE_IMMUTABLE;
        bd.ByteWidth = (UINT)(s.points.size() * sizeof(HdBodyPoint));
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA from = {s.points.data(), 0, 0};
        if (FAILED(dev->CreateBuffer(&bd, &from, &b.points))) return false;
        bd.ByteWidth = (UINT)(s.corners.size() * sizeof(u16));
        bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        from.pSysMem = s.corners.data();
        if (FAILED(dev->CreateBuffer(&bd, &from, &b.corners))) { release(b.points); return false; }
        b.line = s.line; b.first = s.first; b.n = (u32)s.corners.size();
        return true;
    }

    bool body_cb_made() {
        if (body_cb) return true;
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = sizeof(HdBodySeen);
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(dev->CreateBuffer(&bd, nullptr, &body_cb));
    }

    bool card_solid(const HdSolid& s) override {
        Solid& b = card_solids[s.id];
        if (b.made == s.made && s.changed.empty()) return b.points;
        if (!vs_solid || !body_layout || !body_cb_made()) return false;
        D3D11_BUFFER_DESC bd = {};
        if (!order_ib) {
            bd.ByteWidth = (UINT)(HdCard::ORDER * sizeof(u16) * 2);
            bd.Usage = D3D11_USAGE_DYNAMIC;
            bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
            bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(dev->CreateBuffer(&bd, nullptr, &order_ib))) return false;
            order_at = 0;
        }
        if (b.made != s.made) {
            release(b.points); release(b.order);
            b.made = s.made;
            s.changed.clear();
            bd = {};
            bd.Usage = D3D11_USAGE_DEFAULT;
            bd.ByteWidth = (UINT)(s.points.size() * sizeof(HdBodyPoint));
            bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            D3D11_SUBRESOURCE_DATA from = {s.points.data(), 0, 0};
            if (FAILED(dev->CreateBuffer(&bd, &from, &b.points))) { b.points = nullptr; return false; }
            if (s.order.empty()) return true;
            bd.ByteWidth = (UINT)(s.order.size() * sizeof(u32));
            bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
            from.pSysMem = s.order.data();
            if (FAILED(dev->CreateBuffer(&bd, &from, &b.order))) release(b.points);
            return b.points;
        }
        if (b.points) for (const HdSolid::Part& p : s.changed) {
            const D3D11_BOX box = {p.from * (UINT)sizeof(HdBodyPoint), 0, 0, (p.from + p.n) * (UINT)sizeof(HdBodyPoint), 1, 1};
            ctx->UpdateSubresource(b.points, 0, &box, s.points.data() + p.from, 0, 0);
        }
        s.changed.clear();
        return b.points;
    }

    // a batch's part of a buffer that is written from its start to its end like vb (`most`: how many it takes); where it is, or ~0u
    template <typename T> UINT to_ring(ID3D11Buffer* b, UINT& at, size_t most, const std::vector<T>& from) {
        if (from.empty()) return ~0u;
        if (at + from.size() > most) at = 0;
        D3D11_MAPPED_SUBRESOURCE m;
        if (FAILED(ctx->Map(b, 0, at ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD, 0, &m))) return ~0u; // device lost
        memcpy((T*)m.pData + at, from.data(), from.size() * sizeof(T));
        ctx->Unmap(b, 0);
        const UINT start = at;
        at += (UINT)from.size();
        return start;
    }

    struct Sent { UINT tris = ~0u, models = ~0u, order = ~0u; };
    Sent card_send() { // what this batch's ground and models need, and where they are
        card_upload(card_points, card.to_points, card.new_points.data());
        card_upload(card_corners, card.to_corners, card.new_corners.data());
        card.uploaded();
        Sent sent;
        sent.tris = to_ring(card_tris, card_at, HdCard::TRIS * 2, card.tris);
        sent.models = to_ring(model_vb, model_at, HdCard::MODELS * 2, card.models);
        sent.order = to_ring(order_ib, order_at, HdCard::ORDER * 2, card.order);
        return sent;
    }

    void batch_input() {
        ctx->IASetInputLayout(layout);
        ctx->VSSetShader(vs, nullptr, 0);
        const UINT stride = sizeof(HwVertex), offset = 0;
        ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    }

    void card_input(HdCard::How how) {
        const bool ground = how == HdCard::GROUND, model = how == HdCard::MODEL;
        ctx->IASetInputLayout(ground ? card_layout : model ? model_layout : body_layout);
        ctx->VSSetShader(ground ? vs_ground : model ? vs_model : how == HdCard::BODY ? vs_body : vs_solid, nullptr, 0);
        ctx->VSSetConstantBuffers(1, 1, ground ? &card_cb : model ? &model_cb : &body_cb);
        const UINT stride = ground ? sizeof(HdCard::Tri) : sizeof(HdVertex), offset = 0;
        if (ground || model) ctx->IASetVertexBuffers(ground ? 1 : 0, 1, ground ? &card_tris : &model_vb, &stride, &offset);
    }

    // what of the card's own comes before vertex `until` of the batch
    void card_draw(const Sent& sent, size_t& next, size_t until) {
        if (next >= card.draws.size() || card.draws[next].before > until) return;
        const HdCard::Draw* was = nullptr;
        bool pictured = false; // the backdrop's picture is in the icons' place
        auto picture = [&](bool on) {
            if (on == pictured) return;
            pictured = on;
            ctx->PSSetShaderResources(2, 1, on ? &back_srv : &icon_srv);
            ctx->PSSetSamplers(0, 1, on ? &back_smp : &icon_smp);
        };
        for (; next < card.draws.size() && card.draws[next].before <= until; next++) {
            const HdCard::Draw& d = card.draws[next];
            const HdCard::Draw* const like = was && was->how == d.how ? was : nullptr;
            if (!like) card_input(d.how);
            picture(d.picture);
            if (!was || was->kind != d.kind || (d.kind && (was->mode != d.mode || was->over != d.over))) {
                batch_mode = d.mode; batch_over = d.over; // blend_source(), blend_target()
                const float to = blend_target(), bf[4] = {to, to, to, 1.0f};
                set_cb(0, d.kind ? blend_source() : 1.0f);
                ctx->OMSetBlendState(d.kind ? bs_mode[d.mode] : bs_opaque, d.kind ? bf : nullptr, 0xFFFFFFFF);
            }
            if (!was || was->x0 != d.x0 || was->y0 != d.y0 || was->x1 != d.x1 || was->y1 != d.y1) {
                const D3D11_RECT sc = {d.x0, d.y0, d.x1, d.y1};
                ctx->RSSetScissorRects(1, &sc);
            }
            was = &d;
            if (d.how == HdCard::GROUND) {
                if (!like || like->net != d.net) {
                    const HdCard::Shared s = HdCard::shared(d.net);
                    ctx->UpdateSubresource(card_cb, 0, nullptr, &s, 0, 0);
                }
                if (!like || like->what.page != d.what.page) card_shape(card_points[d.what.page], sizeof(HdPoint), card_corners[d.what.page]);
                if (sent.tris != ~0u) ctx->DrawIndexedInstanced(d.what.n, 1, d.what.first, (INT)d.what.points, sent.tris + d.first);
            } else if (d.how == HdCard::MODEL) {
                if (!like || memcmp(&like->moved, &d.moved, sizeof d.moved)) ctx->UpdateSubresource(model_cb, 0, nullptr, &d.moved, 0, 0);
                if (sent.models != ~0u) ctx->Draw(d.n, sent.models + d.first);
            } else if (d.how == HdCard::SOLID) {
                const Solid& b = card_solids[d.pic];
                if (!like || like->pic != d.pic || like->fixed != d.fixed) card_shape(b.points, sizeof(HdBodyPoint), d.fixed ? b.order : order_ib, d.fixed ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_R16_UINT);
                if (!like || like->body != d.body) ctx->UpdateSubresource(body_cb, 0, nullptr, &card.bodies[d.body], 0, 0);
                if (d.fixed || sent.order != ~0u) ctx->DrawIndexed(d.n, (d.fixed ? 0 : sent.order) + d.first, 0);
            } else {
                const Body& b = card_bodies[d.pic];
                const HdBodySeen& s = card.bodies[d.body];
                card_shape(b.points, sizeof(HdBodyPoint), b.corners);
                ctx->UpdateSubresource(body_cb, 0, nullptr, &s, 0, 0);
                const u32 from = s.row[3] > 0 ? 0 : b.line, end = s.light[3] > 0 ? b.line + b.first : b.n;
                ctx->DrawIndexed(end - from, from, 0);
            }
        }
        picture(false);
        batch_input();
    }
    void card_shape(ID3D11Buffer* points, UINT stride, ID3D11Buffer* corners, DXGI_FORMAT size = DXGI_FORMAT_R16_UINT) {
        const UINT offset = 0;
        ctx->IASetVertexBuffers(0, 1, &points, &stride, &offset);
        ctx->IASetIndexBuffer(corners, size, 0);
    }

    void flush() override {
        hd_wait(); // the ground's shapes still being worked out
        if (!xc_bakes.empty()) bake_cells();
        if (batch.empty() && card.draws.empty()) return;
        if (glyph_mips && glyph_srv) { ctx->GenerateMips(glyph_srv); glyph_mips = false; }
        bind_target();
        batch_input();
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->PSSetShader(batch_shader(), nullptr, 0);
        ctx->PSSetShaderResources(0, 1, &copy_srv);
        const bool back = batch_back && back_srv && back_smp;
        ctx->PSSetShaderResources(2, 1, back ? &back_srv : &icon_srv);
        ctx->PSSetShaderResources(5, 1, &glyph_srv);
        ctx->PSSetShaderResources(7, 1, &xc_srv);
        ctx->PSSetSamplers(0, 1, back ? &back_smp : &icon_smp);
        ctx->PSSetSamplers(1, 1, &lin_smp);
        if (batch.size() > run_from) runs.push_back({run_from, batch_kind, batch_mode, batch_over, batch_scissor});
        timing_batch(runs.size() + card.draws.size(), batch.size() + card.models.size());
        const Sent sent = card_send();
        size_t ground = 0;
        for (size_t done = 0, r0 = 0; done < batch.size();) {
            const size_t n = std::min(batch.size() - done, (size_t)(VB_SIZE / 6 * 6)), start = done; // whole triangles
            UINT first;
            if (!vb_write(batch.data() + done, n, first)) break;
            done += n;
            for (size_t r = r0; r < runs.size() && runs[r].from < done; r++) { // the runs with vertices among these
                const size_t end = r + 1 < runs.size() ? runs[r + 1].from : batch.size(), a = std::max(start, runs[r].from), b = std::min(done, end);
                if (end <= done) r0 = r + 1;
                for (size_t c = a; c < b;) { // the ground lies between them, as the game has ordered it
                    card_draw(sent, ground, c);
                    const size_t e = ground < card.draws.size() ? std::min(b, card.draws[ground].before) : b;
                    draw_run(runs[r], first + (UINT)(c - start), (UINT)(e - c));
                    c = e;
                }
            }
        }
        card_draw(sent, ground, batch.size());
        card.sent();
        runs.clear();
        run_from = 0;
        batch.clear();
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(0, 1, &none);
        ctx->PSSetShaderResources(7, 1, &none); // free to be drawn into by the next cells
    }

    // ------------------------------------------------------------ vram operations
    void draw_rect_pass(ID3D11PixelShader* p, ID3D11ShaderResourceView* srv, int x, int y, int w, int h, const float* col, bool veil = false) {
        bind_target();
        float r[4] = {(float)(x * S), (float)(y * S), (float)((x + w) * S), (float)((y + h) * S)};
        set_cb(0, 1.0f, r, col);
        D3D11_RECT sc = {x * S - tox, y * S - toy, (x + w) * S - tox, (y + h) * S - toy};
        ctx->RSSetScissorRects(1, &sc);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->VSSetShader(vs_rect, nullptr, 0);
        ctx->PSSetShader(p, nullptr, 0);
        ID3D11ShaderResourceView* srvs[2] = {nullptr, srv};
        ctx->PSSetShaderResources(0, 2, srvs);
        const float half[4] = {.5f, .5f, .5f, 1};
        ctx->OMSetBlendState(veil ? bs_veil : bs_opaque, veil ? half : nullptr, 0xFFFFFFFF);
        ctx->Draw(4, 0);
        ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
        ctx->PSSetShaderResources(0, 2, none);
        if (!redirect) mark_dirty(x, y, x + w - 1, y + h - 1);
    }

    void upload_pixels(int x, int y, int w, int h, const u32* rgba) override {
        D3D11_BOX box = {(UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1};
        ctx->UpdateSubresource(up, 0, &box, rgba, w * 4, 0);
        draw_rect_pass(ps_upload, up_srv, x, y, w, h, nullptr);
    }

    void fill_rect(int x, int y, int w, int h, const float* col) override { draw_rect_pass(ps_fill, nullptr, x, y, w, h, col); }

    void copy_rect(int sx, int sy, int dx, int dy, int w, int h) override {
        if (MS > 1) { // a multisampled texture takes no region copies: draw the source over the destination
            copy_off[0] = (sx - dx) * S;
            copy_off[1] = (sy - dy) * S;
            draw_rect_pass(ps_copy, copy_srv, dx, dy, w, h, nullptr);
            copy_off[0] = copy_off[1] = 0;
            return;
        }
        D3D11_BOX box = {(UINT)(sx * S), (UINT)(sy * S), 0, (UINT)((sx + w) * S), (UINT)((sy + h) * S), 1};
        ctx->CopySubresourceRegion(rt, 0, dx * S, dy * S, 0, copy, 0, &box);
        mark_dirty(dx, dy, dx + w - 1, dy + h - 1);
    }

    void veil_save(int x, int y, int w, int h) override {
        if (!redirect) { sync_copy(); return; }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        if (MS > 1) ctx->ResolveSubresource(irt_res, 0, irt, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
        const int fx = x * S - tox, fy = y * S - toy;
        const D3D11_BOX box = {(UINT)fx, (UINT)fy, 0, (UINT)std::min(fx + w * S, irt_w), (UINT)std::min(fy + h * S, irt_h), 1};
        if (box.left < box.right && box.top < box.bottom) ctx->CopySubresourceRegion(copy, 0, x * S, y * S, 0, MS > 1 ? irt_res : irt, 0, &box);
    }
    void veil_mix(int x, int y, int w, int h) override {
        copy_off[0] = tox; copy_off[1] = toy;
        draw_rect_pass(ps_copy, copy_srv, x, y, w, h, nullptr, true);
        copy_off[0] = copy_off[1] = 0;
    }

    void download(int x, int y, int w, int h) override {
        // downsample the upscaled VRAM (its single-sample copy, brought up to date), then read it back
        sync_copy();
        bind_target();
        ctx->OMSetRenderTargets(1, &down_rtv, nullptr);
        D3D11_VIEWPORT vp = {0, 0, 1024, 512, 0, 1};
        ctx->RSSetViewports(1, &vp);
        float r[4] = {(float)(x * S), (float)(y * S), (float)((x + w) * S), (float)((y + h) * S)};
        set_cb(0, 1.0f, r, nullptr);
        D3D11_RECT sc = {x, y, x + w, y + h};
        ctx->RSSetScissorRects(1, &sc);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        ctx->VSSetShader(vs_rect, nullptr, 0);
        ctx->PSSetShader(ps_down, nullptr, 0);
        ctx->PSSetShaderResources(0, 1, &copy_srv);
        ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
        // vs_rect divides by the scale, so feed it native coordinates scaled by S on a 1024x512 target
        ctx->Draw(4, 0);
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(0, 1, &none);
        D3D11_BOX box = {(UINT)x, (UINT)y, 0, (UINT)(x + w), (UINT)(y + h), 1};
        ctx->CopySubresourceRegion(down_stage, 0, x, y, 0, down_rt, 0, &box);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(down_stage, 0, D3D11_MAP_READ, 0, &m))) {
            for (int yy = 0; yy < h; yy++) {
                const u32* row = (const u32*)((const u8*)m.pData + (y + yy) * m.RowPitch);
                for (int xx = 0; xx < w; xx++) shadow[(y + yy) * 1024 + x + xx] = rgba_to_555(row[x + xx]);
            }
            ctx->Unmap(down_stage, 0);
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
            release(irtv); release(irt_srv); release(irt); release(irt_res_srv); release(irt_res);
            irt_w = irt_h = irt_ms = 0;
            D3D11_TEXTURE2D_DESC td = {};
            td.Width = w;
            td.Height = h;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = MS;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(dev->CreateTexture2D(&td, nullptr, &irt))) return false;
            dev->CreateRenderTargetView(irt, nullptr, &irtv);
            dev->CreateShaderResourceView(irt, nullptr, &irt_srv);
            if (MS > 1) {
                td.SampleDesc.Count = 1;
                td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                if (FAILED(dev->CreateTexture2D(&td, nullptr, &irt_res))) { release(irtv); release(irt_srv); release(irt); return false; }
                dev->CreateShaderResourceView(irt_res, nullptr, &irt_res_srv);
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
        if (MS > 1) { // sample by sample (no region copies between multisampled textures)
            ctx->OMSetRenderTargets(1, &irtv, nullptr);
            D3D11_VIEWPORT vp = {0, 0, (float)irt_w, (float)irt_h, 0, 1};
            ctx->RSSetViewports(1, &vp);
            D3D11_RECT sc = {0, 0, irt_w, irt_h};
            ctx->RSSetScissorRects(1, &sc);
            ctx->RSSetState(rs);
            ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
            copy_off[0] = d.x * S;
            copy_off[1] = d.y * S;
            set_cb(0, 1.0f);
            copy_off[0] = copy_off[1] = 0;
            ctx->VSSetConstantBuffers(0, 1, &cb);
            ctx->PSSetConstantBuffers(0, 1, &cb);
            ctx->IASetInputLayout(nullptr);
            ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ctx->VSSetShader(vs_full, nullptr, 0);
            ctx->PSSetShader(ps_copy_ms, nullptr, 0);
            ctx->PSSetShaderResources(3, 1, &rt_srv);
            ctx->Draw(3, 0);
            ID3D11ShaderResourceView* none = nullptr;
            ctx->PSSetShaderResources(3, 1, &none);
        } else {
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            D3D11_BOX box = {(UINT)(d.x * S), (UINT)(d.y * S), 0, (UINT)(d.x * S + irt_w), (UINT)(d.y * S + irt_h), 1};
            ctx->CopySubresourceRegion(irt, 0, 0, 0, 0, rt, 0, &box);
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
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        if (MS > 1) ctx->ResolveSubresource(irt_res, 0, irt, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
        show(MS > 1 ? irt_res_srv : irt_srv, 0, 0, irt_w, irt_h, irt_w, irt_h, d, pace);
    }

    // ------------------------------------------------------------ the picture on screen
    // FXAA over w x h pixels at (x, y) of src (tw x th) into `post`; false if it could not
    bool fxaa(ID3D11ShaderResourceView* src, int x, int y, int w, int h, int tw, int th) {
        w = std::min(w, tw - x);
        h = std::min(h, th - y);
        if (w <= 0 || h <= 0) return false;
        if (w != post_w || h != post_h) {
            release(post_rtv); release(post_srv); release(post);
            post_w = post_h = 0;
            D3D11_TEXTURE2D_DESC td = {};
            td.Width = w;
            td.Height = h;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_DEFAULT;
            td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(dev->CreateTexture2D(&td, nullptr, &post))) return false;
            dev->CreateRenderTargetView(post, nullptr, &post_rtv);
            dev->CreateShaderResourceView(post, nullptr, &post_srv);
            post_w = w;
            post_h = h;
        }
        ctx->OMSetRenderTargets(1, &post_rtv, nullptr);
        D3D11_VIEWPORT vp = {0, 0, (float)w, (float)h, 0, 1};
        ctx->RSSetViewports(1, &vp);
        D3D11_RECT sc = {0, 0, w, h};
        ctx->RSSetScissorRects(1, &sc);
        ctx->RSSetState(rs);
        ctx->OMSetBlendState(bs_opaque, nullptr, 0xFFFFFFFF);
        float r[4] = {(float)x, (float)y, 1.0f / tw, 1.0f / th};
        float lim[4] = {(x + 0.5f) / tw, (y + 0.5f) / th, (x + w - 0.5f) / tw, (y + h - 0.5f) / th};
        set_cb(0, 1.0f, r, lim);
        ctx->VSSetConstantBuffers(0, 1, &cb);
        ctx->PSSetConstantBuffers(0, 1, &cb);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(vs_full, nullptr, 0);
        ctx->PSSetShader(ps_fxaa, nullptr, 0);
        ctx->PSSetShaderResources(4, 1, &src);
        ctx->PSSetSamplers(1, 1, &lin_smp);
        ctx->Draw(3, 0);
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(4, 1, &none);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        return true;
    }

    // show w x h pixels at (x, y) of src (tw x th), through FXAA when it is on; pace = wait for the next vblank
    void show(ID3D11ShaderResourceView* src, int x, int y, int w, int h, int tw, int th, const DisplayInfo& d, bool pace) {
        ID3D11ShaderResourceView* srv = src;
        float u0 = (float)x / tw, v0 = (float)y / th, u1 = (float)(x + w) / tw, v1 = (float)(y + h) / th;
        if (settings_aa(g_settings) == AA_FXAA && fxaa(src, x, y, w, h, tw, th)) {
            srv = post_srv;
            u0 = v0 = 0;
            u1 = v1 = 1;
            w = post_w;
            h = post_h;
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        if (pace) d3d_present_texture(srv, u0, v0, u1, v1, w, h, d.h, d.enabled);
        else d3d_show(srv, u0, v0, u1, v1, w, h, d.h, d.enabled);
    }

    void show_vram(const DisplayInfo& d) override {
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        if (MS > 1) sync_copy(); // the screen shows the resolved copy
        show(MS > 1 ? copy_srv : rt_srv, d.x * S, d.y * S, d.w * S, d.h * S, 1024 * S, 512 * S, d, true);
    }
};

Renderer* renderer_create_d3d11(u16* vram) {
    if (!d3d_device()) return nullptr;
    return new D3DRenderer(vram);
}

Renderer* renderer_create_hardware(u16* vram) {
    if (g_settings.renderer != 1) return nullptr;
    if (Renderer* r = platform_d3d12_renderer(vram)) return r;
    return renderer_create_d3d11(vram);
}
