// touch_pad_drawing.cpp - the controller on a phone's screen as it is drawn (game/platform/touch_pad.h): round plates that the battle is seen
// through, with the PlayStation's sign, which the prompts of the battle have too, and what it does; gold while a finger is on it.
#include "game/platform/touch_pad.h"
#include "hud_hd.h"
#include "shared/settings.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace touch_pad {
namespace {

const u32 NIGHT = 0x14301F, GOLD = 0xF6C81C, WHITE = 0xFFFFFF, INK = 0x0D0D0E;
const float SEEN_THROUGH = 0.55f;

struct Drawn { // a round picture, painted again when what it is made from changes
    FpsOverlay overlay;
    VecPic picture;
    int radius = 0, language = -1;
    bool held = false;
    bool same(int its_radius, bool is_held) {
        if (radius == its_radius && language == g_settings.language && held == is_held) return true;
        radius = its_radius;
        language = g_settings.language;
        held = is_held;
        picture.size(2 * radius, 2 * radius);
        return false;
    }
    void painted() {
        overlay.rgba = picture.px.data();
        overlay.w = picture.w;
        overlay.h = picture.h;
        overlay.version++;
    }
    const FpsOverlay* at(Point middle) {
        overlay.x = (int)std::lround(middle.x) - radius;
        overlay.y = (int)std::lround(middle.y) - radius;
        return &overlay;
    }
};
Drawn s_buttons[BUTTONS], s_stick, s_knob;

void plate(VecPic& p, float r, bool held) {
    vec_circle(p, r, r, r * 0.96f, held ? GOLD : NIGHT, VEC_NONE, 0, held ? 0.9f : SEEN_THROUGH);
    vec_circle(p, r, r, r * 0.93f, VEC_NONE, held ? INK : WHITE, r * 0.05f, held ? 0.9f : SEEN_THROUGH);
}

void word_in_middle(VecPic& p, const std::string& word, float x, float baseline, float size, float widest) {
    size *= std::min(1.f, widest / vec_text_width(word, size));
    vec_text(p, word, x - vec_text_width(word, size) / 2, baseline, size, size * 0.2f);
}

// the shape buttons have their sign over the word; the others, which have none, the pad's name for them
void draw_button(VecPic& p, const Button& button, float r, bool held) {
    static const struct { u16 bit; int sign; const char* name; } SIGNS[] = {
        {PAD_CROSS, 0, ""}, {PAD_CIRCLE, 1, ""}, {PAD_SQUARE, 2, ""}, {PAD_TRIANGLE, 3, ""}, {PAD_L1, -1, "L1"}, {PAD_L2, -1, "L2"},
        {PAD_R1, -1, "R1"}, {PAD_R2, -1, "R2"}, {PAD_SELECT, -1, ""}, {PAD_L3, -1, ""}};
    const auto& its = *std::find_if(std::begin(SIGNS), std::end(SIGNS), [&](const auto& s) { return s.bit == button.bit; });
    const std::string word = in_players_language(button.word);
    plate(p, r, held);
    if (its.sign >= 0) {
        HdButton sign;
        sign.id = its.sign;
        hd_button(p, sign, r, r * 0.76f, r * 1.0f);
        word_in_middle(p, word, r, r * 1.62f, r * 0.40f, r * 1.4f);
    } else if (*its.name) {
        word_in_middle(p, its.name, r, r * 0.98f, r * 0.62f, r * 1.4f);
        word_in_middle(p, word, r, r * 1.46f, r * 0.42f, r * 1.6f);
    } else word_in_middle(p, word, r, r * 1.17f, r * 0.50f, r * 1.6f);
}

} // namespace

void overlays(int window_w, int window_h, const FpsOverlay** out) {
    std::fill(out, out + OVERLAYS, nullptr);
    const View seen = view();
    if (!seen.shown || window_w <= 0 || window_h <= 0) return;
    const auto pixels = [&](float part) { return std::max(1, (int)std::lround(part * (float)window_h)); };
    for (int i = 0; i < BUTTONS; i++) {
        Drawn& it = s_buttons[i];
        const bool held = (seen.held & BUTTON[i].bit) != 0;
        if (!it.same(pixels(BUTTON[i].place.radius), held)) {
            draw_button(it.picture, BUTTON[i], (float)it.radius, held);
            it.painted();
        }
        out[i] = it.at(middle_of(BUTTON[i].place, window_w, window_h));
    }
    const float KNOB = 0.065f;
    const Point rest = middle_of(STICK, window_w, window_h);
    if (!s_stick.same(pixels(STICK.radius), seen.steering)) {
        plate(s_stick.picture, (float)s_stick.radius, false);
        s_stick.painted();
    }
    if (!s_knob.same(pixels(KNOB), seen.steering)) {
        const float r = (float)s_knob.radius;
        vec_circle(s_knob.picture, r, r, r * 0.92f, seen.steering ? GOLD : WHITE, INK, r * 0.1f, seen.steering ? 0.9f : SEEN_THROUGH + 0.1f);
        s_knob.painted();
    }
    out[BUTTONS] = s_stick.at(seen.steering ? seen.stick : rest);
    out[BUTTONS + 1] = s_knob.at(seen.steering ? seen.knob : rest);
}

} // namespace touch_pad
