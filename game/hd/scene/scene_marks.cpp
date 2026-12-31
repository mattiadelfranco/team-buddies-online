// scene_marks.cpp - see scene_marks.h; how the marks look is in mark_drawings.h
#include "scene_marks.h"
#include "game/battle/effects/effects.h"
#include "game/hd/effects/mark_drawings.h"
#include "game/battle/effects/marks.h"
#include "game/platform/platform_common.h"
#include <algorithm>
#include <cmath>

namespace scene {
namespace {

using effect_shapes::V3, effect_shapes::Watcher;
using mark_drawings::Strip, mark_drawings::Strips;

// The pictures of the effects that are marks, by their numbers in the game (seen_effect::look)
constexpr u8 GLOBE = 41;

// ---------------------------------------------------------------- the button over a seat
const Strips& seat_mark_of(u32 effect) {
    constexpr u32 BUTTON_THAT_ACTS = 10;           // which of the game's own
    const u32 who = seat_mark::unit(effect), its_view = who ? unit::view(who) : 0, buttons = its_view ? view::buttons(its_view) : 0;
    const u16 its_button = buttons ? mem_read16(buttons + 2 * BUTTON_THAT_ACTS) : (u16)PAD_CIRCLE;
    constexpr int PLAYERS = 4;                     // that can play here
    int player = 0;
    while (player < PLAYERS && unit_of_player(player) != who) player++;
    HdButton button;
    return mark_drawings::arrow_with(hd_button_of(player < PLAYERS ? player : 0, its_button, button) ? &button : nullptr);
}

// ---------------------------------------------------------------- where a drawing goes
struct Mark {
    const Strips* strips;
    float size;                                    // how much of the world 1 of its strips is
    float middle;                                  // the height of its strips that is at its place
};

// As large as the game's picture of it, and drawn aside as that is
void add_strips(u32 effect, const Mark& mark, const Watcher& watcher, Drawing& drawing) {
    const V3 place = {(float)seen_effect::place(effect, 0), -(float)seen_effect::place(effect, 1), (float)seen_effect::place(effect, 2)};
    const V3 to_eye = watcher.eye - place;
    const float distance = effect_shapes::len(to_eye), nearer = seen_effect::size(effect) / 2.f / distance;
    if (nearer >= 1) return;
    // The game takes it to be nearer by half its size, so that who has it over the head does not cover it: there it is smaller by as much
    const V3 at = place + to_eye * nearer;
    const float scale = 1 - nearer, aside = seen_effect::drawn_aside(effect, 0);
    const float down = (float)seen_effect::drawn_aside(effect, 1) / 2 / mark_drawings::A_ROW;   // it counts half as many rows as dots
    float widest = std::max(mark.middle, 2 - mark.middle);   // from its place to the farthest of its strips
    for (const Strip& strip : *mark.strips) widest = std::max({widest, -strip.left, strip.right});
    if (watcher.misses_for_long(at, (widest * mark.size + std::fabs(aside) + std::fabs(down)) * scale)) return;
    const Watcher::Card card = watcher.card_along_picture();
    const auto corner = [&](float across, float below, const Strip& strip) {
        const V3 there = at + card.right * ((across * mark.size + aside) * scale) - card.up * (((below - mark.middle) * mark.size + down) * scale);
        return Corner{{there.x, -there.y, there.z}, {strip.r, strip.g, strip.b}};
    };
    Triangles triangles;
    triangles.corners.reserve(mark.strips->size() * 6);
    for (const Strip& strip : *mark.strips) {
        const Corner left_top = corner(strip.left, strip.top, strip), right_top = corner(strip.right, strip.top, strip);
        const Corner left_bottom = corner(strip.left, strip.bottom, strip), right_bottom = corner(strip.right, strip.bottom, strip);
        triangles.corners.insert(triangles.corners.end(), {left_top, right_top, left_bottom, right_top, right_bottom, left_bottom});
    }
    drawing.see_through({effect, 0}, {at.x, -at.y, at.z}, std::move(triangles));
}

// ---------------------------------------------------------------- which drawing
constexpr float MIDDLE = .5f, FILLS_THE_PICTURE = 1.2f;   // a mark is as large as the game's, whose picture has no border

Mark mark_of(u32 effect) {
    const u32 kind = seen_effect::routines(effect);
    const u8 look = seen_effect::look(effect);
    const float size = (float)(s16)seen_effect::size(effect);
    if (kind == effect_types::SEAT_MARK.mark) return {&seat_mark_of(effect), size * FILLS_THE_PICTURE, MIDDLE};
    if (kind == effect_types::CLOUD.mark && cloud_effect::kind(effect) == effects::DARK_RING) {   // over a pad: the thing just chosen, or all things
        constexpr float GLOBE_IS_LARGER = 1.14f, THING_IS_SMALLER = .74f;   // the game's pictures leave a border, more or less of it
        if (look == GLOBE) {
            const auto draw = [](VecPic& picture, float x, float y) { hd_icon(picture, HD_GLOBE, x - mark_drawings::POINTS / 2.f, y - mark_drawings::POINTS / 2.f, mark_drawings::POINTS); };
            return {&mark_drawings::drawing_of("globe", mark_drawings::POINTS, draw), size * GLOBE_IS_LARGER * FILLS_THE_PICTURE, MIDDLE};
        }
        return {mark_drawings::made_thing(look, seen_effect::place(effect, 0), seen_effect::place(effect, 2)), size * THING_IS_SMALLER * FILLS_THE_PICTURE, MIDDLE};
    }
    if (kind == effect_types::OVER_HEAD.mark) {
        constexpr float ABOVE_ITS_POINT = .657f;   // the bubble's: its place is just over the head
        if (const u16 icon = over_head_mark::says(effect); icon != over_head_mark::SAYS_NOTHING) return {mark_drawings::bubble_with(icon), size, ABOVE_ITS_POINT};
        if (look == marks::ATTACK || look == marks::BUILD || look == marks::DEFEND)
            return {&mark_drawings::order(look == marks::ATTACK ? HD_ATTACK : look == marks::BUILD ? HD_BUILD : HD_DEFEND), size * FILLS_THE_PICTURE, MIDDLE};
    }
    return {nullptr, 0, 0};
}

} // namespace

bool add_mark(u32 effect, const Watcher& watcher, Drawing& drawing) {
    const Mark mark = mark_of(effect);
    if (mark.strips) add_strips(effect, mark, watcher, drawing);
    return mark.strips != nullptr;
}

}
