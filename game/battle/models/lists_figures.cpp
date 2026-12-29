// lists_figures.cpp - the figures of a battle, a record for each thing that is drawn as a model
// (game_records.h, figure): which model it is, and for one that moves by itself where its bones are. The places of both, of
// the figures and of the rows of bones, are given out by lists (lists_places.cpp). And the animations that bones move by.
//
// Each routine here stands for one of the game's and leaves the same memory.
#include "game/battle/buddies/buddy_rules.h"
#include "game/battle/memory/lists.h"
#include "game/battle/weapons/shots.h"
#include "figures.h"
#include "game/data/animations.h"
#include "game/recompiled/region.h"

namespace figures {

using lists::forget_rows_of, lists::lay_out_list, lists::take, lists::give_back;

namespace {

const u32 FIGURE_LIST = ra(0x800BD974u);           // game_list
const u32 FIGURES = ra(0x800BE724u);               // -> the figures
const u32 FIGURES_OF_GAME = ra(0x800BD98Cu);       // and where the game keeps its own (model_places.cpp)
constexpr u32 FIGURE_COUNT_OF_GAME = 290;
const u32 BONE_LIST = ra(0x800BE72Cu);             // game_list; the rows of bones are at figures_at()

const u32 ANIMATION_COUNT = ra(0x800BE728u), ANIMATIONS = ra(0x800BFFECu);   // the number of each, by its place

constexpr s16 ONE = 4096;                          // in a matrix

u32 bones_in(u32 animation) { return animation == BUDDY_RULES_ANIMATION ? BUDDY_RULES_BONES : animations::numbered(animation).bones(); }

maths::BoneRest pose_in(u32 animation, u32 bone_number, u16 frame) {
    if (animation == BUDDY_RULES_ANIMATION) return buddy_rules_pose(bone_number, frame);
    const animations::Pose pose = animations::numbered(animation).pose(bone_number, frame);
    return {{pose.angles[0], pose.angles[1], pose.angles[2]}, {pose.place[0], pose.place[1], pose.place[2]}};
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

// ---------------------------------------------------------------- the animations and the poses
void forget_animations() {
    mem_write32(ANIMATION_COUNT, 0);
    for (u32 place = 0; place < ANIMATION_PLACES; place++) mem_write32(ANIMATIONS + place * 4, animations::NONE);
}

u32 animation_count() { return mem_read32(ANIMATION_COUNT); }
u32 animation_at(u32 place) { return mem_read32(ANIMATIONS + place * 4); }

void put_animation(u32 place, u32 animation) {
    mem_write32(ANIMATIONS + place * 4, animation);
    mem_write32(ANIMATION_COUNT, animation_count() + 1);
}

maths::BoneRest pose_of_file(u32 first, u32 second) {
    constexpr s32 LAST_ANGLE = 4095;               // a turn has 4096
    maths::BoneRest pose = maths::bone_rest(first, second);
    for (s32* const angle : {&pose.angles.x, &pose.angles.y, &pose.angles.z}) *angle = -*angle & LAST_ANGLE;
    return pose;
}

void lay_bone(u32 one_bone, const maths::BoneRest& pose) {
    maths::write_matrix(bone::turn.at(one_bone, 0), maths::turning_z_last(pose.angles));
    bone::place.set(one_bone, 0, pose.place.x);
    bone::place.set(one_bone, 1, pose.place.y);
    bone::place.set(one_bone, 2, pose.place.z);
}

void pose_bones(u32 animation, u16 frame, u32 first_bone, u32 bones) {
    const u32 which = bones & ((1u << bones_in(animation)) - 1);
    for (u32 number = 0; which >> number; number++)
        if (which >> number & 1) lay_bone(first_bone + number * bone::SIZE, pose_in(animation, number, frame));
}

void write_pose_of_bone(u32 animation, u16 frame, u32 bone_number, u32 to) {
    constexpr u32 PLACE = 8;
    const maths::BoneRest pose = pose_in(animation, bone_number, frame);
    shots::write_vector(to, pose.angles);
    shots::write_vector(to + PLACE, pose.place);
    for (const u32 vector : {to, to + PLACE}) mem_write16(vector + 6, 1);   // the fourth number of each, which nothing reads
}

} // namespace figures

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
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
void bones_take_pose(CPU* c) { pose_bones(c->r[4], (u16)c->r[5], c->r[6], c->r[7]); }   // ENG 800ADD90
void pose_of_bone(CPU* c) { write_pose_of_bone(c->r[4], (u16)c->r[5], c->r[7], c->r[6]); }   // ENG 800ADED8

} // namespace lists
