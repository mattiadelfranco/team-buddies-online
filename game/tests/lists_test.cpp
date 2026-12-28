// lists_test.cpp - test harness: the cases on which the routines of lists_*.cpp are compared with the game's own (routine_test.h).
// The lists and the chains are those of the battle, so that they hold together; a case picks who and what, and how often one
// already watches the other.
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "routine_test.h"

namespace {

const u32 NUMBERS = ra(0x800B7C8Cu), LINKS = ra(0x800B7CA4u), ENDS = ra(0x800B7CBCu);
const u32 WHAT_IT_WATCHES = ra(0x800BEFB4u), WHO_WATCHES_IT = ra(0x800BF734u), WATCHERS = ra(0x800BE834u);
const u32 TOY_COUNT = ra(0x800BC328u), TOYS = ra(0x800BC32Cu), MATCH_SETUP = ra(0x8004B394u);
const u32 UNIT_TYPES = ra(0x80119B00u), TOYS_OF_BATTLE = ra(0x8011A328u);

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

u32 any_list(RoutineCase& test) { return test.pick({NUMBERS, LINKS, ENDS, ra(0x8011603Cu), ra(0x801198F8u), ra(0x800BC240u)}); }
u32 word_of(u32 table, u32 number) { return mem_read32(watched_table(table) + number * 4); }

// ---------------------------------------------------------------- lists of places
void list_alone(RoutineCase& test) { test.argument(0, any_list(test)); }

void list_to_lay_out(RoutineCase& test) {
    test.argument(0, any_list(test));
    test.argument(1, test.chance(10) ? 0 : 1 + test.random(500));
}

void list_to_take_from(RoutineCase& test) {
    const u32 list = any_list(test);
    test.argument(0, list);
    if (test.chance(20)) set(test, game_list::first, list, game_list::END);
}

void place_in_use(RoutineCase& test) {
    const u32 list = any_list(test);
    std::vector<u32> places;
    for (u32 place = game_list::first(list); place != game_list::END; place = game_list::next(list, place)) places.push_back(place);
    if (places.empty()) return test.skip();
    test.argument(0, list);
    test.argument(1, test.chance(20) ? places.front() : test.chance(20) ? places.back() : test.pick(places));
}

void places_of_store(RoutineCase& test) { test.argument(0, test.random(3000)); }
void no_argument(RoutineCase&) {}

// ---------------------------------------------------------------- who watches whom
u32 someone(RoutineCase& test) {
    std::vector<u32> all;
    for (u32 number = game_list::first(NUMBERS); number != game_list::END; number = game_list::next(NUMBERS, number))
        all.push_back(word_of(WATCHERS, number));
    if (all.empty()) test.skip();
    return all.empty() ? 0 : test.pick(all);
}

// One that has a chain in this table, and one of those in it; 0 when the battle has none
struct Pair { u32 one, other, ends, link; };
Pair linked_pair(RoutineCase& test, u32 table) {
    std::vector<Pair> all;
    for (u32 number = game_list::first(NUMBERS); number != game_list::END; number = game_list::next(NUMBERS, number)) {
        const u32 ends = word_of(table, number);
        if (!ends) continue;
        for (u32 link = list_ends::first(ends); link; link = watch_link::next(link))
            all.push_back({word_of(WATCHERS, number), watch_link::other(link), ends, link});
    }
    if (all.empty()) test.skip();
    const Pair pair = all.empty() ? Pair{} : test.pick(all);
    if (pair.link) set(test, watch_link::times, pair.link, 1 + test.random(3));
    return pair;
}

void one_alone(RoutineCase& test) {
    const u32 one = someone(test);
    test.argument(0, one);
    if (!test.skipped() && test.chance(20)) set(test, watcher::number, one, watcher::NO_NUMBER);
}

void one_watched_or_not(RoutineCase& test) {
    test.argument(0, test.chance(20) ? someone(test) : linked_pair(test, test.pick({WHAT_IT_WATCHES, WHO_WATCHES_IT})).one);
}

void one_that_leaves(RoutineCase& test) {
    one_watched_or_not(test);
    if (test.chance(5)) one_alone(test);
}

void one_and_flags(RoutineCase& test) {
    test.argument(0, someone(test));
    test.argument(1, test.pick({0u, 2u}));         // to free memory it did not take would break the battle for both
}

void one_or_none(RoutineCase& test) { test.argument(0, test.chance(10) ? 0 : someone(test)); }

void number_or_none(RoutineCase& test) {
    const u32 one = someone(test);
    if (!test.skipped()) test.argument(0, test.chance(20) ? watcher::NO_NUMBER : watcher::number(one));
}

void who_and_what(RoutineCase& test) {
    if (test.chance(50)) {
        const Pair pair = linked_pair(test, WHAT_IT_WATCHES);
        test.argument(0, pair.one);
        test.argument(1, pair.other);
        if (pair.link && test.chance(10)) set(test, watch_link::other, pair.link, pair.one);   // a chain that lost one of its two links
        return;
    }
    test.argument(0, someone(test));
    test.argument(1, someone(test));
}

// A link that was given back and still says whose it was: the game looks for one
void who_and_what_to_watch(RoutineCase& test) {
    who_and_what(test);
    if (test.skipped() || test.chance(70)) return;
    const u32 next_link = mem_read16(game_list::free_row(LINKS) + game_list::used(LINKS) * 2);
    const u32 next_but_one = mem_read16(game_list::free_row(LINKS) + game_list::used(LINKS) * 2 + 2);
    const u32 left_in_it = someone(test);
    for (const u32 link : {next_link, next_but_one}) {
        set(test, watch_link::other, links_at() + link * watch_link::SIZE, left_in_it);
        set(test, watch_link::times, links_at() + link * watch_link::SIZE, test.random(4));
    }
    if (test.chance(70)) test.argument(test.random(2), left_in_it);
}

void who_and_what_or_none(RoutineCase& test) {
    who_and_what(test);
    if (test.chance(10)) test.argument(1, 0);
    else if (test.chance(10)) {
        const u32 unknown = someone(test);
        if (test.skipped()) return;
        set(test, watcher::number, unknown, watcher::NO_NUMBER);
        test.argument(1, unknown);
    }
}

void two_chains(RoutineCase& test) {
    const Pair one = linked_pair(test, WHO_WATCHES_IT), other = linked_pair(test, WHAT_IT_WATCHES);
    test.argument(0, test.chance(50) ? one.other : someone(test));
    test.argument(1, test.chance(50) ? other.other : someone(test));
    test.argument(2, one.ends);
    test.argument(3, other.ends);
}

void chain_and_one(RoutineCase& test) {
    const Pair pair = linked_pair(test, test.pick({WHAT_IT_WATCHES, WHO_WATCHES_IT}));
    test.argument(0, pair.ends);
    test.argument(1, test.chance(80) ? pair.other : someone(test));
}

void chain_and_its_link(RoutineCase& test) {
    const Pair pair = linked_pair(test, test.pick({WHAT_IT_WATCHES, WHO_WATCHES_IT}));
    test.argument(0, pair.ends);
    test.argument(1, pair.link);
}

void chain_and_new_link(RoutineCase& test) {
    const Pair pair = linked_pair(test, test.pick({WHAT_IT_WATCHES, WHO_WATCHES_IT}));
    if (test.skipped()) return;
    if (test.chance(30)) {
        set(test, list_ends::first, pair.ends, 0);
        set(test, list_ends::last, pair.ends, 0);
    }
    const u32 next_link = mem_read16(game_list::free_row(LINKS) + game_list::used(LINKS) * 2);
    test.argument(0, pair.ends);
    test.argument(1, links_at() + next_link * watch_link::SIZE);
}

// ---------------------------------------------------------------- things
void thing_and_touched(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 3);
    if (test.skipped()) return;
    const u32 before = things[1];
    test.argument(0, things[0]);
    test.argument(1, test.chance(30) ? 0 : test.chance(30) ? before : things[2]);
    set(test, thing::touched, things[0], test.chance(30) ? 0 : before);
}

void thing_to_begin(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(0, test.chance(5) ? 0 : things[0]);
    test.argument(1, test.random(2));
}

void thing_to_end(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (test.skipped()) return;
    test.argument(0, things[0]);
    test.argument(1, test.pick({0u, 2u}));
    const u32 drawn = thing::skeleton(things[0]);
    if (test.chance(10)) set(test, thing::skeleton, things[0], 0);
    else if (drawn && test.chance(20)) set(test, figure::bones, drawn, 0);
}

void any_thing(RoutineCase& test) {
    const std::vector<u32> things = different_things(test, 1);
    if (!test.skipped()) test.argument(0, things[0]);
}

// ---------------------------------------------------------------- toys
u32 any_toy(RoutineCase& test) { return mem_read32(TOYS) + test.random(mem_read32(TOY_COUNT)) * toy::SIZE; }

void file_of_toys(RoutineCase& test) {
    constexpr u32 ROW_WORDS = 3, MOST_TOYS = 60, KINDS = 4, FEW_NUMBERS = 6, PLACES = 60;
    const u32 GOALS = ra(0x80119AECu);               // -> the memory for goals, whose last places no battle comes to
    const u32 file = mem_read32(GOALS) + (mind_places() - PLACES) * goal::SIZE, count = test.random(MOST_TOYS);
    test.set32(file, count);
    for (u32 i = 0; i < count; i++) {
        const u32 row = file + 4 + i * ROW_WORDS * 4;
        test.set32(row, test.random(KINDS));
        test.set32(row + 4, test.random(FEW_NUMBERS));
        test.set32(row + 8, test.random(1000));
    }
    test.argument(0, file);
}

void toy_number(RoutineCase& test) { test.argument(0, test.random(100) | test.random(2) << 16); }

void toys_as_read(RoutineCase& test) {
    for (u32 i = 0; i < 20; i++) set(test, toy::picture, any_toy(test), test.chance(30) ? toy::NO_PICTURE : test.random(65536));
}

void units_of_piles(RoutineCase& test) {
    std::vector<u32> buddies;
    for (u32 i = 0; i < mem_read32(TOY_COUNT); i++) {
        const u32 one = mem_read32(TOYS) + i * toy::SIZE;
        if (toy::kind(one) == toy::BUDDY && mem_read32(UNIT_TYPES + toy::number(one) * 4)) buddies.push_back(one);
    }
    if (buddies.empty()) return test.skip();
    for (u32 pile = 0; pile < 18; pile++) {
        if (!test.chance(40)) continue;
        const u32 given = test.pick(buddies);
        set(test, toy::icon, given, test.random(200));
        test.set32(TOYS_OF_BATTLE + pile * 4, test.chance(10) ? 0 : given);
        set(test, unit_type::alike, mem_read32(UNIT_TYPES + toy::number(given) * 4), test.chance(20) ? 0xFFFF : test.random(100));
    }
}

void toy_to_tell(RoutineCase& test) {
    const u32 one = any_toy(test);
    set(test, setup::story, MATCH_SETUP, !test.chance(10));
    set(test, setup::tutorial, MATCH_SETUP, test.chance(10));
    set(test, toy::name_shown, one, test.random(2));
    set(test, toy::name, one, test.random(0x10000));
    if (test.chance(20)) set(test, toy::row, one, toy::FIRST_POWERUP + test.random(3));
    test.argument(0, one);
    test.argument(1, test.random(2));
}

void toy_to_find(RoutineCase& test) {
    const u32 one = any_toy(test);
    test.argument(0, test.chance(80) ? toy::kind(one) : test.random(5));
    test.argument(1, test.chance(80) ? toy::number(one) : test.random(100));
    if (test.chance(5)) test.set32(TOY_COUNT, 0);
}

const RoutineTests tests(OURS_LISTS, {
    {"forget_rows", ra(0x80074834u), NO_ANSWER, list_alone},
    {"store_begin", ra(0x80074870u), NO_ANSWER, places_of_store},
    {"store_trim", ra(0x800748D4u), NO_ANSWER, no_argument},
    {"lay_out", ra(0x8007490Cu), NO_ANSWER, list_to_lay_out},
    {"take_place", ra(0x800749C4u), ANSWERS, list_to_take_from},
    {"give_back_place", ra(0x80074A34u), NO_ANSWER, place_in_use},
    {"chain_begin", ra(0x80074650u), NO_ANSWER, chain_and_one},
    {"chain_put_first", ra(0x80074690u), NO_ANSWER, chain_and_new_link},
    {"chain_take_out", ra(0x80074710u), NO_ANSWER, chain_and_its_link},
    {"chain_drop_one", ra(0x80075430u), NO_ANSWER, chain_and_one},
    {"chain_drop", ra(0x800754F4u), NO_ANSWER, chain_and_one},
    {"watcher_begin", ra(0x80074AB0u), ANSWERS, one_or_none},
    {"watcher_end", ra(0x80074AD0u), NO_ANSWER, one_and_flags},
    {"watcher_join_anew", ra(0x80074B0Cu), NO_ANSWER, one_alone},
    {"watcher_join", ra(0x80074CC0u), NO_ANSWER, one_alone},
    {"watcher_has_number", ra(0x80074B70u), ANSWERS, one_alone},
    {"watcher_give_back_number", ra(0x80074D70u), NO_ANSWER, number_or_none},
    {"watcher_leave", ra(0x80074D14u), NO_ANSWER, one_that_leaves},
    {"watcher_leave (its twin)", ra(0x80074DBCu), NO_ANSWER, one_that_leaves},
    {"tell_watchers", ra(0x80074FA0u), NO_ANSWER, one_watched_or_not},
    {"unwatch_all", ra(0x80074E18u), NO_ANSWER, one_watched_or_not},
    {"unwatched_by_all", ra(0x80074EDCu), NO_ANSWER, one_watched_or_not},
    {"watch", ra(0x80075084u), NO_ANSWER, who_and_what_to_watch},
    {"watch (its caller)", ra(0x80074B30u), NO_ANSWER, who_and_what},
    {"watch_in_chains", ra(0x80075174u), NO_ANSWER, two_chains},
    {"unwatch", ra(0x80075338u), NO_ANSWER, who_and_what_or_none},
    {"unwatch (its caller)", ra(0x80074B50u), NO_ANSWER, who_and_what_or_none},
    {"unwatch_wholly", ra(0x800753B4u), NO_ANSWER, who_and_what_or_none},
    {"watch_make_ready", ra(0x80074BC4u), ANSWERS, no_argument},
    {"watch_begin_program", ra(0x80075740u), NO_ANSWER, no_argument},
    {"sectors_begin_program", ra(0x8006E8FCu), NO_ANSWER, no_argument},
    {"rounds_begin_program", ra(0x80082180u), NO_ANSWER, no_argument},
    {"teams_begin_program", ra(0x800A730Cu), NO_ANSWER, no_argument},
    {"units_begin_program", ra(0x800E4454u), NO_ANSWER, no_argument},
    {"crates_begin_program", ra(0x800E53A8u), NO_ANSWER, no_argument},
    {"pads_begin_program", ra(0x800E6678u), NO_ANSWER, no_argument},
    {"special_crates_begin_program", ra(0x800EB878u), NO_ANSWER, no_argument},
    {"conditions_begin_program", ra(0x800EBB78u), NO_ANSWER, no_argument},
    {"sensors_begin_program", ra(0x800EC17Cu), NO_ANSWER, no_argument},
    {"rules_begin_program", ra(0x800EDC9Cu), NO_ANSWER, no_argument},
    {"endings_begin_program", ra(0x800F0650u), NO_ANSWER, no_argument},
    {"set_touched", ra(0x80075788u), NO_ANSWER, thing_and_touched},
    {"thing_begin", ra(0x800757DCu), ANSWERS, thing_to_begin},
    {"thing_end", ra(0x800758DCu), NO_ANSWER, thing_to_end},
    {"thing_leaves", ra(0x80075964u), NO_ANSWER, any_thing},
    {"toys_read", ra(0x80073FE4u), NO_ANSWER, file_of_toys},
    {"toy_numbered", ra(0x8007409Cu), ANSWERS, toy_number},
    {"toys_choose_icons", ra(0x800740BCu), NO_ANSWER, toys_as_read},
    {"toys_share_icons", ra(0x800741A0u), NO_ANSWER, units_of_piles},
    {"toy_tell_name", ra(0x800744E8u), NO_ANSWER, toy_to_tell},
    {"toy_find", ra(0x80074584u), ANSWERS, toy_to_find},
});

} // namespace
