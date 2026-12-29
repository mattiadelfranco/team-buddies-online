// level_layout.cpp - the rewrite's battle family: the row that a battle's map has in the levels' settings (level_row). How
// strongly things fall there, how warm it is, how often crates and power-ups come, what its hidden crates hold.
#include "level_parts.h"
#include "game/battle/crates/crate_routines.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/teams/teams.h"
#include "game/console/custom_level_routines.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- where the battle keeps what the row says
const u32 LEVEL_MOTION = ra(0x800BE7FCu);            // three words; the middle one is what falling adds to a speed in a step
const u32 LEVEL_SONG = ra(0x800BE808u);              // u8
const u32 COLD_LIMIT = ra(0x800B57C8u), COLD_SCALE = ra(0x800B5800u);     // for units in the cold (ai_questions.cpp)
const u32 LAVA_TEMPERATURE = ra(0x800B57F0u);
const u32 WORD_108 = ra(0x800B57E8u), WORD_112 = ra(0x800B57ECu);         // nothing is known to read them
const u32 HIDDEN_TOYS = ra(0x8011A334u);             // -> the toys that the map itself hides, among those of the battle
constexpr u32 HIDDEN_TOY_PLACES = 2;

// ---------------------------------------------------------------- how a battle's settings become its map's
const u32 ROUTINE_READ_TIMERS = ra(0x8008397Cu);     // (how many, -> timer_row for each, -> their toys): timed_powerups.cpp
const u32 ROUTINE_READ_ZONES = ra(0x8007057Cu);      // (how many, the first one's row, -> zone_row): crate_zone_rows_read, below
const u32 ROUTINE_READ_HIDDEN_TOYS = ra(0x800713B4u);    // (level_row): level_hidden_toys_read, below
const u32 ROUTINE_CHOOSE_PLACES = ra(0x800717A0u);   // (): level_places_choose, below
const u32 ROUTINE_TOY_NUMBERED = ra(0x8007409Cu);    // (toy::row) -> the toy
const u32 ROUTINE_FILL_SCENERY = ra(0x800935D0u);    // (): what is hidden in the scenery becomes toys of this battle
const u32 ROUTINE_BEGIN_BACKDROP = ra(0x80097090u);  // (the world): the colours behind the map
constexpr u32 WORLD_SHIFT = 2;                       // a world has four maps

// ---------------------------------------------------------------- the light on the map
const u32 ROUTINE_SET_LIGHT = ra(0x800B1A5Cu);       // (which of three, -> its colour, -> its direction)
const u32 ROUTINE_USE_LIGHTS = ra(0x800B1AB4u);      // (): the geometry unit works with them from now on
const u32 ROUTINE_LIGHT_GROUND = ra(0x800A8BE0u);    // (): how bright each corner of the ground is
const u32 LIGHTS = ra(0x800BE7ACu);                  // namespace lights
const u32 SUN_DIRECTION = ra(0x800B57D8u), SUN_COLOUR = ra(0x800B57D0u), SHADE = ra(0x800B57E0u);   // three s16 each

void light_the_map(CPU* c) {
    c->r[6] = SUN_COLOUR;
    call_game(c, ROUTINE_SET_LIGHT, 0, SUN_DIRECTION);
    for (u32 i = 0; i < lights::shade.count; i++) lights::shade.set(LIGHTS, i, mem_read16(SHADE + i * 2));
    call_game(c, ROUTINE_USE_LIGHTS);
    call_game(c, ROUTINE_LIGHT_GROUND);
}

// ---------------------------------------------------------------- the colours behind the map
const u32 BACKDROP = ra(0x800C00E8u);                // nine rows of nine: blue, green and red, a byte each, from the third
constexpr u32 SIDE = 9;
constexpr u32 BLUE = 0xFF0000, WHITE = 0xFFFFFF;     // blue is the third byte

// The colour of the horizon in each world; between them the backdrop goes from blue through white
u32 horizon_of(u32 world) {
    switch (world) {
    case 0: return 0x5BFF67;
    case 2: return 0x07B3FF;
    case 4: return 0xFF80FF;
    case 6: return 0x00A600;
    default: return 0;
    }
}

// `share` parts of `whole` on the way from a colour to another. The game adds the first one once more, which from blue and from white
// makes it darker by one: kept
u32 between(u32 from, u32 to, s32 share, s32 whole) {
    u32 colour = 0;
    for (u32 shift = 0; shift < 24; shift += 8) {
        const s32 first = from >> shift & 0xFF, last = to >> shift & 0xFF;
        colour |= (u32)((first + (last - first) * share / whole) & 0xFF) << shift;
    }
    return (colour + from) & 0xFFFFFF;
}

// It bulges: the middle columns get to the horizon's colour higher up than those at the sides
u32 colour_at(u32 world, s32 column, s32 row) {
    constexpr s32 COLUMN_WIDTH = 80, MIDDLE = 320, RADIUS = 420, ROW_HEIGHT = 32, WHITE_AT = 100, HORIZON_AT = 256;
    const s32 aside = column * COLUMN_WIDTH - MIDDLE;
    const s32 bulge = maths::square_root(RADIUS * RADIUS - aside * aside);
    const s32 down = row * ROW_HEIGHT * bulge / RADIUS;
    if (down < WHITE_AT) return between(BLUE, WHITE, down, WHITE_AT);
    return between(WHITE, horizon_of(world), down - WHITE_AT, HORIZON_AT - WHITE_AT);
}

// ---------------------------------------------------------------- the temperatures
// How much each degree below the limit counts, so that a hundred below zero count for the whole, 4096
s32 cold_scale(s32 limit) {
    constexpr s32 WHOLE = 4096, COLDEST = -100;
    const s32 span = COLDEST - limit;
    return span ? WHOLE / span : -1;                 // a division by zero gives that on the console
}

// ---------------------------------------------------------------- the zones where crates fall
const u32 ZONE_COUNT = ra(0x80117790u);              // u16
const u32 ZONES = ra(0x80117794u);                   // -> the first zone
const u32 ROUTINE_DROP = ra(0x800E9E58u);            // (a zone, how many crates, zone::RED or BLUE)

// As long as the settings say nothing more of a zone, its crates come one after the other without an end
void begin_zones(u32 pause) {
    constexpr u32 SHORTEST = 4;
    const u32 zones = mem_read32(ZONES);
    for (u32 i = 0; i < mem_read16(ZONE_COUNT); i++) {
        const u32 one = zones + i * zone::SIZE;
        for (u32 colour = 0; colour < zone::COLOURS; colour++) {
            zone::pause.set(one, colour, (u16)std::max(pause, SHORTEST));
            zone::supply.set(one, colour, zone::NO_END);
            zone::dropping.set(one, colour, 1);
            zone::from.set(one, colour, zone::NO_END);
            zone::to.set(one, colour, zone::NO_END);
        }
    }
}

// How many crates fall from the time a zone begins to its end
u32 supply_of(u32 row, u32 colour) {
    if (!zone_row::to(row, colour)) return (u32)(s32)zone::NO_END;
    const u32 pause = zone_row::pause(row, colour);
    const u32 time = zone_row::to(row, colour) - zone_row::from(row, colour);
    return zone_budget(pause ? time / pause : ~0u);  // a division by zero gives that on the console
}

// The game asks for red crates both times, so a level's first blue ones come down red; they count as red ones too
void drop_the_first(CPU* c, u32 one, u32 how_many) {
    c->r[6] = zone::RED;
    call_game(c, ROUTINE_DROP, one, how_many);
}

void read_zone(CPU* c, u32 one, u32 row) {
    for (u32 colour = 0; colour < zone::COLOURS; colour++) {
        zone::pause.set(one, colour, (u16)zone_row::pause(row, colour));
        zone::most.set(one, colour, (u16)zone_row::most(row, colour));
        zone::supply.set(one, colour, (s16)supply_of(row, colour));
        zone::dropping.set(one, colour, zone_row::from(row, colour) == 0);
        zone::from.set(one, colour, (s32)zone_row::from(row, colour));
        zone::to.set(one, colour, (s32)zone_row::to(row, colour));
        if (const u32 first = zone_row::at_first(row, colour)) drop_the_first(c, one, first & 0xFFFF);
    }
}

}  // namespace

// ENG 800702F4 (the map, the levels' settings): what they say of the map
void level_lay_out(CPU* c) {
    zones_levels(c);                                 // a custom level's own settings, in the place of the disc's
    const u32 map = c->r[4] & 0xFFFF, file = c->r[5];
    const u32 row = level_settings::row(file, map), timers = level_settings::timers(file);
    const u32 rows = timers + level_row::first_timer(row) * timer_row::SIZE;
    const u32 zone_rows = level_settings::zone_rows(file);
    c->r[6] = level_settings::toys(file) + timer_row::first_toy(rows) * 4;
    call_game(c, ROUTINE_READ_TIMERS, level_row::timer_count(row), rows);

    const s32 limit = level_row::cold_limit(row);
    mem_write32(COLD_LIMIT, (u32)limit);
    mem_write32(COLD_SCALE, (u32)cold_scale(limit));
    mem_write32(LAVA_TEMPERATURE, level_row::lava_temperature(row));
    for (u32 i = 0; i < level_row::motion.count; i++) mem_write32(LEVEL_MOTION + i * 4, level_row::motion(row, i));

    begin_zones(level_row::pause(row));
    c->r[6] = zone_rows;
    call_game(c, ROUTINE_READ_ZONES, level_row::zone_count(row), level_row::first_zone(row));
    light_the_map(c);
    mem_write32(WORD_112, level_row::word_112(row));
    mem_write32(WORD_108, level_row::word_108(row));
    mem_write8(LEVEL_SONG, (u8)level_row::song(row));
    call_game(c, ROUTINE_READ_HIDDEN_TOYS, row);
    call_game(c, ROUTINE_FILL_SCENERY);
    call_game(c, ROUTINE_CHOOSE_PLACES);
    call_game(c, ROUTINE_BEGIN_BACKDROP, map >> WORLD_SHIFT);
}

// ENG 80097090 (the world): the colours behind the map. The tutorial, which is in no world, has any
void level_backdrop_begin(CPU* c) {
    const u32 world = c->r[4];
    const bool any_colours = setup::tutorial(MATCH_SETUP) != 0;
    for (u32 column = 0; column < SIDE; column++)
        for (u32 row = 0; row < SIDE; row++) {
            const u32 number = row * SIDE + column;
            // the numbers are in a colour's fourth byte, which nothing is known to read
            const u32 colour = any_colours ? number << 24 | (maths::random_number() & 0xFFFFFF) : colour_at(world, (s32)column, (s32)row);
            mem_write32(BACKDROP + number * 4, colour);
        }
}

// ENG 8007057C (how many zones the settings have for the map, the first one's row, -> all the rows). A battle of five or six
// teams has more zones, whose rows six_crates (six.cpp) has put after the level's before this runs
void crate_zone_rows_read(CPU* c) {
    const u32 rows = c->r[6] + c->r[5] * zone_row::SIZE;
    const u32 count = std::min<u32>(c->r[4], mem_read16(ZONE_COUNT));
    for (u32 i = 0; i < count; i++) read_zone(c, mem_read32(ZONES) + i * zone::SIZE, rows + i * zone_row::SIZE);
}

// ENG 800713B4 (level_row): the toys that the map itself hides. A map with one of them has it in the first place
void level_hidden_toys_read(CPU* c) {
    const u32 row = c->r[4];
    u32 place = HIDDEN_TOYS;
    for (u32 i = 0; i < HIDDEN_TOY_PLACES; i++) {
        const s16 number = level_row::hidden_toys(row, i);
        if (number == level_row::NO_TOY) continue;
        mem_write32(place, call_game(c, ROUTINE_TOY_NUMBERED, (u16)number));
        place += 4;
    }
}

// ENG 800717A0 (): some of the places the level lists are drawn by lot. Only the first is ever used: the end of the battle
// is seen from there
void level_places_choose(CPU* c) {
    const u32 CHOSEN = ra(0x800B5804u);              // u16 each
    constexpr u32 HOW_MANY = 4;
    const u32 count = level_part::count(part_of_level(c, level_part::PLACES));
    if (!count) return;
    for (u32 i = 0; i < HOW_MANY; i++) mem_write16(CHOSEN + i * 2, (u16)(maths::random_number() % count));
}
