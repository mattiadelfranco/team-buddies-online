// gpu.hlsl - the hardware renderer's shaders (sdl/gpu_sdlgpu.cpp): SPIR-V for Vulkan (sdl/shaders_spirv.inc) and DXBC for
// Direct3D 12 (sdl/shaders_d3d12.inc). After editing, run tools/build_shaders.py: it writes the .inc files.
#ifdef __spirv__
// SDL GPU: textures are texture-sampler pairs in set 2, numbered like the registers; the constants are in
// set 3 for pixel shaders and set 1 for vertex shaders (built with VERTEX defined)
#define SLOT(n) [[vk::combinedImageSampler]] [[vk::binding(n, 2)]]
#ifdef VERTEX
#define CBUFFER [[vk::binding(0, 1)]] cbuffer
#else
#define CBUFFER [[vk::binding(0, 3)]] cbuffer
#endif
#define FRAG
#define UBO
#define GROUND_B b1
#define AT(n, semantic) semantic // vertex inputs go by the order they are declared in
#else
// SDL GPU's Direct3D 12 (shader model 5.1): the same sets as register spaces, vertex inputs named TEXCOORD<location>
#define SLOT(n)
#define CBUFFER cbuffer
#define FRAG , space2
#ifdef VERTEX
#define UBO , space1
#else
#define UBO , space3
#endif
#define GROUND_B b0, space1
#define AT(n, semantic) TEXCOORD##n
#endif
CBUFFER Draw : register(b0 UBO) {
    int pass_mode;     // 0 = all texels, 1 = opaque texels only, 2 = semi-transparent texels only
    float src_factor;
    int scale;
    int true_color;
    float4 rect;       // upload/fill: x0 y0 x1 y1 in render target pixels
    float4 fill_color;
    int filter;        // bilinear texture filtering
    int samples;       // samples per pixel of the render target (MSAA / SSAA)
    int2 copy_off;     // copies: source position minus destination position, render target pixels
};
SLOT(0) Texture2D<float4> vram : register(t0 FRAG);
SLOT(2) Texture2D<float4> icons : register(t2 FRAG);   // button glyph atlas, premultiplied (icon_atlas.cpp)
SLOT(4) Texture2D<float4> picture : register(t4 FRAG); // FXAA input
SLOT(5) Texture2D<float4> glyphs : register(t5 FRAG);  // HD letters (hd_text.cpp): coverage, opacity, fill, fill position
SLOT(7) Texture2D<float4> xcache : register(t7 FRAG);  // xBR cache (gpu_hw.h): texels redrawn by xBR, premultiplied
static const float HD_K = 12.0, HD_PAD = 1.0, HD_ATLAS = 4096.0; // HD_TEXT_K, HD_TEXT_PAD (psx.h), GLYPH_ATLAS
// (its width; the height grows from a quarter of it: v is scaled by 4, 2 or 1, exact in floating point)
SLOT(0) SamplerState vram_smp : register(s0 FRAG);
SLOT(2) SamplerState icon_smp : register(s2 FRAG);
SLOT(4) SamplerState picture_smp : register(s4 FRAG);
SLOT(5) SamplerState glyphs_smp : register(s5 FRAG);
SLOT(7) SamplerState xcache_smp : register(s7 FRAG);

// box: the texels the primitive uses (u0 v0 u1 v1); filters read no neighbours outside it, so a letter never
// picks up the edge of the next one in the font. xc: its xBR cache cell (x | y << 14, flag 128)
struct VSIn { float2 pos : AT(0, POSITION); float4 col : AT(1, COLOR); float2 uv : AT(2, TEXCOORD); uint2 attr : AT(3, ATTR); uint4 box : AT(4, BOX); uint xc : AT(5, XC);
              float w : AT(6, PW); }; // w: perspective (PGXP), else 1
struct VSOut { float4 pos : SV_Position; float4 col : COLOR; float2 uv : TEXCOORD0; nointerpolation uint2 attr : ATTR; nointerpolation uint4 box : BOX;
               nointerpolation uint xc : XC; };
// SSAA builds this file with PER_SAMPLE: colours and texture coordinates are taken at every sample. Otherwise
// at the centroid of the covered samples, so a pixel on a polygon's edge (MSAA) never reads texels from outside it.
#ifdef PER_SAMPLE
#define AA_AT sample
#else
#define AA_AT centroid
#endif
struct PSIn { float4 pos : SV_Position; AA_AT float4 col : COLOR; AA_AT float2 uv : TEXCOORD0; nointerpolation uint2 attr : ATTR; nointerpolation uint4 box : BOX;
              nointerpolation uint xc : XC; };

// What the HD look's depth buffer holds (sdl/gpu_sdlgpu.cpp): this over the distance w, so nearer is more, up to 1 at 16 of
// the game's units, and a floating point buffer tells things apart as well far away as close by. No other pass looks at it.
static const float DEEP = 16.0 / 4096.0;

VSOut vs_main(VSIn i) {
    VSOut o;
    o.pos = float4((i.pos.x / 512.0 - 1.0) * i.w, (1.0 - i.pos.y / 256.0) * i.w, DEEP, i.w);
    o.col = i.col;
    o.uv = i.uv;
    o.attr = i.attr;
    o.box = i.box;
    o.xc = i.xc;
    return o;
}

uint enc(float4 c) {
    uint3 v = (uint3)(c.rgb * 31.0 + 0.5);
    return v.r | (v.g << 5) | (v.b << 10) | (c.a > 0.5 ? 0x8000u : 0u);
}
float4 at(int2 n, int2 sub) { return vram.Load(int3((n & int2(1023, 511)) * scale + sub, 0)); }

static const int dither[16] = { -4, 0, -3, 1, 2, -2, 3, -1, -3, 1, -4, 0, 3, -1, 2, -2 };

// one texel through the texture window, page and palette; sub = position inside an upscaled texel
float4 texel(int2 uvi, int2 sub, uint texpage, uint clut, uint win) {
    int mx = win & 31, my = (win >> 5) & 31, ox = (win >> 10) & 31, oy = (win >> 15) & 31;
    int u = ((uvi.x & ~(mx * 8)) | ((ox & mx) * 8)) & 255;
    int v = ((uvi.y & ~(my * 8)) | ((oy & my) * 8)) & 255;
    int tpx = (texpage & 15) * 64, tpy = ((texpage >> 4) & 1) * 256;
    int depth = (texpage >> 7) & 3;
    int2 cl = int2((clut & 63) * 16, (clut >> 6) & 511);
    if (depth == 0) {
        uint w = enc(at(int2(tpx + u / 4, tpy + v), int2(0, 0)));
        return at(int2(cl.x + ((w >> ((u & 3) * 4)) & 15), cl.y), int2(0, 0));
    }
    if (depth == 1) {
        uint w = enc(at(int2(tpx + u / 2, tpy + v), int2(0, 0)));
        return at(int2(cl.x + ((w >> ((u & 1) * 8)) & 255), cl.y), int2(0, 0));
    }
    return at(int2(tpx + u, tpy + v), sub);
}

// a texel for the filters: kept inside the primitive's box, colour premultiplied by opacity (transparent = 0)
float4 tx(int2 p, int4 box, uint texpage, uint clut, uint win) {
    float4 s = texel(clamp(p, box.xy, box.zw), int2(0, 0), texpage, clut, win);
    float op = enc(s) == 0 ? 0.0 : 1.0;
    return float4(s.rgb * op, op);
}
// the semi-transparency bit of a filtered pixel whose own texel is transparent (a filter's picture reaches a
// little into it): that of the nearest texel that is not, so a see-through sprite's edge blends as the sprite
// does (it was drawn opaque: dark dots around the zone circle and the shadows)
bool edge_stp(int2 uvi, float2 fr, int4 box, uint texpage, uint clut, uint win) {
    int2 d = int2(fr.x < 0.5 ? -1 : 1, fr.y < 0.5 ? -1 : 1);
    bool xfirst = abs(fr.x - 0.5) > abs(fr.y - 0.5);
    int2 o[3] = { xfirst ? int2(d.x, 0) : int2(0, d.y), xfirst ? int2(0, d.y) : int2(d.x, 0), d };
    for (int k = 0; k < 3; k++) {
        uint v = enc(texel(clamp(uvi + o[k], box.xy, box.zw), int2(0, 0), texpage, clut, win));
        if (v != 0) return (v & 0x8000) != 0;
    }
    return false;
}
// brightness for xBR's edge tests (48 = its weight for luma); transparency counts as a colour of its own
float lum(float4 c) { return c.a > 0.5 ? dot(c.rgb, float3(0.299, 0.587, 0.114)) * 48.0 : 200.0; }
float4 wdist(float4 a, float4 b, float4 c, float4 d, float4 e, float4 f, float4 g, float4 h) {
    return abs(a - b) + abs(a - c) + abs(d - e) + abs(d - f) + 4.0 * abs(g - h);
}
bool4 near_eq(float4 a, float4 b) { return abs(a - b) < 15.0; }

// xBR-lv2 by Hyllian (MIT licence: licenses/xBR-lv2.txt), free scale: the texel E under the sample and its
// neighbours decide, per corner, whether an edge crosses E at 45 (or 30 / 60) degrees, and the part of E beyond
// it takes the neighbour's colour. Pixel art keeps hard, smooth edges at any size instead of blocks (nearest) or
// blur (bilinear). w = texels per pixel.
//      A1 B1 C1
//   A0 A  B  C  C4
//   D0 D  E  F  F4
//   G0 G  H  I  I4
//      G5 H5 I5
float4 xbr(float2 uv, float w, int4 box, uint texpage, uint clut, uint win) {
    int2 e = (int2)floor(uv);
    float2 fp = uv - e;
#define T(dx, dy) tx(e + int2(dx, dy), box, texpage, clut, win)
    float4 E = T(0, 0), B = T(0, -1), D = T(-1, 0), F = T(1, 0), H = T(0, 1);
    float4 b = float4(lum(B), lum(D), lum(H), lum(F));
    // every rule needs E to differ from a side neighbour: inside a flat patch E stays (5 texels read, not 21)
    [branch] if (all(b == lum(E).xxxx)) return E;
    float4 A1 = T(-1, -2), B1 = T(0, -2), C1 = T(1, -2);
    float4 A0 = T(-2, -1), A = T(-1, -1), C = T(1, -1), C4 = T(2, -1);
    float4 D0 = T(-2, 0), F4 = T(2, 0);
    float4 G0 = T(-2, 1), G = T(-1, 1), I = T(1, 1), I4 = T(2, 1);
    float4 G5 = T(-1, 2), H5 = T(0, 2), I5 = T(1, 2);
#undef T
    float4 c = float4(lum(C), lum(A), lum(G), lum(I));
    float4 ee = lum(E).xxxx;
    float4 d = b.yzwx, f = b.wxyz, g = c.zwxy, h = b.zwxy, ii = c.wxyz;
    float4 i4 = float4(lum(I4), lum(C1), lum(A0), lum(G5));
    float4 i5 = float4(lum(I5), lum(C4), lum(A1), lum(G0));
    float4 h5 = float4(lum(H5), lum(F4), lum(B1), lum(D0));
    float4 f4 = h5.yzwx;
    // edge lines through E, per corner (bottom right, top right, top left, bottom left)
    const float4 Ao = float4(1.0, -1.0, -1.0, 1.0), Bo = float4(1.0, 1.0, -1.0, -1.0), Co = float4(1.5, 0.5, -0.5, 0.5);
    const float4 Bx = float4(0.5, 2.0, -0.5, -2.0), Cx = float4(1.0, 1.0, -0.5, 0.0);
    const float4 By = float4(2.0, 0.5, -2.0, -0.5), Cy = float4(2.0, 0.0, -1.0, 0.5);
    const float4 Ci = float4(0.25, 0.25, 0.25, 0.25);
    float4 fx = Ao * fp.y + Bo * fp.x, fx_left = Ao * fp.y + Bx * fp.x, fx_up = Ao * fp.y + By * fp.x;
    // anti-aliased edge: about one screen pixel wide, whatever the magnification
    float dl = clamp(w, 0.02, 0.5);
    float4 delta = dl.xxxx, deltaL = float4(0.5, 1.0, 0.5, 1.0) * dl, deltaU = deltaL.yxwz;
    bool4 r0 = ee != f && ee != h;
    bool4 r1 = r0 && (!near_eq(f, b) && !near_eq(h, d) || near_eq(ee, ii) && !near_eq(f, i4) && !near_eq(h, i5) || near_eq(ee, g) || near_eq(ee, c));
    bool4 r2l = ee != g && d != g, r2u = ee != c && b != c;
    float4 wd1 = wdist(ee, c, g, ii, h5, f4, h, f), wd2 = wdist(h, d, i5, f, i4, b, ee, ii);
    bool4 edri = wd1 <= wd2 && r0, edr = wd1 < wd2 && r1;
    bool4 edr_l = 2.0 * abs(f - g) <= abs(h - c) && r2l && edr, edr_u = abs(f - g) >= 2.0 * abs(h - c) && r2u && edr;
    float4 fx45i = saturate((fx + delta - Co - Ci) / (2.0 * delta)) * edri;
    float4 fx45 = saturate((fx + delta - Co) / (2.0 * delta)) * edr;
    float4 fx30 = saturate((fx_left + deltaL - Cx) / (2.0 * deltaL)) * edr_l;
    float4 fx60 = saturate((fx_up + deltaU - Cy) / (2.0 * deltaU)) * edr_u;
    bool4 px = abs(ee - f) <= abs(ee - h);
    float4 m = max(max(fx30, fx60), max(fx45, fx45i));
    float4 r1c = lerp(E, px.x ? F : H, m.x);
    r1c = lerp(r1c, px.z ? D : B, m.z);
    float4 r2c = lerp(E, px.y ? B : F, m.y);
    r2c = lerp(r2c, px.w ? H : D, m.w);
    float3 d1 = abs(E.rgb - r1c.rgb) + abs(E.a - r1c.a), d2 = abs(E.rgb - r2c.rgb) + abs(E.a - r2c.a);
    return dot(d1, 1) <= dot(d2, 1) ? r2c : r1c;
}

// the xBR cache (gpu_hw.h): a cell of the atlas holds xbr() of a primitive's box of texels at `scale` pixels per
// texel, drawn once by vs_bake / ps_bake (positions in atlas pixels, rect.x = its side); ps_main samples it
VSOut vs_bake(VSIn i) {
    VSOut o;
    o.pos = float4(i.pos.x / rect.x * 2.0 - 1.0, 1.0 - i.pos.y / rect.x * 2.0, 0, 1);
    o.col = i.col;
    o.uv = i.uv;
    o.attr = i.attr;
    o.box = i.box;
    o.xc = i.xc;
    return o;
}
float4 ps_bake(PSIn i) : SV_Target {
    return xbr(i.uv, 1.0 / scale, (int4)i.box, i.attr.x & 0xFFFF, i.attr.x >> 16, i.attr.y & 0xFFFFF);
}
float4 cached(float2 uv, int4 box, uint xc) {
    float2 sz = float2(box.zw - box.xy + 1) * scale;
    float2 p = clamp((uv - float2(box.xy)) * scale, 0.5, sz - 0.5); // never a neighbouring cell's pixels
    uint w, h;
    xcache.GetDimensions(w, h);
    return xcache.SampleLevel(xcache_smp, (float2(xc & 0x3FFF, xc >> 14) + p) / float2(w, h), 0);
}

float4 ps_main(PSIn i) : SV_Target {
    uint texpage = i.attr.x & 0xFFFF, clut = i.attr.x >> 16;
    uint win = i.attr.y & 0xFFFFF, flags = i.attr.y >> 20;
    float3 rgb = i.col.rgb;
    float mask = (flags & 8) ? 1.0 : 0.0;
    float2 duv = fwidth(i.uv); // texels per pixel (before any branch: derivatives need all four pixels)
    if (flags & 16) {
        // replaced button prompt: texpage = atlas slot, clut = sprite size in texels, uv relative to the sprite
        float2 sz = float2(clut & 255, clut >> 8);
        float2 a = (float2(texpage % 10, texpage / 10) + clamp(i.uv / sz, 0.002, 0.998)) / float2(10, 2); // ICON_COUNT x 2 rows
        float4 t = icons.Sample(icon_smp, a);
        if (t.a < 0.5 || pass_mode == 2) discard;
        t.rgb /= t.a;
        if (flags & 2) rgb = t.rgb;
        else rgb = saturate(t.rgb * i.col.rgb * (255.0 / 128.0));
    } else if (flags & 1) {
        float4 t;
        bool stp;
        if (flags & 64) {
            // HD letter (hd_text.cpp): box = its cell in the glyph atlas, uv relative to the sprite, win = the
            // palette entries of its rim (low 4 bits) and of the letter; coverage blends the two, opacity cuts out.
            // A gradient letter (win bit 16): its fill from entries f0 (bits 8-11) to f0 + n (n: bits 12-15) by position
            float2 cell = float2(i.box.x | (i.box.y << 8), i.box.z | (i.box.w << 8));
            uint gw, gh;
            glyphs.GetDimensions(gw, gh);
            float2 guv = (cell + (i.uv + HD_PAD) * HD_K) / HD_ATLAS;
            guv.y *= (float)(4096u / max(gh, 1u));
            float4 g = glyphs.Sample(glyphs_smp, guv);
            if (g.y < 0.5) discard;
            int2 cl = int2((clut & 63) * 16, (clut >> 6) & 511);
            float4 rim = at(int2(cl.x + (win & 15), cl.y), int2(0, 0)), fill = at(int2(cl.x + ((win >> 4) & 15), cl.y), int2(0, 0));
            t = lerp(rim, fill, g.x);
            stp = (g.x < 0.5 ? rim.a : fill.a) > 0.5;
            if (win & 0x10000) {
                int n = (int)((win >> 12) & 15), k = min((int)(g.w * n), max(n - 1, 0));
                int e = cl.x + (int)((win >> 8) & 15) + k;
                float4 c = lerp(at(int2(e, cl.y), int2(0, 0)), at(int2(e + (n > 0 ? 1 : 0), cl.y), int2(0, 0)), saturate(g.w * n - k));
                t = lerp(t, c, g.z);
                if (g.z >= 0.5) stp = c.a > 0.5;
            }
        } else {
            int2 uvi = (int2)floor(i.uv);
            float2 fr = i.uv - uvi;
            t = texel(uvi, (int2)min(fr * scale, scale - 1), texpage, clut, win);
            uint tv = enc(t);
            stp = (tv & 0x8000) != 0;
            int4 box = (int4)i.box;
            // flag 128: the xBR cache's cell for these texels, drawn at `scale` pixels per texel; seen more than
            // twice as close as that, xBR runs here for its sharper edges
            bool cell = (flags & 128) && max(duv.x, duv.y) * scale >= 0.5;
            // filter 1 bilinear (small sprites such as letters stay sharp: flag 32), 2 xBR (for them too); 15-bit
            // textures, which may be pictures the game rendered at the upscaled resolution, are never redrawn by xBR
            // (with a cell they are texture_filtering = ai's: the cell holds the AI picture)
            int mode = filter == 1 && (flags & 32) ? 0 : filter == 2 && ((texpage >> 7) & 3) >= 2 && !cell ? 1 : filter;
            if (mode == 2) {
                float4 x;
                [branch] if (cell) x = cached(i.uv, box, i.xc);
                else x = xbr(i.uv, max(duv.x, duv.y), box, texpage, clut, win);
                if (x.a < 0.5) discard;
                t.rgb = x.rgb / x.a;
                if (tv == 0) stp = edge_stp(uvi, fr, box, texpage, clut, win);
            } else if (mode == 1) {
                // bilinear between the four nearest texels; transparent texels carry no weight
                float2 uc = i.uv - 0.5;
                int2 b = (int2)floor(uc);
                float2 f = uc - b;
                float4 acc = 0;
                for (int k = 0; k < 4; k++) {
                    int2 o = int2(k & 1, k >> 1);
                    float wgt = (o.x ? f.x : 1 - f.x) * (o.y ? f.y : 1 - f.y);
                    acc += tx(b + o, box, texpage, clut, win) * wgt;
                }
                if (acc.a < 0.5) discard;
                t.rgb = acc.rgb / acc.a;
                if (tv == 0) stp = edge_stp(uvi, fr, box, texpage, clut, win);
            } else if (tv == 0) discard;
        }
        if (pass_mode == 1 && stp) discard;
        if (pass_mode == 2 && !stp) discard;
        if (flags & 2) rgb = t.rgb;
        else rgb = saturate(t.rgb * i.col.rgb * (255.0 / 128.0));
        if (stp) mask = 1.0;
    }
    if (!true_color) {
        float3 c8 = rgb * 255.0;
        if (flags & 4) {
            int2 p = (int2)(i.pos.xy) / scale;
            c8 = clamp(c8 + dither[(p.y & 3) * 4 + (p.x & 3)], 0, 255);
        }
        rgb = floor(c8 / 8.0) / 31.0;
    }
    return float4(rgb * src_factor, mask);
}

// a solid with a picture of its own (hd_textured.h), which is bound in the button prompts' place
// col, from vs_solid: how light it is, all white, nothing, how frozen
float4 ps_textured(PSIn i) : SV_Target {
    float4 texel = icons.Sample(icon_smp, i.uv);
    if (texel.a < 0.5) discard;
    float3 rgb = i.col.g > 0.5 ? 1.0 : texel.rgb;
    rgb = lerp(rgb, float3(191, 230, 250) / 255.0, i.col.a);
    rgb = saturate(rgb * i.col.r);
    if (!true_color) rgb = floor(rgb * 255.0 / 8.0) / 31.0; // as ps_main without its dither
    uint flags = i.attr.y >> 20;
    return float4(rgb * src_factor, (flags & 8) ? 1.0 : 0.0);
}

// full-rect helpers for uploads and fills
float4 vs_rect(uint id : SV_VertexID) : SV_Position {
    float2 p = float2(id & 1, id >> 1);
    float2 xy = lerp(rect.xy, rect.zw, p);
    return float4(xy.x / (512.0 * scale) - 1.0, 1.0 - xy.y / (256.0 * scale), 0, 1);
}
SLOT(1) Texture2D<float4> native : register(t1 FRAG);
SLOT(1) SamplerState native_smp : register(s1 FRAG);
float4 ps_upload(float4 pos : SV_Position) : SV_Target { return native.Load(int3((int2)pos.xy / scale, 0)); }
float4 ps_fill(float4 pos : SV_Position) : SV_Target { return fill_color; }
float4 ps_down(float4 pos : SV_Position) : SV_Target { return vram.Load(int3((int2)pos.xy * scale, 0)); }

// a region copy into the render target, from the single-sample copy
float4 ps_copy(float4 pos : SV_Position) : SV_Target { return native.Load(int3((int2)pos.xy + copy_off, 0)); }

// a triangle over the whole target
float4 vs_full(uint id : SV_VertexID) : SV_Position {
    float2 p = float2((id << 1) & 2, id & 2);
    return float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0, 1);
}

// HD letter reconstruction (hd_text.cpp), drawn into the letter's atlas cell (rect.xy = its origin) when it is
// first used. glyph_src, per texel on the letter's padded grid with two zero texels beyond each side: opacity,
// coverage (brightness between the rim and the letter colour), a gradient letter's fill and its position (the last
// with the B-spline, so the colour runs smoothly between the rows), interpolated (Catmull-Rom) to the pixel's centre,
// texel j's centre being at (j + 0.5) * HD_K pixels. The letter ends at half coverage. The dark rim, never past
// the original's opaque texels, runs out to where coverage fades (anti-aliased letters: an even rim) or, for
// letters with a drawn outline rect.z texels wide, to that distance from the letter's edge: the most coverage
// on rings around the pixel (16 directions, three radii up to rect.z) passes half, so the outline is the
// letter's smooth shape grown by a disc. Their opacity is interpolated with the smoother B-spline, so where the
// original outline is thinner, or around a see-through counter (0, 6, 8, 9), the cut is round too. A fill ends at
// half its field, like the letter.
SLOT(6) Texture2D<float4> glyph_src : register(t6 FRAG);
SLOT(6) SamplerState glyph_src_smp : register(s6 FRAG);
float4 cr_weights(float t) {
    float t2 = t * t, t3 = t2 * t;
    return 0.5 * float4(-t + 2 * t2 - t3, 2 - 5 * t2 + 3 * t3, t + 4 * t2 - 3 * t3, t3 - t2);
}
float4 bspline_weights(float t) {
    float u = 1 - t, t2 = t * t, t3 = t2 * t;
    return float4(u * u * u, 3 * t3 - 6 * t2 + 4, -3 * t3 + 3 * t2 + 3 * t + 1, t3) / 6.0;
}
// the fields at s (texel units on the padded grid); reads beyond the texture return 0
float4 glyph_fields(float2 s, bool smooth = false) {
    int2 i = (int2)floor(s);
    float4 wx = smooth ? bspline_weights(s.x - i.x) : cr_weights(s.x - i.x), wy = smooth ? bspline_weights(s.y - i.y) : cr_weights(s.y - i.y);
    float4 f = 0;
    [unroll] for (int y = 0; y < 4; y++) {
        float4 r = 0;
        [unroll] for (int x = 0; x < 4; x++) r += wx[x] * glyph_src.Load(int3(i + int2(x, y) + 1, 0));
        f += wy[y] * r;
    }
    return f;
}
float4 ps_glyph(float4 pos : SV_Position) : SV_Target {
    float2 s = (pos.xy - rect.xy) / HD_K - 0.5;
    float4 f = glyph_fields(s);
    float rim, opaque = f.x, at_fill = f.w; // at_fill: the fill's position
    if (rect.z > 0.5) {
        float grown = f.y;
        [loop] for (int k = 0; k < 16; k++) {
            float2 d;
            sincos(k * 0.3926991, d.y, d.x);
            [unroll] for (int ring = 1; ring <= 3; ring++) grown = max(grown, glyph_fields(s + d * (rect.z * ring / 3.0)).y);
        }
        rim = saturate((grown - 0.5) * HD_K + 0.5);
        float4 b = glyph_fields(s, true);
        opaque = b.x;
        at_fill = b.w;
    } else {
        rim = saturate((f.y - 0.08) * HD_K * 2.5 + 0.5);
    }
    float a = min(rim, saturate((opaque - 0.15) * HD_K + 0.5));
    return float4(a > 0 ? saturate((f.y - 0.5) * HD_K * 0.7 + 0.5) : 0, a, a > 0 ? saturate((f.z - 0.5) * HD_K * 0.7 + 0.5) : 0,
                  saturate(at_fill));
}

// FXAA (after Timothy Lottes): find the edge direction from the luma of the four diagonal neighbours, blend
// along it, and fall back to the shorter blend where the longer one leaves the local contrast range.
// rect.xy = the picture's top left in the input, rect.zw = 1 / input size; fill_color = the picture's texel
// centres (u0 v0 u1 v1), so nothing next to it in VRAM bleeds in.
float3 pic(float2 uv) { return picture.SampleLevel(picture_smp, clamp(uv, fill_color.xy, fill_color.zw), 0).rgb; }
float4 ps_fxaa(float4 pos : SV_Position) : SV_Target {
    float2 rcp = rect.zw;
    float2 uv = (rect.xy + pos.xy) * rcp;
    const float3 L = float3(0.299, 0.587, 0.114);
    float3 m = pic(uv);
    float lnw = dot(pic(uv + float2(-1, -1) * rcp), L);
    float lne = dot(pic(uv + float2(1, -1) * rcp), L);
    float lsw = dot(pic(uv + float2(-1, 1) * rcp), L);
    float lse = dot(pic(uv + float2(1, 1) * rcp), L);
    float lm = dot(m, L);
    float lmin = min(lm, min(min(lnw, lne), min(lsw, lse)));
    float lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));
    float2 dir = float2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
    float reduce = max((lnw + lne + lsw + lse) * (0.25 / 8.0), 1.0 / 128.0);
    float rmin = 1.0 / (min(abs(dir.x), abs(dir.y)) + reduce);
    dir = clamp(dir * rmin, -8.0, 8.0) * rcp;
    float3 a = 0.5 * (pic(uv + dir * (1.0 / 3.0 - 0.5)) + pic(uv + dir * (2.0 / 3.0 - 0.5)));
    float3 b = a * 0.5 + 0.25 * (pic(uv - dir * 0.5) + pic(uv + dir * 0.5));
    float lb = dot(b, L);
    return float4(lb < lmin || lb > lmax ? a : b, 1);
}

// ---------------------------------------------------------------- the HD ground from the card's own memory (hd_card.h)
// what HwRenderer::hd_job() works out on the processor for every point in every picture; the pixel shader is ps_main
#ifdef __spirv__
#define GROUND_CBUFFER [[vk::binding(0, 1)]] cbuffer // the one uniform buffer of vs_ground, vs_model, vs_body, vs_solid
#else
#define GROUND_CBUFFER cbuffer
#endif
// what every triangle of one picture of the liquids shares
GROUND_CBUFFER Ground : register(GROUND_B) {
    float4 net[73];    // the net of light on lava and mud, 17 x 17 places (hd_net.cpp), row by row
    float4 net_at;     // x: how far the strokes on water are
    float4 tone;       // hd_tone.cpp: colour and light at full strength (x, y), and at half (z, w)
};

// a point of the painted ground (HdPoint: place within its square, colour, what moves there), and per triangle the corners
// the game has worked out (x, y, w), what explosions have left of their colours, and which corner of the square each one is
struct GroundIn {
    float2 at : AT(0, POSITION);
    uint4 rgbn : AT(1, COLOR);
    float3 c0 : AT(2, CORNER0); float3 c1 : AT(3, CORNER1); float3 c2 : AT(4, CORNER2);
    float3 b0 : AT(5, BURNT0); float3 b1 : AT(6, BURNT1); float3 b2 : AT(7, BURNT2);
    uint2 how : AT(8, HOW);   // the corners, two bits each; HwVertex::a1
};

float3 whole(float3 c) { return floor(clamp(c, 0.0, 255.0)); } // as a byte is made of a float

float3 toned(float3 c, float2 by) { // hd_env_tone()
    if (tone.x >= 1.0 && tone.y >= 1.0) return c;
    float keep = by.x, grey = dot(c, float3(0.299, 0.587, 0.114)) * (1.0 - by.x);
    float high = max(c.r, max(c.g, c.b)) * keep + grey;
    if (high > 110.0) {
        float k = (110.0 + (high - 110.0) * (255.0 * by.y - 110.0) / 145.0) / high;
        keep *= k;
        grey *= k;
    }
    return whole(c * keep + grey + 0.5);
}

float3 lit(float3 c, uint kind, float2 at) { // hd_net_on()
    if (kind >= 128) {
        float u = (float)(kind - 128) / 127.0 - net_at.x / 44.0;
        u -= floor(u);
        float s = clamp(min(u, 0.42 - u) / 0.1, 0.0, 1.0);
        return toned(whole(c + (float3(238, 248, 246) - c) * s + 0.5), tone.xy);
    }
    uint2 g = (uint2)clamp(floor(at * 16.0 + 0.5), 0.0, 16.0);
    uint i = g.y * 17 + g.x;
    float n = net[i >> 2][i & 3] * (float)kind / 127.0;
    bool lava = c.r > 170.0 && c.b < 90.0;
    float3 to = n > 0.0 ? (lava ? float3(255, 226, 90) : float3(255, 252, 246)) : (lava ? float3(206, 58, 12) : c * float3(0.70, 0.78, 0.86));
    float s = n > 0.0 ? n * (lava ? 0.85 : 0.62) : -n * 0.8;
    return toned(whole(c + (to - c) * s + 0.5), lava ? tone.zw : tone.xy);
}

VSOut vs_ground(GroundIn i) {
    uint3 k = uint3(i.how.x & 3, (i.how.x >> 2) & 3, (i.how.x >> 4) & 3);
    float2 a = float2(k.x & 1, k.x >> 1), b = float2(k.y & 1, k.y >> 1) - a, c = float2(k.z & 1, k.z >> 1) - a, d = i.at - a;
    float det = b.x * c.y - b.y * c.x; // 1 or -1
    precise float s1 = (d.x * c.y - d.y * c.x) * det;
    precise float s2 = (b.x * d.y - b.y * d.x) * det;
    precise float w0 = (1.0 - s1 - s2) * i.c0.z, w1 = s1 * i.c1.z, w2 = s2 * i.c2.z, w = w0 + w1 + w2;
    precise float x = (w0 * i.c0.x + w1 * i.c1.x + w2 * i.c2.x) / w;
    precise float y = (w0 * i.c0.y + w1 * i.c1.y + w2 * i.c2.y) / w;
    precise float4 pos = float4((x / 512.0 - 1.0) * w, (1.0 - y / 256.0) * w, DEEP, w);
    float3 rgb = (float3)i.rgbn.rgb;
    if (i.rgbn.a) rgb = lit(rgb, i.rgbn.a, i.at);
    if (i.how.x & 64) rgb = whole(rgb * ((1.0 - s1 - s2) * i.b0 + s1 * i.b1 + s2 * i.b2) + 0.5);
    VSOut o;
    o.pos = pos;
    o.col = float4(rgb / 255.0, 1);
    o.uv = 0;
    o.attr = uint2(0, i.how.y);
    o.box = 0;
    o.xc = 0;
    return o;
}

// a triangle of the ground for the depth buffer alone: the game's own, which its shapes cover
struct GroundTri { float3 c0 : AT(0, CORNER0); float3 c1 : AT(1, CORNER1); float3 c2 : AT(2, CORNER2); };
float4 vs_ground_deep(GroundTri i, uint id : SV_VertexID) : SV_Position {
    float3 c = id == 0 ? i.c0 : id == 1 ? i.c1 : i.c2;
    return float4((c.x / 512.0 - 1.0) * c.z, (1.0 - c.y / 256.0) * c.z, DEEP, c.z);
}

// what else the HD look draws in plain colours, worked out on the processor (HwRenderer::hd_model): vs_main for HdVertex
GROUND_CBUFFER Model : register(GROUND_B) {
    float2 move;
    uint model_attr;   // HwVertex::a1
};
struct ModelIn { float3 at : AT(0, POSITION); float4 col : AT(1, COLOR); }; // x, y, w
VSOut vs_model(ModelIn i) {
    precise float2 at = i.at.xy + move;
    VSOut o;
    o.pos = float4((at.x / 512.0 - 1.0) * i.at.z, (1.0 - at.y / 256.0) * i.at.z, DEEP, i.at.z);
    o.col = float4(i.col.rgb, 1);
    o.uv = 0;
    o.attr = uint2(0, model_attr);
    o.box = 0;
    o.xc = 0;
    return o;
}

// a buddy's body as it lies on the card (HdBodyPoint), turned and lit as put_body() in hd_buddy.cpp does
GROUND_CBUFFER Body : register(GROUND_B) {
    float4 to_view[3];
    float4 on_screen;  // the middle, the distance of the picture, how wide a pixel is
    float4 rows;       // View::row; w: how much the line grows it
    float4 body_eye;   // w: how frozen
    float4 body_light; // w: all white
    float4 cloth[3];
    uint4 body_attr;   // x: HwVertex::a1
};
struct BodyIn { float3 at : AT(0, POSITION); float4 outwards : AT(1, NORMAL); float4 face : AT(2, FACE); uint4 rgbs : AT(3, COLOR); };
VSOut vs_body(BodyIn i) {
    VSOut o;
    o.pos = float4(-2, -2, 0, 1); // turned away: nothing of it
    o.col = float4((float3)i.rgbs.rgb / 255.0, 1);
    o.uv = 0;
    o.attr = uint2(0, body_attr.x);
    o.box = 0;
    o.xc = 0;
    bool edge = i.rgbs.a == 4; // the line: its far side, grown
    precise float before = dot(i.face.xyz, body_eye.xyz) - i.face.w * 512.0; // the same for all of a cell
    if ((before > 0) == edge) return o;
    precise float4 p = float4(edge ? i.at + i.outwards.xyz * rows.w : i.at, 1);
    precise float3 c = float3(dot(to_view[0], p), dot(to_view[1], p), dot(to_view[2], p));
    precise float d = on_screen.z / c.z, w = c.z / 4096.0;
    precise float2 at = on_screen.xy + float2(c.x * d * on_screen.w, c.y * d);
    o.pos = float4((at.x / 512.0 - 1.0) * w, (1.0 - at.y / 256.0) * w, DEEP, w);
    if (edge) return o;
    float3 rgb = body_light.w > 0 ? 255.0 : i.rgbs.a ? cloth[i.rgbs.a - 1].rgb : (float3)i.rgbs.rgb;
    rgb += (float3(191, 230, 250) - rgb) * body_eye.w;
    float3 n = normalize(float3(dot(to_view[0].xyz, i.outwards.xyz), dot(to_view[1].xyz, i.outwards.xyz), dot(to_view[2].xyz, i.outwards.xyz)) * rows.xyz);
    float t = saturate((dot(n, body_light.xyz) + 0.35) / 1.2);
    o.col.rgb = whole(rgb * (0.84 + (1.03 - 0.84) * t * t * (3.0 - 2.0 * t)) + 0.5) / 255.0;
    return o;
}

// a thing of flat faces as it lies on the card (hd_kept.h: solid_point()), turned, grown and lit as hd_kept.cpp does; also the
// backdrop, some of which is behind the camera: nothing is divided here
VSOut vs_solid(BodyIn i) {
    uint kind = i.rgbs.a & 7; // HdSolidKind
    float grown = kind == 4 ? rows.w : kind == 5 ? body_eye.x : 0.0;
    precise float4 p = float4(i.at + i.face.xyz * (grown * 2.0), 1);
    precise float3 c = float3(dot(to_view[0], p), dot(to_view[1], p), dot(to_view[2], p));
    precise float w = c.z / 4096.0, d = on_screen.z / 4096.0;
    precise float2 at = on_screen.xy * w + float2(c.x * d * on_screen.w, c.y * d);
    VSOut o;
    o.pos = float4(at.x / 512.0 - w, w - at.y / 256.0, DEEP, w);
    o.col = float4((float3)i.rgbs.rgb / 255.0, 1);
    o.uv = 0;
    o.attr = uint2(0, body_attr.x);
    o.box = 0;
    o.xc = 0;
    if (kind == 7) { // the backdrop's picture, which is bound in the button prompts' place: a cell of it, all of that
        o.uv = i.outwards.xy;
        o.attr = uint2(i.rgbs.r | 0x1010000u, body_attr.x | (19u << 20));
        return o;
    }
    if (kind == 4 || kind == 5) return o;
    bool textured = kind == 6; // solid_textured_point(): two of its numbers lie in the colour's place
    float low = textured ? (float)i.rgbs.r / 255.0 : i.face.w, light = low;
    if (!(i.rgbs.a & 8)) {
        float3 n = float3(dot(to_view[0].xyz, i.outwards.xyz), dot(to_view[1].xyz, i.outwards.xyz), dot(to_view[2].xyz, i.outwards.xyz)) * rows.xyz;
        float t = saturate((dot(n, body_light.xyz) / sqrt(max(dot(n, n), 1e-9)) + 0.35) / 1.2);
        light = low + (1.03 - low) * t * t * (3.0 - 2.0 * t);
    }
    if (textured) { // for ps_textured
        o.uv = float2(i.outwards.w, i.face.w) * (float)i.rgbs.g;
        o.col = float4(light, body_light.w > 0 ? 1.0 : 0.0, 0, body_eye.w);
        return o;
    }
    float3 rgb = (float3)i.rgbs.rgb;
    if (kind >= 1 && kind <= 3) rgb *= cloth[kind - 1].rgb / 255.0;
    if (body_light.w > 0) rgb = 255.0;
    rgb += (float3(191, 230, 250) - rgb) * body_eye.w;
    o.col.rgb = whole(rgb * light + 0.5) / 255.0;
    return o;
}
