#include "frame.h"
#include <cstdlib>

namespace frame {
static Edges s_edges;

bool phone() {
#if defined(__ANDROID__)
    return true;
#else
    static const bool asked = getenv("TB_LAUNCHER_PHONE") != nullptr;
    return asked;
#endif
}
void set_edges(Edges e) { s_edges = e; }
Edges edges() { return s_edges; }

float menu_w() { return phone() ? 104 + s_edges.left : 248.0f; }
float foot_h() { return phone() ? 0.0f : 80.0f; }
float title_y() { return phone() ? 8.0f : 36.0f; }
float tabs_y() { return phone() ? 14.0f : 72.0f; }
float top() { return phone() ? 72.0f : 122.0f; }
Rc over() {
    const float y = phone() ? 10.0f : 56.0f, below = phone() ? 10.0f : 24.0f;
    return {menu_w() + 24, y, ui::W - menu_w() - 48 - s_edges.right, ui::H - y - below};
}
} // namespace frame
