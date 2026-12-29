// animations_check.cpp - game/data/animations.*: reads animations/ in a folder and prints all that it says (test_animations.py), as the
// texts have it: for each animation that is named its poses, bone after bone, and the moves of every unit.   animations_check <folder> <name>...
#include "../../game/data/animations.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

std::string g_base_dir;
void plog(const char*, ...) {}
void fatal(const char* format, ...) {
    va_list values;
    va_start(values, format);
    vprintf(format, values);
    va_end(values);
    exit(1);
}

int main(int count, char** words) {
    if (count < 2) return 2;
    g_base_dir = std::string(words[1]) + "/";
    animations::open();
    for (int i = 2; i < count; i++) {
        const animations::Animation& one = animations::numbered(animations::number_of(words[i]));
        for (u32 bone = 0; bone < one.bones(); bone++)
            for (u32 frame = 0; frame < one.frames(); frame++) {
                const auto [angles, place] = one.pose(bone, frame);
                printf("%s %d %d %d %d %d %d\n", words[i], angles[0], angles[1], angles[2], place[0], place[1], place[2]);
            }
        const auto last = one.pose(0, one.frames() - 1), after = one.pose(0, one.frames() + 100);
        if (last.place[1] != after.place[1] || one.pose(one.bones(), 0).place[1]) return 3;
    }
    for (u32 unit = 0; unit < 64; unit++) {
        const animations::UnitMoves& its = animations::moves_of(unit);
        if (its.like_buddy) printf("unit %u like\n", unit);
        else if (its.body) printf("unit %u %u %u\n", unit, its.poses, its.body);
        for (const auto& gait : its.gaits) printf("walk %u %u %u %u %d %u\n", gait.begin, gait.first, gait.last, gait.end, gait.of_buddy, gait.flags);
        for (const auto& clip : its.clips) printf("clip %u %u %u\n", clip.first, clip.last, clip.flags);
    }
    printf("hash %016llx\n", (unsigned long long)animations::hash());
    return 0;
}
