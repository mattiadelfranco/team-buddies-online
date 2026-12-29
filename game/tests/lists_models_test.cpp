// lists_models_test.cpp - test harness: the cases on which the routines of lists_models.cpp and lists_figures.cpp are compared with
// the game's own (routine_test.h). The models are those of the battle; files, names and bones are made up in memory that is
// not in use. What reads the disc is not here: a battle that begins runs it.
#include "game/battle/memory/game_records.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/recompiled/region.h"
#include "routine_test.h"
#include <string>

namespace {

const u32 MODEL_COUNT = ra(0x800C05D4u), MODELS = ra(0x800BE0E4u), MODEL_ROWS = ra(0x800BE56Cu);
constexpr u32 KINDS = 9;
const u32 FIGURE_LIST = ra(0x800BD974u), FIGURES = ra(0x800BE724u), BONE_LIST = ra(0x800BE72Cu);
const u32 PICTURES = ra(0x80049964u), PICTURE_COUNT = ra(0x8004CCD8u);   // named_picture; u8
const u32 SPARE_MEMORY = PORT_RAM + 0xFE000;       // nothing is kept there,
const u32 SPARE_FOR_ANSWER = SPARE_MEMORY + 0x1000;   // nor there

template <class T> void set(RoutineCase& test, const Field<T>& field, u32 record, u32 value) {
    if constexpr (sizeof(T) == 2) test.set16(field.at(record), value);
    else test.set32(field.at(record), value);
}

u32 any_word(RoutineCase& test) { return test.random(65536) << 16 | test.random(65536); }

// ---------------------------------------------------------------- models
u32 any_model_number(RoutineCase& test) {
    std::vector<u32> numbers;
    for (u32 number = 0; number < mem_read16(MODEL_COUNT); number++)
        if (mem_read32(MODELS + number * 4)) numbers.push_back(number);
    if (numbers.empty()) test.skip();
    return numbers.empty() ? 0 : test.pick(numbers);
}
u32 any_model(RoutineCase& test) { return mem_read32(MODELS + any_model_number(test) * 4); }

void write_name(RoutineCase& test, std::string name) {
    name.resize((name.size() / 4 + 1) * 4);
    for (u32 i = 0; i < name.size(); i += 4) {
        u32 word;
        memcpy(&word, &name[i], 4);
        test.set32(SPARE_MEMORY + i, word);
    }
}

// The name of one of the models in small letters or in capitals, and sometimes of none
void any_name(RoutineCase& test) {
    const u32 a_model = any_model(test);
    if (test.skipped()) return;
    std::string name;
    while (name.size() < model::NAME_BYTES && mem_read8(a_model + (u32)name.size())) name += (char)mem_read8(a_model + (u32)name.size());
    if (test.chance(50)) for (char& letter : name) letter = (char)tolower(letter);
    if (test.chance(20)) name += "x";
    else if (test.chance(10)) name = "";
    write_name(test, name);
    if (test.chance(30)) test.set32(MODELS + any_model_number(test) * 4, 0);
    test.argument(0, SPARE_MEMORY);
}

void name_and_answer(RoutineCase& test) {
    any_name(test);
    test.argument(1, SPARE_FOR_ANSWER);
}

void model_to_add(RoutineCase& test) { test.argument(0, any_model(test)); }

// The game's own knows nothing of the number that the port keeps in every part (mesh_part::picture), and leaves the copy with the
// one of the model: that is made the right one beforehand
void with_picture_already(RoutineCase& test, u32 number, u32 picture) {
    const u32 a_model = mem_read32(MODELS + number * 4);
    for (u32 i = 0; i < model::mesh_count(a_model); i++) {
        const u32 its_mesh = model::mesh_at(a_model, i);
        for (u32 part = 0; part < (u32)mesh::part_count(its_mesh); part++)
            set(test, mesh_part::picture, mesh::parts(its_mesh) + part * mesh_part::SIZE, thing_pictures::number_of(picture));
    }
    test.argument(1, picture);
}

void model_to_copy(RoutineCase& test) {
    const u32 a_model = any_model_number(test);
    if (test.skipped()) return;
    test.argument(0, a_model);
    const u32 count = mem_read8(PICTURE_COUNT);
    if (test.chance(20) || !count) return with_picture_already(test, a_model, 0);
    const u32 picture = PICTURES + test.random(count) * named_picture::SIZE;
    if (test.chance(50)) set(test, named_picture::flags, picture, test.random(4));
    if (test.chance(50)) test.set16(named_picture::x.at(picture), test.random(1024));
    if (test.chance(50)) test.set16(named_picture::y.at(picture), test.random(512));
    with_picture_already(test, a_model, picture);
}

void row_to_make(RoutineCase& test) {
    test.argument(0, test.random(KINDS));
    test.argument(1, 1 + test.random(200));
}

// One of the things that have a row, with any model or none
struct ThingInRow { u32 kind, which; };
ThingInRow thing_in_row(RoutineCase& test) {
    std::vector<u32> kinds;
    for (u32 kind = 0; kind < KINDS; kind++)
        if (mem_read32(MODEL_ROWS + kind * 4)) kinds.push_back(kind);
    if (kinds.empty()) {
        test.skip();
        return {};
    }
    const ThingInRow thing{test.pick(kinds), test.random(2)};
    test.set16(mem_read32(MODEL_ROWS + thing.kind * 4) + thing.which * 2, test.chance(10) ? 0xFFFF : any_model_number(test));
    return thing;
}

void row_and_name(RoutineCase& test) {
    any_name(test);
    const ThingInRow thing = thing_in_row(test);
    test.argument(0, thing.kind);
    test.argument(1, thing.which);
    test.argument(2, SPARE_MEMORY);
}

void row_and_colours(RoutineCase& test) {
    const ThingInRow thing = thing_in_row(test);
    test.argument(0, thing.kind);
    test.argument(1, thing.which);
    test.argument(2, test.chance(10) ? any_word(test) : (u32)test.random_between(-5, 5));
}

void mesh_and_colours(RoutineCase& test) {
    const u32 a_model = any_model(test);
    if (test.skipped()) return;
    test.argument(0, model::mesh_at(a_model, test.random(model::mesh_count(a_model))));
    test.argument(1, test.chance(10) ? any_word(test) : (u32)test.random_between(-5, 5));
}

// ---------------------------------------------------------------- figures and bones
void no_argument(RoutineCase&) {}

template <const u32& LIST> void place_to_take(RoutineCase& test) {
    if (game_list::full(LIST)) return test.skip();
    if (test.chance(20)) set(test, game_list::first, LIST, game_list::END);
}

u32 any_in_use(RoutineCase& test, u32 list) {
    std::vector<u32> places;
    for (u32 place = game_list::first(list); place != game_list::END; place = game_list::next(list, place)) places.push_back(place);
    if (places.empty()) test.skip();
    return places.empty() ? 0 : test.pick(places);
}

void any_figure(RoutineCase& test) { test.argument(0, mem_read32(FIGURES) + any_in_use(test, FIGURE_LIST) * figure::SIZE); }
void any_bones(RoutineCase& test) { test.argument(0, figures_at() + any_in_use(test, BONE_LIST) * bone_row::SIZE); }

void figure_and_thing(RoutineCase& test) {
    any_figure(test);
    const ThingInRow thing = thing_in_row(test);
    if (test.chance(20)) test.set32(MODEL_ROWS + thing.kind * 4, 0);
    test.argument(1, thing.kind);
    test.argument(2, thing.which);
}

// ---------------------------------------------------------------- files of poses
void file_to_keep(RoutineCase& test) {
    const u32 words = 1 + test.random(60);
    for (u32 i = 0; i < words; i++) test.set32(SPARE_MEMORY + i * 4, any_word(test));
    if (test.chance(80)) test.set32(SPARE_MEMORY, pose_file::MAGIC);
    test.argument(0, SPARE_MEMORY);
    test.argument(1, words * 4 + (words > 1 ? test.random(4) : 0));
}

struct PoseFile { u32 frames, bones; };
PoseFile any_poses(RoutineCase& test) {
    const PoseFile file{1 + test.random(4), 1 + test.random(bone_row::BONES)};
    const u32 bytes = pose_file::HEAD + file.bones * (pose_file::NAME + file.frames * pose_file::FRAME);
    for (u32 i = 0; i < bytes; i += 4) test.set32(SPARE_MEMORY + i, any_word(test));
    set(test, pose_file::frames, SPARE_MEMORY, file.frames);
    set(test, pose_file::bones, SPARE_MEMORY, file.bones);
    test.argument(0, SPARE_MEMORY);
    test.argument(1, test.random(file.frames));
    test.argument(2, SPARE_FOR_ANSWER);
    return file;
}

void poses_and_bones(RoutineCase& test) {
    any_poses(test);
    test.argument(3, test.chance(50) ? ~0u : test.random(1u << bone_row::BONES));
}

void poses_and_bone(RoutineCase& test) {
    const PoseFile file = any_poses(test);
    test.argument(3, test.random(file.bones));
}

const RoutineTests tests(OURS_LISTS, {
    {"model_add", ra(0x800AD75Cu), ANSWERS, model_to_add},
    {"model_copy", ra(0x800AD51Cu), ANSWERS, model_to_copy},
    {"model_find", ra(0x800AD790u), ANSWERS, name_and_answer},
    {"model_named", ra(0x800AD874u), ANSWERS, any_name},
    {"model_number_named", ra(0x800AD894u), ANSWERS, any_name},
    {"models_make_row", ra(0x800AD8B8u), NO_ANSWER, row_to_make},
    {"models_fill_row", ra(0x800AD934u), NO_ANSWER, row_and_name},
    {"model_change_colours", ra(0x800AD988u), NO_ANSWER, row_and_colours},
    {"mesh_change_colours", ra(0x8009F584u), NO_ANSWER, mesh_and_colours},
    {"figures_begin_program", ra(0x800ADBF4u), NO_ANSWER, no_argument},
    {"bones_begin_program", ra(0x800AE0C4u), NO_ANSWER, no_argument},
    {"figures_make_ready", ra(0x800ADA40u), NO_ANSWER, no_argument},
    {"bones_make_ready", ra(0x800ADF6Cu), NO_ANSWER, no_argument},
    {"figure_new", ra(0x800ADA68u), ANSWERS, place_to_take<FIGURE_LIST>},
    {"figure_end", ra(0x800ADAB0u), NO_ANSWER, any_figure},
    {"figure_set_model", ra(0x800ADAD8u), NO_ANSWER, figure_and_thing},
    {"bones_new", ra(0x800ADF94u), ANSWERS, place_to_take<BONE_LIST>},
    {"bones_end", ra(0x800AE058u), NO_ANSWER, any_bones},
    {"poses_keep", ra(0x800ADC3Cu), ANSWERS, file_to_keep},
    {"bones_take_pose", ra(0x800ADD90u), NO_ANSWER, poses_and_bones},
    {"pose_of_bone", ra(0x800ADED8u), NO_ANSWER, poses_and_bone},
});

}  // namespace
