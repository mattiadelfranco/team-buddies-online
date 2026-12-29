// team_colour_rows.cpp - the disc's pictures in the colours that the disc has none in (team_colour_rows.h). Which of a row's sixteen
// colours are the team's shows in the nine of the disc: they are the ones that change from one to the next. The port's have those in
// the shades of their own team, as dark or as pale as the blue team's, and the others as they are.
#include "team_colour_rows.h"
#include "shared/team_colours.h"
#include <algorithm>

namespace team_colour_rows {

using thing_pictures::IN_ROW, thing_pictures::Row;     // 5 bits each of red, green and blue, red lowest, and one that says how it is mixed

namespace {

constexpr u32 OF_DISC = team_colours::DISC_COLOURS;
constexpr u16 MIXED = 0x8000;

struct Shade { int part[3]; };                         // red, green and blue, 0 to 255

Shade shade_of(u16 colour) {
    const auto whole = [](u32 five_bits) { return (int)(five_bits & 31) * 255 / 31; };
    return {{whole(colour), whole(colour >> 5), whole(colour >> 10)}};
}
Shade shade_of(u32 plain) { return {{team_colours::red(plain), team_colours::green(plain), team_colours::blue(plain)}}; }

// The team's colour as dark as the blue one is in `blue`, or as pale
u16 as_in_blue(u16 blue, const Shade& team) {
    const Shade plain = shade_of(team_colours::of(0).plain), seen = shade_of(blue);
    const auto most = [](const Shade& shade) { return *std::max_element(shade.part, shade.part + 3); };
    const auto least = [](const Shade& shade) { return *std::min_element(shade.part, shade.part + 3); };
    const int light = most(seen), white = std::max(0, least(seen) - least(plain));
    u32 made = blue & MIXED;
    for (u32 i = 0; i < 3; i++) {
        const int dark = team.part[i] * light / most(plain);
        const int part = dark + (255 - dark) * white / (255 - least(plain));
        made |= (u32)(part >> 3) << 5 * i;
    }
    return (u16)made;
}

Row in_port_colour(const std::vector<Row>& of_disc, const team_colours::TeamColour& its) {
    const Row& blue = of_disc[0];
    Row made = blue;
    for (u32 i = 0; i < IN_ROW; i++) {
        const bool is_teams = std::any_of(of_disc.begin(), of_disc.begin() + OF_DISC, [&](const Row& other) { return other[i] != blue[i]; });
        if (is_teams) made[i] = as_in_blue(blue[i], shade_of(its.plain));
    }
    return made;
}

} // namespace

std::vector<Row> of_port(const std::vector<Row>& of_disc) {
    std::vector<Row> made;
    if (of_disc.size() < OF_DISC) return made;
    for (int colour = team_colours::FIRST_OF_PORT; colour < team_colours::COLOURS; colour++) made.push_back(in_port_colour(of_disc, team_colours::of(colour)));
    return made;
}

u32 in_colour(thing_pictures::Number picture, u32 row, u32 colour) {
    const thing_pictures::Picture& its = thing_pictures::picture(picture);
    if (!its.first_of_port) return row;
    if (team_colours::is_of_port((int)colour)) return its.first_of_port + colour - team_colours::FIRST_OF_PORT;
    return colour < its.colours.size() / IN_ROW ? row + colour : row;      // few have one for what is nobody's
}

std::optional<u32> colour_of(thing_pictures::Number picture, u32 row) {
    const thing_pictures::Picture& its = thing_pictures::picture(picture);
    constexpr u32 OF_PORT = team_colours::COLOURS - team_colours::FIRST_OF_PORT;
    if (its.first_of_port && row >= its.first_of_port && row - its.first_of_port < OF_PORT) return row - its.first_of_port + team_colours::FIRST_OF_PORT;
    if (its.first_row && row >= its.first_row && row - its.first_row < its.colours.size() / IN_ROW) return row - its.first_row;
    return {};
}

} // namespace team_colour_rows
