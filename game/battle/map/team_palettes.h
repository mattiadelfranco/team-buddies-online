// team_palettes.h - the colours of the disc's pictures for the teams that have a colour of the port's (team_colours.h). A picture that
// comes in the teams' colours has nine palettes on the disc, one below the other: for the others the port makes them.
#pragma once
#include "game/console/psx.h"

namespace team_palettes {

void forget_all();                       // a battle is loaded: none has been made for it
void make_for(CPU* c, u32 first);        // one in each of the port's colours, unless they are there; `first` as below
void make_for_scenery(CPU* c);           // for all that shows whose it is, once it stands and the teams have their colours
void make_again();                       // those the battle's memory says there are: it came from another machine, which made them

// The number of a picture's palette in a team's colour, from that of its first one, which is the blue team's
u32 in_colour(u32 first, u32 colour);

} // namespace team_palettes
