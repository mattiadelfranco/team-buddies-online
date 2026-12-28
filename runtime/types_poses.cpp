// types_poses.cpp - the rewrite, family OURS_TYPES: what a type of weapon gets once the models and the moves of a battle are
// loaded: the moves of a Buddy with it in hand, and the colours of its model.
//
// A weapon says one of 14 ways to hold it (weapon_type::hold), and each has a file of moves of its own: how a Buddy shoots,
// holds still and runs with it. Which frames of the file are which move the game's authors wrote in the code.
//
// Each routine here stands for one of the game's (recomp/types.inc) and leaves the same memory.
#include "types.h"

namespace types {
namespace {

const u32 WEAPON_COUNT = ra(0x8011A524u);          // u16: the numbers there are types for
const u32 FIRST_POSES = ra(0x800BCB24u);           // the file of moves of the first way to hold a weapon, by its place in memory

const u32 ROUTINE_NEW_CLIP = ra(0x800961D4u), ROUTINE_NEW_GAIT = ra(0x8009623Cu);   // () -> one that was free
const u32 ROUTINE_FREE_GAIT = ra(0x80096284u);     // (it)
const u32 ROUTINE_SET_COLOURS = ra(0x800AD988u);   // (what kind of model, its number, how many palettes on from the one it has)

// ---------------------------------------------------------------- the moves
struct Frames { s16 first, last; };
struct Run { s16 begin, first, last, end; };       // as gait
struct Moves {
    Frames shoot;
    s16 shot_frame;                                // when the shot leaves
    bool moves_about;                              // or the Buddy stands still with it, and it has no more than its shot
    Run run;
    Frames still;
};
const Moves BY_HOLD[] = {
    {{2, 4}, 2, true, {5, 9, 20, 24}, {0, 1}},
    {{20, 29}, 22, true, {30, 34, 45, 49}, {0, 19}},
    {{20, 39}, 21, true, {40, 44, 55, 59}, {0, 19}},
    {{1, 9}, 2, true, {10, 14, 25, 29}, {0, 1}},
    {{0, 19}, 0, true, {20, 24, 35, 39}, {20, 21}},
    {{10, 19}, 10, true, {20, 24, 35, 39}, {0, 9}},
    {{2, 9}, 2, true, {10, 14, 25, 29}, {0, 1}},
    {{0, 14}, 7, false, {}, {}},
    {{0, 29}, 19, false, {}, {}},
    {{1, 9}, 2, true, {10, 14, 25, 29}, {0, 1}},
    {{1, 6}, 6, true, {15, 19, 30, 34}, {0, 1}},
    {{1, 9}, 4, true, {10, 14, 25, 29}, {0, 1}},
    {{0, 14}, 8, false, {}, {}},
    {{0, 9}, 5, false, {}, {}},
};
constexpr u32 HOLDS = sizeof BY_HOLD / sizeof *BY_HOLD;
constexpr Frames LONGER_SHOT{1, 5};                // of LONGER, which are held the first way
const u32 LONGER[] = {16, 56, 57, 74};
const u32 WITHOUT_MOVES[] = {37, 40, 85, 86, 87};  // these weapons are in nobody's hands

Frames shot_of(u32 type) {
    const u32 hold = weapon_type::hold(type);
    return hold == 0 && is_in(LONGER, weapon::number(type)) ? LONGER_SHOT : BY_HOLD[hold].shoot;
}

void set_frames(u32 its_clip, const Frames& frames) {
    clip::first.set(its_clip, frames.first);
    clip::last.set(its_clip, frames.last);
}

u32 new_clip(CPU* c, u16 poses, u16 flags) {
    const u32 made = call_game(c, ROUTINE_NEW_CLIP);
    clip::poses.set(made, poses);
    clip::flags.set(made, flags);
    clip::next.set(made, 0);
    return made;
}

void set_run(u32 its_gait, u16 poses, const Run& run) {
    gait::poses.set(its_gait, poses);
    gait::begin.set(its_gait, run.begin);
    gait::first.set(its_gait, run.first);
    gait::last.set(its_gait, run.last);
    gait::end.set(its_gait, run.end);
}

void set_moves(CPU* c, u32 type) {
    const u32 hold = weapon_type::hold(type);
    const u16 poses = (u16)(mem_read16(FIRST_POSES) + hold);
    const u32 shoot = new_clip(c, poses, clip::SHOOT), run = call_game(c, ROUTINE_NEW_GAIT);
    gait::next.set(run, 0);
    gait::flags.set(run, gait::WITH_WEAPON | gait::STEPS_OUT);
    weapon_type::shoot.set(type, shoot);
    weapon_type::walk.set(type, run);
    if (hold >= HOLDS) return;

    const Moves& moves = BY_HOLD[hold];
    set_frames(shoot, shot_of(type));
    weapon_type::shot_frame.set(type, moves.shot_frame);
    if (moves.moves_about) {
        set_run(run, poses, moves.run);
        const u32 still = new_clip(c, poses, clip::WITH_WEAPON | clip::IDLE);
        set_frames(still, moves.still);
        clip::next.set(shoot, still);
    } else {
        call_game(c, ROUTINE_FREE_GAIT, run);
        weapon_type::walk.set(type, 0);
    }
}

// ---------------------------------------------------------------- the colours
// Weapons that share a drawing on the disc are told apart by its palettes, which lie one after the other
struct Colours { u32 palette; std::initializer_list<u32> weapons; };
const Colours COLOURS[] = {
    {1, {58, 59, 15, 52, 64, 65, 56, 57}},
    {2, {23, 61, 8, 60, 20, 79, 75, 76}},
    {3, {14, 77, 21, 70, 71, 72, 42}},
    {4, {22, 80}},
    {5, {10, 66}},
    {6, {16, 74, 3, 73}},
    {7, {18, 78, 19, 69}},
    {8, {9}},
};

} // namespace

// GAME 8010341C ()
void set_weapon_moves(CPU* c) {
    for (u32 number = mem_read16(WEAPON_COUNT); number-- > 0;) {
        const u32 type = weapon_type_of(number);
        if (type && weapon_type::model(type) && !is_in(WITHOUT_MOVES, number)) set_moves(c, type);
    }
}

// GAME 801031C4 ()
void set_weapon_colours(CPU* c) {
    constexpr u32 OF_A_WEAPON = 4;                 // the kind of model
    for (const Colours& same : COLOURS)
        for (const u32 weapon : same.weapons) call_game(c, ROUTINE_SET_COLOURS, OF_A_WEAPON, weapon, same.palette);
}

} // namespace types
