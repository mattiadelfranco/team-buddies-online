// ai_tables.cpp - the tables of the computer's Buddies: made from the disc's files as a battle is loaded (ai.h).
//
// ATTITUDE has the states, one file for each type of mind, PERCEPT the senses and ACTION the orders. A file is a row for
// each and, before the rows, the lists they have (game_records.h, attitude_file and those after it). In memory every record
// points to its own part of one block with all the lists.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
constexpr u32 COMPARE_TEXTS = ra(0x80023110u);          // two texts: 0 when they are the same
constexpr u32 SAY_TO_DEVELOPERS = ra(0x8002099Cu);      // a text
}

constexpr u32 STATE_TABLES = ra(0x80119968u);           // for each type of mind, -> its states,
constexpr u32 STATE_COUNTS = ra(0x80119A60u);           // and u16 how many it has
constexpr u32 SENSES = ra(0x8010E65Cu);                 // -> the senses
constexpr u32 SENSE_COUNT = ra(0x8010E660u);
constexpr u32 SENSES_OF_TIME = ra(0x8010E664u);         // u16, the numbers of four that ask how long the battle has lasted
constexpr u32 SENSES_OF_TIME_COUNT = 4;
constexpr u32 ORDERS = ra(0x80119ADCu);                 // -> the orders
constexpr u32 ORDER_COUNT = ra(0x80119AE0u);
constexpr u32 MATCH_SETUP = ra(0x8004B394u);
constexpr u32 QUESTIONS = ra(0x800C427Cu);              // for each question 8 bytes: what a sense keeps in `adjust` and `routine`
constexpr u32 QUESTION_SIZE = 8;

// texts
constexpr u32 DEBUG_FILE = ra(0x800C424Cu);             // how the files begin that the developers' tools left unfinished
constexpr u32 NAME_OF_LISTS = ra(0x800C4254u);
constexpr u32 NAME_OF_LISTS_OF_TIME = ra(0x800C4264u);
constexpr u32 NAME_OF_ORDER_PARTS = ra(0x800C4770u);
constexpr u32 ORDERS_ARE_DEBUG = ra(0x800C4744u);

constexpr u32 HALF_BYTES = 2, WORD_BYTES = 4;

bool is_debug_file(CPU* c, u32 file) { return call(c, routine::COMPARE_TEXTS, file, DEBUG_FILE) == 0; }

// ------------------------------------------------------------------ the states
constexpr u32 TYPES_OF_MIND = 62;

// The three lists of a state, one after the other: the order, the sense and the next state of each of its ways.
// -> what comes after them in the file
u32 fill_ways(u32 of_state, u32 way, u32 count, u32 lists) {
    const u32 orders = lists;
    const u32 senses = orders + HALF_BYTES * count;
    const u32 next_states = senses + HALF_BYTES * count;
    mind_state::orders.set(of_state, orders);
    mind_state::senses.set(of_state, senses);
    mind_state::next_states.set(of_state, next_states);
    for (u32 i = 0; i < count; i++) {
        mem_write16(orders + HALF_BYTES * i, (u16)attitude_file::way::order(way));
        mem_write16(senses + HALF_BYTES * i, (u16)attitude_file::way::sense(way));
        mem_write16(next_states + HALF_BYTES * i, (u16)attitude_file::way::next_state(way));
        way += attitude_file::way::SIZE;
    }
    return way;
}

void fill_no_ways(u32 of_state) {
    mind_state::orders.set(of_state, 0);
    mind_state::senses.set(of_state, 0);
    mind_state::next_states.set(of_state, 0);
}

void load_states(CPU* c, u32 file, u32 type_of_mind) {
    const u32 LISTS_OF_A_WAY = 3;
    const u32 count = attitude_file::states(file) & 0xFFFF;
    const u32 all_ways = attitude_file::ways(file);
    const u32 lists_bytes = LISTS_OF_A_WAY * HALF_BYTES * all_ways;
    mem_write16(STATE_COUNTS + HALF_BYTES * type_of_mind, (u16)count);
    const u32 states = take_battle_memory(c, count * mind_state::SIZE + lists_bytes);
    mem_write32(STATE_TABLES + WORD_BYTES * type_of_mind, states);

    u32 way = file + attitude_file::LISTS;
    u32 row = way + attitude_file::way::SIZE * all_ways;
    u32 lists = states + count * mind_state::SIZE;
    for (u32 i = 0; i < count; i++) {
        const u32 state = states + mind_state::SIZE * i;
        const u32 ways = attitude_file::state::ways(row);
        mind_state::number.set(state, (u16)attitude_file::state::number(row));
        mind_state::ways.set(state, (u16)ways);
        if (ways) way = fill_ways(state, way, ways, lists);
        else fill_no_ways(state);
        lists += LISTS_OF_A_WAY * HALF_BYTES * ways;
        row += attitude_file::state::SIZE;
    }
}

// ------------------------------------------------------------------ the senses
// Where the next list is read from, and where it goes
struct ListCopy {
    u32 from, to;
};

u32 first_row(u32 file) {
    const u32 points_bytes = percept_file::point::SIZE * percept_file::points(file);
    const u32 parts_bytes = percept_file::part::SIZE * percept_file::parts(file);
    return file + percept_file::LISTS + points_bytes + parts_bytes;
}

bool has_parts(u32 row) { return percept_file::row::question(row) >= percept_file::row::FIRST_OF_PARTS; }

void fill_parts(u32 of_sense, u32 count, ListCopy& lists) {
    sense::answers.set(of_sense, 0);
    sense::points.set(of_sense, 0);
    sense::parts.set(of_sense, lists.to);
    for (u32 i = 0; i < count; i++) {
        mem_write32(lists.to, percept_file::part::sense(lists.from) & 0xFFFF);
        lists.from += percept_file::part::SIZE;
        lists.to += WORD_BYTES;
    }
}

// The answers of a line lie together, and what each is worth after them. An answer becomes answer * times / divided_by
void fill_points(u32 of_sense, u32 count, ListCopy& lists, u32 times = 1, u32 divided_by = 1) {
    const u32 answers = lists.to;
    const u32 points = answers + WORD_BYTES * count;
    sense::answers.set(of_sense, answers);
    sense::points.set(of_sense, points);
    sense::part_count.set(of_sense, 0);
    sense::parts.set(of_sense, 0);
    for (u32 i = 0; i < count; i++) {
        mem_write32(answers + WORD_BYTES * i, percept_file::point::answer(lists.from) * times / divided_by);
        mem_write32(points + WORD_BYTES * i, percept_file::point::points(lists.from));
        lists.from += percept_file::point::SIZE;
    }
    lists.to = points + WORD_BYTES * count;
}

// The table of the questions is in the order the developers wrote them in, and the disc's numbers are another. A number
// that is none of these asks the first question.
u32 place_of_question(u32 number) {
    struct Run {
        u32 first, last, place; // from number `first` on they are in the table from `place` on
    };
    static const Run k_runs[] = {
        {0, 19, 0},    {20, 28, 21}, {29, 29, 20},   {30, 63, 30},     {64, 64, 66},
        {65, 65, 64},  {66, 66, 65}, {67, 106, 67},  {1001, 1005, 107},
        {2001, 2002, 113}, {2003, 2003, 112},
    };
    for (const Run& run : k_runs)
        if (number >= run.first && number <= run.last) return run.place + number - run.first;
    return 0;
}

void set_question(u32 of_sense, u32 number) {
    const u32 entry = QUESTIONS + QUESTION_SIZE * place_of_question(number);
    mem_write32(sense::adjust.at(of_sense), mem_read32(entry));
    sense::routine.set(of_sense, mem_read32(entry + WORD_BYTES));
}

// GAME 800C868C
void load_senses(CPU* c, u32 file) {
    const u32 count = percept_file::senses(file);
    const u32 all_points = percept_file::points(file);
    const u32 all_parts = percept_file::parts(file);
    mem_write32(SENSE_COUNT, count);
    const u32 senses = take_battle_memory(c, count * sense::SIZE);
    mem_write32(SENSES, senses);

    const u32 in_memory = take_battle_memory(c, 2 * WORD_BYTES * all_points + WORD_BYTES * all_parts, NAME_OF_LISTS);
    ListCopy lists = {file + percept_file::LISTS, in_memory};
    u32 row = first_row(file);
    for (u32 i = 0; i < count; i++) {
        const u32 one = senses + sense::SIZE * i;
        const u32 its_count = percept_file::row::count(row) & 0xFFFF;
        sense::point_count.set(one, (u16)its_count);
        sense::most.set(one, sense::NOT_KNOWN);
        if (has_parts(row)) {
            sense::part_count.set(one, (u16)its_count);
            fill_parts(one, its_count, lists);
        } else {
            fill_points(one, its_count, lists);
        }
        set_question(one, percept_file::row::question(row));
        row += percept_file::row::SIZE;
    }
}

// ------------------------------------------------------------------ the senses of time
u32 bytes_in_file(u32 row) {
    const u32 its_count = percept_file::row::count(row);
    return its_count * (has_parts(row) ? percept_file::part::SIZE : percept_file::point::SIZE);
}

// How long the battle can last, in seconds; the file's answers are made for one of USUAL_SECONDS
constexpr u32 USUAL_SECONDS = 1500;
u32 seconds_of_battle() {
    const u32 STEPS_A_SECOND = 25;
    const s16 NO_LIMIT = -1;
    const s16 steps = setup::steps_left(MATCH_SETUP);
    return steps == NO_LIMIT ? USUAL_SECONDS : (u32)(s32)steps / STEPS_A_SECOND;
}

// The game does not ask the file whether a sense has parts, but the sense that was there: one that had no answers has. And it
// says that there are as many as in the sense whose number is that of the round, 0 to 3: a fault of the game's, kept here.
// The disc's four senses have no parts, so nothing shows it.
void replace_sense(u32 one, u32 row, u32 round, ListCopy& lists, u32 seconds) {
    const u32 its_count = percept_file::row::count(row) & 0xFFFF;
    sense::point_count.set(one, (u16)its_count);
    sense::most.set(one, sense::NOT_KNOWN);
    if (sense::answers(one)) return fill_points(one, its_count, lists, seconds, USUAL_SECONDS);
    const u32 taken_for_it = mem_read32(SENSES) + sense::SIZE * round;
    sense::part_count.set(one, sense::point_count(taken_for_it));
    fill_parts(one, its_count, lists);
}

// GAME 800C88FC: the file has a set of four for each level of difficulty.
void replace_senses_of_time(CPU* c, u32 file, u32 which_set) {
    ListCopy lists = {file + percept_file::LISTS, 0};
    u32 row = first_row(file);
    for (u32 skipped = 0; skipped < which_set * SENSES_OF_TIME_COUNT; skipped++) {
        lists.from += bytes_in_file(row);
        row += percept_file::row::SIZE;
    }

    u32 bytes = 0;
    for (u32 i = 0; i < SENSES_OF_TIME_COUNT; i++) bytes += bytes_in_file(row + percept_file::row::SIZE * i);
    lists.to = take_battle_memory(c, bytes, NAME_OF_LISTS_OF_TIME);

    const u32 seconds = seconds_of_battle();
    for (u32 i = 0; i < SENSES_OF_TIME_COUNT; i++) {
        const u32 one = mem_read32(SENSES) + sense::SIZE * half_at(SENSES_OF_TIME, i);
        replace_sense(one, row, i, lists, seconds);
        row += percept_file::row::SIZE;
    }
}

// ------------------------------------------------------------------ the orders
void load_orders(CPU* c, u32 file) {
    const u32 count = action_file::orders(file);
    const u32 all_parts = action_file::parts(file);
    mem_write32(ORDER_COUNT, count);
    const u32 orders = take_battle_memory(c, count * order_row::SIZE);
    mem_write32(ORDERS, orders);

    u32 list = take_battle_memory(c, HALF_BYTES * all_parts, NAME_OF_ORDER_PARTS);
    u32 part = file + action_file::LISTS;
    u32 row = part + action_file::part::SIZE * all_parts;
    for (u32 i = 0; i < count; i++) {
        const u32 order = orders + order_row::SIZE * i;
        const u32 part_count = action_file::row::part_count(row);
        order_row::number.set(order, (u16)action_file::row::number(row));
        order_row::sort.set(order, (u16)action_file::row::sort(row));
        order_row::part_count.set(order, (u16)part_count);
        order_row::weight.set(order, action_file::row::weight(row));
        order_row::time.set(order, action_file::row::time(row));
        order_row::parts.set(order, part_count ? list : 0);
        for (u32 k = 0; k < part_count; k++) {
            mem_write16(list, (u16)action_file::part::order(part));
            list += HALF_BYTES;
            part += action_file::part::SIZE;
        }
        row += action_file::row::SIZE;
    }
}

} // namespace
} // namespace ai

// ------------------------------------------------------------------ in the place of the game's routines
using namespace ai;

// GAME 800C8444 (): a battle is loaded, no type of mind has its states yet
void ai_forget_states(CPU*) {
    for (u32 type = 0; type < TYPES_OF_MIND; type++) {
        mem_write16(STATE_COUNTS + HALF_BYTES * type, 0);
        mem_write32(STATE_TABLES + WORD_BYTES * type, 0);
    }
}

// GAME 800C84D8 (an ATTITUDE file, the type of mind it is for)
void ai_load_states(CPU* c) { load_states(c, c->r[4], c->r[5]); }

// GAME 800C868C (the PERCEPT file)
void ai_load_senses(CPU* c) { load_senses(c, c->r[4]); }

// GAME 800C88FC (a file of senses, which four of it) -> 0
u32 ai_load_senses_of_time(CPU* c) {
    const u32 file = c->r[4], which_set = c->r[5];
    if (!is_debug_file(c, file)) replace_senses_of_time(c, file, which_set);
    return 0;
}

// GAME 800C8CC8 (a sense, the number of its question)
void ai_set_question(CPU* c) { set_question(c->r[4], c->r[5]); }

// GAME 800CEB14 (the ACTION file)
void ai_load_orders(CPU* c) {
    const u32 file = c->r[4];
    if (is_debug_file(c, file)) call(c, routine::SAY_TO_DEVELOPERS, ORDERS_ARE_DEBUG);
    load_orders(c, file);
}
