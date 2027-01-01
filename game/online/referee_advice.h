// referee_advice.h - does the match of this room run better with the match server as its referee, or without?
//
// A player's own moves are seen at once either way (online_battle.h). With it the others' are as late as the way to the
// server and back takes, and a little more. Without it the games send their pads to each other, and the others' are as late
// as one way between the two takes. So most rooms far from the server do better without it; with it do those whose players
// reach each other by a long way round, as two who only hear each other through a far host.
//
// The host's game says which one is better while the room waits, and its launcher tells the host, who decides.
#pragma once
#include "game/console/psx.h"

namespace referee_advice {

// Round trips in ms. to_server: of the player farthest from the match server. to_each_other: of the two players farthest
// from each other
RefereeAdvice advise(u32 to_server, u32 to_each_other);

}
