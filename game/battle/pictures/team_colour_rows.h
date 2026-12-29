// team_colour_rows.h - the colours of the disc's pictures for the teams that have a colour of the port's (team_colours.h). A picture
// that comes in the teams' colours has a row for each of the disc's nine, from the blue team's on: for the others the port makes them.
#pragma once
#include "thing_pictures.h"
#include <vector>

namespace team_colour_rows {

// One in each of the port's colours, from the rows of a picture. None when those are too few to be the teams'
std::vector<thing_pictures::Row> of_port(const std::vector<thing_pictures::Row>& of_disc);

// The number of a row of a picture in a team's colour, from that of the blue team's. A picture that does not come in them stays as it is
u32 in_colour(thing_pictures::Number picture, u32 row, u32 colour);

} // namespace team_colour_rows
