// match_vote_check.cpp - whose match counts when the players' are no longer the same (game/online/match_vote.h).
// Run by test_match_vote.py.
#include "game/online/match_vote.h"
#include <cstdio>

static int s_bad;
// matches: a letter for each player's match, '-' for one who is out
static void is(const char* what, const char* matches, int from, int to) {
    uint64_t prints[8] = {};
    uint8_t in = 0;
    for (int p = 0; matches[p]; p++) {
        prints[p] = (uint64_t)matches[p];
        if (matches[p] != '-') in |= (uint8_t)(1 << p);
    }
    const match_vote::Passing next = match_vote::next_passing(match_vote::who_is_right(prints, in), in);
    const bool ok = next.to == to && (to < 0 || next.from == from);
    printf("%s %s (%s): from %d to %d\n", ok ? "ok   " : "WRONG", what, matches, next.from, next.to);
    s_bad += !ok;
}

int main() {
    is("all alike", "aaaa", 0, -1);
    is("two players: the host's", "ab", 0, 1);
    is("one of three", "aba", 0, 1);
    is("the host is the one of three", "baa", 1, 0);
    is("two against two: the host's", "aabb", 0, 2);
    is("everyone another: the host's", "abc", 0, 1);
    is("the most, but not more than half: the host's", "abbcd", 0, 1);
    is("the host and another against four", "baabaa", 1, 0);
    is("who is out does not count", "a-b", 0, 2);
    is("two against the host, with one out", "b-aa", 2, 0);
    return s_bad != 0;
}
