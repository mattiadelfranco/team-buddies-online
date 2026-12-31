// match_vote.cpp - whose match counts (match_vote.h).
#include "match_vote.h"

namespace {

constexpr int PLAYERS = 8;  // bits of a byte

int count(uint8_t players) {
    int n = 0;
    for (; players; players &= (uint8_t)(players - 1)) n++;
    return n;
}

int first_of(uint8_t players) {
    for (int p = 0; p < PLAYERS; p++) if (players >> p & 1) return p;
    return -1;
}

uint8_t alike(const uint64_t* prints, uint8_t in, int player) {
    uint8_t same = 0;
    for (int p = 0; p < PLAYERS; p++) if ((in >> p & 1) && prints[p] == prints[player]) same |= (uint8_t)(1 << p);
    return same;
}

}

uint8_t match_vote::who_is_right(const uint64_t* prints, uint8_t in) {
    for (int p = 0; p < PLAYERS; p++) {
        if (!(in >> p & 1)) continue;
        const uint8_t same = alike(prints, in, p);
        if (2 * count(same) > count(in)) return same;
    }
    return alike(prints, in, HOST);
}

match_vote::Passing match_vote::next_passing(uint8_t right, uint8_t in) {
    if (!(right >> HOST & 1)) return {first_of(right), HOST};
    return {HOST, first_of((uint8_t)(in & ~right))};
}
