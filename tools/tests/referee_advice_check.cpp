// referee_advice_check.cpp - what the host of a room is advised about the match server's referee (game/online/referee_advice.h).
// Run by test_referee_advice.py.
#include "game/online/referee_advice.h"

static int s_bad;
static void is(const char* room, u32 to_server, u32 to_each_other, RefereeAdvice::Better better) {
    const RefereeAdvice advice = referee_advice::advise(to_server, to_each_other);
    const bool ok = advice.better == better;
    printf("%s %s: %d\n", ok ? "ok   " : "WRONG", room, (int)advice.better);
    s_bad += !ok;
}

int main() {
    is("near each other, far from the server", 292, 40, RefereeAdvice::OFF);
    is("near each other and near the server", 30, 40, RefereeAdvice::NEITHER);
    is("near each other, the server not far enough to give up coming back", 85, 40, RefereeAdvice::NEITHER);
    is("far from each other, the server between them", 150, 300, RefereeAdvice::NEITHER);
    is("far from each other and from the server", 292, 300, RefereeAdvice::OFF);
    is("a long way round through the host, near the server", 60, 600, RefereeAdvice::ON);
    return s_bad != 0;
}
