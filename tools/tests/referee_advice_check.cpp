// referee_advice_check.cpp - what the host of a room is advised about the match server's referee (game/online/referee_advice.h).
// Run by test_referee_advice.py.
#include "game/online/referee_advice.h"

static int s_bad;
static void is(const char* room, u32 to_server, u32 moves_wait, RefereeAdvice::Better better) {
    const RefereeAdvice advice = referee_advice::advise(to_server, moves_wait);
    const bool ok = advice.better == better;
    printf("%s %s: %d\n", ok ? "ok   " : "WRONG", room, (int)advice.better);
    s_bad += !ok;
}

int main() {
    is("near each other, far from the server", 292, 60, RefereeAdvice::OFF);
    is("near each other and near the server", 30, 40, RefereeAdvice::NEITHER);
    is("near each other, the server not far enough to give up coming back", 85, 40, RefereeAdvice::NEITHER);
    is("far from each other, the server between them", 150, 180, RefereeAdvice::ON);
    is("far from each other and from the server", 292, 180, RefereeAdvice::ON);
    is("neither near nor far from each other", 292, 100, RefereeAdvice::NEITHER);
    is("the server out of reach", 550, 180, RefereeAdvice::NEITHER);
    is("near each other, the server out of reach", 550, 60, RefereeAdvice::OFF);
    return s_bad != 0;
}
