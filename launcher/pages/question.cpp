// question.cpp - see question.h
#include "question.h"
#include "launcher/ui/frame.h"
#include "launcher/ui/look.h"

namespace question {

float head(const std::wstring& title, const std::wstring& sub, float top) {
    using namespace ui;
    look::use_night();
    fill({0, 0, W, H}, col::surface);
    if (frame::phone()) top -= 92; // no room for it there
    else look::art("logo", {W / 2 - 110, top, 220, 84});
    text(title, {40, top + 92, W - 80, 40}, F_HEADLINE, col::on_surface, A_CENTER);
    const float width = 860, height = text_height(sub, F_BODY, width);
    text(sub, {(W - width) / 2, top + 136, width, height}, F_BODY, col::on_surface_variant, A_CENTER, true);
    return top + 136 + height + 18;
}

float given(Given is, const std::wstring& what, const std::wstring& more, float x, float y, float width) {
    using namespace ui;
    circle(x + 13, y + 13, 13, is == YES ? col::success : is == NO ? col::error : col::tertiary);
    icon(is == YES ? ic::check : is == NO ? ic::close : ic::hourglass, {x, y, 26, 26}, 0xFFFFFFFF);
    text(what, {x + 38, y, width - 38, 24}, F_TITLE, col::on_surface);
    const float height = text_height(more, F_BODY_SMALL, width - 38);
    text(more, {x + 38, y + 24, width - 38, height}, F_BODY_SMALL, col::on_surface_variant, A_LEFT, true);
    return y + 24 + height + 13;
}

bool Answers::button(int which, Rc r, const std::wstring& label, wchar_t glyph, bool main) {
    const int id = first_id + which;
    if (which == 0) ui::select_first(id);
    return main ? ui::button_hero(id, r, label, glyph) : ui::button_text(id, r, label, glyph);
}

} // namespace question
