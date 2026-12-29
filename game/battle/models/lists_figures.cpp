// lists_figures.cpp - the rewrite, family OURS_LISTS: the figures of a battle, a record for each thing that is drawn as a model
// (game_records.h, figure): which model it is, and for one that moves by itself where its bones are. The places of both, of
// the figures and of the rows of bones, are given out by lists (lists_places.cpp). And the files of poses that bones move by.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/lists.h"
#include "game/battle/memory/stack_room.h"
#include "figures.h"
#include "game/recompiled/region.h"

namespace figures {

using lists::forget_rows_of, lists::lay_out_list, lists::take, lists::give_back;

namespace {

const u32 FIGURE_LIST = ra(0x800BD974u);           // game_list
const u32 FIGURES = ra(0x800BE724u);               // -> the figures
const u32 FIGURES_OF_GAME = ra(0x800BD98Cu);       // and where the game keeps its own (model_places.cpp)
constexpr u32 FIGURE_COUNT_OF_GAME = 290;
const u32 BONE_LIST = ra(0x800BE72Cu);             // game_list; the rows of bones are at figures_at()

const u32 POSE_FILES = ra(0x800BE728u);            // how many are kept

const u32 ROUTINE_UNPACK_POSE = ra(0x800B1778u);   // (a pose's two words, -> three angles, -> a position)
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B0E84u);   // (-> three angles, -> the 3 x 3 matrix to make of them)
constexpr u32 POSITION_BYTES = 8;                  // of the angles too
constexpr s16 ONE = 4096;                          // in a matrix
constexpr u32 LAST_ANGLE = 4095;                   // a turn has 4096

// What a file says of a bone in a frame. The files count angles the other way round.
void read_pose(CPU* c, u32 pose, u32 angles, u32 place) {
    call_game(c, ROUTINE_UNPACK_POSE, mem_read32(pose), mem_read32(pose + 4), angles, place);
    for (u32 axis = 0; axis < 3; axis++) mem_write16(angles + axis * 2, (u16)((0u - mem_read16(angles + axis * 2)) & LAST_ANGLE));
}

void at_rest(u32 one_bone) {
    mem_write32(bone::turn.at(one_bone, 0), (u32)ONE);        // two numbers of the matrix at once
    mem_write32(bone::turn.at(one_bone, 2), 0);
    mem_write32(bone::turn.at(one_bone, 4), (u32)ONE);
    mem_write32(bone::turn.at(one_bone, 6), 0);
    bone::turn.set(one_bone, 8, ONE);
}

} // namespace

// ---------------------------------------------------------------- the places
void begin_program_of_figures() {
    forget_rows_of(FIGURE_LIST);
    for (u32 i = 0; i < FIGURE_COUNT_OF_GAME; i++) {
        const u32 one = FIGURES_OF_GAME + i * figure::SIZE;
        figure::model.set(one, 0);
        figure::bones.set(one, 0);
    }
}

void begin_program_of_bones() { forget_rows_of(BONE_LIST); }

void begin_battle_of_figures() {
    lay_out_list(FIGURE_LIST, FIGURE_COUNT_OF_GAME);
    model_places();
}

void begin_battle_of_bones() { lay_out_list(BONE_LIST, figure_places()); }

u32 take_figure() {
    const u32 place = take(FIGURE_LIST), one = mem_read32(FIGURES) + place * figure::SIZE;
    figure::place.set(one, (u16)place);
    return one;
}

void give_back_figure(u32 one) { give_back(FIGURE_LIST, figure::place(one)); }

u32 take_bones() {
    const u32 place = take(BONE_LIST), row = figures_at() + place * bone_row::SIZE;
    bone_row::place.set(row, (u16)place);
    for (u32 number = 0; number < bone_row::BONES; number++) at_rest(row + number * bone::SIZE);
    return row;
}

void give_back_bones(u32 row) { give_back(BONE_LIST, bone_row::place(row)); }

void draw_as(u32 one, u32 kind, u16 which) { figure::model.set(one, model_of(kind, which)); }

// ---------------------------------------------------------------- the poses
u32 keep_poses(u32 file, u32 bytes) {
    if (mem_read32(file) != pose_file::MAGIC) return 0;
    const u32 kept = battle_storage::take(bytes);
    for (u32 i = 0; i < bytes / 4; i++) mem_write32(kept + i * 4, mem_read32(file + i * 4));
    mem_write32(POSE_FILES, mem_read32(POSE_FILES) + 1);
    return kept;
}

void pose_bones(CPU* c, u32 file, u16 frame, u32 first_bone, u32 bones) {
    const u32 which = bones & ((1u << pose_file::bones(file)) - 1);
    const StackRoom room(c, 2 * POSITION_BYTES);   // the two routines below take where the numbers are, not the numbers
    const u32 angles = room.address(), place = room.at(POSITION_BYTES);
    for (u32 number = 0; which >> number; number++) {
        if (!(which >> number & 1)) continue;
        const u32 one_bone = first_bone + number * bone::SIZE;
        read_pose(c, pose_file::frame_at(file, number, frame), angles, place);
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, angles, one_bone);
        for (u32 axis = 0; axis < 3; axis++) bone::place.set(one_bone, axis, (s16)mem_read16(place + axis * 2));
    }
}

void write_pose_of_bone(CPU* c, u32 file, u16 frame, u32 bone_number, u32 to) {
    read_pose(c, pose_file::frame_at(file, bone_number, frame), to, to + POSITION_BYTES);
}

} // namespace figures

// ---------------------------------------------------------------- still called by their addresses (recomp/lists.inc)
namespace lists {

using namespace figures;

void figures_begin_program(CPU*) { begin_program_of_figures(); }   // ENG 800ADBF4
void bones_begin_program(CPU*) { begin_program_of_bones(); }       // ENG 800AE0C4
void figures_make_ready(CPU*) { begin_battle_of_figures(); }       // ENG 800ADA40
void bones_make_ready(CPU*) { begin_battle_of_bones(); }           // ENG 800ADF6C
u32 figure_new(CPU*) { return take_figure(); }                     // ENG 800ADA68
void figure_end(CPU* c) { give_back_figure(c->r[4]); }             // ENG 800ADAB0
u32 bones_new(CPU*) { return take_bones(); }                       // ENG 800ADF94
void bones_end(CPU* c) { give_back_bones(c->r[4]); }               // ENG 800AE058
void figure_set_model(CPU* c) { draw_as(c->r[4], c->r[5], (u16)c->r[6]); }   // ENG 800ADAD8
u32 poses_keep(CPU* c) { return keep_poses(c->r[4], c->r[5]); }    // ENG 800ADC3C
void bones_take_pose(CPU* c) { pose_bones(c, c->r[4], (u16)c->r[5], c->r[6], c->r[7]); }   // ENG 800ADD90
void pose_of_bone(CPU* c) { write_pose_of_bone(c, c->r[4], (u16)c->r[5], c->r[7], c->r[6]); }   // ENG 800ADED8

} // namespace lists
