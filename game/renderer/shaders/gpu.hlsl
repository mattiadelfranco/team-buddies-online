// gpu.hlsl - the hardware renderer's shaders (gpu_sdlgpu.cpp): SPIR-V for Vulkan (shaders_spirv.inc) and DXBC for
// Direct3D 12 (shaders_d3d12.inc). After editing, run tools/build_shaders.py: it writes the .inc files.
#ifdef __spirv__
// SDL GPU: the texture is a texture-sampler pair in set 2; the constants are in set 3 for pixel shaders and
// set 1 for vertex shaders (built with VERTEX defined)
#define PICTURE [[vk::combinedImageSampler]] [[vk::binding(0, 2)]]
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
#define PICTURE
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
    float strength;    // what is drawn is multiplied by it
    int scale;
    int2 copy_off;     // copies: source position minus destination position, render target pixels
    float4 rect;       // a part to fill or copy: x0 y0 x1 y1 in render target pixels
    float4 fill_color;
};
// what a pixel shader takes its picture from: a thing's own, or what was drawn before
PICTURE Texture2D<float4> picture : register(t0 FRAG);
PICTURE SamplerState picture_smp : register(s0 FRAG);

// at: x, y in the game's dots, and w, how far it is; cell: of the backdrop's picture, from 1 on, or 0: it has only its colour
struct VSIn { float3 at : AT(0, POSITION); float4 col : AT(1, COLOR); float2 uv : AT(2, TEXCOORD); uint cell : AT(3, CELL); };
struct VSOut { float4 pos : SV_Position; float4 col : COLOR; float2 uv : TEXCOORD0; nointerpolation uint cell : CELL; };
// Colours and places on a picture are taken at the centroid of the covered samples, so a pixel on a polygon's edge (MSAA)
// never reads what is outside it.
struct PSIn { float4 pos : SV_Position; centroid float4 col : COLOR; centroid float2 uv : TEXCOORD0; nointerpolation uint cell : CELL; };

// What the HD look's depth buffer holds (gpu_sdlgpu.cpp): this over the distance w, so nearer is more, up to 1 at 16 of
// the game's units, and a floating point buffer tells things apart as well far away as close by. No other pass looks at it.
static const float DEEP = 16.0 / 4096.0;

VSOut vs_main(VSIn i) {
    VSOut o;
    o.pos = float4((i.at.x / 512.0 - 1.0) * i.at.z, (1.0 - i.at.y / 256.0) * i.at.z, DEEP, i.at.z);
    o.col = i.col;
    o.uv = i.uv;
    o.cell = i.cell;
    return o;
}

// plain colours, or the backdrop's picture (hd_back.cpp): 10 x 2 cells
float4 ps_main(PSIn i) : SV_Target {
    float3 rgb = i.col.rgb;
    if (i.cell) {
        uint cell = i.cell - 1;
        float4 seen = picture.Sample(picture_smp, (float2(cell % 10, cell / 10) + clamp(i.uv, 0.002, 0.998)) / float2(10, 2));
        if (seen.a < 0.5) discard;
        rgb = seen.rgb / seen.a;
    }
    return float4(rgb * strength, 0);
}

// a solid with a picture of its own (hd_textured.h)
// col, from vs_solid: how light it is, all white, nothing, how frozen
float4 ps_textured(PSIn i) : SV_Target {
    float4 texel = picture.Sample(picture_smp, i.uv);
    if (texel.a < 0.5) discard;
    float3 rgb = i.col.g > 0.5 ? 1.0 : texel.rgb;
    rgb = lerp(rgb, float3(191, 230, 250) / 255.0, i.col.a);
    rgb = saturate(rgb * i.col.r);
    return float4(rgb * strength, 0);
}

// triangles with a picture of the port's own (HdPictured); col: the light on it, 128 leaves
// the picture as it is. At an edge the dots that are see-through are mixed in: what is left is the colour of the others
float4 ps_picture(PSIn i) : SV_Target {
    float4 texel = picture.Sample(picture_smp, i.uv);
    if (texel.a < 0.5) discard;
    float3 rgb = saturate(texel.rgb / texel.a * i.col.rgb * (255.0 / 128.0));
    return float4(rgb * strength, 0);
}

// a part of the target
float4 vs_rect(uint id : SV_VertexID) : SV_Position {
    float2 p = float2(id & 1, id >> 1);
    float2 xy = lerp(rect.xy, rect.zw, p);
    return float4(xy.x / (512.0 * scale) - 1.0, 1.0 - xy.y / (256.0 * scale), 0, 1);
}
float4 ps_fill(float4 pos : SV_Position) : SV_Target { return fill_color; }

// what was drawn before into a target of the same resolution
float4 ps_copy(float4 pos : SV_Position) : SV_Target { return picture.Load(int3((int2)pos.xy + copy_off, 0)); }

// a triangle over the whole target
float4 vs_full(uint id : SV_VertexID) : SV_Position {
    float2 p = float2((id << 1) & 2, id & 2);
    return float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0, 1);
}

// what was drawn at another resolution, over the whole target: 640 x 512 dots, TARGET_WIDE x TARGET_HIGH
float4 ps_scale(float4 pos : SV_Position) : SV_Target { return picture.SampleLevel(picture_smp, pos.xy / (float2(640, 512) * scale), 0); }

// FXAA (after Timothy Lottes): find the edge direction from the luma of the four diagonal neighbours, blend
// along it, and fall back to the shorter blend where the longer one leaves the local contrast range.
// rect.xy = the picture's top left in the input, rect.zw = 1 / input size; fill_color = the picture's texel
// centres (u0 v0 u1 v1), so nothing next to it bleeds in.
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
    uint how : AT(8, HOW);    // the corners, two bits each; 64: something is left of the colours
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
    uint3 k = uint3(i.how & 3, (i.how >> 2) & 3, (i.how >> 4) & 3);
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
    if (i.how & 64) rgb = whole(rgb * ((1.0 - s1 - s2) * i.b0 + s1 * i.b1 + s2 * i.b2) + 0.5);
    VSOut o;
    o.pos = pos;
    o.col = float4(rgb / 255.0, 1);
    o.uv = 0;
    o.cell = 0;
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
};
struct ModelIn { float3 at : AT(0, POSITION); float4 col : AT(1, COLOR); }; // x, y, w
VSOut vs_model(ModelIn i) {
    precise float2 at = i.at.xy + move;
    VSOut o;
    o.pos = float4((at.x / 512.0 - 1.0) * i.at.z, (1.0 - at.y / 256.0) * i.at.z, DEEP, i.at.z);
    o.col = float4(i.col.rgb, 1);
    o.uv = 0;
    o.cell = 0;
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
};
struct BodyIn { float3 at : AT(0, POSITION); float4 outwards : AT(1, NORMAL); float4 face : AT(2, FACE); uint4 rgbs : AT(3, COLOR); };
VSOut vs_body(BodyIn i) {
    VSOut o;
    o.pos = float4(-2, -2, 0, 1); // turned away: nothing of it
    o.col = float4((float3)i.rgbs.rgb / 255.0, 1);
    o.uv = 0;
    o.cell = 0;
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
    o.cell = 0;
    if (kind == 7) { // the backdrop's picture: a cell of it, all of that
        o.uv = i.outwards.xy;
        o.cell = i.rgbs.r + 1;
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
