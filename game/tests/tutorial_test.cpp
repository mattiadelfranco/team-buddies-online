// tutorial_test.cpp - test harness: the cases on which the routines of tutorial_*.cpp are compared with the game's own
// (routine_test.h). They need a battle that is a lesson: the game's code for it is loaded only then. The words a case asks
// about or carries out are the game's own, read from its memory.
#include "routine_test.h"
#include "game/battle/tutorial/tutorial.h"
#include <string>

using namespace tutorial;

namespace {

const u32 FREE_MEMORY = PORT_RAM + 0x7A000;          // nothing uses it (0x6000 bytes)
const u32 MADE_UP_SENSORS = FREE_MEMORY, MADE_UP_ROW = FREE_MEMORY + 0x1000, MADE_UP_SCRIPT = FREE_MEMORY + 0x2000;
const u32 MADE_UP_VEHICLE = FREE_MEMORY + 0x3000, MADE_UP_MARK = FREE_MEMORY + 0x4000;
const u32 SENSORS = ra(0x8011A37Cu), SENSOR_LIST = ra(0x801197A4u);
const u32 ANIMAL_LIST = ra(0x8010E6F4u), ITEM_LIST = ra(0x800B5874u);
const u32 PAD_1 = ra(0x8004CE38u);
constexpr u32 QUESTIONS_FROM = 56, COMMANDS_FROM = 488, COMMANDS_TO = 812, AMMO = 68;   // the words, from WORDS on
constexpr u32 LESSONS = 9;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 1) {
        const u32 at = record + field.offset, even = at & ~1u, other = mem_read8(at ^ 1);
        test.set16(even, at & 1 ? value << 8 | other : other << 8 | (value & 0xFF));
    } else if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

bool is_lesson() { return setup::tutorial(MATCH_SETUP) != 0; }

void set_text(RoutineCase& test, u32 at, std::string text) {
    text.push_back('\0');
    if (text.size() & 1) text.push_back('\0');
    for (size_t i = 0; i < text.size(); i += 2) test.set16(at + (u32)i, (u8)text[i] | (u8)text[i + 1] << 8);
}

std::string text_at(u32 at) {
    std::string text;
    for (; const u8 letter = mem_read8(at); at++) text.push_back((char)letter);
    return text;
}

// The game's words between two places: each begins at a multiple of 4
std::vector<std::string> words_between(u32 from, u32 to) {
    std::vector<std::string> words;
    for (u32 at = WORDS + from; at < WORDS + to;) {
        const std::string one = text_at(at);
        words.push_back(one);
        at += ((u32)one.size() + 4) & ~3u;
        while (at < WORDS + to && !mem_read8(at)) at += 4;
    }
    return words;
}
std::string any_question(RoutineCase& test) { return test.pick(words_between(QUESTIONS_FROM, COMMANDS_FROM)); }

s32 any_number(RoutineCase& test) {
    if (test.chance(50)) return test.random_between(0, 5);
    return test.chance(50) ? test.random_between(-2, 60) : test.random_between(-4096, 4096);
}

void any_numbers(RoutineCase& test) {
    set(test, lesson::number_count, LESSON, test.random(5));
    for (u32 i = 0; i < 5; i++) test.set16(lesson::numbers.at(LESSON, i), (u32)any_number(test));
}

// ---------------------------------------------------------------- the player's Buddy, its team and the map

void any_buddy_state(RoutineCase& test, u32 buddy) {
    const u32 its_team = unit::team(buddy);
    set(test, unit::ammo, buddy, test.random(100));
    set(test, unit::buttons_held, buddy, test.random(0x10000));
    set(test, unit::body_flags, buddy, unit::body_flags(buddy) ^ test.random(2));
    set(test, unit::hurt, buddy, test.chance(50) ? 0 : test.random(unit::life(buddy)));
    set(test, unit::target, buddy, test.random(2));
    if (test.chance(30)) set(test, unit::in_hand, buddy, 0);
    set(test, view::wait_steps, view_at(0), test.random(2));
    set(test, team::free_build, its_team, test.random(3));
    set(test, team::build_item, its_team, test.random(6));
    set(test, team::points, its_team, (u32)test.random_between(-3, 9));
    set(test, team::points, team_at(1), (u32)test.random_between(-3, 9));
    set(test, team::alive, team_at(1), test.random(2));
    if (const u32 enemy_base = pad::base_thing(team::pad(team_at(1)))) {
        if (test.chance(20)) set(test, pad::base_thing, team::pad(team_at(1)), 0);
        set(test, thing::flash, enemy_base, test.random(4));
    }
}

// Only its record: no routine of a vehicle is called
void any_vehicle(RoutineCase& test, u32 buddy) {
    set(test, unit::vehicle, buddy, MADE_UP_VEHICLE);
    set(test, vehicle::crates, MADE_UP_VEHICLE, test.random(5));
    set(test, unit::pace, MADE_UP_VEHICLE, (u32)test.random_between(-2, 20));
}

void any_sensors(RoutineCase& test) {
    constexpr u32 COUNT = 6;
    if (test.chance(30)) return;
    test.set32(SENSORS, MADE_UP_SENSORS);
    set(test, game_list::first, SENSOR_LIST, test.chance(10) ? game_list::END : 0);
    set(test, game_list::next_row, SENSOR_LIST, MADE_UP_ROW);
    for (u32 i = 0; i < COUNT; i++) {
        const u32 one = MADE_UP_SENSORS + i * sensor::SIZE;
        test.set16(MADE_UP_ROW + 2 * i, i + 1 < COUNT ? i + 1 : game_list::END);
        test.set16(one, i);
        set(test, sensor::teams_in, one, test.random(3));
        set(test, sensor::vehicles_in, one, test.random(2));
        set(test, sensor::count, one, test.random(3));
        set(test, sensor::mode, one, test.chance(70) ? sensor::ZONE_TO_TAKE : sensor::IN_ZONES);
        set(test, sensor::owner, one, (u32)test.random_between(-1, 1));
    }
}

void any_animal(RoutineCase& test) {
    if (test.chance(40)) return;
    set(test, game_list::first, ANIMAL_LIST, 0);
    set(test, thing::life, animals_at(), 100);
    set(test, thing::hurt, animals_at(), test.random(101));
}

void any_scenery(RoutineCase& test) {
    const u32 most_gone = test.pick({0u, 20u, 80u, 100u});
    const bool leaning = test.chance(40);
    for (const u32 one : AllScenery()) {
        if (test.chance(most_gone)) set(test, thing::sector, one, 0);
        else if (test.chance(30)) set(test, thing::hurt, one, (u32)(u16)thing::life(one));
        if (test.chance(5)) set(test, scenery::flags, one, 1u << test.random(9));
        if (leaning && thing::sector(one) && test.chance(20)) test.set16(scenery::lean.at(one, test.random(2)), 40);
    }
}

void any_open_part(RoutineCase& test) {
    constexpr s32 EDGE = 16384;
    if (test.chance(40)) return;
    test.set16(OPEN_LEAST_X, (u32)test.random_between(-EDGE, 0));
    test.set16(OPEN_LEAST_Z, (u32)test.random_between(-EDGE, 0));
    test.set16(OPEN_MOST_X, (u32)test.random_between(0, EDGE));
    test.set16(OPEN_MOST_Z, (u32)test.random_between(0, EDGE));
}

// Everything a question or a command looks at. -> the player's Buddy, 0 when this is no lesson or it is not there
u32 any_lesson_state(RoutineCase& test) {
    const u32 buddy = is_lesson() ? player_buddy() : 0;
    if (!buddy) {
        test.skip();
        return 0;
    }
    any_buddy_state(test, buddy);
    any_sensors(test);
    any_animal(test);
    any_scenery(test);
    any_open_part(test);
    set(test, lesson::steps_left, LESSON, (u32)test.random_between(-1, 3));
    set(test, lesson::texts_shown, LESSON, test.random(64));
    set(test, lesson::buttons, LESSON, test.random(0x4000));
    set(test, game_list::used, ITEM_LIST, test.random(3));
    test.set32(LESSON_NUMBER, test.random(LESSONS));
    return buddy;
}

// ---------------------------------------------------------------- the cases

void question(RoutineCase& test) {
    const u32 buddy = any_lesson_state(test);
    if (!buddy) return;
    any_numbers(test);
    if (test.chance(30)) any_vehicle(test, buddy);
    set_text(test, MADE_UP_SCRIPT, test.chance(3) ? "nothing_the_game_knows" : any_question(test) + (test.chance(30) ? ">there" : ""));
    test.argument(0, MADE_UP_SCRIPT);
    test.argument(1, buddy);
}

void two_pads(RoutineCase& test) {
    if (!any_lesson_state(test)) return;
    for (const u32 one : AllScenery())
        if (test.chance(70)) set(test, scenery::base, one, 0);
    test.argument(0, test.random(8));
    test.argument(1, test.random(8));
}

void any_lesson(RoutineCase& test) {
    if (!any_lesson_state(test)) return;
    if (test.chance(50)) set(test, team::order_mark, team_at(0), MADE_UP_MARK);
    set(test, over_head_mark::team, MADE_UP_MARK, team_at(0));
    set(test, game_list::used, ITEM_LIST, game_list::used(ITEM_LIST));     // as it is: these are taken away one by one
    set(test, game_list::first, ANIMAL_LIST, game_list::first(ANIMAL_LIST));
    for (const u32 one : AllScenery()) set(test, thing::sector, one, thing::sector(one));
}

std::string any_command(RoutineCase& test) {
    std::vector<std::string> words = words_between(COMMANDS_FROM, COMMANDS_TO);
    words.push_back(text_at(WORDS + AMMO));
    std::string command = test.pick(words);
    if (command == text_at(WORDS + 504) || command == text_at(WORDS + 512)) command += "_" + any_question(test);
    if (command == text_at(WORDS + 520) || command == text_at(WORDS + 524)) command += "_" + any_question(test) + (test.chance(80) ? ">there" : "");
    if (command == text_at(WORDS + 552)) command += "_there";
    if (test.chance(4)) return ":a_label";
    if (test.chance(4)) return text_at(WORDS);         // the next lesson begins
    if (test.chance(3)) return "nothing_the_game_knows";
    return command;
}

// Numbers that fit the commands: a Buddy joins team 0 or 1, a pad is one the level has
std::string some_numbers(RoutineCase& test) {
    std::string numbers;
    const u32 count = test.random(5);
    for (u32 i = 0; i < count; i++) numbers += (i ? "," : " ") + std::to_string(test.chance(8) ? -1 : (s32)test.random(i ? 9 : 8));
    return numbers;
}

// Some commands one after the other. The first is the word the lesson has come to, the others are in the script
void set_script(RoutineCase& test) {
    std::string script;
    const u32 count = test.random(3);
    for (u32 i = 0; i < count; i++) script += any_command(test) + some_numbers(test) + "\n";
    const std::string frame = text_at(WORDS + 592);
    script += frame + "\n:there\n" + frame + "\n" + text_at(WORDS) + " 1\n" + frame + "\n";
    set_text(test, MADE_UP_SCRIPT, script);
    test.set32(lesson::script.at(LESSON), MADE_UP_SCRIPT);
    test.set32(lesson::begins.at(LESSON), MADE_UP_SCRIPT);
    set_text(test, word(), any_command(test));
    set(test, lesson::number_count, LESSON, test.random(5));
    for (u32 i = 0; i < 5; i++) test.set16(lesson::numbers.at(LESSON, i), test.chance(8) ? ~0u : test.random(i ? 9 : 2));
}

void a_step(RoutineCase& test) {
    const u32 buddy = any_lesson_state(test);
    if (!buddy) return;
    test.argument(0, test.random(2));
    set_script(test);
    set(test, game_list::first, ANIMAL_LIST, game_list::first(ANIMAL_LIST));
    set(test, lesson::text, LESSON, (u32)test.random_between(-1, 40));
    set(test, lesson::ring_at, LESSON, test.random(9));
    set(test, lesson::darkness, LESSON, test.chance(50) ? 0 : test.random(256));
    set(test, lesson::ring_size, LESSON, test.random(300));
    if (test.chance(20)) set(test, pad::base_thing, pad_of(buddy), 0);
    test.set32(STEPS_IN_STATE, test.chance(50) ? test.random(1024) : 1020 + test.random(12));
    test.set32(PAD_1, (test.chance(50) ? 0x4000 : 0) | (test.chance(50) ? 0x40000000 : 0) | test.random(0x4000));
}

const RoutineTests tests(OURS_TUTORIAL, {
    {"begin_lesson", ra(0x8011B444u), NO_ANSWER, any_lesson},
    {"ask", ra(0x8011B89Cu), ANSWERS, question},
    {"step", ra(0x8011C468u), NO_ANSWER, a_step},
    {"use_pads", ra(0x8011DF54u), NO_ANSWER, two_pads},
});

}  // namespace
