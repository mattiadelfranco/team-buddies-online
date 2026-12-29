// loading_progress.h - whether a battle is loading, and how far that is. The load says it (battle_load.cpp, battle_models.cpp).
// What is on the screen meanwhile follows it (game/menus/loading_screen.cpp), a load's frames run as fast as they go
// (game/platform/platform_common.cpp), and in a session they take no one's buttons (game/online/netplay.cpp).
#pragma once

namespace loading {

struct Progress {
    unsigned number = 0;       // of loads begun so far, this one included
    int map = 0;
    float part = 0;            // that is done, 0 to 1
    bool done = false;
};

const Progress& progress();    // of the last load begun

// A battle loads for as long as this lives, also when the load is broken off by a restart of the console (SoftReset). No
// snapshot is taken or put back meanwhile (view_match_step), so it is in none
class Load {
public:
    explicit Load(int map);
    ~Load();
    Load(const Load&) = delete;
    Load& operator=(const Load&) = delete;
};

bool is_under_way();
void go_on(int points);        // that much more is done, of the WHOLE

constexpr int WHOLE = 205;     // points: about what a load comes to. It has more when more kinds of units and toys are read; its end is the whole

}  // namespace loading
