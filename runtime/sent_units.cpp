// sent_units.cpp - the units that a battle's rules send. The game gets a type of unit ready, its model and its mind, only
// when the level places one, and it places none in most types of battle: a rule that sent one found nothing there and the
// game stopped. The types the rules name are got ready too, whatever the type of battle.
#include "game_records.h"
#include "psx.h"
#include "region.h"
#include "script_file.h"
#include <set>

namespace {
const u32 SETUP = ra(0x8004B394u);
const u32 TEAMS = ra(0x800BAC58u);                   // the records of the teams, and of the groups after them (team)
const u32 UNIT_TYPES = ra(0x80119B00u), TYPE_COUNT = 62; // -> the numbers of each type (unit_type), 0 when it is not ready

// the types of unit that the rules of the battle about to start send
std::set<u32> types_sent() {
    std::set<u32> types;
    const ScriptFile script(pack_script(setup::mission(SETUP)));
    const auto add = [&](ScriptFile::List units, u32 item_bytes) {
        for (u32 i = 0; i < units.count; i++) {
            const u32 type = script.word(units.at + item_bytes * i);
            if (type < TYPE_COUNT) types.insert(type);
        }
    };
    script.each_rule([&](size_t rule) {
        add(script.units_anywhere(rule), 8);
        add(script.units_at_place(rule), 16);
    });
    return types;
}

// The level's first group of units, which every battle of up to seven teams has. All the teams are its enemies unless the script says otherwise
u32 first_group() { return g_six ? six_first_group() : 4; }

u32 units_alive(u32 group) { return team::alive(TEAMS + group * team::SIZE); }
}  // namespace

// GAME 800E2BB8, once it has listed the types to get ready: adds those that the rules send and the list lacks. Returns
// how long the list is then
u32 sent_units_list(u32 list, u32 count) {
    std::set<u32> missing = types_sent();
    for (u32 i = 0; i < count; i++) missing.erase(mem_read16(list + 2 * i));
    for (u32 type : missing) {
        if (count == UNIT_TYPES_LISTED) break;
        plog("the rules send units of type %u, which the level has none of\n", type);
        mem_write16(list + 2 * count++, (u16)type);
    }
    return count;
}

// GAME 800E3EE4, which marks the types that need their model and their mind
void sent_units_models() {
    for (u32 type : types_sent()) {
        const u32 record = mem_read32(UNIT_TYPES + 4 * type);
        if (record) unit_type::in_battle.set(record, 1);
    }
}

// GAME 800EEB08, before it makes a unit that a rule sends: must it do without? The game asked none of these
// questions. Eight teams leave no place for a group it could join
bool sent_unit_left_out(u32 type) { return !can_be_placed(type) || (g_six && six_no_group(0)) || placed_units_full(type); }

// GAME 800EEB08: the group that a unit sent by a rule joins. The game takes the first of its type's groups with fewer than
// four units alive. A type the level places none of has no groups, and it was given to the first team; and with four in each
// of its groups the game read past the last one. Now the first goes to the level's first group, and the second to the
// group with the fewest units. The story's missions are left as they are.
// type: the numbers of its type; index: which of its groups the game chose
u32 sent_unit_group(u32 type, u32 index) {
    const u32 groups = unit_type::group_count(type);
    const bool chosen_well = index < groups || setup::has(SETUP, battle_trait::IS_MISSION);
    if (chosen_well) return unit_type::groups(type, index);
    if (!groups) return first_group();
    u32 emptiest = unit_type::groups(type, 0);
    for (u32 i = 1; i < groups; i++) {
        const u32 group = unit_type::groups(type, i);
        if (units_alive(group) < units_alive(emptiest)) emptiest = group;
    }
    return emptiest;
}

// ENG 800958A4, which gives each type its moves: where it lists the types that are drawn with a model of their own. The
// game's list is on its stack, with room for nine: a longer one is kept elsewhere
u32 types_with_moves_list(u32 stack_list) {
    const u32 ROOM_ON_STACK = 9;
    u32 count = 0;
    for (u32 number = 0; number < TYPE_COUNT; number++) {
        const u32 type = mem_read32(UNIT_TYPES + 4 * number);
        if (type && unit_type::in_battle(type) && unit_type::model(type) == unit_type::NOTHING) count++;
    }
    return count <= ROOM_ON_STACK ? stack_list : TYPES_WITH_MOVES;
}
