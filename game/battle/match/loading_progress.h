// loading_progress.h - how far the load of a battle is. The load says it (battle_load.cpp, battle_models.cpp); what is on the
// screen meanwhile follows it (game/menus/loading_screen.cpp). Nothing of a battle depends on it.
#pragma once

namespace loading {

constexpr int NO_MAP = -1;     // it is not known yet which battle comes

struct Progress {
    unsigned number = 0;       // of loads begun so far, this one included
    int map = NO_MAP;
    float part = 0;            // that is done, 0 to 1
    bool done = false;
};

const Progress& progress();    // of the last load begun

void begin(int map);
void go_on(int points);        // that much more is done, of the WHOLE
void end();

constexpr int WHOLE = 224;     // points: more than any battle's load has

}  // namespace loading
