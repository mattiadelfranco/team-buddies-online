// referee_advice.cpp - with the referee or without (referee_advice.h).
#include "referee_advice.h"

namespace {

// What comes on top of the way to the server and back before the others' moves are seen: the pads are there two frames
// early, and a step of the battle is two frames. Measured with two games and a slowed network: 110 ms with a ping of 10,
// 80 with 200, 100 with 300, 120 with 400.
const u32 RIVALS_LATE_MORE = 100;

// A player's own moves this late are hardly felt; from the second on they are. In between nothing is advised: both do.
const u32 WAIT_NOT_FELT = 85, WAIT_FELT = 120;

// Without the referee nobody comes back who lost the connection: it must be worth that.
const u32 WORTH_IT = 150;

// Past this the others' moves come so late with the referee that waiting for them is no worse.
const u32 SERVER_TOO_FAR = 400;

}

RefereeAdvice referee_advice::advise(u32 to_server, u32 moves_wait) {
    RefereeAdvice advice;
    advice.moves_wait = (int)moves_wait;
    advice.rivals_late = (int)(to_server + RIVALS_LATE_MORE);
    if (moves_wait <= WAIT_NOT_FELT && moves_wait + WORTH_IT <= to_server + RIVALS_LATE_MORE) advice.better = RefereeAdvice::OFF;
    else if (moves_wait >= WAIT_FELT && to_server <= SERVER_TOO_FAR) advice.better = RefereeAdvice::ON;
    return advice;
}
