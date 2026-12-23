// hd_tone.cpp - trial of the HD look (TB_HD): how strong the surroundings' colours are, so that what plays stands out from
// them. TB_HD_TONE="saturation,light": 1,1 (as painted) if it is not there. Ground, walls, water and backdrop take all of
// it, the scenery half, lava too; buddies, crates, pads, weapons, effects and panels none, nor do the virtual maps.
#include "hd_world.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

static const struct Tone {
    float colour = 1, light = 1;
    Tone() {
        const char* s = getenv("TB_HD_TONE");
        float c, l;
        if (s && std::sscanf(s, "%f,%f", &c, &l) == 2) { colour = std::clamp(c, 0.f, 1.f); light = std::clamp(l, 0.5f, 1.f); }
    }
} s_tone;

bool hd_env_toned() { return s_tone.colour < 1 || s_tone.light < 1; }

void hd_env_tone(u8& r, u8& g, u8& b, float share) {
    if (!hd_env_toned()) return;
    const float colour = 1 - (1 - s_tone.colour) * share, light = 1 - (1 - s_tone.light) * share;
    float c[3] = {(float)r, (float)g, (float)b};
    const float grey = c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f;
    for (float& v : c) v = grey + (v - grey) * colour;
    const float KNEE = 110, high = std::max({c[0], c[1], c[2]}); // up to there as it is, from there on less and less: white becomes `light`
    if (high > KNEE) {
        const float k = (KNEE + (high - KNEE) * (255 * light - KNEE) / (255 - KNEE)) / high;
        for (float& v : c) v *= k;
    }
    auto whole = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); };
    r = whole(c[0]); g = whole(c[1]); b = whole(c[2]);
}

void hd_env_tone(HdPiece& piece) {
    if (hd_env_toned()) for (HdPoint& q : piece.pts) if (!q.net) hd_env_tone(q.r, q.g, q.b);
}
