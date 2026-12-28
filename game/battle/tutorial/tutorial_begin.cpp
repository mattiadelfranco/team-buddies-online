// tutorial_begin.cpp - the rewrite's tutorial family: a lesson begins. All that an earlier one left on the map goes, and the
// player gets their first Buddy.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 SCRIPT = ra(0x800C04A0u);                  // -> the text of all lessons
const u32 ROUTINE_COMPARE_TEXTS = ra(0x80023110u);   // (-> a text, -> another) -> 0: they are the same
const u32 ROUTINE_FIRST_UNIT = ra(0x800E38E8u), ROUTINE_FIRST_PLACED = ra(0x800E3960u);   // () -> the first of its list, 0 none
const u32 PLACED_LIST = ra(0x8010E6DCu), ANIMAL_LIST = ra(0x8010E6F4u);   // the units a level places, and the animals
const u32 ITEM_LIST = ra(0x800B5874u);
const u32 ROUTINE_NEAREST_VEHICLE = ra(0x800F27D0u); // (-> a place, a vehicle that does not count) -> the vehicle, 0 none
const u32 ROUTINE_ADD_FIRST_UNIT = ra(0x80070970u);  // (-> a first_unit, the team's number, which of its units this is)
const u32 SCREEN_WIDTH = 0x1F8003F4u, SCREEN_HEIGHT = 0x1F8003F6u;

constexpr u32 WORD_LESSON = 0;                       // from WORDS on
constexpr u32 FIRST_UNIT = 24, FIRST_UNIT_OF_WEAPONS = 40;   // two rows of first_unit lie among the words
constexpr u32 LESSON_OF_WEAPONS = 6, LESSON_OF_ZONES = 7;
constexpr s32 FIRST_RING_SIZE = 50;
constexpr u32 OPEN_SQUARES = 8;                      // each way

void clear_state() {
    lesson::darkness.set(LESSON, 0);
    lesson::ring_size.set(LESSON, FIRST_RING_SIZE);
    lesson::ring_at.set(LESSON, 0);
    lesson::ring_x.set(LESSON, (s16)mem_read16(SCREEN_WIDTH) >> 1);
    lesson::ring_y.set(LESSON, (s16)mem_read16(SCREEN_HEIGHT) >> 1);
    lesson::texts_shown.set(LESSON, 0);
    lesson::buttons.set(LESSON, lesson::ALWAYS_THERE);
    lesson::directions.set(LESSON, 1);
}

void find_lesson(CPU* c) {
    lesson::script.set(LESSON, mem_read32(SCRIPT));
    do next_command(c);
    while (call_game(c, ROUTINE_COMPARE_TEXTS, WORDS + WORD_LESSON, word()) != 0 || (u32)number(0) != lesson_number());
    lesson::begins.set(LESSON, lesson::script(LESSON));
    next_command(c);
}

void end_thing(CPU* c, u32 one) { call_own(c, one, own_routine::END, FREE_ITS_PLACE); }

// The first of a list goes until there is none
template <class First> void end_all(CPU* c, u32 list, First first_of_it) {
    while (game_list::first(list) != game_list::END)
        if (const u32 one = first_of_it()) end_thing(c, one);
}

void clear_map(CPU* c) {
    end_all(c, ITEM_LIST, [] { return items_at() + game_list::first(ITEM_LIST) * item::SIZE; });
    end_all(c, UNIT_LIST, [c] { return call_game(c, ROUTINE_FIRST_UNIT); });
    end_all(c, PLACED_LIST, [c] { return call_game(c, ROUTINE_FIRST_PLACED); });
    end_all(c, ANIMAL_LIST, [c] { return call_game(c, ROUTINE_FIRST_ANIMAL); });
    call_game(c, ROUTINE_SUPPLY, 0, 0);
    const StackRoom middle_of_map(c, position::SIZE);
    clear_vector(middle_of_map.address());
    while (const u32 vehicle = call_game(c, ROUTINE_NEAREST_VEHICLE, middle_of_map.address(), 0)) end_thing(c, vehicle);
    call_game(c, ROUTINE_CRATES_LEAVE, 0, 0);
    for (const u32 one : AllScenery())
        if (thing::sector(one)) call_game(c, ROUTINE_ON_SQUARE, one, 1);
}

void forget_order(u32 a_team) {
    const u32 mark = team::order_mark(a_team);
    if (!mark) return;
    over_head_mark::team.set(mark, 0);
    team::order_mark.set(a_team, 0);
}

void add_first_buddy(CPU* c) {
    const u32 row = WORDS + (lesson_number() == LESSON_OF_WEAPONS ? FIRST_UNIT_OF_WEAPONS : FIRST_UNIT);
    call_with(c, ROUTINE_ADD_FIRST_UNIT, {row, 0, 0});
}

// One lesson is about zones to take, and is played as such a battle
void choose_battle_type() {
    const bool with_zones = lesson_number() == LESSON_OF_ZONES;
    setup::battle_type.set(MATCH_SETUP, with_zones ? setup::DOMINATION : setup::STORY);
    setup::all_points.set(MATCH_SETUP, with_zones);
}

}  // namespace

// TUTO 8011B444 (): the lesson the player chose begins
void begin_lesson(CPU* c) {
    clear_state();
    find_lesson(c);
    clear_map(c);
    forget_order(team_at(0));
    call_with(c, ROUTINE_OPEN_PART, {0, 0, OPEN_SQUARES, OPEN_SQUARES});
    call_game(c, ROUTINE_TAKE_PAD, team_at(0), 0);
    add_first_buddy(c);
    choose_battle_type();
}

}  // namespace tutorial
