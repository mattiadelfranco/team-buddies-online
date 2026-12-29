// lists_program.cpp - the rewrite, family OURS_LISTS: what the game's two programs of a battle do once as they come into memory,
// before anything asks for them. Their lists have no rows yet and their records belong to nothing (ENG's in the order of its
// table at 800543F4, GAME's at 800C83E8). The same for the things watched, the figures and the bones is beside what they are for
// (lists_watch.cpp, lists_figures.cpp).
#include "lists.h"
#include "game/recompiled/region.h"

namespace lists {
namespace {

// What makes a program's records is told so; with 0 in its first place it would end them
constexpr u32 MADE = 1, BY_THE_PROGRAM = 0xFFFF;
void make_records(CPU* c, u32 routine) { call_game(c, routine, MADE, BY_THE_PROGRAM); }

const u32 SECTORS_OF_GAME = ra(0x800B2A00u);       // sector
constexpr u32 SECTOR_COUNT_OF_GAME = 64;
const u32 FREE_LINKS = ra(0x800B4500u);            // list_ends of those line_link that no sector has
const u32 LINKS = ra(0x800B4508u);
constexpr u32 LINK_COUNT = 300;
const u32 ROUTINES_OF_LINK = ra(0x80053224u);

const u32 ROUNDS = ra(0x800BC130u);                // the ways that units go round, route
constexpr u32 ROUND_COUNT = 10;
const u32 ROUTINES_OF_ROUND = ra(0x800C4714u);

const u32 MAKE_TEAMS = ra(0x800A722Cu), MAKE_UNITS = ra(0x800E4230u), MAKE_CRATES = ra(0x800E52E8u), MAKE_PADS = ra(0x800E65D8u);

const u32 SPECIAL_CRATES = ra(0x80119590u), SPECIAL_CRATE_LIST = ra(0x80119574u);
constexpr u32 SPECIAL_CRATE_COUNT = 2;
const u32 MAKE_SPECIAL_CRATE = ra(0x800EA678u);    // (it)

// What a level's mission script is read into (mode_lists.cpp)
const u32 CONDITION_LIST = ra(0x80119788u), SENSOR_LIST = ra(0x801197A4u), RULE_LIST = ra(0x801197C0u), ENDING_LIST = ra(0x801197D8u);

void make_empty(u32 chain) {
    list_ends::first.set(chain, 0);
    list_ends::last.set(chain, 0);
}

} // namespace

// ENG 8006E8FC (): the blocks of the map and the edges of its high land in them
void sectors_begin_program(CPU*) {
    for (u32 i = 0; i < SECTOR_COUNT_OF_GAME; i++) make_empty(SECTORS_OF_GAME + i * sector::SIZE + sector::LINES);
    make_empty(FREE_LINKS);
    for (u32 i = 0; i < LINK_COUNT; i++) {
        const u32 link = LINKS + i * line_link::SIZE;
        line_link::next.set(link, 0);
        line_link::previous.set(link, 0);
        line_link::routines.set(link, ROUTINES_OF_LINK);
        line_link::line.set(link, 0);
    }
}

// ENG 80082180 ()
void rounds_begin_program(CPU*) {
    for (u32 i = 0; i < ROUND_COUNT; i++) route::routines.set(ROUNDS + i * route::ROUND_SIZE, ROUTINES_OF_ROUND);
}

// ENG 800A730C, GAME 800E4454, 800E53A8 and 800E6678 ()
void teams_begin_program(CPU* c) { make_records(c, MAKE_TEAMS); }
void units_begin_program(CPU* c) { make_records(c, MAKE_UNITS); }
void crates_begin_program(CPU* c) { make_records(c, MAKE_CRATES); }
void pads_begin_program(CPU* c) { make_records(c, MAKE_PADS); }

// GAME 800EB878 ()
void special_crates_begin_program(CPU* c) {
    forget_rows_of(SPECIAL_CRATE_LIST);
    for (u32 i = 0; i < SPECIAL_CRATE_COUNT; i++) call_game(c, MAKE_SPECIAL_CRATE, SPECIAL_CRATES + i * special_crate::SIZE);
}

// GAME 800EBB78, 800EC17C, 800EDC9C and 800F0650 ()
void conditions_begin_program(CPU*) { forget_rows_of(CONDITION_LIST); }
void sensors_begin_program(CPU*) { forget_rows_of(SENSOR_LIST); }
void rules_begin_program(CPU*) { forget_rows_of(RULE_LIST); }
void endings_begin_program(CPU*) { forget_rows_of(ENDING_LIST); }

} // namespace lists
