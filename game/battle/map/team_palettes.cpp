// team_palettes.cpp - palettes in the colours that the disc has none in (team_palettes.h). Which of a palette's sixteen colours are
// the team's shows in the nine of the disc: they are the ones that change from one to the next. The port's have those in the shades of
// their own team, as dark or as pale as the blue team's, and the others as they are.
//
// A battle's memory says which were made and where, so every machine of a session has the same.
#include "team_palettes.h"
#include "ground.h"
#include "scenery.h"
#include "game/battle/pictures/thing_pictures.h"
#include "shared/team_colours.h"
#include <array>
#include <vector>

namespace team_palettes {
namespace {

using scenery_ours::has;

// ---------------------------------------------------------------- which were made
// For each picture the number of its first palette and that of the first of the port's
const u32 MADE = PORT_RAM + 0x61400;
constexpr u32 MOST_MADE = 16, OF_PORT = team_colours::COLOURS - team_colours::FIRST_OF_PORT;
constexpr u32 NEXT_PALETTE = thing_pictures::NEXT_ROW; // from one to the one below it, in their numbers

inline u32 made_count() { return mem_read32(MADE); }
inline u32 made_at(u32 place) { return MADE + 4 + 4 * place; }
inline u32 first_of_disc(u32 made) { return mem_read16(made); }
inline u32 first_of_port(u32 made) { return mem_read16(made + 2); }

u32 made_for(u32 first) {
    for (u32 place = 0; place < made_count(); place++)
        if (first_of_disc(made_at(place)) == first) return made_at(place);
    return 0;
}

// ---------------------------------------------------------------- how one is made
constexpr u32 IN_PALETTE = thing_pictures::IN_ROW;
using Palette = thing_pictures::Row;                   // 5 bits each of red, green and blue, red lowest, and one that says how it is mixed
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

Palette in_port_colour(u32 first, const team_colours::TeamColour& its) {
    const Palette blue = thing_pictures::row(first);
    std::array<bool, IN_PALETTE> is_teams = {};
    for (u32 colour = 1; colour < team_colours::DISC_COLOURS; colour++) {
        const Palette other = thing_pictures::row(first + colour * NEXT_PALETTE);
        for (u32 i = 0; i < IN_PALETTE; i++) is_teams[i] |= other[i] != blue[i];
    }
    Palette made = blue;
    for (u32 i = 0; i < IN_PALETTE; i++)
        if (is_teams[i]) made[i] = as_in_blue(blue[i], shade_of(its.plain));
    return made;
}

// The game hands out rows of the video memory where no palette is, and takes them back after the battle
u32 take_rows(CPU* c, u32 count) {
    const u32 ROUTINE_TAKE_PALETTES = ra(0x80040A98u); // (how many) -> the first of so many free ones, one below the other
    constexpr u32 FIRST_COLUMN = 992 / 16, FIRST_ROW = 256, ROWS = 256;
    const u32 number = (u16)call_game(c, ROUTINE_TAKE_PALETTES, count);
    return (FIRST_ROW + number % ROWS) * NEXT_PALETTE + FIRST_COLUMN + number / ROWS;
}

inline u32 number_in(u32 made, u32 of_port) { return first_of_port(made) + of_port * NEXT_PALETTE; }

// In the video memory too, for what the renderer still takes from there
void make_rows(u32 made) {
    for (u32 i = 0; i < OF_PORT; i++) {
        const Palette palette = in_port_colour(first_of_disc(made), team_colours::of(team_colours::FIRST_OF_PORT + (int)i));
        const u32 number = number_in(made, i);
        thing_pictures::add_row(number, palette);
        gpu_vram_write((int)(number % NEXT_PALETTE * IN_PALETTE), (int)(number / NEXT_PALETTE), IN_PALETTE, 1, palette.data());
    }
}

void make_for_model(CPU* c, u32 a_model) {
    if (!a_model) return;
    const u32 its_mesh = model::mesh(a_model);
    for (u32 i = 0; i < (u32)mesh::part_count(its_mesh); i++)
        make_for(c, mesh_part::picture_palette(mesh::parts(its_mesh) + i * mesh_part::SIZE));
}

bool a_team_has_one_of_port() {
    for (u32 number = 0; number < teams_in_battle(); number++)
        if (team_colours::is_of_port((int)team::colour(team_at(number)))) return true;
    return false;
}

} // namespace

void forget_all() { mem_write32(MADE, 0); }

void make_for(CPU* c, u32 first) {
    if (!first || made_for(first) || made_count() == MOST_MADE) return;
    const u32 made = made_at(made_count());
    mem_write16(made, (u16)first);
    mem_write16(made + 2, (u16)take_rows(c, OF_PORT));
    mem_write32(MADE, made_count() + 1);
    make_rows(made);
}

void make_again() {
    for (u32 place = 0; place < made_count(); place++) make_rows(made_at(place));
}

void make_for_scenery(CPU* c) {
    if (!a_team_has_one_of_port()) return;
    make_for_model(c, figure::model(mem_read32(terrain::GRAVESTONE_MODEL)));
    constexpr u32 IN_ITS_TEAMS_COLOUR = scenery::BASE | scenery::BASE_SIGN | scenery::SHOWS_COLOUR;
    scenery_ours::for_each([&](u32 one) {
        if (has(one, IN_ITS_TEAMS_COLOUR) && !has(one, scenery::NO_TEAM_COLOUR)) make_for_model(c, figure::model(thing::skeleton(one)));
    });
}

u32 in_colour(u32 first, u32 colour) {
    if (!team_colours::is_of_port((int)colour)) return first + colour * NEXT_PALETTE;
    if (const u32 made = made_for(first)) return number_in(made, colour - team_colours::FIRST_OF_PORT);
    return first + (u32)team_colours::of((int)colour).alike * NEXT_PALETTE;
}

} // namespace team_palettes
