// shots_test.cpp - test harness: the cases on which the routines of shots_*.cpp are compared with the game's own
// (routine_test.h). A battle often has no shot in the air, so each case makes one up: three places of the list of shots
// stand for the shot, for its type and for the places and directions a routine is given. All is put back after a case.
#include "region.h"
#include "routine_test.h"
#include "shots.h"

namespace {

constexpr s32 WHOLE_16_MIN = -32768, WHOLE_16_MAX = 32767;
constexpr s32 ONE = 4096;                          // one, for a direction or a share
constexpr u32 FIRST_VECTOR = 0, SECOND_VECTOR = 8, WRITTEN_VECTOR = 16;   // within the third place

u32 place_in_list(u32 number) { return mem_read32(ra(0x8011A690u)) + number * shot::SIZE; }
// the last three: the game takes places from the first on
u32 made_up_shot() { return place_in_list(shots_most() - 3); }
u32 made_up_type() { return place_in_list(shots_most() - 2); }
u32 made_up_vectors() { return place_in_list(shots_most() - 1); }
u32 made_up_model() { return made_up_vectors(); }

// Mostly what a battle has, often one of those the code decides by (nothing, next to nothing), now and then any that fits
s32 any_number(RoutineCase& test, s32 usual) {
    const u32 kind = test.random(8);
    if (kind == 0) return 0;
    if (kind == 1) return test.random_between(-20, 20);
    if (kind == 2) return test.random_between(WHOLE_16_MIN, WHOLE_16_MAX);
    return test.random_between(-usual, usual);
}

void set_vector(RoutineCase& test, u32 address, s32 usual) {
    for (u32 i = 0; i < 3; i++) test.set16(address + i * 2, (u32)any_number(test, usual));
}

void any_type(RoutineCase& test) {
    const u32 type = made_up_type();
    const u32 kind = test.pick({shot_type::RAY, shot_type::STRAIGHT, shot_type::FUSED, shot_type::SEEKER});
    test.set16(type + shot_type::kind.offset - 1, kind << 8);     // a byte, the second of two
    test.set16(type + shot_type::damage.offset, test.random(65536));
    for (const Field<u16>& field : {shot_type::top_speed, shot_type::speed_gain, shot_type::speed_loss, shot_type::bend,
                                    shot_type::reach, shot_type::push})
        test.set16(field.at(type), (u32)any_number(test, 1000));
}

void any_shot(RoutineCase& test) {
    any_type(test);
    const u32 the_shot = made_up_shot();
    test.argument(0, the_shot);
    test.set32(shot::type.at(the_shot), made_up_type());
    set_vector(test, shot::place.at(the_shot, 0), WHOLE_16_MAX);
    set_vector(test, shot::velocity.at(the_shot, 0), 1000);
    set_vector(test, shot::heading.at(the_shot, 0), ONE);
    test.set16(shot::speed.at(the_shot), (u32)any_number(test, 1000));
    test.set32(shot::body_flags.at(the_shot), test.chance(30) ? shot::FALLS : 0);
    test.set32(shot::range_left.at(the_shot), (u32)test.random_between(-2, 40));
    test.set16(shot::fuse_left.at(the_shot), (u32)test.random_between(-1, 3));
    test.set16(shot::thrust.at(the_shot), test.random(3));
    test.set32(shot::drag.at(the_shot), test.chance(20) ? 0 : test.random(ONE));
    test.set32(shot::state.at(the_shot), test.pick({0u, shot::HAS_RANGE, shot::UPGRADED, shot::HAS_RANGE | shot::UPGRADED}));
}

// The game bends the path of a shot without a heading by what is on its stack: ours does not follow it there
void shot_with_heading(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot();
    const u32 along = test.random(3);
    test.set16(shot::heading.at(the_shot, along), (u32)test.random_between(1, ONE) * (test.chance(50) ? 1 : -1));
}

// in: (unused), a vector in two registers, where the answer goes
void vector_in_registers(RoutineCase& test) {
    const u32 x = (u16)any_number(test, ONE), y = (u16)any_number(test, ONE), z = (u16)any_number(test, ONE);
    test.argument(1, x | y << 16);
    test.argument(2, z);
    test.argument(3, made_up_vectors() + WRITTEN_VECTOR);
}

// in: (unused), two directions, where the answer goes
void two_directions(RoutineCase& test) {
    set_vector(test, made_up_vectors() + FIRST_VECTOR, ONE);
    set_vector(test, made_up_vectors() + SECOND_VECTOR, ONE);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, made_up_vectors() + SECOND_VECTOR);
    test.argument(3, made_up_vectors() + WRITTEN_VECTOR);
}

// in: the shot, its direction, its speed
void shot_to_send_off(RoutineCase& test) {
    any_shot(test);
    set_vector(test, made_up_vectors() + FIRST_VECTOR, ONE);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, (u32)any_number(test, 1000));
}

// in: the shot, the place of what it hits, the push to add to
void shot_that_hits(RoutineCase& test) {
    any_shot(test);
    set_vector(test, made_up_vectors() + FIRST_VECTOR, WHOLE_16_MAX);
    set_vector(test, made_up_vectors() + SECOND_VECTOR, 1000);
    test.argument(1, made_up_vectors() + FIRST_VECTOR);
    test.argument(2, made_up_vectors() + SECOND_VECTOR);
}

// ---- how a shot begins and ends

// a Buddy of the battle, or no one
u32 any_shooter(RoutineCase& test) {
    const u32 buddy = units_moved() ? units_at() : ra(0x80110058u);
    return unit::type(buddy) && test.chance(70) ? buddy : 0;
}

// what stands in a place before a shot is made there: whatever the last one left
void any_place(RoutineCase& test) {
    any_shot(test);
    const u32 record = made_up_shot();
    for (const Field<u32>& field : {shot::model, shot::shape, shot::prey, shot::owner, shot::locked, shot::shooter, shot::trail})
        test.set32(field.at(record), test.random(65536));
    test.argument(1, test.random(2));
}

void shot_to_launch(RoutineCase& test) {
    any_shot(test);
    const u32 type = made_up_type();
    test.set16(shot_type::top_speed.at(type), 1 + test.random(1000));
    test.set16(shot_type::drag.at(type), test.random(2 * ONE));
    test.set16(shot_type::range.at(type), (u32)any_number(test, 4000));
    test.set16(shot_type::fuse.at(type), test.random(200));
    test.set32(shot_type::has_fuse.at(type), test.random(2));
    test.set16(shot_type::children.at(type), (u32)test.random_between(-1, 2));
    test.argument(1, type);
    test.argument(2, any_shooter(test));
}

// in: a type, who fires
void weapon_that_fires(RoutineCase& test) {
    shot_to_launch(test);
    test.argument(0, test.chance(10) ? 0 : made_up_type());
    test.argument(1, any_shooter(test));
}

// One the battle does not know of, so that nothing else points at it; with a model or without
void shot_to_end(RoutineCase& test) {
    any_shot(test);
    const u32 the_shot = made_up_shot(), model = made_up_model();
    test.set32(shot::thing.at(the_shot), shot::UNKNOWN);
    test.set32(shot::square.at(the_shot), 0);
    test.set32(shot::trail.at(the_shot), 0);
    test.set16(shot::number.at(the_shot), test.random(shots_most()));
    test.set32(shot::model.at(the_shot), test.chance(50) ? model : 0);
    test.set32(drawn_thing::figure.at(model), 0);
    test.set16(model + 8, test.random(4));         // its number in the list of what is drawn
    test.argument(1, test.random(4));
}

// in: the shot, what ended
void shot_that_forgets(RoutineCase& test) {
    any_shot(test);
    const u32 one = made_up_type(), another = made_up_vectors();
    for (const Field<u32>& field : {shot::prey, shot::owner, shot::locked, shot::shooter})
        test.set32(field.at(made_up_shot()), test.pick({one, another, 0u}));
    test.argument(1, one);
}

// what the battle has at this step
void nothing_to_prepare(RoutineCase&) {}

const RoutineTests tests(OURS_SHOTS, {
    {"damage", ra(0x80108500u), ANSWERS, any_shot},
    {"burn_fuse", ra(0x80108BE8u), ANSWERS, any_shot},
    {"direction", ra(0x80109938u), NO_ANSWER, vector_in_registers},
    {"slow_by_drag", ra(0x80109CC0u), NO_ANSWER, any_shot},
    {"gain_speed", ra(0x8010A050u), NO_ANSWER, any_shot},
    {"lose_speed", ra(0x8010A140u), NO_ANSWER, any_shot},
    {"follow_velocity", ra(0x8010A1D4u), NO_ANSWER, any_shot},
    {"stop", ra(0x8010A6D8u), NO_ANSWER, any_shot},
    {"angles_to_look_along", ra(0x8010A73Cu), NO_ANSWER, vector_in_registers},
    {"bend_path", ra(0x8010A8CCu), NO_ANSWER, shot_with_heading},
    {"square_to_both", ra(0x8010AB3Cu), ANSWERS, two_directions},
    {"send_off", ra(0x8010C12Cu), NO_ANSWER, shot_to_send_off},
    {"add_push", ra(0x8010C194u), NO_ANSWER, shot_that_hits},
    {"take_place", ra(0x80106E34u), ANSWERS, nothing_to_prepare},
    {"make_and_launch", ra(0x80106EA0u), ANSWERS, weapon_that_fires},
    {"step_all", ra(0x80106F58u), NO_ANSWER, nothing_to_prepare},
    {"give_place_back", ra(0x80107024u), NO_ANSWER, shot_to_end},
    {"make", ra(0x8010779Cu), ANSWERS, any_place},
    {"make_unused", ra(0x801077FCu), ANSWERS, any_place},
    {"end", ra(0x80107868u), NO_ANSWER, shot_to_end},
    {"launch", ra(0x80107988u), ANSWERS, shot_to_launch},
    {"forget", ra(0x80109C40u), NO_ANSWER, shot_that_forgets},
    {"leave_battle", ra(0x8010A030u), NO_ANSWER, shot_to_end},
    {"end_blow", ra(0x8010D230u), NO_ANSWER, shot_to_end},
    {"make_blow", ra(0x8010D284u), ANSWERS, any_place},
    {"end_second_blow", ra(0x8010DC90u), NO_ANSWER, shot_to_end},
    {"make_second_blow", ra(0x8010DCE4u), ANSWERS, any_place},
    {"end_third_blow", ra(0x8010DD20u), NO_ANSWER, shot_to_end},
    {"make_third_blow", ra(0x8010DD74u), ANSWERS, any_place},
    {"end_blast", ra(0x8010DF10u), NO_ANSWER, shot_to_end},
    {"make_blast", ra(0x8010DF64u), ANSWERS, any_place},
});

}
