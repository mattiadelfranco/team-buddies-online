// scenery_colours.cpp - the colours of the splinters that fly when a thing of the scenery breaks. They are state of the
// battle, since the splinters are, so they must come from what every machine has: the thing's model.
//
// The game took them for the model's first part alone. One without a picture gave it the top left corner of the screen: a cactus
// burst into the colours of whatever was drawn there, other ones on each player's machine. Such a part has one plain colour, and
// that is taken here.
#include "scenery.h"
#include "game/battle/pictures/team_colour_rows.h"

namespace {

u32 first_part(u32 thing) { return mesh::parts(model::mesh(figure::model(thing::skeleton(thing)))); }
u32 part_count(u32 thing) { return (u16)mesh::part_count(model::mesh(figure::model(thing::skeleton(thing)))); }

// 8 bits each of red, green and blue as a palette has them, 5 bits each
u16 as_in_palette(u32 colour) {
    const u32 red = colour & 0xFF, green = colour >> 8 & 0xFF, blue = colour >> 16 & 0xFF;
    return (u16)(red >> 3 | green >> 3 << 5 | blue >> 3 << 10);
}

}  // namespace

// The first part with a colour decides: a building's first one may only hold the others
thing_pictures::Row scenery_ours::splinter_colours(u32 thing) {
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
