// referee_advice.h - does the match of this room run better with the match server as its referee, or without?
//
// With it a player's own moves are seen at once, and the others' as late as the way to the server and back takes, and a
// little more (online_battle.h). Without it the games send their pads to each other: everyone's moves, the player's own
// too, wait for the time that the slowest of those ways takes. So players who are near each other and far from the server do
// better without it, and players who are far from each other never do.
//
// The host's game says which one is better while the room waits, and its launcher tells the host, who decides.
#pragma once
#include "game/console/psx.h"

namespace referee_advice {

// Round trips in ms. to_server: of the player farthest from the match server. moves_wait: for how long the pads of a match
// without the referee wait (delay_for_rtt, netplay.cpp)
RefereeAdvice advise(u32 to_server, u32 moves_wait);

}
