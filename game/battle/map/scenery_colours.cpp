// scenery_colours.cpp - the colours of the splinters that fly when a thing of the scenery breaks. They are state of the
// battle, since the splinters are, so they must come from what every machine has: the thing's model.
//
// They are the ones that the port's drawing of it shows most of, by the number of its shape. A thing that a level brings with a
// shape of its own has them from its picture, or from the one plain colour of a part without a picture.
#include "scenery.h"
#include "game/battle/pictures/team_colour_rows.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <iterator>
#include <optional>
#include <vector>

namespace {

u32 first_part(u32 thing) { return mesh::parts(model::mesh(figure::model(thing::skeleton(thing)))); }
u32 part_count(u32 thing) { return (u16)mesh::part_count(model::mesh(figure::model(thing::skeleton(thing)))); }

// 8 bits each of red, green and blue as a palette has them, 5 bits each
u16 as_in_palette(u32 colour) {
    const u32 red = colour & 0xFF, green = colour >> 8 & 0xFF, blue = colour >> 16 & 0xFF;
    return (u16)(red >> 3 | green >> 3 << 5 | blue >> 3 << 10);
}

constexpr u32 TEAMS = 0xFFFFFFFF;                  // the colour of whose it is
struct OfShape {
    u32 shape, colours[4];                         // 0xRRGGBB
};
constexpr OfShape SPLINTERS[] = {                  // by the number of the shape, the lowest first
#include "splinter_colours.inc"
};

const OfShape* splinters_of(u32 shape) {
    const OfShape* const its = std::lower_bound(std::begin(SPLINTERS), std::end(SPLINTERS), shape, [](const OfShape& one, u32 number) { return one.shape < number; });
    return its != std::end(SPLINTERS) && its->shape == shape ? its : nullptr;
}

// The colours of all its parts, taken in turn: a tree breaks into bits of its trunk and of its crown. Nothing: none is in the table
std::optional<thing_pictures::Row> of_port(u32 thing) {
    std::vector<const OfShape*> in_table;
    for (u32 i = 0; i < part_count(thing); i++)
        if (const OfShape* const its = splinters_of(mesh_part::shape(first_part(thing) + i * mesh_part::SIZE))) in_table.push_back(its);
    if (in_table.empty()) return std::nullopt;

    const u32 of_team = team_colours::of(scenery::own_colour(thing)).plain;
    thing_pictures::Row colours = {};
    for (size_t i = 0; i < colours.size(); i++) {
        const auto& its = in_table[i % in_table.size()]->colours;
        const u32 colour = its[i / in_table.size() % std::size(its)];
        colours[i] = as_in_palette(team_colours::as_in_game(colour == TEAMS ? of_team : colour));
    }
    return colours;
}

}  // namespace

// Of a level's own thing the first part with a colour decides: a building's first one may only hold the others
thing_pictures::Row scenery_ours::splinter_colours(u32 thing) {
    if (const auto colours = of_port(thing)) return *colours;
    const u32 parts = first_part(thing), count = part_count(thing);
    thing_pictures::Row colours = {};
    for (u32 i = 0; i < count; i++) {
        const u32 part = parts + i * mesh_part::SIZE;
        if (const u32 colours_of_it = mesh_part::picture_colours(part)) {
            const u32 its_teams = scenery::flags(thing) & scenery::BASE ? (u32)scenery::own_colour(thing) : 0;
            return thing_pictures::row(team_colour_rows::in_colour(mesh_part::picture(part), colours_of_it, its_teams));
        }
        if (const u32 colour = mesh_part::plain_colour(part) & 0xFFFFFF) {
            colours.fill(as_in_palette(colour));
            return colours;
        }
    }
    return colours;
}

// The game's own routine (ENG 80090820) has copied its pixels to `at` by now
void splinter_colours_at(u32 thing, u32 at) {
    for (const u16 colour : scenery_ours::splinter_colours(thing)) {
        mem_write16(at, colour);
        at += sizeof colour;
    }
}
