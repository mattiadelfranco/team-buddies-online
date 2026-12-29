// battle_program.cpp - the program of the battles, from an empty memory: its lists and first values are put there
// once, then one battle follows the other.
#include "battle_program.h"
#include "battle.h"
#include "battle_options.h"
#include "game/battle/ai/ai_routines.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/effects/effect_routines.h"
#include "game/battle/items/item_routines.h"
#include "game/battle/map/ground_routines.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists_routines.h"
#include "game/battle/models/model_routines.h"
#include "game/battle/models/type_routines.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the memory
// From below: the variables that stay from one battle to the next, those of one battle, the battle's storage, the stack. They lie where
// the console's programs had theirs, and are 0 at the start but for these
struct FirstValue { u32 address, bytes, value; };
constexpr u32 NOT_YET = ~0u;
const FirstValue OF_THE_PROGRAM[] = {
    {ra(0x800B29E8u), 4, NOT_YET}, {ra(0x800B29E8u) + 4, 4, NOT_YET}, {ra(0x800B29E8u) + 8, 4, NOT_YET}, {ra(0x800B29E8u) + 12, 4, NOT_YET},
                                                     // when one of each team last cheered (unit_voice.cpp)
    {ra(0x800B5804u), 4, NOT_YET}, {ra(0x800B5804u) + 4, 4, NOT_YET},
                                                     // which four of its places a level has chosen (level_layout.cpp), one without any none
    {ra(0x800BC8C8u), 4, 9421},                      // where the numbers by chance of what is only seen begin (effects_kinds.cpp)
};
const FirstValue OF_A_BATTLE[] = {
    {ra(0x8011989Cu), 4, 1},                         // which leg a walker kicks with (vehicles_walker.cpp)
    {ra(0x801198CCu), 2, 4},                         // how much of the scenery round the boss is still there (vehicles_boss.cpp)
};

const u32 BATTLE_BEGINS = ra(0x800C4240u);
const u32 LAST_VARIABLE = ra(0x8011A7B8u), STORAGE_BEGINS = (LAST_VARIABLE + 0x1000) & ~0xFFFu;   // of a battle, and well behind it
constexpr u32 MEMORY_ENDS = PORT_RAM & RAM_MASK, STACK_BEGINS = MEMORY_ENDS - 64, STORAGE_ENDS = MEMORY_ENDS - 0x1008;

template <size_t COUNT> void write_first_values(const FirstValue (&values)[COUNT]) {
    for (const FirstValue& its : values) its.bytes == 4 ? mem_write32(its.address, its.value) : mem_write16(its.address, (u16)its.value);
}

void begin_stack(CPU* c) {
    constexpr u32 STACK_REGISTER = 29;
    c->r[STACK_REGISTER] = STACK_BEGINS;
}

// ---------------------------------------------------------------- the lists
// Nothing is in them yet: in those that stay, and in those of one battle
using Opener = void (*)(CPU*);
constexpr Opener LISTS_OF_THE_PROGRAM[] = {
    lists::sectors_begin_program, items::prepare, lists::watch_begin_program, lists::rounds_begin_program, effects::prepare,
    models::forget_lists, terrain::forget_animations, view_ours::write_button_layouts, view_ours::clear_views, lists::teams_begin_program,
    lists::figures_begin_program, lists::bones_begin_program};
constexpr Opener LISTS_OF_A_BATTLE[] = {
    ai_goals_clear_list, lists::units_begin_program, lists::crates_begin_program, lists::pads_begin_program,
    lists::special_crates_begin_program, lists::conditions_begin_program, lists::sensors_begin_program,
    lists::rules_begin_program, lists::endings_begin_program, types::begin_vehicle_list, types::begin_weapon_list,
    types::begin_shot_list};

// ---------------------------------------------------------------- what every battle finds there
const u32 LANGUAGE = ra(0x8004CEF8u);                // of the texts and the pictures with words

void write_options() {
    put_usual_options_in_memory();
    put_options_in_memory(g_settings.battle);
    mem_write32(LANGUAGE, (u32)rt_language());
}

void begin_program(CPU* c) {
    begin_stack(c);
    write_first_values(OF_THE_PROGRAM);
    battle_storage::lay_out(STORAGE_BEGINS, STORAGE_ENDS);
    battle_storage::begin();
    write_options();
    for (const Opener open : LISTS_OF_THE_PROGRAM) open(c);
}

bool s_battle_is_loaded = false;

// Its variables are as at the start, each time
void begin_battle(CPU* c) {
    battle_storage::begin();
    write_first_values(OF_A_BATTLE);
    for (const Opener open : LISTS_OF_A_BATTLE) open(c);
    s_battle_is_loaded = true;
}

void clear_battle() {
    s_battle_is_loaded = false;
    std::fill(g_ram + (BATTLE_BEGINS & RAM_MASK), g_ram + (STORAGE_BEGINS & RAM_MASK), (u8)0);
}

}  // namespace

bool battle_is_loaded() { return s_battle_is_loaded; }

void battle_program(CPU* c) {
    s_battle_is_loaded = false;
    begin_program(c);
    for (;;) {
        battle::wait_for_next();
        begin_battle(c);
        battle::play(c);
        clear_battle();
    }
}
