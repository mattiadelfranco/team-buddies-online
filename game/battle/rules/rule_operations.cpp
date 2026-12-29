// rule_operations.cpp - what the rules of a level can ask and do beyond the game's own 21 operations.
//
// A condition's record names an operation by its number (game_records.h, condition). The game knows 0 to 20, each a case of
// two of its routines (ENG 80072528 and 80072788). From FIRST_NEW_OPERATION up they are entries of the list below, and those
// two routines come here (recomp/mode_rules.inc). A new operation is a new entry at the end: a level holds the number, so
// no entry ever moves, and OPERATIONS_END in rule_routines.h says how many there are, as the checks of a level need it.
//
// Points before were given only by the rules of a battle for the team that held a zone. GIVE_POINTS gives them to any team,
// and the comparisons let a rule or an ending wait for a team's points.
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"
#include "game/recompiled/region.h"
#include "shared/tbmap.h"
#include "game/battle/memory/team_table.h"

namespace {
const u32 SCORE_TEAM_COUNT = ra(0x800BE814u);      // the teams that have points

// These operations' value: a team in the high half, points in the low one, below 0 too.
s32 points_asked(u32 some_condition) { return (s16)condition::value(some_condition); }

// -> the team, 0: there is none (nobody owns the zone, or the battle has fewer teams)
u32 team_asked(u32 some_condition) {
    const u32 zone = condition::sensor_a(some_condition);
    u32 number = (u32)condition::value(some_condition) >> 16;
    if (number == OWNER_OF_THE_ZONE) number = zone ? (u32)(s32)sensor::owner(zone) : OWNER_OF_THE_ZONE;
    return number < mem_read32(SCORE_TEAM_COUNT) ? team_at(number) : 0;
}

// an action's answer as a condition: it never holds a rule back
bool always(u32) { return true; }
void nothing(u32) {}

void give_points(u32 some_condition) {
    const u32 to = team_asked(some_condition);
    if (to) team::points.set(to, team::points(to) + points_asked(some_condition));
}
bool points_equal(u32 some_condition) {
    const u32 whose = team_asked(some_condition);
    return whose && team::points(whose) == points_asked(some_condition);
}
bool points_below(u32 some_condition) {
    const u32 whose = team_asked(some_condition);
    return whose && team::points(whose) < points_asked(some_condition);
}
bool points_above(u32 some_condition) {
    const u32 whose = team_asked(some_condition);
    return whose && team::points(whose) > points_asked(some_condition);
}

struct Operation {
    bool (*holds)(u32 some_condition);             // as a condition of a rule or an ending
    void (*act)(u32 some_condition);               // once the rule is done, or at the start of the match
};
const Operation k_operations[] = {
    {always, give_points},                         // 32 GIVE_POINTS
    {points_equal, nothing},                       // 33 POINTS_EQUAL
    {points_below, nothing},                       // 34 POINTS_BELOW
    {points_above, nothing},                       // 35 POINTS_ABOVE
};
static_assert(sizeof k_operations / sizeof *k_operations == OPERATIONS_END - FIRST_NEW_OPERATION, "one entry per operation");
static_assert(tbmap::NEW_OPERATION == FIRST_NEW_OPERATION && tbmap::NEW_OPERATIONS == OPERATIONS_END - FIRST_NEW_OPERATION &&
                  tbmap::ZONE_OWNER == OWNER_OF_THE_ZONE, "a level's checks (tbmap_level.cpp) know the same operations");

// 0: the number is no operation, or its sensor is off, which stops it as it stops the game's own
const Operation* operation_of(u32 some_condition) {
    const u32 number = condition::operation(some_condition);
    const u32 some_sensor = condition::sensor_a(some_condition);
    if (number >= OPERATIONS_END) return nullptr;
    if (some_sensor && !sensor::on(some_sensor)) return nullptr;
    return &k_operations[number - FIRST_NEW_OPERATION];
}
}

bool new_operation_holds(u32 some_condition) {
    if (condition::always_true(some_condition)) return true;
    const Operation* operation = operation_of(some_condition);
    return operation && operation->holds(some_condition);
}

void new_operation_act(u32 some_condition) {
    const Operation* operation = operation_of(some_condition);
    if (operation) operation->act(some_condition);
}
