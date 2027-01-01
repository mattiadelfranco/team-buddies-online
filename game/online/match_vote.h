// match_vote.h - whose match counts once the players' matches are no longer the same, without the match server to say it.
//
// The one that most players have, if more than half of them do. Else the host's: with two players it always is, and with two
// against two. The match server decides the same way (server/tbmatch.cpp), but for the host.
//
// The host does the counting, on everyone's fingerprints of one frame; it may be the one who is wrong.
#pragma once
#include <cstdint>

namespace match_vote {

constexpr int HOST = 0;

// Bit k: player k's match counts. prints: each player's fingerprint; in: the players still in the match (bits), the host too
uint8_t who_is_right(const uint64_t* prints, uint8_t in);

// The next player to get the match, and who gives it: one of the two is always the host, whom everyone reaches. A host that is
// wrong comes first. to: -1 when everyone is right
struct Passing { int from, to; };
Passing next_passing(uint8_t right, uint8_t in);

}
