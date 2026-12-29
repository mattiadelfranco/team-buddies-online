// colours.h - a colour in parts from 0 to 255, and a place in a plane: what the pictures of the ground are measured with
#pragma once
#include <algorithm>
#include <cmath>

namespace ground {

struct Rgb { float r, g, b; };
struct V2 { float x, z; };

inline Rgb mul(Rgb a, float k) { return {a.r * k, a.g * k, a.b * k}; }
inline float apart(Rgb a, Rgb b) { return std::fabs(a.r - b.r) + std::fabs(a.g - b.g) + std::fabs(a.b - b.b); }

inline Rgb richer(Rgb c, float more, float least) { // away from its grey, and not darker than `least`
    const float grey = (c.r + c.g + c.b) / 3;
    Rgb o = {grey + (c.r - grey) * more, grey + (c.g - grey) * more, grey + (c.b - grey) * more};
    const float high = std::max({o.r, o.g, o.b, 1.f});
    if (high < least) o = mul(o, least / high);
    return {std::clamp(o.r, 0.f, 255.f), std::clamp(o.g, 0.f, 255.f), std::clamp(o.b, 0.f, 255.f)};
}

} // namespace ground
