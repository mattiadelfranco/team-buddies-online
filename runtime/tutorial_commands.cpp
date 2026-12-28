// tutorial_commands.cpp - the rewrite's tutorial family: the commands of a lesson's script, one function each. A command
// whose numbers are not as it wants them is taken for one the game does not know: it does nothing, and ends the step.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 ROUTINE_GO_TO = ra(0x8011B0F4u);           // (-> a label's name): the script goes on behind it
const u32 ROUTINE_USE_PADS = ra(0x8011DF54u);        // (which of the level's pads the first team gets, the second): use_pads
const u32 ROUTINE_BUTTON_ON = ra(0x8011AB70u), ROUTINE_BUTTON_OFF = ra(0x8011AB8Cu);   // (which)
const u32 ROUTINE_HEAL = ra(0x80075FD0u);            // (a thing, how much life it gets back)
const u32 ROUTINE_ADD_AMMUNITION = ra(0x80077BD4u);  // (a unit, how much)
const u32 ROUTINE_BUILD_FREELY = ra(0x80079CC0u);    // (a team, 1: anything may be put together, 0: only what was picked)
const u32 ROUTINE_DROP_RECIPE = ra(0x800E500Cu);     // (a pad, which recipe, 0): the crates for it come down there
const u32 ROUTINE_ADD_FIRST_UNIT = ra(0x80070970u);  // (-> a first_unit, the team's number, which of its units this is)
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_NEW_PLACED_UNIT = ra(0x80071440u); // (a type) -> a new unit of the level's own
const u32 ROUTINE_EQUIP = ra(0x8005B490u);           // (a unit): what its type comes with
const u32 ROUTINE_SET_TEAM = ra(0x8005469Cu);        // (a unit, a team): it is that team's, and stands on its pad
const u32 ROUTINE_ADD_MEMBER = ra(0x80078D34u);      // (a team, a unit)
const u32 ROUTINE_NEAREST_ROUTE = ra(0x80082088u);   // (-> a place) -> the round that begins nearest to it
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u);    // (a thing): its body goes where it is
const u32 ROUTINE_RANDOM = ra(0x800209DCu);
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_SHOW_CLOUD = ra(0x80086228u);      // (an effect, -> where, 0, which look, size, 3, colour, colour at its end)
const u32 SENSORS = ra(0x8011A37Cu);                 // -> the level's sensors
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)
const u32 STATE_TABLES = ra(0x80119968u);            // for each type of mind, -> its states

// Switches: on without a number and with any but 0
bool switched_on() { return number_count() == 0 || number(0) != 0; }

void set_flag(const Field<u32>& field, u32 record, u32 flag, bool on) { field.set(record, on ? field(record) | flag : field(record) & ~flag); }

void stand_on_ground(CPU* c, u32 one, s32 above = 0) {
    thing::y.set(one, (s16)(call_game(c, ROUTINE_GROUND_HEIGHT, one + thing::POSITION) - above));
}

// ---------------------------------------------------------------- texts and the way through the script

// A text while the battle goes on
Outcome message(CPU*, Turn&) {
    if (number_count() != 1 || number(0) <= 0) return NOT_THIS;
    lesson::text.set(LESSON, number(0) - 1);
    return DONE;
}

// A text to read while the battle stands still; what the ring points at; and, for one that is shown only once, its bit
Outcome explain(CPU*, Turn& turn) {
    const u32 count = number_count();
    if (count == 0 || number(0) <= 0) return NOT_THIS;
    const u32 shown_once = 1u << (number(2) & 31);
    if (count >= 3 && lesson::texts_shown(LESSON) & shown_once) return DONE;
    if (count >= 2) {
        lesson::texts_shown.set(LESSON, lesson::texts_shown(LESSON) | shown_once);
        lesson::ring_at.set(LESSON, (u32)number(1));
    }
    lesson::text.set(LESSON, number(0) - 1);
    turn.stands_still = true;
    return DONE;
}

// The two words that ask something: "wait_" or "waitNOT_" and then the question, "if_" or "ifNOT_"
struct Asking {
    u32 negated, letters;                            // the word with NOT
    u32 question, question_negated;                  // how far from the word's beginning the question is
};
bool is_so(CPU* c, u32 buddy, const Asking& asking) {
    const bool negated = same_word(c, WORDS + asking.negated, word(), asking.letters);
    const bool yes = answer(c, word() + (negated ? asking.question_negated : asking.question), buddy) != 0;
    return yes != negated;
}

Outcome wait(CPU* c, Turn& turn) {
    turn.waits = !is_so(c, turn.buddy, {512, 7, 5, 8});
    return DONE;
}

// Where to go on is in the same word, behind '>'
Outcome branch(CPU* c, Turn& turn) {
    if (!is_so(c, turn.buddy, {524, 5, 3, 6})) return DONE;
    u32 letter = word();
    while (mem_read8(letter) && mem_read8(letter) != '>') letter++;
    if (mem_read8(letter)) call_game(c, ROUTINE_GO_TO, letter + 1);
    return DONE;
}

Outcome go_to(CPU* c, Turn&) {
    constexpr u32 LABEL = 5;
    call_game(c, ROUTINE_GO_TO, word() + LABEL);
    return DONE;
}

Outcome let_a_step_pass(CPU*, Turn&) { return ENOUGH; }

Outcome wind_up_clock(CPU*, Turn&) {
    if (number_count() != 1) return NOT_THIS;
    lesson::steps_left.set(LESSON, number(0));
    return DONE;
}

Outcome set_counter(CPU*, Turn&) {
    if (number_count() < 2) return NOT_THIS;
    sensor::on.set(mem_read32(SENSORS) + (u32)number(0) * sensor::SIZE, (s16)number(1));
    return DONE;
}

Outcome end_lesson(CPU* c, Turn&) {
    lesson::begins.set(LESSON, lesson::script(LESSON));
    next_command(c);
    mem_write32(BATTLE_STATE, IS_LEFT);
    mem_write32(STEPS_IN_STATE, 0);
    setup::battle_type.set(MATCH_SETUP, setup::STORY);
    return LESSON_OVER;
}

// ---------------------------------------------------------------- the map

s16 within(s16 where, s16 least, s16 most) {
    const s16 not_less = where < least ? least : where;
    return most < not_less ? most : not_less;
}

// The first and the last square of the part of the map that is open from now on. The Buddy is moved there
Outcome open_part(CPU* c, Turn& turn) {
    call_with(c, ROUTINE_OPEN_PART, {(u32)number(0), (u32)number(1), (u32)number(2), (u32)number(3)});
    unit::x.set(turn.buddy, within(unit::x(turn.buddy), position::x(MAP_LEAST), position::x(MAP_MOST)));
    unit::z.set(turn.buddy, within(unit::z(turn.buddy), position::z(MAP_LEAST), position::z(MAP_MOST)));
    return DONE;
}

// Which of the level's pads the two teams get; without a second number any other. The Buddy goes to its own
Outcome choose_pads(CPU* c, Turn& turn) {
    constexpr u32 OF_FIRST = 0, OF_SECOND = 1;
    if (number_count() == 0) return NOT_THIS;
    if (number_count() < 2) lesson::numbers.set(LESSON, OF_SECOND, number(OF_FIRST) == 0);
    call_game(c, ROUTINE_USE_PADS, (u32)number(OF_FIRST), (u32)number(OF_SECOND));
    call_game(c, ROUTINE_TAKE_PAD, team_at(1), 1);
    call_game(c, ROUTINE_TAKE_PAD, team_at(0), 0);
    unit::x.set(turn.buddy, thing::x(pad_of(turn.buddy)));
    unit::z.set(turn.buddy, thing::z(pad_of(turn.buddy)));
    return DONE;
}

Outcome supply_crates(CPU* c, Turn& turn) {
    if (number_count() != 1) return NOT_THIS;
    if (number(0) == 0) {
        const u32 its_team = unit::team(turn.buddy);
        call_game(c, ROUTINE_CRATES_LEAVE, 0, 0);
        call_game(c, ROUTINE_BUILD_FREELY, its_team, 0);
        team::captain.set(its_team, 0);
        team::build_item.set(its_team, 0);
    }
    call_game(c, ROUTINE_SUPPLY, (u32)number(0), 0);
    return DONE;
}

Outcome supply_blue_crates(CPU* c, Turn&) {
    constexpr u32 NO_END = 99;
    call_game(c, ROUTINE_SUPPLY, 0, NO_END);
    return DONE;
}

Outcome drop_recipe(CPU* c, Turn& turn) {
    if (number_count() != 1) return NOT_THIS;
    call_with(c, ROUTINE_DROP_RECIPE, {pad_of(turn.buddy), (u32)number(0), 0});
    return DONE;
}

Outcome protect_scenery(CPU*, Turn&) {
    constexpr u32 FIRST_OTHER_TYPE = 100;
    if (number_count() != 1) return NOT_THIS;
    for (const u32 one : AllScenery()) {
        const u32 type = scenery::type(one);
        if (scenery_type::number(type) < FIRST_OTHER_TYPE) set_flag(scenery_type::flags, type, scenery_type::UNHARMED, number(0) != 0);
    }
    return DONE;
}

// In lesson 3 the last targets are for later: they are put up when six or more are asked for
bool is_for_later(u32 one) {
    constexpr u32 LESSON_OF_TARGETS = 3;
    constexpr s32 ALL_TARGETS = 6;
    constexpr s16 ROW_FOR_LATER = 2880;
    return lesson_number() == LESSON_OF_TARGETS && number(0) < ALL_TARGETS && thing::z(one) == ROW_FOR_LATER;
}

bool can_be_put_up(u32 one) {
    const u32 flags = scenery::flags(one);
    const bool of_the_sort = flags & scenery::BASE_SIGN || !(flags & scenery::NO_TARGET);
    return is_open(one) && !is_for_later(one) && of_the_sort && !thing::sector(one);
}

// The targets that are gone come back: so many, or one. With a second number they are where they were, else they come down from above
Outcome put_up_targets(CPU* c, Turn&) {
    constexpr s32 HIGH_UP = 5000;
    for (const u32 one : AllScenery()) {
        if (!can_be_put_up(one)) continue;
        call_game(c, ROUTINE_ON_SQUARE, one, 0);
        call_game(c, ROUTINE_BODY_FOLLOWS, one);
        if (number_count() < 2) stand_on_ground(c, one, HIGH_UP);
        if (number_count() == 0) return DONE;
        lesson::numbers.set(LESSON, 0, (s16)(number(0) - 1));
        if (number(0) <= 0) return DONE;
    }
    return DONE;
}

// ---------------------------------------------------------------- what the player can do

Outcome choose_buttons(CPU* c, Turn&) {
    lesson::buttons.set(LESSON, lesson::ALWAYS_THERE);
    for (u32 i = 0; i < number_count(); i++) call_game(c, ROUTINE_BUTTON_ON, (u16)number(i));
    return DONE;
}

// A number below 0 stands for the pad's directions
void switch_buttons(CPU* c, bool on) {
    for (u32 i = 0; i < number_count(); i++) {
        if (number(i) < 0) lesson::directions.set(LESSON, on);
        else call_game(c, on ? ROUTINE_BUTTON_ON : ROUTINE_BUTTON_OFF, (u32)number(i));
    }
}
Outcome buttons_on(CPU* c, Turn&) {
    switch_buttons(c, true);
    return DONE;
}
Outcome buttons_off(CPU* c, Turn&) {
    switch_buttons(c, false);
    return DONE;
}

Outcome full_ammunition(CPU*, Turn&) {
    set_flag(setup::cheats, MATCH_SETUP, setup::FULL_AMMUNITION, switched_on());
    return DONE;
}

Outcome protect_buddy(CPU*, Turn& turn) {
    set_flag(unit::state_flags, turn.buddy, unit::UNHARMED, switched_on());
    return DONE;
}

// The Buddy cannot move; the second number hides it
Outcome hold_buddy(CPU*, Turn& turn) {
    set_flag(unit::state_flags, turn.buddy, unit::STEPLESS, switched_on());
    if (number_count() >= 2) set_flag(unit::body_flags, turn.buddy, unit::SHOWN, number(1) == 0);
    return DONE;
}

Outcome hold_everyone(CPU*, Turn&) {
    const bool on = switched_on();
    for_each_unit([on](u32 one) { set_flag(unit::state_flags, one, unit::STEPLESS, on); });
    return DONE;
}

// ---------------------------------------------------------------- the Buddy and its team

void set_ammunition(CPU* c, u32 one) {
    call_own(c, one, own_routine::SPEND_AMMUNITION, unit::ammo(one));
    call_game(c, ROUTINE_ADD_AMMUNITION, one, (u16)number(0));
}

// With a second number it is for all the others and not for the player's Buddy
Outcome give_ammunition(CPU* c, Turn& turn) {
    if (number_count() == 0) return NOT_THIS;
    if (number_count() < 2) set_ammunition(c, turn.buddy);
    else for_each_unit([c, &turn](u32 one) { if (one != turn.buddy) set_ammunition(c, one); });
    return DONE;
}

Outcome move_buddy(CPU* c, Turn& turn) {
    if (number_count() < 2) return NOT_THIS;
    const Flat place = place_on_field(number(0), number(1));
    unit::x.set(turn.buddy, (s16)place.x);
    unit::z.set(turn.buddy, (s16)place.z);
    stand_on_ground(c, turn.buddy);
    return DONE;
}

// The team it joins and its type, a usual one when there is no second number
Outcome new_buddy(CPU* c, Turn&) {
    constexpr u32 USUAL_TYPE = 1;
    if (number_count() == 0) return NOT_THIS;
    const StackRoom room(c, first_unit::SIZE);
    const u32 row = room.address(), its_team = team_at((u32)number(0));
    mem_write32(row, number_count() < 2 ? USUAL_TYPE : (u32)number(1));
    first_unit::weapon.set(row, first_unit::NONE);
    first_unit::vehicle.set(row, first_unit::NONE);
    first_unit::has_crate.set(row, 0);
    call_with(c, ROUTINE_ADD_FIRST_UNIT, {row, (u16)number(0), (u16)team::alive(its_team)});
    return DONE;
}

// It stands four squares up the map from the Buddy. Which one is the second number; nothing looks at the first
Outcome new_vehicle(CPU* c, Turn& turn) {
    constexpr s16 AWAY = 2048;
    if (number_count() == 0) return NOT_THIS;
    unit::z.set(turn.buddy, (s16)(unit::z(turn.buddy) - AWAY));
    call_game(c, ROUTINE_NEW_VEHICLE, (u32)number(1), turn.buddy + unit::POSITION);
    unit::z.set(turn.buddy, (s16)(unit::z(turn.buddy) + AWAY));
    return DONE;
}

Outcome clear_points(CPU*, Turn&) {
    team::points.set(team_at(0), 0);
    team::points.set(team_at(1), 0);
    return DONE;
}

// ---------------------------------------------------------------- the dog, which the player learns to order about

Outcome heal_dog(CPU* c, Turn&) {
    constexpr u32 ALL_ITS_LIFE = 999;
    if (const u32 dog = call_game(c, ROUTINE_FIRST_ANIMAL)) call_game(c, ROUTINE_HEAL, dog, ALL_ITS_LIFE);
    return DONE;
}

u32 random_number(CPU* c) { return call_game(c, ROUTINE_RANDOM); }

// Yellowish or bluish, each a little different
u32 colour_of_puff(CPU* c) {
    constexpr u32 YELLOWISH = 0x80B0B0, BLUISH = 0xB0B080, UP_TO = 0x7F;
    random_number(c);                                // the game draws one it does not look at
    if (random_number(c) & 1) return BLUISH | (random_number(c) & UP_TO);
    return YELLOWISH | (random_number(c) & UP_TO) << 16;
}

void puffs_at(CPU* c, u32 place) {
    constexpr u32 PUFFS = 8, LOOK = 6, LEAST_SIZE = 120, KIND = 3, QUARTER = 0x3F3F3F;
    for (u32 i = 0; i < PUFFS; i++) {
        const u32 colour = colour_of_puff(c);
        const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
        const u32 size = (random_number(c) & 0x3F) + LEAST_SIZE;
        const u32 puff = call_with(c, ROUTINE_SHOW_CLOUD, {effect, place, 0, LOOK, size, KIND, colour, colour >> 2 & QUARTER});
        if (puff) seen_effect::y.set(puff, (u16)(seen_effect::y(puff) - (random_number(c) & 0x1FF)));
    }
}

void give_type(CPU* c, u32 dog, u32 type) {
    constexpr u16 NEVER_STUNNED = 30000;
    unit::type.set(dog, type);
    unit::life.set(dog, (s16)unit_type::life(type));
    unit_type::stun_limit.set(type, NEVER_STUNNED);
    call_own(c, dog, own_routine::NEW_PICTURE);
    call_game(c, ROUTINE_EQUIP, dog);
    const u32 its_mind = dog + unit::MIND, mind_type = unit_type::number(type);
    mind::type.set(its_mind, (u16)mind_type);
    mind::state_row.set(its_mind, mem_read32(STATE_TABLES + 4 * mind_type));
}

// A quarter of the way across the field, half way down
void place_dog(CPU* c, u32 dog) {
    unit::x.set(dog, (s16)((position::x(MAP_LEAST) * 3 + position::x(MAP_MOST)) >> 2));
    unit::z.set(dog, (s16)((position::z(MAP_LEAST) + position::z(MAP_MOST)) >> 1));
    stand_on_ground(c, dog);
}

Outcome new_dog(CPU* c, Turn&) {
    constexpr u32 DOG = 50;                          // a type of unit
    constexpr s16 FLAT = -3840;                      // it grows out of the ground
    const u32 dog = call_game(c, ROUTINE_NEW_PLACED_UNIT, DOG), its_team = team_at(1);
    give_type(c, dog, mem_read32(UNIT_TYPES + 4 * DOG));
    call_game(c, ROUTINE_SET_TEAM, dog, its_team);
    place_dog(c, dog);
    call_game(c, ROUTINE_ADD_MEMBER, its_team, dog);
    set_control(c, dog, unit::BY_COMPUTER);
    unit::colour.set(dog, 0);
    unit::route.set(dog, call_game(c, ROUTINE_NEAREST_ROUTE, dog + unit::POSITION));
    unit::route_place.set(dog, 0);
    unit::lean.set(dog, unit::LEAN_UP, FLAT);
    unit::lean_speed.set(dog, unit::LEAN_UP, 0);
    puffs_at(c, dog + unit::POSITION);
    return DONE;
}

// ---------------------------------------------------------------- which word is which
// In the order the game looks for them. The words lie one after the other from WORDS on (tutorial.h). The game has two more
// commands, for the life of the player's Buddy, that it never comes to: their words (640, 760) begin with the four letters
// by which it knows the one that heals the dog.
struct Command {
    u32 word, letters;
    Outcome (*carry_out)(CPU* c, Turn& turn);
};
constexpr Command COMMANDS[] = {
    {488, WHOLE, open_part},          {496, WHOLE, message},           {500, WHOLE, explain},
    {504, 4, wait},                   {520, 2, branch},                {532, 4, heal_dog},
    {540, WHOLE, clear_points},       {552, 4, go_to},                 {560, 4, full_ammunition},
    {568, WHOLE, set_counter},        {584, WHOLE, choose_pads},       {592, WHOLE, let_a_step_pass},
    {600, WHOLE, supply_crates},      {608, WHOLE, supply_blue_crates}, {620, WHOLE, wind_up_clock},
    {68, WHOLE, give_ammunition},     {628, WHOLE, protect_scenery},
    {648, WHOLE, protect_buddy},      {660, WHOLE, hold_buddy},        {672, WHOLE, hold_everyone},
    {684, WHOLE, new_buddy},          {696, WHOLE, new_vehicle},       {712, WHOLE, choose_buttons},
    {724, WHOLE, buttons_on},         {736, WHOLE, buttons_off},       {748, WHOLE, drop_recipe},
    {772, WHOLE, move_buddy},         {784, WHOLE, put_up_targets},    {800, WHOLE, new_dog},
};
constexpr u32 WORD_LESSON = 0;                       // the next lesson begins: this one is over

}  // namespace

Outcome carry_out(CPU* c, Turn& turn) {
    for (const Command& command : COMMANDS) {
        if (!same_word(c, WORDS + command.word, word(), command.letters)) continue;
        const Outcome outcome = command.carry_out(c, turn);
        if (outcome != NOT_THIS) return outcome;
    }
    if (mem_read8(word()) == ':') return DONE;       // a label
    return same_word(c, WORDS + WORD_LESSON, word(), WHOLE) ? end_lesson(c, turn) : ENOUGH;
}

}  // namespace tutorial
