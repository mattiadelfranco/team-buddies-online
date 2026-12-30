// question.h - what the questions asked over the whole window are made of (disc_question.cpp, problem_question.cpp): the page
// with the logo and the title, the lines of what a choice gives, and two answers that the keys can reach too.
#pragma once
#include "launcher/ui/ui.h"
#include <string>

namespace question {

// The page over the whole window; returns where what is under its title begins
float head(const std::wstring& title, const std::wstring& sub, float top);

// One line of what a choice gives, doesn't, or will give soon; returns the next one's top
enum Given { YES, NO, SOON };
float given(Given is, const std::wstring& what, const std::wstring& more, float x, float y, float width);

// The two answers, and the one the keys are on
struct Answers {
    int first_id;                 // of the widgets: the second has the next
    int focus = 0;
    bool keys = false, pressed = false; // the keys are in use; they pressed it

    void again();                 // other answers, from the first
    void key(int key);            // a NavKey (plat.h)
    bool button(int which, Rc r, const std::wstring& label, wchar_t glyph, bool main);
};

} // namespace question
