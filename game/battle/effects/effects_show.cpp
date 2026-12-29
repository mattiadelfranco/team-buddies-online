// effects_show.cpp - the rewrite, family OURS_EFFECTS: the shows, the ready-made effects that the rest of the battle asks for
// by number (what a pile looks like as it opens, the smoke behind a shot, ...), and which of them goes with a shot as it
// leaves its weapon, hits and ends.
#include "effects.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/weapons/weapon_routines.h"

namespace effects {
namespace {

// ---- the game's rows that say how a puff or a flash grows and fades (puff_course, flash_course)
const u32 SMALL_FLASH = ra(0x800BC8CCu), BIG_FLASH = ra(0x800BC8DCu), GROWING_FLASH = ra(0x800BC8ECu);
const u32 PUFF_OF_HIT = ra(0x800BC90Cu), PUFF_OF_MARK = ra(0x800BC924u);
const u32 LIGHT_PUFF = ra(0x800BC93Cu), RED_PUFF = ra(0x800BC954u);
const u32 SMALL_PUFF = ra(0x800BC96Cu);
const u32 TRAIL_LIGHT = ra(0x800BC984u), TRAIL_RED = ra(0x800BC99Cu);
const u32 THIN_SMOKE = ra(0x800BC9B4u), DARK_SMOKE = ra(0x800BC9CCu), SMOKE = ra(0x800BC9E4u);

constexpr u8 STAR = 4;                             // a picture of a cloud and a flash
constexpr u32 WHITE = 0xFFFFFF;

void puff(CPU* c, u32 at, s32 blend, u32 course) { make_puff_at(take_effect(c), at, blend, course); }
void flash(CPU* c, u32 at, s32 size, u8 look, u32 course) { make_flash_at(take_effect(c), at, size, look, course); }
void clouds(CPU* c, u32 at, u32 how_many, const CloudLook& look) {
    for (u32 i = 0; i < how_many; i++) make_cloud_at(take_effect(c), at, 0, look);
}

// ---------------------------------------------------------------- the shows that are more than a list

// Two pairs of puffs behind something that flies, half a step and a whole one after the place where it was before
void show_trail(CPU* c, u32 at, u32 step_at) {
    const Vector place = vector_at(at), step = vector_at(step_at);
    const auto before = [](s32 here, s32 way) { return (s32)map_sub16((u32)here, (u32)way); };
    const StackRoom room(c, PLACE_BYTES);
    put_place(room.address(), {before(place.x, step.x), before(place.y, step.y), before(place.z, step.z)});
    for (u32 i = 0; i < 2; i++) {
        write_vector(room.address(), sum(vector_at(room.address()), {step.x >> 1, step.y >> 1, step.z >> 1}));
        if (!view_blocks::holds(room.address())) continue;
        puff(c, room.address(), seen_effect::ADDED, TRAIL_LIGHT);
        puff(c, room.address(), seen_effect::ADDED, TRAIL_RED);
    }
}

// A mark that stands upright on its place, as large as the game's row says
void show_mark(CPU* c, u32 at) {
    constexpr u8 MARK_PICTURE = 88;
    const StackRoom room(c, PLACE_BYTES);
    copy_place(room.address(), at);
    write_vector(room.address(), sum(vector_at(at), {0, -(puff_course::size(PUFF_OF_MARK) >> 1), 0}));
    const u32 mark = make_puff_at(take_effect(c), room.address(), seen_effect::ADDED, PUFF_OF_MARK);
    if (mark) seen_effect::look.set(mark, MARK_PICTURE);
}

// What comes out of a pile that opens stands on a grid, half a square from one to the next, and flies away from the middle
constexpr s32 GRID = 128;
s32 flies_aside(s32 distance) { return distance / 8 + (s32)(random_number() & 31) - 15; }
Vector flies_from(u32 middle_at, u32 at) {
    const Vector middle = vector_at(middle_at), place = vector_at(at);
    const s32 x = flies_aside(place.x - middle.x);
    const s32 y = (place.y - middle.y) / 8 - ((s32)(random_number() & 15) + 15);
    const s32 z = flies_aside(place.z - middle.z);
    return {x, y, z};
}

enum PileColour { RED, BLUE, OTHER };

void colour_piece(u32 spark, PileColour pile) {
    constexpr u8 PIECE_PICTURE = 5;
    constexpr u32 YELLOW_ONE = 0x00FFFF, RED_ONE = 0x0000FF, BLUE_ONE = 0xFF0000, GREY_ONE = 0xA0A0A0;
    seen_effect::look.set(spark, PIECE_PICTURE);
    if (random_number() & 1) seen_effect::colour.set(spark, YELLOW_ONE);
    else if (pile == RED) seen_effect::colour.set(spark, RED_ONE);
    else if (pile == BLUE) seen_effect::colour.set(spark, BLUE_ONE);
    else {
        seen_effect::colour.set(spark, GREY_ONE);
        seen_effect::blend.set(spark, seen_effect::TAKEN_AWAY);
    }
}

// Sparks from the outside of a pile of crates. `half_at`: -> how many crates it is wide, high and deep
void show_pile(CPU* c, u32 at, u32 half_at, PileColour pile) {
    if (!half_at || !view_blocks::holds(at)) return;
    const Vector middle = vector_at(at), crates = vector_at(half_at);
    const Vector low = {(s16)(middle.x - crates.x * GRID), (s16)(middle.y - crates.y * 2 * GRID), (s16)(middle.z - crates.z * GRID)};
    const Vector high = {(s16)(middle.x + crates.x * GRID), middle.y, (s16)(middle.z + crates.z * GRID)};
    // every other point of the grid is left out, counted from what the game takes for the number of those outside
    const s32 all = (2 * crates.x + 1) * (2 * crates.y + 1) * (2 * crates.z + 1);
    s32 left = all - (2 * crates.x - 1) * 2 * crates.y * (2 * crates.z - 1);

    const StackRoom room(c, PLACE_BYTES);
    const u32 point_at = room.address();
    for (s32 x = low.x; x <= high.x; x = (s16)(x + GRID))
        for (s32 y = low.y; y <= high.y; y = (s16)(y + GRID))
            for (s32 z = low.z; z <= high.z; z = (s16)(z + GRID)) {
                const bool outside = x == low.x || x == high.x || y == low.y || z == low.z || z == high.z;
                if (!(--left & 1) || !outside) continue;
                put_place(point_at, {x, y, z});
                const Vector speed = flies_from(at, point_at);
                const u32 effect = take_effect(c), size = (random_number() & 7) * 16 + 150;
                const u32 spark = make_spark_at(c, effect, point_at, speed, size);
                if (spark) colour_piece(spark, pile);
            }
}

// Clouds from a grid of 3 x 3 x 3 points around one crate: every other one, and these by turns yellow and `other`
void show_crate(CPU* c, u32 at, u32 other_colour) {
    constexpr s32 WIDE = GRID, HIGH = 2 * GRID;
    constexpr u32 YELLOW_CLOUD = 0x00FFFF;
    const auto sixteenth = [](u32 colour) { return colour >> 4 & 0x0F0F0F; };
    if (!view_blocks::holds(at)) return;
    const Vector middle = vector_at(at);
    const StackRoom room(c, PLACE_BYTES);
    const u32 point_at = room.address();
    s32 left = 25;
    for (s32 x = (s16)(middle.x - WIDE); x <= middle.x + WIDE; x = (s16)(x + GRID))
        for (s32 y = (s16)(middle.y - HIGH); y <= middle.y; y = (s16)(y + GRID))
            for (s32 z = (s16)(middle.z - WIDE); z <= middle.z + WIDE; z = (s16)(z + GRID)) {
                if (!(--left & 1)) continue;
                const bool yellow = left & 2;
                const u32 colour = yellow ? YELLOW_CLOUD : other_colour;
                put_place(point_at, {x, y, z});
                const CloudLook look = {NARROW_FOUNTAIN, yellow ? 120 : 80, STAR, colour, sixteenth(colour)};
                const u32 cloud = make_cloud_at(take_effect(c), point_at, 0, look);
                if (cloud) write_vector(seen_effect::speed.at(cloud, 0), flies_from(at, point_at));
            }
}

// Three feathers around a place, thrown the way of `direction_at`
void show_feathers(CPU* c, u32 at, u32 direction_at) {
    static constexpr Vector ASIDE[] = {{0, 0, 0}, {50, -200, 0}, {-50, -100, 50}};
    const Vector direction = vector_at(direction_at);
    const StackRoom room(c, PLACE_BYTES);
    copy_place(room.address(), at);
    for (const Vector& aside : ASIDE) {
        write_vector(room.address(), sum(vector_at(at), aside));
        const u32 effect = take_effect(c), size = (random_number() & 127) + 100;
        make_feather_at(c, effect, room.address(), direction, size);
    }
}

void show_colours(CPU* c, u32 at) {
    for (const u32 colour : {0x00FFFFu, 0x0000FFu, 0x00FF00u, 0xFF00FFu, 0xFFFF00u})
        clouds(c, at, 1, {LOW_FOUNTAIN, 150, 5, colour, colour >> 4 & 0x0F0F0F});
    clouds(c, at, 5, {NARROW_FOUNTAIN, 50, STAR, WHITE, 0x0F0F0F});
}

// ---------------------------------------------------------------- all of them, by their number in the game
enum Show : u32 {
    TRAIL = 0, TWO_PUFFS = 1, SMALL_FLASH_SEEN = 2, BIG_FLASH_SEEN = 3, HIT = 4, SPLASHES = 5, OTHER_SPLASHES = 6,
    BIG_SPLASHES = 7, COLOURS = 8, DUST = 9, RED_PILE = 10, BLUE_PILE = 11, OTHER_PILE = 12, RED_CRATE = 13, BLUE_CRATE = 14,
    MARK_SEEN = 15, GREY_DUST = 16, PUFF = 17, THIN_SMOKE_SEEN = 18, SMOKE_SEEN = 19, DARK_SMOKE_SEEN = 20, FEATHERS = 21
};

struct Colours { u32 first, loss; };
constexpr Colours WATER = {0x604040, 0x181010}, OTHER_WATER = {0x405060, 0x101418}, GREY = {0x404040, 0x101010};

void splashes(CPU* c, u32 at, u32 drops, u32 dust, const Colours& colours) {
    clouds(c, at, drops, {SPLASH, 80, STAR, colours.first, colours.loss});
    clouds(c, at, dust, {HOPS, 280, 10, colours.first, colours.loss});
}

// `direction_at`: what only some of them need; for a pile its size in crates
void show_at(CPU* c, u32 show, u32 at, u32 direction_at) {
    switch (show) {                                // these see for themselves whether a view looks there, or do not care
    case TRAIL: return show_trail(c, at, direction_at);
    case RED_PILE: return show_pile(c, at, direction_at, RED);
    case BLUE_PILE: return show_pile(c, at, direction_at, BLUE);
    case OTHER_PILE: return show_pile(c, at, direction_at, OTHER);
    case MARK_SEEN: return show_mark(c, at);
    }
    if (show > FEATHERS || !view_blocks::holds(at)) return;
    switch (show) {
    case TWO_PUFFS:
        puff(c, at, seen_effect::ADDED, LIGHT_PUFF);
        puff(c, at, seen_effect::ADDED, RED_PUFF);
        break;
    case SMALL_FLASH_SEEN: flash(c, at, 500, STAR, SMALL_FLASH); break;
    case BIG_FLASH_SEEN: flash(c, at, 600, STAR, BIG_FLASH); break;
    case HIT:
        flash(c, at, 300, STAR, SMALL_FLASH);
        clouds(c, at, 3, {EVERY_WAY, 80, STAR, 0x008080, 0x001818});
        puff(c, at, seen_effect::ADDED, PUFF_OF_HIT);
        break;
    case SPLASHES: splashes(c, at, 2, 1, WATER); break;
    case OTHER_SPLASHES: splashes(c, at, 2, 1, OTHER_WATER); break;
    case BIG_SPLASHES: splashes(c, at, 1, 3, WATER); break;
    case GREY_DUST: splashes(c, at, 0, 1, GREY); break;
    case COLOURS: show_colours(c, at); break;
    case DUST:
        clouds(c, at, 5, {NARROW_FOUNTAIN, 150, 0, 0x808080, 0x060606});
        clouds(c, at, 5, {NARROW_FOUNTAIN, 50, STAR, WHITE, 0x0C0C0C});
        break;
    case RED_CRATE: show_crate(c, at, 0x0000FF); break;
    case BLUE_CRATE: show_crate(c, at, 0xFF0000); break;
    case PUFF: puff(c, at, seen_effect::ADDED, SMALL_PUFF); break;
    case THIN_SMOKE_SEEN: puff(c, at, seen_effect::ADDED, THIN_SMOKE); break;
    case SMOKE_SEEN: puff(c, at, seen_effect::ADDED, SMOKE); break;
    case DARK_SMOKE_SEEN: puff(c, at, seen_effect::TAKEN_AWAY, DARK_SMOKE); break;
    case FEATHERS: show_feathers(c, at, direction_at); break;
    }
}

void show_burst(CPU* c, u32 the_shot, BurstLook look, u32 size) {
    make_burst_at(take_small_effect(c), look, shot::place.at(the_shot, 0), size, 0);
}

// A light that grows, a little above where the shot ends
void show_growing_flash(CPU* c, u32 the_shot) {
    const StackRoom room(c, PLACE_BYTES);
    put_place(room.address(), sum(vector_at(shot::place.at(the_shot, 0)), {0, -150, 0}));
    if (view_blocks::holds(room.address())) flash(c, room.address(), 400, 6, GROWING_FLASH);
}

}  // namespace

// ENG 80084868: a ready-made effect.
// in: which (Show), -> its place, -> a direction, or 0 for those that need none
void show(CPU* c) { show_at(c, c->r[4], c->r[5], c->r[6]); }

// ENG 8008591C: a shot hits something, or a blow does. What explodes shows that itself.
// in: what is hit, the shot
void show_hit(CPU* c) {
    const u32 the_shot = c->r[5], type = shot::type(the_shot);
    if (shot_type::beam(type)) return;
    const bool is_blow = shots::call_method(c, shot::routines(the_shot), shots::IS_BLOW, the_shot) != 0;
    if (is_blow || shot_type::reach(type) <= shots::SMALLEST_REACH) show_at(c, HIT, shot::place.at(the_shot, 0), 0);
}

// ENG 800859A4: what is seen where a shot leaves its weapon.
// in: the shot
void show_launch(CPU* c) {
    const u32 the_shot = c->r[4], at = shot::place.at(the_shot, 0);
    // a set of weapons can give it the look of another shot
    switch (weapon_set_launch_effect_of(shot_type::number(shot::type(the_shot)) & 0xFFFF)) {
    case 0: case 1: case 14: case 15: case 16: case 17: case 56:
        show_at(c, SMALL_FLASH_SEEN, at, 0);
        break;
    case 25: case 26: case 27:
        show_at(c, SMOKE_SEEN, at, 0);
        show_at(c, BIG_FLASH_SEEN, at, 0);
        break;
    }
}

// ENG 80085A38: what is seen where a shot ends: as large as its explosion.
// in: the shot
void show_end(CPU* c) {
    const u32 the_shot = c->r[4], type = shot::type(the_shot), usual = shot_type::reach(type);
    const u32 size = shot::state(the_shot) & shot::UPGRADED ? shots::upgraded_reach(usual) : usual;
    switch (shot_type::number(type) & 0xFFFF) {
    case 2: return show_burst(c, the_shot, BURST_4, size);
    case 7: return show_burst(c, the_shot, LASTING, size);
    case 19: case 42: return show_burst(c, the_shot, BURST_1, size);
    case 52: case 53: return show_burst(c, the_shot, FADING, size);
    case 54: case 55: case 76: return;
    case 83: return show_growing_flash(c, the_shot);
    }
    if (shot_type::flags(type) & shot_type::MAKES_CRATER)
        make_mark_at(take_small_effect(c), shot::place.at(the_shot, 0), size, 0);
}

// ENG 80085BF4: the two puffs that a shot of some types leaves behind in each step.
// in: the shot
void show_smoke(CPU* c) {
    const u32 the_shot = c->r[4];
    if (shot_type::flags(shot::type(the_shot)) & shot_type::LEAVES_SMOKE)
        show_at(c, TWO_PUFFS, shot::place.at(the_shot, 0), 0);
}

}
