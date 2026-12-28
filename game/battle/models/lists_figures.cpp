// lists_figures.cpp - the rewrite, family OURS_LISTS: the figures of a battle, a record for each thing that is drawn as a model
// (game_records.h, figure): which model it is, and for one that moves by itself where its bones are. The places of both, of
// the figures and of the rows of bones, are given out by lists (lists_places.cpp). And the files of poses that bones move by.
//
// Each routine here stands for one of the game's (recomp/lists.inc) and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/recompiled/region.h"

namespace lists {
namespace {

const u32 FIGURE_LIST = ra(0x800BD974u);           // game_list
const u32 FIGURES = ra(0x800BE724u);               // -> the figures
const u32 FIGURES_OF_GAME = ra(0x800BD98Cu);       // and where the game keeps its own (model_places.cpp)
constexpr u32 FIGURE_COUNT_OF_GAME = 290;
const u32 BONE_LIST = ra(0x800BE72Cu);             // game_list; the rows of bones are at figures_at()

const u32 POSE_FILES = ra(0x800BE728u);            // how many are kept
const u32 ROUTINE_TAKE_MEMORY = ra(0x8003D44Cu);   // (bytes, at which end, its name) -> where it is
constexpr u32 FOR_BATTLE = 0;
const u32 NAME_OF_POSES = ra(0x800542B4u);         // a text, by which the game calls what it takes for them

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
// ENG 800ADBF4 (): the game's program begins, there is no figure
void figures_begin_program(CPU*) {
    forget_rows_of(FIGURE_LIST);
    for (u32 i = 0; i < FIGURE_COUNT_OF_GAME; i++) {
        const u32 one = FIGURES_OF_GAME + i * figure::SIZE;
        figure::model.set(one, 0);
        figure::bones.set(one, 0);
    }
}

// ENG 800AE0C4 (): the same for the bones
void bones_begin_program(CPU*) { forget_rows_of(BONE_LIST); }

// ENG 800ADA40 (): a battle is being loaded, all places are free
void figures_make_ready(CPU*) {
    lay_out_list(FIGURE_LIST, FIGURE_COUNT_OF_GAME);
    model_places();
}

// ENG 800ADF6C (): the same for the bones
void bones_make_ready(CPU*) { lay_out_list(BONE_LIST, figure_places()); }

// ENG 800ADA68 () -> a figure of nothing yet: what it had before is still there
u32 figure_new(CPU*) {
    const u32 place = take(FIGURE_LIST), one = mem_read32(FIGURES) + place * figure::SIZE;
    figure::place.set(one, (u16)place);
    return one;
}

// ENG 800ADAB0 (a figure): it is no more
void figure_end(CPU* c) { give_back(FIGURE_LIST, figure::place(c->r[4])); }

// ENG 800ADF94 () -> a row of bones, all at rest; where they are is still what it was
u32 bones_new(CPU*) {
    const u32 place = take(BONE_LIST), row = figures_at() + place * bone_row::SIZE;
    bone_row::place.set(row, (u16)place);
    for (u32 number = 0; number < bone_row::BONES; number++) at_rest(row + number * bone::SIZE);
    return row;
}

// ENG 800AE058 (a row of bones): it is no more
void bones_end(CPU* c) { give_back(BONE_LIST, bone_row::place(c->r[4])); }

// ENG 800ADAD8 (a figure, a kind of thing, which of them): it is drawn as that
void figure_set_model(CPU* c) {
    const u32 one = c->r[4], kind = c->r[5], which = (u16)c->r[6];
    figure::model.set(one, model_of(kind, which));
}

// ---------------------------------------------------------------- the poses
// ENG 800ADC3C (a file as it was read, its bytes) -> where it is kept for the battle; 0: it is no file of poses
u32 poses_keep(CPU* c) {
    const u32 file = c->r[4], bytes = c->r[5];
    if (mem_read32(file) != pose_file::MAGIC) return 0;
    const u32 kept = call_game(c, ROUTINE_TAKE_MEMORY, bytes, FOR_BATTLE, NAME_OF_POSES);
    for (u32 i = 0; i < bytes / 4; i++) mem_write32(kept + i * 4, mem_read32(file + i * 4));
    mem_write32(POSE_FILES, mem_read32(POSE_FILES) + 1);
    return kept;
}

// ENG 800ADD90 (a file of poses, a frame, the first of a row of bones, which bones, a bit each): puts them as that frame has them
void bones_take_pose(CPU* c) {
    const u32 file = c->r[4], frame = (u16)c->r[5], first_bone = c->r[6];
    const u32 which = c->r[7] & ((1u << pose_file::bones(file)) - 1);
    const StackRoom room(c, 2 * POSITION_BYTES);
    const u32 angles = room.address(), place = room.at(POSITION_BYTES);
    for (u32 number = 0; which >> number; number++) {
        if (!(which >> number & 1)) continue;
        const u32 one_bone = first_bone + number * bone::SIZE;
        read_pose(c, pose_file::frame_at(file, number, frame), angles, place);
        call_game(c, ROUTINE_MATRIX_OF_ANGLES, angles, one_bone);
        for (u32 axis = 0; axis < 3; axis++) bone::place.set(one_bone, axis, (s16)mem_read16(place + axis * 2));
    }
}

// ENG 800ADED8 (a file of poses, a frame, where to write three angles and after them a position, a bone): how that frame has it
void pose_of_bone(CPU* c) {
    const u32 file = c->r[4], frame = (u16)c->r[5], answer = c->r[6], number = c->r[7];
    read_pose(c, pose_file::frame_at(file, number, frame), answer, answer + POSITION_BYTES);
}

} // namespace lists
