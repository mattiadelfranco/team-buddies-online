// loading_progress.cpp - whether a battle is loading, and how far that is
#include "loading_progress.h"
#include <algorithm>

namespace loading {
namespace {
Progress s_progress;
bool s_under_way;
int s_points;                  // done, of the WHOLE
}

const Progress& progress() { return s_progress; }
bool is_under_way() { return s_under_way; }

Load::Load(int map) {
    s_under_way = true;
    s_points = 0;
    s_progress = {s_progress.number + 1, map, 0, false};
}

void go_on(int points) {
    s_points = std::min(s_points + points, WHOLE);
    s_progress.part = (float)s_points / (float)WHOLE;
}

Load::~Load() {
    s_under_way = false;
    s_progress.part = 1;
    s_progress.done = true;
}

}  // namespace loading
