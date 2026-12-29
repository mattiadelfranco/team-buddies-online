// timed_powerups.cpp - the rewrite's rules family: the power-ups that come by themselves. A level lists places on its map;
// the settings of the battle say how many timers there are, what each may bring and in which of the places, and how often.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/map/ground.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/teams/teams.h"
#include "game/battle/effects/effects.h"
#include "items.h"
#include "timed_powerups.h"
#include "toys.h"
#include <algorithm>

namespace timed_powerups {
namespace {

const u32 PLACE_COUNT = ra(0x800BC218u), PLACES = ra(0x800BC21Cu);       // -> powerup_place
const u32 TIMER_COUNT = ra(0x800BC220u), TIMERS = ra(0x800BC224u);       // -> powerup_timer
const u32 STOPPED = ra(0x800BC23Cu);                 // not 0: no power-up comes
const u32 CLOCK = ra(0x800BFEF8u);                   // in steps, since the level was read
constexpr u32 STEPS_IN_A_SECOND = 25;

u32 timer_at(u32 number) { return mem_read32(TIMERS) + number * powerup_timer::SIZE; }

// ENG 80083798: it appears in a puff of smoke. One that comes only once stays until it is taken
void bring(CPU* c, u32 toy, u32 at, bool once) {
    constexpr u16 STAYS = 0xFFFF;
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    clear_vector(place);
    position::x.set(place, powerup_place::x(at));
    position::z.set(place, powerup_place::z(at));
    position::y.set(place, (s16)terrain::height_at(position::x(place), position::z(place)));
    position::half_6.set(place, 0);                  // no one reads it; the game copied along what lay there
    effects::show_at(c, effects::COLOURS, place, 0);
    const u32 an_item = items::put(c, toy, 0, place);
    if (an_item && once) item::steps_left.set(an_item, STAYS);
}

// ENG 800838BC: one of its power-ups in one of its places
void time_is_up(CPU* c, u32 timer) {
    const u32 toys = powerup_timer::toy_count(timer), places = powerup_timer::place_count(timer);
    if (!toys || !places) return;
    const u32 toy = powerup_timer::toys(timer, maths::random_number() % toys);
    const u32 at = powerup_timer::places(timer, maths::random_number() % places);
    bring(c, toy, at, powerup_timer::starts(timer) == powerup_timer::ends(timer));
}

bool is_running(u32 timer, u32 now) {
    const u32 ends = powerup_timer::ends(timer);
    return now >= powerup_timer::starts(timer) && (!ends || now <= ends);
}

// ENG 80083818 (): the places the level has for them
void read_places(CPU* c) {
    const u32 part = part_of_level(c, level_part::TIMED_POWERUPS);
    const u32 count = level_part::count(part);
    mem_write32(PLACE_COUNT, count);
    const u32 places = count ? battle_storage::take(count * powerup_place::SIZE) : 0;
    mem_write32(PLACES, places);
    for (u32 i = 0; i < count; i++) {
        const u32 place = places + i * powerup_place::SIZE;
        const u32 in_file = part + level_part::RECORDS + i * powerup_place::SIZE;
        powerup_place::x.set(place, powerup_place::x(in_file));
        powerup_place::z.set(place, powerup_place::z(in_file));
    }
}

void set_times(u32 timer, u32 row) {
    constexpr u32 SHORTEST = 16 * STEPS_IN_A_SECOND, WHEN_ONCE = 4 * STEPS_IN_A_SECOND;
    powerup_timer::every.set(timer, timer_row::every(row) * STEPS_IN_A_SECOND + SHORTEST);
    powerup_timer::starts.set(timer, timer_row::starts(row) * STEPS_IN_A_SECOND);
    powerup_timer::ends.set(timer, timer_row::ends(row) * STEPS_IN_A_SECOND);
    if (timer_row::once(row)) {
        powerup_timer::every.set(timer, WHEN_ONCE);
        powerup_timer::ends.set(timer, powerup_timer::starts(timer));
    }
    powerup_timer::steps_since.set(timer, powerup_timer::every(timer));
}

void add_toy(u32 timer, u32 toy) {
    const u32 count = powerup_timer::toy_count(timer);
    powerup_timer::toys.set(timer, count, toy);
    powerup_timer::toy_count.set(timer, count + 1);
}

void add_place(u32 timer, u32 place) {
    const u32 count = powerup_timer::place_count(timer);
    powerup_timer::places.set(timer, count, place);
    powerup_timer::place_count.set(timer, count + 1);
}

}  // namespace

void begin(CPU* c) {
    read_places(c);
    mem_write32(CLOCK, 0);
    mem_write32(STOPPED, 0);
}

// The places are shared out in their order, and there are never more timers than places.
void read_timers(u32 asked, u32 rows, u32 toys_of_all) {
    constexpr u32 TOY_BYTES = 4;
    u32 next_toy = toys_of_all;
    const u32 count = std::min(asked, mem_read32(PLACE_COUNT));
    mem_write32(TIMER_COUNT, count);
    mem_write32(TIMERS, count ? battle_storage::take(count * powerup_timer::SIZE) : 0);
    for (u32 i = 0; i < count; i++) {
        powerup_timer::toy_count.set(timer_at(i), 0);
        powerup_timer::place_count.set(timer_at(i), 0);
    }
    u32 next_place = 0;
    for (u32 i = 0; i < count; i++) {
        const u32 timer = timer_at(i), row = rows + i * timer_row::SIZE;
        set_times(timer, row);
        for (u32 toy = 0; toy < timer_row::toy_count(row); toy++) {
            add_toy(timer, toys::numbered(mem_read16(next_toy)));
            next_toy += TOY_BYTES;
        }
        for (u32 place = 0; place < timer_row::place_count(row); place++) {
            add_place(timer, mem_read32(PLACES) + next_place * powerup_place::SIZE);
            next_place++;
        }
    }
}

void step(CPU* c) {
    if (mem_read32(STOPPED)) return;
    const u32 now = mem_read32(CLOCK) + 1;
    mem_write32(CLOCK, now);
    for (u32 i = 0; i < mem_read32(TIMER_COUNT); i++) {
        const u32 timer = timer_at(i);
        if (!is_running(timer, now)) continue;
        const u32 steps = powerup_timer::steps_since(timer) + 1;
        const bool is_time = steps >= powerup_timer::every(timer);
        powerup_timer::steps_since.set(timer, is_time ? 0 : steps);
        if (is_time) time_is_up(c, timer);
    }
}

}  // namespace timed_powerups

// ---------------------------------------------------------------- still called by their addresses (recomp/mode_rules.inc)
void timed_powerups_begin(CPU* c) { timed_powerups::begin(c); }                              // ENG 80083C14
void timed_powerups_read(CPU* c) { timed_powerups::read_timers(c->r[4], c->r[5], c->r[6]); } // ENG 8008397C
void timed_powerups_step(CPU* c) { timed_powerups::step(c); }                                // ENG 80083C40
