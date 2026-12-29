// team_numbers.h - the numbers of how a battle's teams begin that the disc has inside its programs (numbers.h).
#pragma once
#include "numbers.h"

struct TeamNumbers {
    static constexpr u32 OF_FOUR = 24, OF_TWO = 2, IN_AN_ORDER = 4;       // orders of four pads, orders of two; the bytes of each
    u8 orders_of_four[OF_FOUR * IN_AN_ORDER];     // which pad each team gets, by the team's number
    u8 orders_of_two[OF_TWO * IN_AN_ORDER];       // the same for two teams: the last two bytes of each say nothing
};
const TeamNumbers& team_numbers();
