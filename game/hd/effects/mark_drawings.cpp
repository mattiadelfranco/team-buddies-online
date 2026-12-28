// mark_drawings.cpp - see mark_drawings.h
#include "mark_drawings.h"
#include "game/platform/platform_common.h"
#include <algorithm>
#include <cstdlib>
#include <map>

namespace mark_drawings {
namespace {

constexpr int BORDER = 4;                          // points round a drawing, for what its line needs
constexpr float HALF = POINTS / 2.f;

struct Colour { int r, g, b; };
bool is_there(u32 point) { return point >> 31; }   // it covers at least a half
Colour colour_of(u32 point) {                      // which is multiplied by how much it covers
    const auto part = [&](int shift) { return (int)std::min(255u, (point >> shift & 255) * 255 / std::max(1u, point >> 24)); };
    return {part(0), part(8), part(16)};
}
bool is_near(Colour a, Colour b) {
    constexpr int NOT_TOLD_APART = 24;
    return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b) <= NOT_TOLD_APART;
}

// `high`: how many of its points are 1
Strips strips_of(const VecPic& picture, int high) {
    constexpr float OVER_THE_NEXT = 1.5f;          // a strip is so many rows high: no seam is seen between two
    const float point = 1.f / (float)high, middle = (float)picture.w / 2;
    Strips strips;
    for (int y = 0; y < picture.h; y++) {
        const u32* row = &picture.px[(size_t)y * (size_t)picture.w];
        for (int x = 0; x < picture.w;) {
            if (!is_there(row[x])) { x++; continue; }
            const Colour colour = colour_of(row[x]);
            int end = x + 1;
            while (end < picture.w && is_there(row[end]) && is_near(colour_of(row[end]), colour)) end++;
            const float top = (float)(y - BORDER) * point;
            strips.push_back({((float)x - middle) * point, ((float)end - middle) * point, top, top + OVER_THE_NEXT * point, (u8)colour.r, (u8)colour.g, (u8)colour.b});
            x = end;
        }
    }
    return strips;
}

} // namespace

const Strips& drawing_of(const std::string& name, float wide, const Draw& draw) {
    static std::map<std::string, Strips> all;      // its nodes stay where they are
    const auto [at, is_new] = all.try_emplace(name);
    if (is_new) {
        VecPic picture;
        picture.size((int)wide + 2 * BORDER, POINTS + 2 * BORDER);
        draw(picture, (float)picture.w / 2, BORDER + HALF);
        at->second = strips_of(picture, POINTS);
    }
    return at->second;
}

const Strips* bubble_with(int icon) {
    constexpr int WIDE = 128, HIGH = WIDE * 5 / 4; // its point hangs below; its strips count in its width
    static std::map<int, Strips> all;
    const auto [at, is_new] = all.try_emplace(icon);
    if (is_new) {
        VecPic picture;
        picture.size(WIDE + 2 * BORDER, HIGH + 2 * BORDER);
        if (hd_say(picture, icon, (float)picture.w / 2, BORDER + WIDE / 2.f, (float)WIDE)) at->second = strips_of(picture, WIDE);
    }
    return at->second.empty() ? nullptr : &at->second;
}

const Strips& arrow_with(const HdButton* button) {
    if (!button) return drawing_of("arrow", POINTS, [](VecPic& picture, float x, float y) { hd_arrow_down(picture, x, y + POINTS * .29f, POINTS * .42f); });
    const std::string name = "button " + std::to_string(button->kind) + " " + std::to_string(button->id) + " " + std::to_string(button->mouse) + " " + button->cap;
    return drawing_of(name, std::max((float)POINTS, hd_button_width(*button, POINTS * .56f)),
                      [&](VecPic& picture, float x, float y) { hd_prompt(picture, *button, x, y, POINTS); });
}

const Strips* made_thing(int picture, int x, int z) {
    BuildIcon icon;
    int team = 0;
    if (!build_hud_rising(picture, x, z, icon, team)) return nullptr;
    constexpr int SMALL = 8;                       // only to ask whether there is one
    VecPic probe;
    probe.size(SMALL, SMALL);
    if (!hd_item(probe, icon.toy, icon.name, icon.crc, 0, 0, SMALL, team)) return nullptr;
    const std::string name = "item " + std::to_string(icon.toy) + " " + icon.name + " " + std::to_string(icon.crc) + " " + std::to_string(team);
    return &drawing_of(name, POINTS, [&](VecPic& drawing, float at_x, float at_y) { hd_item(drawing, icon.toy, icon.name, icon.crc, at_x - HALF, at_y - HALF, POINTS, team); });
}

const Strips& order(HdOrder order) {
    return drawing_of("order " + std::to_string(order), POINTS, [&](VecPic& picture, float x, float y) { hd_order(picture, order, x, y, POINTS); });
}

} // namespace mark_drawings
