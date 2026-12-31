// referee_advice.cpp - with the referee or without (referee_advice.h).
#include "referee_advice.h"

namespace {

// What comes on top of the way before the others' moves are seen: a step of the battle is two frames, and the referee
// decides a frame after it has the pads. Measured with two games and a slowed network, as how far back the battle is played
// again. With the referee: 280 ms with a ping of 200, 400 with 300. Without: 60 ms with 80 between the players, 120 with
// 200, 240 with 400, 330 with 600.
const u32 MORE_WITH = 100, MORE_WITHOUT = 30;

// How much sooner the others' moves must be seen for the host to be bothered. Without the referee nobody comes back who lost
// the connection, either: it must be worth that.
const int WORTH_IT = 150;

}

RefereeAdvice referee_advice::advise(u32 to_server, u32 to_each_other) {
    RefereeAdvice advice;
    advice.late_with = (int)(to_server + MORE_WITH);
    advice.late_without = (int)(to_each_other / 2 + MORE_WITHOUT);
    if (advice.late_without + WORTH_IT <= advice.late_with) advice.better = RefereeAdvice::OFF;
    else if (advice.late_with + WORTH_IT <= advice.late_without) advice.better = RefereeAdvice::ON;
    return advice;
}
