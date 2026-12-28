// scene_views.cpp - gathers and shows what the port draws of each view (scene_views.h). One line for each family of drawings.
#include "scene_views.h"
#include "bodies.h"
#include "scene.h"
#include "scene_drawing.h"
#include "scene_effects.h"
#include <map>

namespace scene {
namespace {
constexpr size_t MOST_KEPT = 16;               // views: of the picture being gathered and of the one on its way to the card
std::map<int, Drawing> s_drawings;             // by the view's number
}

void gather_view(int number, u32 part_of_screen, u32 view) {
    while (s_drawings.size() >= MOST_KEPT) s_drawings.erase(s_drawings.begin());
    const Scene scene = of_view(part_of_screen, view, bodies::is_invisible_to);
    Drawing drawing(scene.camera);
    add_effects(scene, drawing);
    s_drawings.insert_or_assign(number, std::move(drawing));
}

void show_view(int number, float ox, float oy, const GpuDrawState& state) {
    const auto found = s_drawings.find(number);
    if (found == s_drawings.end()) return;
    found->second.show_on_ground(ox, oy, state);
    found->second.show(ox, oy, state);
}

}
