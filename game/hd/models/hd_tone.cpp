// hd_tone.cpp - trial of the HD look (TB_HD): how strong the surroundings' colours are, so that what plays stands out from
// them. TB_HD_TONE="saturation,light" instead of the usual; 1,1 is as painted. Ground, walls, water and backdrop take all of
// it, the scenery with its fruit and plants half, lava too; buddies, crates, pads, weapons, effects and panels none, nor do the virtual maps.
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

static const struct Tone {
    float colour = 0.85f, light = 0.97f;
    Tone() {
        const char* s = getenv("TB_HD_TONE");
        float c, l;
        if (s && std::sscanf(s, "%f,%f", &c, &l) == 2) { colour = std::clamp(c, 0.f, 1.f); light = std::clamp(l, 0.5f, 1.f); }
    }
} s_tone;

bool hd_env_toned() { return s_tone.colour < 1 || s_tone.light < 1; }

void hd_env_tone_by(float share, float& colour, float& light) { colour = 1 - (1 - s_tone.colour) * share; light = 1 - (1 - s_tone.light) * share; }

static void hd_env_tone_of(const float (&c)[3], float share, float& keep, float& grey) {
    float colour, light;
    hd_env_tone_by(share, colour, light);
    keep = colour;
    grey = (c[0] * 0.299f + c[1] * 0.587f + c[2] * 0.114f) * (1 - colour);
    const float KNEE = 110, high = std::max({c[0], c[1], c[2]}) * keep + grey; // up to there as it is, from there on less and less: white becomes `light`
    if (high > KNEE) {
        const float k = (KNEE + (high - KNEE) * (255 * light - KNEE) / (255 - KNEE)) / high;
        keep *= k;
        grey *= k;
    }
}

void hd_env_tone(u8& r, u8& g, u8& b, float share) {
    if (!hd_env_toned()) return;
    float keep, grey;
    hd_env_tone_of({(float)r, (float)g, (float)b}, share, keep, grey);
    for (u8* v : {&r, &g, &b}) *v = (u8)std::clamp(*v * keep + grey + 0.5f, 0.f, 255.f);
}

void hd_env_tone(HdPiece& piece) {
    if (hd_env_toned()) for (HdPoint& q : piece.pts) if (!q.net) hd_env_tone(q.r, q.g, q.b);
}
