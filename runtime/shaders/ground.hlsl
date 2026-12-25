// ground.hlsl - the HD ground from the card's own memory (sdl/hd_card.h): what HwRenderer::hd_square() works out on the
// processor for every point in every picture, worked out here. SDL GPU only so far; the pixel shader is gpu.hlsl's ps_main.
// After editing, run tools/build_shaders.py.
#include "gpu.hlsl"

// what every triangle of one picture of the liquids shares
CBUFFER Ground : register(b0) {
    float4 net[73];    // the net of light on lava and mud, 17 x 17 places (hd_net.cpp), row by row
    float4 net_at;     // x: how far the strokes on water are
    float4 tone;       // hd_tone.cpp: colour and light at full strength (x, y), and at half (z, w)
};

// a point of the painted ground (HdPoint: place within its square, colour, what moves there), and per triangle the corners
// the game has worked out (x, y, w), what explosions have left of their colours, and which corner of the square each one is
struct GroundIn {
    float2 at : POSITION;
    uint4 rgbn : COLOR;
    float3 c0 : CORNER0; float3 c1 : CORNER1; float3 c2 : CORNER2;
    float3 b0 : BURNT0; float3 b1 : BURNT1; float3 b2 : BURNT2;
    uint2 how : HOW;   // the corners, two bits each; HwVertex::a1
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
    precise float4 pos = float4((x / 512.0 - 1.0) * w, (1.0 - y / 256.0) * w, 0, w);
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
