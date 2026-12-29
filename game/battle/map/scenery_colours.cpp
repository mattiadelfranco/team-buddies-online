// scenery_colours.cpp - the colours of the splinters that fly when a thing of the scenery breaks. They are state of the
// battle, since the splinters are, so they must come from what every machine has: the thing's model.
//
// The game copied sixteen pixels from the video memory, those where the model's first part says its palette is. A part
// without a picture says 0, which is the top left corner of the screen: a cactus burst into the colours of whatever was
// drawn there, other ones on each player's machine. Such a part has one plain colour, and that is taken here.
#include <algorithm>
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "scenery_routines.h"

namespace {

// Where a palette is, as the graphics chip is told: x in units of 16 pixels, then y
constexpr u32 PALETTE_X_BITS = 6, PALETTE_X_UNIT = 16, VRAM_LINE = 1024, VRAM_LINES = 512;
constexpr u32 ONE_LINE_DOWN = 1 << PALETTE_X_BITS;   // the palettes of a base in the teams' colours are below each other

u32 first_part(u32 thing) { return mesh::parts(model::mesh(figure::model(thing::skeleton(thing)))); }
u32 part_count(u32 thing) { return (u16)mesh::part_count(model::mesh(figure::model(thing::skeleton(thing)))); }

// 8 bits each of red, green and blue as a palette has them, 5 bits each
u16 as_in_palette(u32 colour) {
    const u32 red = colour & 0xFF, green = colour >> 8 & 0xFF, blue = colour >> 16 & 0xFF;
    return (u16)(red >> 3 | green >> 3 << 5 | blue >> 3 << 10);
}

// From the pictures as they were loaded: the renderer's own copy differs where something was drawn
void read_palette(u32 place, u16* colours) {
    const u32 x = (place & (ONE_LINE_DOWN - 1)) * PALETTE_X_UNIT, y = (place >> PALETTE_X_BITS) % VRAM_LINES;
    memcpy(colours, gpu_vram_shared() + y * VRAM_LINE + x, SPLINTER_COLOURS * sizeof *colours);
}

}  // namespace

// Sixteen colours to choose from. The first part with a colour decides: a building's first one may only hold the others.
void splinter_colours(u32 thing, u16* colours) {
    const u32 parts = first_part(thing), count = part_count(thing);
    std::fill_n(colours, SPLINTER_COLOURS, (u16)0);
    for (u32 i = 0; i < count; i++) {
        const u32 part = parts + i * mesh_part::SIZE;
        if (const u32 palette = mesh_part::picture_palette(part)) {
            const u32 line = scenery::flags(thing) & scenery::BASE ? (u32)scenery::own_colour(thing) : 0;
            return read_palette(palette + line * ONE_LINE_DOWN, colours);
        }
        if (const u32 colour = mesh_part::plain_colour(part) & 0xFFFFFF)
            return (void)std::fill_n(colours, SPLINTER_COLOURS, as_in_palette(colour));
    }
}

// The game's own routine (ENG 80090820) has copied its pixels to `at` by now
void splinter_colours_at(u32 thing, u32 at) {
    u16 colours[SPLINTER_COLOURS];
    splinter_colours(thing, colours);
    for (u32 i = 0; i < SPLINTER_COLOURS; i++) mem_write16(at + i * sizeof *colours, colours[i]);
}
