// ai_tables_test.cpp - test harness: the cases on which the routines of ai_tables.cpp, ai_nearest.cpp and ai_pad.cpp are
// compared with the game's own (routine_test.h). The disc's files are gone when a battle runs, so a small one is made up.
#include "ai_test.h"

namespace {
using namespace ai_test;

constexpr u32 SENSES = ra(0x8010E65Cu), SENSES_OF_TIME = ra(0x8010E664u), SENSES_OF_TIME_COUNT = 4;
constexpr u32 MATCH_SETUP = ra(0x8004B394u);
constexpr u32 GROUP_COUNT = ra(0x800C04B8u);          // of the teams and the level's groups together

// ------------------------------------------------------------------ files
// Writes a file number by number, in the last places of the memory for goals, which no battle comes to
class FileInMemory {
public:
    explicit FileInMemory(RoutineCase& test) : test_(test) {
        const u32 PLACES = ra(0x80119AECu), PLACES_FOR_FILE = 60;
        start_ = next_ = mem_read32(PLACES) + (mind_places() - PLACES_FOR_FILE) * goal::SIZE;
    }
    u32 start() const { return start_; }
    void write(u32 number) {
        test_.set32(next_, number);
        next_ += 4;
    }
    void write_any(u32 how_many) {
        const u32 MOST = 70000;                 // more than 16 bits hold: the game cuts some of them
        for (u32 i = 0; i < how_many; i++) write(test_.random(MOST));
    }

private:
    RoutineCase& test_;
    u32 start_, next_;
};

std::vector<u32> any_counts(RoutineCase& test, u32 how_many) {
    const u32 MOST = 4;
    std::vector<u32> counts;
    for (u32 i = 0; i < how_many; i++) counts.push_back(test.random(MOST));
    return counts;
}

u32 sum(const std::vector<u32>& numbers) {
    u32 all = 0;
    for (const u32 one : numbers) all += one;
    return all;
}

void file_of_states(RoutineCase& test) {
    const u32 MOST_STATES = 6, TYPES_OF_MIND = 60;
    const std::vector<u32> ways = any_counts(test, test.random(MOST_STATES));
    FileInMemory file(test);
    file.write((u32)ways.size());
    file.write(sum(ways));
    file.write_any(3 * sum(ways));
    for (const u32 count : ways) {
        file.write_any(1);
        file.write(count);
    }
    test.argument(0, file.start());
    test.argument(1, test.random(TYPES_OF_MIND));
}

u32 any_question(RoutineCase& test) {
    const u32 PAST_THE_LAST = 110, A_FEW = 7;   // the numbers are in three runs
    if (test.chance(70)) return test.random(PAST_THE_LAST);
    return test.pick({1000u, 2000u}) + test.random(A_FEW);
}

// So many senses, each a line or a sum of others
u32 any_file_of_senses(RoutineCase& test, u32 how_many) {
    const std::vector<u32> counts = any_counts(test, how_many);
    std::vector<u32> questions;
    u32 points = 0, parts = 0;
    for (const u32 count : counts) {
        questions.push_back(any_question(test));
        const bool has_parts = questions.back() >= percept_file::row::FIRST_OF_PARTS;
        (has_parts ? parts : points) += count;
    }
    FileInMemory file(test);
    file.write(how_many);
    file.write(points);
    file.write(parts);
    file.write_any(2 * points + parts);
    for (u32 i = 0; i < how_many; i++) {
        file.write_any(1);
        file.write(questions[i]);
        file.write(counts[i]);
    }
    return file.start();
}

void file_of_senses(RoutineCase& test) {
    const u32 MOST_SENSES = 8;
    test.argument(0, any_file_of_senses(test, test.random(MOST_SENSES)));
}

void file_of_senses_of_time(RoutineCase& test) {
    const u32 SETS = 3, LONGEST = 32000, FEW_SENSES = 6;
    const u32 file = any_file_of_senses(test, SETS * SENSES_OF_TIME_COUNT);
    for (u32 i = 0; i < SENSES_OF_TIME_COUNT; i++) {
        // now and then one of the first senses, whose counts the game takes for those of the others
        const u32 number = test.chance(20) ? test.random(FEW_SENSES) : mem_read16(SENSES_OF_TIME + 2 * i);
        test.set16(SENSES_OF_TIME + 2 * i, number);
        if (test.chance(40)) set(test, sense::answers, mem_read32(SENSES) + sense::SIZE * number, 0);
    }
    set(test, setup::steps_left, MATCH_SETUP, test.chance(30) ? ~0u : test.random(LONGEST));
    const u32 DEBU = 0x55424544, G = 0x47;      // how a file of the developers' begins
    if (test.chance(5)) {
        test.set32(file, DEBU);
        test.set32(file + 4, G);
    }
    test.argument(0, file);
    test.argument(1, test.random(SETS));
}

void sense_and_question(RoutineCase& test) {
    const u32 SOME_SENSES = 800;
    test.argument(0, mem_read32(SENSES) + sense::SIZE * test.random(SOME_SENSES));
    test.argument(1, any_question(test));
}

void file_of_orders(RoutineCase& test) {
    const u32 MOST_ORDERS = 8;
    const std::vector<u32> parts = any_counts(test, test.random(MOST_ORDERS));
    FileInMemory file(test);
    file.write((u32)parts.size());
    file.write(sum(parts));
    file.write_any(sum(parts));
    for (const u32 count : parts) {
        file.write_any(2);
        file.write(count);
        file.write_any(3);
    }
    test.argument(0, file.start());
}

// ------------------------------------------------------------------ units
// Some of them hidden, pumped up, dying, or in another place
void any_units_about(RoutineCase& test, u32 buddy) {
    const s32 NEAR = 1500;
    const u32 SWOLLEN = 4096;
    for (const u32 other : units_in_battle()) {
        if (test.chance(60)) put_near(test, other + unit::POSITION, buddy + unit::POSITION, NEAR);
        if (test.chance(20)) set(test, unit::swollen, other, test.random(SWOLLEN));
        now_and_then_flip(test, unit::state_flags, other, {unit::DYING});
        if (test.chance(15)) make_ghost(test, other);
        if (test.chance(15)) hide(test, other);
    }
}

u32 any_buddy(RoutineCase& test) {
    const std::vector<u32> units = units_in_battle();
    if (units.empty()) return test.skip(), 0;
    const u32 buddy = test.pick(units);
    any_units_about(test, buddy);
    if (test.chance(20)) at_the_two_ends(test, buddy + unit::POSITION, test.pick(units) + unit::POSITION);
    test.argument(0, buddy);
    return buddy;
}

u32 sort_of_some_unit(RoutineCase& test) {
    return test.chance(70) ? (u32)thing::UNIT : test.random(12);
}

void unit_sort_and_type(RoutineCase& test) {
    const u32 ANY_TYPE = ~0u;
    any_buddy(test);
    if (test.skipped()) return;
    test.argument(1, sort_of_some_unit(test));
    test.argument(2, test.chance(50) ? ANY_TYPE : unit_type::number(unit::type(test.pick(units_in_battle()))));
}

void unit_teams_and_sort(RoutineCase& test) {
    const u32 buddy = any_buddy(test);
    if (test.skipped()) return;
    const u32 its_team = unit::team(buddy);
    const bool enemies = test.chance(70);
    test.argument(1, its_team + (enemies ? team::ENEMIES : team::allies.offset));
    test.argument(2, its_team + (enemies ? team::ENEMY_LIST : team::ALLY_LIST));
    test.argument(3, test.chance(50) ? ai::ANY_SORT : sort_of_some_unit(test));
}

void unit_row_and_distance(RoutineCase& test) {
    const u32 FARTHEST = 40000000;
    const u32 buddy = any_buddy(test);
    if (test.skipped()) return;
    const u32 of_team = test.chance(30) ? unit::team(buddy) : unit::team(test.pick(units_in_battle()));
    const u32 distance_at = buddy + unit::LAST_PLACE;       // any word will do
    test.set32(distance_at, test.chance(50) ? ~0u : test.random(FARTHEST));
    test.argument(1, team::units.at(of_team, 0));
    test.argument(2, team::members.at(of_team));
    test.argument(3, distance_at);
}

// Few levels have groups that go with the teams: here each is a copy of one of the teams, now and then without members
void team_and_place(RoutineCase& test) {
    const u32 buddy = any_buddy(test);
    if (test.skipped()) return;
    test.set32(GROUP_COUNT, TEAMS_BY_GAME + test.random(TEAMS_BY_GAME + 1));
    for (u32 i = 0; i < TEAMS_BY_GAME; i++) {
        const u32 copied = TEAMS + team::SIZE * test.random(TEAMS_BY_GAME), group = TEAMS + team::SIZE * (TEAMS_BY_GAME + i);
        for (u32 word = 0; word < team::SIZE; word += 4) test.set32(group + word, mem_read32(copied + word));
        if (test.chance(20)) set(test, game_list::first, team::members.at(group), game_list::END);
    }
    test.argument(0, TEAMS + team::SIZE * test.random(TEAMS_BY_GAME));
    test.argument(1, buddy + unit::POSITION);
}

// ------------------------------------------------------------------ the pad
// Now and then a pile of a shape that no item of the game has: two high and one wide, but deeper
void any_shape(RoutineCase& test, u32 item) {
    const u32 PILE_OF_ITEM = ra(0x80118ADCu), HEIGHT_SHIFT = 2, DEPTH_SHIFT = 4, LONGEST = 2;
    const auto side = [&] { return 1 + test.random(LONGEST); };
    const u32 width = side(), height = side(), depth = side();
    test.set32(PILE_OF_ITEM + 4 * item, width | height << HEIGHT_SHIFT | depth << DEPTH_SHIFT);
}

// The pile's item, and crates on some of the squares: what lies there is never looked at
u32 team_with_pad(RoutineCase& test) {
    const u32 ITEMS = 19, NO_SQUARE = ~0u;
    std::vector<u32> teams;
    for (const u32 buddy : units_in_battle())
        if (team::pad(unit::team(buddy))) teams.push_back(unit::team(buddy));
    const std::vector<u32> crates = crates_in_battle();
    if (teams.empty() || crates.empty()) return test.skip(), 0;
    const u32 of_team = test.pick(teams), its_pad = team::pad(of_team);
    const u32 item = test.random(ITEMS);
    set(test, team::build_item, of_team, item);
    if (test.chance(30)) any_shape(test, item);
    set(test, team::empty_square, of_team, test.chance(10) ? NO_SQUARE : test.random(2 * pad::LAYER));
    const u32 filled_percent = test.pick({15, 50, 85});
    for (u32 square = 0; square < pad::SQUARES; square++)
        test.set32(pad::places.at(its_pad, square), test.chance(filled_percent) ? test.pick(crates) : 0);
    if (test.chance(3)) set(test, team::pad, of_team, 0);
    test.argument(0, of_team);
    return of_team;
}

void team_that_builds(RoutineCase& test) { team_with_pad(test); }

void team_unit_and_mind(RoutineCase& test) {
    const s32 NEAR = 900;
    const u32 of_team = team_with_pad(test);
    if (test.skipped()) return;
    const u32 buddy = test.pick(units_in_battle()), its_pad = team::pad(of_team);
    set(test, position::x, buddy + unit::POSITION, (u32)(pad::x(its_pad) + test.random_between(-NEAR, NEAR)));
    set(test, position::z, buddy + unit::POSITION, (u32)(pad::z(its_pad) + test.random_between(-NEAR, NEAR)));
    test.argument(1, buddy);
    test.argument(2, buddy + unit::MIND);
}

void team_and_unit(RoutineCase& test) {
    const u32 PILES = 14;
    const u32 of_team = team_with_pad(test);
    if (test.skipped()) return;
    set(test, team::pad, of_team, team::pad(of_team));      // it always has one here
    set(test, team::build_item, of_team, test.random(PILES));
    set(test, pad::off, team::pad(of_team), test.chance(20));
    test.argument(1, test.pick(units_in_battle()));
}

const RoutineTests tests(OURS_AI, {
    {"load_states", ra(0x800C84D8u), NO_ANSWER, file_of_states},
    {"load_senses", ra(0x800C868Cu), NO_ANSWER, file_of_senses},
    {"load_senses_of_time", ra(0x800C88FCu), ANSWERS, file_of_senses_of_time},
    {"set_question", ra(0x800C8CC8u), NO_ANSWER, sense_and_question},
    {"load_orders", ra(0x800CEB14u), NO_ANSWER, file_of_orders},
    {"nearest_of_all", ra(0x8007A280u), ANSWERS, unit_sort_and_type},
    {"nearest_of_teams", ra(0x8007A490u), ANSWERS, unit_teams_and_sort},
    {"nearest_of_row", ra(0x8007A5C0u), ANSWERS, unit_row_and_distance},
    {"nearest_treasured", ra(0x8007A7B8u), ANSWERS, team_and_place},
    {"empty_square", ra(0x80079260u), ANSWERS, team_that_builds},
    {"choose_square", ra(0x80079370u), NO_ANSWER, team_unit_and_mind},
    {"build_next_item", ra(0x80079BB8u), NO_ANSWER, team_and_unit},
});

}  // namespace
