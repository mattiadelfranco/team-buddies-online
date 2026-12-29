// ai_pose.cpp - the goals with which a mind changes how its unit looks (ai.h): a move of its body (sort 242), the gait it runs
// with (243), one of its flags (244) or a mark over its head (10). What each shows is where other orders have their time.
#include "ai.h"

namespace ai {
namespace {

namespace routine {
// the game's routines these call: what each takes, and what it answers
constexpr u32 FIND_CLIP = ra(0x80095F4Cu);          // moveset, a place, a category, 0: the move there
constexpr u32 NEW_EFFECT = ra(0x80084314u);         // (): the record of a new effect, 0 when there are too many
constexpr u32 MAKE_ORDER_MARK = ra(0x8008C87Cu);    // record, team, place, -1, thing, height, order: the mark over it
}

const u32 BATTLE_CLOCK = ra(0x800C048Cu);           // in steps

u32 shown_by(const Job& job) { return order_row::time(goal::order_row(job.of_goal)); }

// ------------------------------------------------------------------ a move
u32 clip_to_play(const Job& job) {
    const u32 moves = unit_type::moves(unit::type(job.buddy));
    const u32 place = shown_by(job) & 0xFFFF, category = shown_by(job) >> 16;
    return call_game(job.c, routine::FIND_CLIP, moves, place, category);
}

// GAME 800E1230: both parts of its body begin it. A part that is in the middle of it already goes on from there
void play(const Job& job) {
    const u32 move = clip_to_play(job);
    const s16 first = clip::first(move), last = clip::last(move);
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::walk.set(job.buddy, part, 0);
        unit::clip.set(job.buddy, part, move);
        const s16 now = unit::frame(job.buddy, part);
        if (now < first || now > last) {
            unit::frame_first.set(job.buddy, part, first);
            unit::frame.set(job.buddy, part, first);
        }
        unit::frame_last.set(job.buddy, part, last);
        unit::busy.set(job.buddy, part, activity::IDLE);
    }
}

// GAME 800E1340: once it is all but at its end, or as soon as the unit moves
bool has_played(const Job& job) {
    const s32 ALL_BUT = 3;                          // frames
    const u32 move = clip_to_play(job);
    const bool plays_it = move == unit::clip(job.buddy, unit::UPPER);
    const bool at_the_end = plays_it && size_of(clip::last(move) - unit::frame(job.buddy, unit::UPPER)) < ALL_BUT;
    if (!at_the_end && !unit::speed_x(job.buddy) && !unit::speed_z(job.buddy)) return false;
    unit::last_busy.set(job.buddy, mem_read32(BATTLE_CLOCK));
    return true;
}

// GAME 800E1314: only with empty hands
bool can_play(const Job& job) { return !what_it_carries(job.c, job.buddy); }

// ------------------------------------------------------------------ its gait and its flags
// GAME 800E1440
void change_gait(const Job& job) { unit::gait_number.set(job.buddy, (u16)shown_by(job)); }

// GAME 800E2A4C: some of its flags change over: off if any of them was on
void change_flags(const Job& job) {
    const u32 flags = unit::state_flags(job.buddy), changed = shown_by(job);
    unit::state_flags.set(job.buddy, flags & changed ? flags & ~changed : flags | changed);
}

// GAME 800E2AB8
bool has_enemy(const Job& job) { return job.enemy != 0; }

// ------------------------------------------------------------------ a mark
// GAME 800E2B1C: one at a time
void show_mark(const Job& job) {
    if (unit::bubble(job.buddy)) return;
    const u32 HEIGHT = 256, NO_TEAM = 0, UNKNOWN_MINUS_1 = ~0u;
    const u32 sign = 0 - shown_by(job);             // below 0: a sign, not an order
    const u32 made = call_game(job.c, routine::NEW_EFFECT);
    call_game(job.c, routine::MAKE_ORDER_MARK, {made, NO_TEAM, place_of(job.buddy), UNKNOWN_MINUS_1, job.buddy, HEIGHT, sign});
}

} // namespace

// GAME 800E1204
void play_begin(CPU*, u32 made, u32 order, u32 of_mind) {
    const s16 THOUGHTS = 75;
    goal_begin(made, order, of_mind);
    goal::time.set(made, THOUGHTS);
}

} // namespace ai

// ------------------------------------------------------------------ still called by their addresses (recomp/ai.inc)
using namespace ai;

void ai_play_begin(CPU* c) { play_begin(c, c->r[4], c->r[5], c->r[6]); }       // GAME 800E1204
u32 ai_play_act(CPU* c) { return always_done(Job{c, c->r[4]}, play); }         // GAME 800E1230
u32 ai_play_is_done(CPU* c) { return has_played({c, c->r[4]}); }               // GAME 800E1340
u32 ai_play_is_possible(CPU* c) { return can_play({c, c->r[4]}); }             // GAME 800E1314
u32 ai_gait_act(CPU* c) { return over_at_once({c, c->r[4]}, change_gait); }    // GAME 800E1440
u32 ai_flags_act(CPU* c) { return over_at_once({c, c->r[4]}, change_flags); }  // GAME 800E2A4C
u32 ai_flags_is_possible(CPU* c) { return has_enemy({c, c->r[4]}); }           // GAME 800E2AB8
u32 ai_mark_act(CPU* c) { return over_at_once({c, c->r[4]}, show_mark); }      // GAME 800E2B1C
