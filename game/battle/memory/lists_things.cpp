// lists_things.cpp - the rewrite, family OURS_LISTS: what all things of a battle have in common, units, crates, shots, vehicles,
// items and scenery alike: the first 184 bytes of their records (game_records.h, thing), at rest when one begins and
// taken out of everything that others look at when it ends.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "lists.h"
#include "game/recompiled/region.h"

namespace lists {
namespace {

const u32 ROUTINE_BODY_BEGIN = ra(0x8007CBACu);    // (a body)
const u32 ROUTINE_BODY_END = ra(0x8007CBDCu);      // (a body, flags)
constexpr u32 NOT_OF_LEVEL = 2;                    // the flags of a body that is part of its thing's record
const u32 ROUTINE_CHANGE_SECTOR = ra(0x80075994u); // (a thing, OUT_OF_ALL or 0): it is in the sector where it stands, or in none
constexpr u32 OUT_OF_ALL = 1;
const u32 ROUTINE_FREE_FIGURE = ra(0x800AE058u);   // (the bones of an animated figure)
const u32 ROUTINE_FREE_DRAWN = ra(0x800ADAB0u);    // (what is drawn for a thing)

const u32 THING_ROUTINES = ra(0x800535F0u);        // thing::routines of one that is of no type yet
const u32 TEMPERATURE = ra(0x800B57C8u);           // of the map, in degrees
constexpr u32 PARTS_OF_DEGREE = 64;
constexpr s16 ONE = 4096;                          // in a matrix
constexpr s16 USUAL_LIFE = 100;
constexpr u32 PLACE_BYTES = 8;                     // three s16 and two bytes more

void stand_straight(u32 one) {
    for (u32 i = 0; i < thing::turned.count; i++) thing::turned.set(one, i, i % 4 == 0 ? ONE : 0);
}

void at_rest(u32 one) {
    for (const u32 three_numbers : {thing::POSITION, thing::ANGLES, thing::LAST_PLACE, thing::speed.offset, thing::HEADINGS})
        clear_words(one + three_numbers, PLACE_BYTES);
    stand_straight(one);
    thing::pace.set(one, 0);
    thing::own_colour.set(one, 0);
    thing::colour.set(one, 0);
    thing::flash_steps.set(one, 0);
    thing::flash.set(one, 0);
    thing::life.set(one, USUAL_LIFE);
    thing::hurt.set(one, 0);
    thing::body_flags.set(one, 0);
}

void nothing_known_of_it(u32 one) {
    thing::sector.set(one, 0);
    thing::next_in_sector.set(one, 0);
    thing::previous_in_sector.set(one, 0);
    thing::outline.set(one, 0);
    thing::skeleton.set(one, 0);
    thing::touched.set(one, 0);
}

} // namespace

// ENG 800757DC (a record, whether it is in the battle) -> the same: a thing at the middle of the map, unhurt and at rest
u32 thing_begin(CPU* c) {
    const u32 one = c->r[4];
    const bool in_battle = c->r[5] != 0;
    make_bare(one);
    thing::routines.set(one, THING_ROUTINES);
    call_game(c, ROUTINE_BODY_BEGIN, one + thing::BODY);
    if (!one) return one;

    at_rest(one);
    nothing_known_of_it(one);
    if (in_battle) {
        thing::body_flags.set(one, thing::IN_BATTLE);
        join_anew(one);
    }
    body::thing.set(one + thing::BODY, one);
    thing::burnt.set(one, 0);
    thing::warmth.set(one, (s32)(mem_read32(TEMPERATURE) * PARTS_OF_DEGREE));
    return one;
}

// ENG 800758DC (a thing, flags): it ends; with bit 0 of the flags its memory is free again
void thing_end(CPU* c) {
    const u32 one = c->r[4], flags = c->r[5];
    thing::routines.set(one, THING_ROUTINES);
    if (const u32 drawn = thing::skeleton(one)) {
        figure::model.set(drawn, 0);
        if (const u32 bones = figure::bones(drawn)) {
            call_game(c, ROUTINE_FREE_FIGURE, bones);
            figure::bones.set(drawn, 0);
        }
        call_game(c, ROUTINE_FREE_DRAWN, drawn);
        thing::skeleton.set(one, 0);
    }
    call_game(c, ROUTINE_BODY_END, one + thing::BODY, NOT_OF_LEVEL);
    end_bare(c, one, flags);
}

// ENG 80075964 (a thing): all that watch it forget it, and it is in no sector of the map
void thing_leaves(CPU* c) {
    const u32 one = c->r[4];
    leave(c, one);
    call_game(c, ROUTINE_CHANGE_SECTOR, one, OUT_OF_ALL);
}

// ENG 80075788 (a thing, another or 0): what the first bumps into, and so watches, instead of what it did before
void set_touched(CPU* c) {
    const u32 one = c->r[4], other = c->r[5];
    if (const u32 before = thing::touched(one)) watch_once_less(one, before);
    if (other) start_to_watch(one, other);
    thing::touched.set(one, other);
}

} // namespace lists
