// loading_progress.cpp - how far the load of a battle is
#include "loading_progress.h"
#include <algorithm>

namespace loading {
namespace {
Progress s_progress;
int s_points;                  // done, of the WHOLE
}

const Progress& progress() { return s_progress; }

void begin(int map) {
    s_points = 0;
    s_progress = {s_progress.number + 1, map, 0, false};
}

void go_on(int points) {
    s_points = std::min(s_points + points, WHOLE);
    s_progress.part = (float)s_points / (float)WHOLE;
}

void end() {
    s_progress.part = 1;
    s_progress.done = true;
}

}  // namespace loading
