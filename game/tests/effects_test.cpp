// effects_test.cpp - test harness: the cases on which the routines of effects_*.cpp are compared with the game's own
// (routine_test.h). The records are made up in memory nothing uses, or are those of the battle where a list is changed.
#include "game/battle/effects/effect_routines.h"
#include "routine_test.h"
#include "game/battle/camera/view_routines.h"
#include "game/battle/effects/effects.h"

using namespace effects;

namespace {

const u32 FREE_MEMORY = PORT_RAM + 0x7A000;          // nothing uses it (0x6000 bytes)
const u32 MADE_UP_EFFECT = FREE_MEMORY, MADE_UP_PLACE = FREE_MEMORY + 0x100, MADE_UP_VECTOR = FREE_MEMORY + 0x110;
const u32 MADE_UP_SHOT = FREE_MEMORY + 0x200, MADE_UP_TYPE = FREE_MEMORY + 0x400;
const u32 MADE_UP_ROW = FREE_MEMORY + 0x500, MADE_UP_SOURCES = FREE_MEMORY + 0x600;
const u32 EFFECT_LIST = ra(0x800BC240u), SMALL_LIST = ra(0x800BC258u), SOURCE_LIST = ra(0x800BC270u);
const u32 EFFECTS_AT = ra(0x800BFF00u), SOURCES_AT = ra(0x800BFEFCu), SOURCE_BYTES = ra(0x800BFF08u);
const u32 CHANCE = ra(0x800BC8C8u), FIRST_FLASH = ra(0x800BC8CCu);
const u32 FIRST_COURSE = ra(0x800BC90Cu);            // the game's own rows for puffs, one after the other
constexpr u32 COURSES = 10, COURSE_BYTES = 24, FLASHES = 3, FLASH_BYTES = 16;

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 1) {
        const u32 at = record + field.offset, even = at & ~1u, other = mem_read8(at ^ 1);
        test.set16(even, at & 1 ? value << 8 | other : other << 8 | (value & 0xFF));
    } else if constexpr (sizeof(T) == 2) test.set16(record + field.offset, value);
    else test.set32(record + field.offset, value);
}

void any_vector(RoutineCase& test, u32 at, s32 most) {
    for (u32 i = 0; i < 3; i++) test.set16(at + i * 2, (u32)test.random_between(-most, most));
    test.set16(at + 6, test.random(0x10000));
}

// Near something of the battle, or mostly where a view looks: much is seen or not made at all by that. On the ground,
// under it or above it
void any_place(RoutineCase& test, u32 at) {
    constexpr u32 BLOCK_WIDE = 4096;
    const std::vector<u32> things = different_things(test, 1);
    if (things.empty()) return;
    const Vector near_it = vector_at(things[0] + thing::BODY + body::POSITION);
    s32 x = near_it.x + test.random_between(-900, 900), z = near_it.z + test.random_between(-900, 900);
    if (view_blocks::any() && test.chance(70)) {
        const u32 block = view_blocks::number_of(test.random(view_blocks::count()));
        x = (s32)(block % MAP_BW * BLOCK_WIDE + test.random(BLOCK_WIDE)) - (s32)MAP_HX;
        z = (s32)(block / MAP_BW * BLOCK_WIDE + test.random(BLOCK_WIDE)) - (s32)MAP_HZ;
    }
    test.set16(at, (u32)x);
    test.set16(at + 2, (u32)(near_it.y + test.random_between(-400, 200)));
    test.set16(at + 4, (u32)z);
    test.set16(at + 6, test.random(0x10000));
}

void any_chance(RoutineCase& test) { test.set32(CHANCE, test.random(~0u)); }

// Nothing is known of the record a routine makes something in
u32 any_record(RoutineCase& test, u32 bytes) {
    for (u32 i = 0; i < bytes; i += 2) test.set16(MADE_UP_EFFECT + i, test.random(0x10000));
    any_chance(test);
    return MADE_UP_EFFECT;
}

void new_one(RoutineCase& test, u32 bytes) {
    test.argument(0, any_record(test, bytes));
    any_place(test, MADE_UP_PLACE);
    test.argument(1, MADE_UP_PLACE);
}

void nothing(RoutineCase&) {}
void how_many_sources(RoutineCase& test) { test.argument(0, test.random(5)); }
void sometimes_full(RoutineCase& test) {
    if (test.chance(30)) set(test, game_list::used, EFFECT_LIST, effects_most());
    if (test.chance(30)) set(test, game_list::used, SMALL_LIST, small_effects_most());
    set(test, game_list::used, SOURCE_LIST, 4);      // the levels have at most so many, and their own are never given back
}

// ---------------------------------------------------------------- the effects

// A row that the record can name: those of the disc
u32 a_course(RoutineCase& test) { return FIRST_COURSE + test.random(COURSES) * COURSE_BYTES; }

void new_puff(RoutineCase& test) {
    new_one(test, seen_effect::SIZE);
    test.argument(2, (u32)test.random_between(-2, 3));
    test.argument(3, a_course(test));
}
void a_puff(RoutineCase& test) {
    const u32 puff = any_record(test, seen_effect::SIZE);
    test.argument(0, puff);
    set(test, puff_effect::course, puff, a_course(test));
    set(test, seen_effect::size, puff, test.random(600));
    set(test, seen_effect::colour, puff, test.random(test.chance(50) ? 0x1000000 : 0x202020));
}

u32 a_flash_course(RoutineCase& test) { return FIRST_FLASH + test.random(FLASHES) * FLASH_BYTES; }
void new_flash(RoutineCase& test) {
    new_one(test, seen_effect::SIZE);
    test.argument(2, test.random(1000));
    test.argument(3, test.random(90));
    test.argument(4, a_flash_course(test));
}
void a_flash(RoutineCase& test) {
    const u32 flash = any_record(test, seen_effect::SIZE);
    test.argument(0, flash);
    set(test, puff_effect::course, flash, a_flash_course(test));
    set(test, puff_effect::age, flash, test.random(20));
}

void new_cloud(RoutineCase& test) {
    new_one(test, seen_effect::SIZE);
    any_vector(test, MADE_UP_VECTOR, 200);
    test.argument(2, test.chance(50) ? 0 : MADE_UP_VECTOR);
    test.argument(3, test.random(15));
    test.argument(4, test.random(600));
    test.argument(5, test.random(90));
    test.argument(6, test.random(0x1000000));
    test.argument(7, test.random(0x303030));
}
void a_cloud(RoutineCase& test) {
    const u32 cloud = any_record(test, seen_effect::SIZE);
    test.argument(0, cloud);
    set(test, cloud_effect::kind, cloud, test.random(15));
    set(test, cloud_effect::age, cloud, test.random(test.chance(70) ? 30 : 200));
    set(test, cloud_effect::lifetime, cloud, test.random(200));
    set(test, cloud_effect::fades_from, cloud, test.random(100));
}

void new_feather(RoutineCase& test) {
    new_one(test, seen_effect::SIZE);
    any_vector(test, MADE_UP_VECTOR, 4096);
    test.argument(2, MADE_UP_VECTOR);
    test.argument(3, test.random(300));
}
void a_feather(RoutineCase& test) {
    const u32 feather = any_record(test, seen_effect::SIZE);
    test.argument(0, feather);
    any_place(test, feather);
    any_vector(test, seen_effect::speed.at(feather, 0), 40);
    set(test, feather_effect::ground, feather, (u32)test.random_between(-900, 200));
}

void new_spark(RoutineCase& test) {
    new_one(test, seen_effect::SIZE);
    any_vector(test, MADE_UP_VECTOR, 200);
    test.argument(2, MADE_UP_VECTOR);
    test.argument(3, test.random(300));
}
void a_spark(RoutineCase& test) {
    const u32 spark = any_record(test, seen_effect::SIZE);
    test.argument(0, spark);
    any_place(test, spark);
    any_vector(test, seen_effect::speed.at(spark, 0), test.chance(50) ? 60 : 500);
    set(test, spark_effect::landed, spark, test.chance(25) ? 1 : 0);
    set(test, spark_effect::ground, spark, (u32)(test.chance(70) ? -4096 : test.random_between(-900, 200)));
    set(test, seen_effect::look, spark, test.chance(70) ? 9 : 5);
    set(test, seen_effect::size, spark, test.random(120));
}

// One that is in its list, for what takes it from there
void one_that_ends(RoutineCase& test) {
    const u32 place = game_list::first(EFFECT_LIST);
    if (place == game_list::END) return test.skip();
    test.argument(0, mem_read32(EFFECTS_AT) + place * seen_effect::SIZE);
    test.argument(1, test.random(4));
}

// ---------------------------------------------------------------- the small effects

// The only one in use: the first of the free places
u32 a_small_one_taken(RoutineCase& test) {
    const u32 place = mem_read16(game_list::free_row(SMALL_LIST));
    set(test, game_list::used, SMALL_LIST, 1);
    set(test, game_list::first, SMALL_LIST, place);
    test.set16(game_list::next_row(SMALL_LIST) + 2 * place, game_list::END);
    test.set16(game_list::previous_row(SMALL_LIST) + 2 * place, game_list::END);
    return place;
}
void one_small_that_ends(RoutineCase& test) {
    const u32 in_use = game_list::first(SMALL_LIST);
    const u32 place = in_use == game_list::END ? a_small_one_taken(test) : in_use;
    test.argument(0, small_effects_at() + place * small_effect::SIZE);
    test.argument(1, test.random(4));
}
void new_mark(RoutineCase& test) {
    new_one(test, small_effect::SIZE);
    test.argument(2, test.random(0x10000));
    test.argument(3, test.random(300));
}
void new_burst(RoutineCase& test) {
    test.argument(0, any_record(test, small_effect::SIZE));
    test.argument(1, test.random(9));
    any_place(test, MADE_UP_PLACE);
    test.argument(2, MADE_UP_PLACE);
    test.argument(3, test.random(3000));
    test.argument(4, test.random(300));
}
void a_burst(RoutineCase& test) {
    const u32 burst = any_record(test, small_effect::SIZE);
    test.argument(0, burst);
    any_place(test, burst);
    set(test, small_effect::look, burst, test.random(9));
    set(test, small_effect::age, burst, test.random(test.chance(60) ? 26 : 55));
    set(test, small_effect::size, burst, test.random(3000));
}
void new_edge_glow(RoutineCase& test) {
    test.argument(0, any_record(test, small_effect::SIZE));
    const s32 far = test.pick({3000, 17000, 32000});
    for (u32 i = 1; i <= 3; i++) test.argument(i, (u32)test.random_between(-far, far));
    test.argument(4, test.random(1000));
}
void new_glow(RoutineCase& test) {
    new_one(test, small_effect::SIZE);
    test.argument(2, test.random(0x20000));
    test.argument(3, test.random(3));
}
void a_glow(RoutineCase& test) {
    test.argument(0, any_record(test, small_effect::SIZE));
    set(test, small_effect::age, MADE_UP_EFFECT, test.random(14));
}
void new_piece(RoutineCase& test) {
    new_one(test, small_effect::SIZE);
    test.argument(2, test.random(0x1000000));
}
void a_piece(RoutineCase& test) {
    const u32 piece = any_record(test, small_effect::SIZE);
    test.argument(0, piece);
    any_place(test, piece);
    if (test.chance(20)) test.set16(piece + 4 * test.random(2), (u32)test.random_between(-32000, 32000));
    any_vector(test, small_effect::speed.at(piece, 0), 200);
    set(test, small_effect::bounces, piece, test.random(4));
}
void new_bolt(RoutineCase& test) {
    new_one(test, small_effect::SIZE);
    any_place(test, MADE_UP_VECTOR);
    test.argument(2, MADE_UP_VECTOR);
    test.argument(3, test.random(400));
    test.argument(4, test.random(9));
    test.argument(5, test.random(2));
}
void a_bolt(RoutineCase& test) {
    const u32 bolt = any_record(test, small_effect::SIZE);
    test.argument(0, bolt);
    any_place(test, small_effect::end.at(bolt, 0));
    set(test, small_effect::look, bolt, test.random(11));
    set(test, small_effect::age, bolt, test.random(24));
}

// ---------------------------------------------------------------- the shows

void any_show(RoutineCase& test) {
    constexpr u32 SHOWS = 22, FIRST_PILE = 10, LAST_PILE = 12;
    const u32 which = test.random(SHOWS + 1);
    any_place(test, MADE_UP_PLACE);
    any_chance(test);
    test.argument(0, which);
    test.argument(1, MADE_UP_PLACE);
    test.argument(2, MADE_UP_VECTOR);
    if (which < FIRST_PILE || which > LAST_PILE) return any_vector(test, MADE_UP_VECTOR, 400);
    // no larger pile: with all places taken the game writes the table of an effect it has not got to address 28, and ours does not
    for (u32 i = 0; i < 3; i++) test.set16(MADE_UP_VECTOR + i * 2, 1 + test.random(2));
    if (test.chance(10)) test.argument(2, 0);
}

// A shot of a type of any number, with the table of a true one: that of a shot or of a blow
const u32 SHOT_ROUTINES = ra(0x800C7F44u), BLOW_ROUTINES = ra(0x800C81E4u);
void any_shot(RoutineCase& test) {
    set(test, shot::routines, MADE_UP_SHOT, test.chance(70) ? SHOT_ROUTINES : BLOW_ROUTINES);
    any_place(test, shot::place.at(MADE_UP_SHOT, 0));
    any_vector(test, shot::velocity.at(MADE_UP_SHOT, 0), 400);
    set(test, shot::type, MADE_UP_SHOT, MADE_UP_TYPE);
    set(test, shot::state, MADE_UP_SHOT, test.random(64));
    set(test, shot_type::number, MADE_UP_TYPE, test.chance(50) ? test.random(90) : test.pick({2u, 7u, 19u, 42u, 52u, 53u, 54u, 83u, 26u, 14u}));
    set(test, shot_type::reach, MADE_UP_TYPE, test.pick({0u, 64u, 65u, 300u, 1500u}));
    set(test, shot_type::flags, MADE_UP_TYPE, test.random(0x400));
    set(test, shot_type::beam, MADE_UP_TYPE, test.chance(20) ? 1 : 0);
    any_chance(test);
}
void a_shot(RoutineCase& test) {
    any_shot(test);
    test.argument(0, MADE_UP_SHOT);
}
void what_is_hit_and_the_shot(RoutineCase& test) {
    any_shot(test);
    test.argument(1, MADE_UP_SHOT);
}

// ---------------------------------------------------------------- the steam

void any_source(RoutineCase& test, u32 source) {
    any_place(test, steam_source::one_end.at(source, 0));
    any_place(test, steam_source::other_end.at(source, 0));
    test.set16(steam_source::drift.at(source, 0), (u32)test.random_between(-4096, 4096));
    test.set16(steam_source::drift.at(source, 1), (u32)test.random_between(-4096, 4096));
    set(test, steam_source::sound, source, 0);
}
void a_source(RoutineCase& test) {
    any_chance(test);
    any_source(test, MADE_UP_SOURCES);
    test.set16(ra(0x8004D8C8u), 1 + test.random(4));
    test.argument(0, MADE_UP_SOURCES);
}

// A line of a level's file, somewhere on the map
void source_to_read(RoutineCase& test) {
    const u32 LINE = MADE_UP_SOURCES + steam_source::SIZE;
    a_source(test);
    for (const auto& end : {steam_in_file::one_x, steam_in_file::one_z, steam_in_file::other_x, steam_in_file::other_z})
        test.set32(LINE + end.offset, (u32)test.random_between(-15000, 15000));
    test.set32(LINE + steam_in_file::drifts_to.offset, test.random(8192));
    test.set32(LINE + steam_in_file::word_20.offset, test.random(65536));
    test.argument(1, LINE);
}

// Up to three sources, in a list made up for them
void all_sources(RoutineCase& test) {
    const u32 how_many = test.random(4);
    any_chance(test);
    test.set32(SOURCES_AT, MADE_UP_SOURCES);
    test.set32(SOURCE_BYTES, steam_source::SIZE);
    set(test, game_list::first, SOURCE_LIST, how_many ? 0 : game_list::END);
    set(test, game_list::next_row, SOURCE_LIST, MADE_UP_ROW);
    for (u32 i = 0; i < how_many; i++) {
        any_source(test, MADE_UP_SOURCES + i * steam_source::SIZE);
        test.set16(MADE_UP_ROW + i * 2, i + 1 < how_many ? i + 1 : game_list::END);
    }
}

// The battle's own effects as they are, some of them about to end
void a_step_of_all(RoutineCase& test) {
    all_sources(test);
    if (test.chance(20)) test.set32(ra(0x800C0460u), 1);
    for (u32 place = game_list::first(EFFECT_LIST); place != game_list::END; place = game_list::next(EFFECT_LIST, place)) {
        const u32 effect = mem_read32(EFFECTS_AT) + place * seen_effect::SIZE;
        if (test.chance(20)) set(test, seen_effect::flags, effect, test.random(4));
        if (test.chance(20)) set(test, seen_effect::colour, effect, 0);
    }
}

const RoutineTests tests("effects", {
    {"prepare", ra(0x80085E60u), effects::prepare, NO_ANSWER, nothing},
    {"lay_out_lists", ra(0x800841DCu), effects::lay_out_lists, ANSWERS, nothing},
    {"take_memory", ra(0x80084214u), effects::take_memory, ANSWERS, nothing},
    {"lay_out_sources", ra(0x800842B8u), effects::lay_out_sources, NO_ANSWER, how_many_sources},
    {"new_effect", ra(0x80084314u), effects::new_effect, ANSWERS, sometimes_full},
    {"new_source", ra(0x8008437Cu), effects::new_source, ANSWERS, sometimes_full},
    {"new_small_effect", ra(0x800843E4u), effects::new_small_effect, ANSWERS, sometimes_full},
    {"free_effect", ra(0x80084440u), effects::free_effect, NO_ANSWER, one_that_ends},
    {"free_small_effect", ra(0x80084490u), effects::free_small_effect, NO_ANSWER, one_small_that_ends},
    {"end_small_effect", ra(0x80087650u), effects::end_small_effect, NO_ANSWER, one_small_that_ends},
    {"step_all", ra(0x800844B8u), effects::step_all, NO_ANSWER, a_step_of_all},
    {"stop_steam_sounds", ra(0x80085C3Cu), effects::stop_steam_sounds, NO_ANSWER, all_sources},
    {"begin_steam_sounds", ra(0x80085CD0u), effects::begin_steam_sounds, NO_ANSWER, all_sources},
    {"step_source", ra(0x80083E58u), effects::step_source, NO_ANSWER, a_source},
    {"read_source", ra(0x80083D5Cu), effects::read_source, ANSWERS, source_to_read},
    {"begin_steam_sound", ra(0x80084130u), effects::begin_steam_sound, NO_ANSWER, a_source},
    {"stop_steam_sound", ra(0x8008410Cu), effects::stop_steam_sound, NO_ANSWER, a_source},
    {"make_puff", ra(0x80085EA8u), effects::make_puff, ANSWERS, new_puff},
    {"step_puff", ra(0x80085FE4u), effects::step_puff, ANSWERS, a_puff},
    {"end_puff", ra(0x80085F90u), effects::end_puff, NO_ANSWER, one_that_ends},
    {"make_flash", ra(0x80086090u), effects::make_flash, ANSWERS, new_flash},
    {"step_flash", ra(0x80086164u), effects::step_flash, ANSWERS, a_flash},
    {"end_flash", ra(0x80086110u), effects::end_flash, NO_ANSWER, one_that_ends},
    {"make_cloud", ra(0x80086228u), effects::make_cloud, ANSWERS, new_cloud},
    {"step_cloud", ra(0x80086B84u), effects::step_cloud, ANSWERS, a_cloud},
    {"end_cloud", ra(0x80086B30u), effects::end_cloud, NO_ANSWER, one_that_ends},
    {"make_feather", ra(0x80086CE0u), effects::make_feather, ANSWERS, new_feather},
    {"step_feather", ra(0x80086E04u), effects::step_feather, ANSWERS, a_feather},
    {"end_feather", ra(0x80086C8Cu), effects::end_feather, NO_ANSWER, one_that_ends},
    {"make_spark", ra(0x80086F1Cu), effects::make_spark, ANSWERS, new_spark},
    {"step_spark", ra(0x80087008u), effects::step_spark, ANSWERS, a_spark},
    {"end_spark", ra(0x80086EC8u), effects::end_spark, NO_ANSWER, one_that_ends},
    {"make_mark", ra(0x80087178u), effects::make_mark, ANSWERS, new_mark},
    {"make_burst", ra(0x800871F0u), effects::make_burst, ANSWERS, new_burst},
    {"step_burst", ra(0x80087684u), effects::step_burst, ANSWERS, a_burst},
    {"make_edge_glow", ra(0x80087264u), effects::make_edge_glow, ANSWERS, new_edge_glow},
    {"make_glow", ra(0x80087474u), effects::make_glow, ANSWERS, new_glow},
    {"step_glow", ra(0x80087B0Cu), effects::step_glow, ANSWERS, a_glow},
    {"make_piece", ra(0x800874C0u), effects::make_piece, ANSWERS, new_piece},
    {"step_piece", ra(0x80087B34u), effects::step_piece, ANSWERS, a_piece},
    {"make_bolt", ra(0x80087574u), effects::make_bolt, ANSWERS, new_bolt},
    {"step_bolt", ra(0x80087CE4u), effects::step_bolt, ANSWERS, a_bolt},
    {"show", ra(0x80084868u), effects::show, NO_ANSWER, any_show},
    {"show_hit", ra(0x8008591Cu), effects::show_hit, NO_ANSWER, what_is_hit_and_the_shot},
    {"show_launch", ra(0x800859A4u), effects::show_launch, NO_ANSWER, a_shot},
    {"show_end", ra(0x80085A38u), effects::show_end, NO_ANSWER, a_shot},
    {"show_smoke", ra(0x80085BF4u), effects::show_smoke, NO_ANSWER, a_shot},
});

}  // namespace
