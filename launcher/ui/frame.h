// frame.h - what is around a page. On a computer: the wide menu, the title bar and the disc's bar at the foot. On a phone
// the screen is low and the fingers need room: a narrow menu alone, and the pages begin higher. The pages are the same:
// they take from here where they begin and how much they have.
#pragma once
#include "ui.h"

namespace frame {
bool phone();                          // a phone's screen, touched (TB_LAUNCHER_PHONE=1: as if, to see it on a computer)
struct Edges { float left = 0, right = 0; };
void set_edges(Edges e);               // what a phone's camera and round corners take of the screen's sides, in DIPs
Edges edges();

float menu_w();                        // the menu, at the left
float foot_h();                        // the disc's bar, at the foot; 0 none
float title_y();                       // a page's title
float tabs_y();                        // the buttons beside it that choose what the page shows
float top();                           // a page's contents, under the title
Rc over();                             // a large dialog, which leaves the menu in sight
} // namespace frame
