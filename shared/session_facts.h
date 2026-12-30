// session_facts.h - what a game that runs keeps written about itself, for the launcher to find when the game is over, however it
// ended: the graphics card it draws with, the battle, how many pictures it showed. A text of lines "name = value" beside the log.
// Only when the player lets the launcher send problem reports (Settings::problem_reports); no names, no paths.
//
// The game writes (game/app/session_watch.cpp), the launcher reads (launcher/services/problem_reports.cpp). The names:
//   version                     the launcher's, as the game was told
//   gpu, gpu_driver, gpu_api    the graphics card, its driver, what draws on it (DX12, VULKAN); vram_mb: its own memory
//   refresh_hz, window          the screen's refresh rate; the window's size in pixels
//   resolution, anti_aliasing, frame_rate, vsync
//   ended                       the code the game ended with by itself. Not there: it was cut short
// and about a battle, each after one of these:
//   battle.                     the last one; battle.runs = 1 while it does
//   slow.                       the one with the most seconds of too few pictures, if there were enough of them
//   apart.                      the one in which the players' games no longer had the same state
//   map (the game's own number, or "custom"), type, teams, players (people online, 0 offline), seconds,
//   fps, fps_wanted, fps_low (in the seconds of too few), low_seconds, worst_ms (the longest wait between two pictures),
//   steps_hz (the frames of the game a second, 49.75 when all is well), card_wait (percent of the time spent waiting for the
//   graphics card or the screen), ping_ms, ping_most_ms, waits (seconds in which the others' pads were waited for)
#pragma once
#include "shared/files.h"
#include <cstdio>
#include <map>
#include <string>

namespace session_facts {

typedef std::map<std::string, std::string> Facts;
constexpr char FILE_NAME[] = "session.txt";

// The whole of it or what was there before
inline bool write(const std::string& path, const Facts& facts) {
    const std::string part = path + ".tmp";
    FILE* file = fopen(part.c_str(), "wb");
    if (!file) return false;
    bool whole = true;
    for (const auto& fact : facts) whole &= fprintf(file, "%s = %s\n", fact.first.c_str(), fact.second.c_str()) > 0;
    whole &= fclose(file) == 0;
    return whole && file_move(part, path);
}

// Empty when there is none
inline Facts read(const std::string& text) {
    Facts facts;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        const size_t sign = line.find(" = ");
        if (sign != std::string::npos) facts[line.substr(0, sign)] = line.substr(sign + 3);
        at = end + 1;
    }
    return facts;
}

} // namespace session_facts
