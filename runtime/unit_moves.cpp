// unit_moves.cpp - the rewrite's units family: the moves of a unit's body. What it is asked to do in a step becomes a clip
// or a walk for the upper part of its body and one for its legs, and their frames go on one at a time.
//
// The frames count in the rules: a move ends when its last frame has been shown, and where the hands are says where the
// crate is. Which frames a move has comes from its clip or gait (game_records.h), which a Buddy pack may have changed.
#include "game_records.h"
#include "units.h"
#include <initializer_list>

// The clip at a place of its category's chain. Where there is none the category's first, or else the first idle move;
// only of the deaths there may be none
u32 find_clip(u32 moves, u32 place, u32 category) {
    u32 found = moveset::chain(moves, category);
    for (; found && place; place--) found = clip::next(found);
    if (place) found = 0;
    if (found || category == moveset::DEATH) return found;
    const u32 first = moveset::chain(moves, category);
    return first ? first : moveset::chain(moves, moveset::IDLE);
}

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800A91BCu);   // (-> a place) -> the ground's height there
const u32 ROUTINE_WEAPON_READY = ra(0x80105A04u);    // (what is in a hand) -> not 0: it could shoot now
const u32 ROUTINE_POSE = ra(0x800ADD90u);            // (a pose file, a frame, -> the first bone's matrix, which bones)
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 POSE_FILES = ra(0x800BFFECu);              // -> each pose file in memory
const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began

// ---------------------------------------------------------------- the game's numbers
constexpr u32 STEPS_TO_IDLE = 126;                   // five seconds with nothing to do, then an idle move
constexpr s16 TOY_PHREAK = 79;                       // the power-up that makes its moves twice as quick

// types of unit that move in their own way
constexpr u32 SUPERBUDDY = 5, OTHER_SUPERBUDDY = 39; // they fly: off the ground they have other gaits
constexpr u32 NINJA = 33, OTHER_NINJA = 37;          // they jump and kick with the whole body
constexpr u32 WALKS_BY_WEAPON = 34;                  // it runs in another way while its weapon could shoot

// the places of clips in their category's chain
constexpr u32 LADEN_LIFTS = 0, LADEN_1_BEGINS = 1, LADEN_2_BEGINS = 3, LADEN_3_BEGINS = 5, LADEN_IN_ARMS = 7;
constexpr u32 LADEN_OVERHEAD = LADEN_3_BEGINS;
constexpr u32 LOOKOUT_LOOKS = 0, LOOKOUT_ENDS = 1;
constexpr u32 JUMP_FROM_GROUND = 0, JUMP_FROM_THING = 1;

// and of gaits
constexpr u32 GAIT_BACKWARDS = 1, GAIT_LADEN = 2, GAIT_FLYING = 6, GAIT_FLYING_LADEN = 7;

constexpr s16 NO_FRAME = -1;

// ---------------------------------------------------------------- finding a move
u32 find_gait(u32 moves, u32 place, u32 sort) {
    u32 found = moveset::gaits(moves, sort);
    for (; found && place; place--) found = gait::next(found);
    return place ? 0 : found;
}

// ---------------------------------------------------------------- giving a part of the body a move
struct Part {                                        // one part of a unit that is given its next move
    CPU* c;
    u32 buddy, part, moves;
    u32 weapon;                                      // the type of what is in its hands, 0 none, or it holds up a unit

    u32 clip_at(u32 place, u32 category) const { return find_clip(moves, place, category); }
};

void set_frames(const Part& p, s16 first, s16 last) {
    unit::frame_first.set(p.buddy, p.part, first);
    unit::frame_last.set(p.buddy, p.part, last);
    unit::frame.set(p.buddy, p.part, first);
}

void show_clip(const Part& p, u32 the_clip) {
    unit::clip.set(p.buddy, p.part, the_clip);
    set_frames(p, clip::first(the_clip), clip::last(the_clip));
}

void play(const Part& p, u32 the_clip) {
    unit::walk.set(p.buddy, p.part, 0);
    show_clip(p, the_clip);
}

void play_backwards(const Part& p, u32 the_clip) {
    unit::walk.set(p.buddy, p.part, 0);
    unit::clip.set(p.buddy, p.part, the_clip);
    set_frames(p, clip::last(the_clip), clip::first(the_clip));
    unit::forwards.set(p.buddy, p.part, 0);
}

// An idle move or a lookout is the whole body's
void idle_with_whole_body(u32 buddy, u32 the_clip) {
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::walk.set(buddy, part, 0);
        unit::clip.set(buddy, part, the_clip);
        unit::frame.set(buddy, part, clip::first(the_clip));
        unit::frame_first.set(buddy, part, clip::first(the_clip));
        unit::frame_last.set(buddy, part, clip::last(the_clip));
        unit::busy.set(buddy, part, activity::IDLE);
    }
}

// The same asked for its next step, `idle` 0: it has no such move and stands as it is
void begin_idle(u32 buddy, u32 idle) {
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::walk.set(buddy, part, 0);
        unit::clip.set(buddy, part, idle);
        unit::busy_next.set(buddy, part, idle ? activity::IDLE : 0);
        unit::frame.set(buddy, part, idle ? clip::first(idle) : NO_FRAME);
        unit::frame_first.set(buddy, part, idle ? clip::first(idle) : 0);
        unit::frame_last.set(buddy, part, idle ? clip::last(idle) : 0);
    }
}

void begin_walk(const Part& p, u32 the_gait) {
    unit::walk.set(p.buddy, p.part, the_gait);
    set_frames(p, gait::begin(the_gait), gait::first(the_gait));
}

void walk_another_round(const Part& p, u32 the_gait) {
    set_frames(p, (s16)(gait::first(the_gait) + 1), (s16)(gait::last(the_gait) - 1));
}

// ---------------------------------------------------------------- what its hands are full with
bool has_arms_full(u32 buddy) { return unit::carries(buddy) || unit::grabbed(buddy); }

u32 clip_of_held_weapon(const Part& p) { return p.weapon ? clip::next(weapon_type::shoot(p.weapon)) : 0; }

void stand_laden(const Part& p) {
    unit::busy_next.set(p.buddy, p.part, activity::STAND_LADEN);
    play(p, p.clip_at(LADEN_IN_ARMS, moveset::LADEN));
}

// With its load up over its head it goes on from the frame it is at, if that is one of this move
void stand_laden_overhead(const Part& p) {
    const u32 the_clip = p.clip_at(LADEN_OVERHEAD, moveset::LADEN);
    const s16 now = unit::frame(p.buddy, p.part), first = clip::first(the_clip), last = clip::last(the_clip);
    unit::walk.set(p.buddy, p.part, 0);
    unit::clip.set(p.buddy, p.part, the_clip);
    set_frames(p, now < first || now > last ? first : now, last);
}

void keep_load_up(const Part& p) {
    if (unit::holds_up(p.buddy)) stand_laden_overhead(p);
    else stand_laden(p);
}

// ---------------------------------------------------------------- nothing asked
void stand_with_weapon(const Part& p) {
    const u32 the_clip = clip_of_held_weapon(p);
    if (!unit::target(p.buddy) && the_clip) {
        play(p, the_clip);
        return;
    }
    unit::walk.set(p.buddy, p.part, 0);
    if (const u32 its_gait = weapon_type::walk(p.weapon)) {   // it stands as it does between two steps
        unit::clip.set(p.buddy, p.part, the_clip);
        set_frames(p, gait::begin(its_gait), gait::begin(its_gait));
        return;
    }
    unit::clip.set(p.buddy, p.part, 0);
    unit::busy.set(p.buddy, p.part, 0);
    set_frames(p, NO_FRAME, NO_FRAME);
}

bool may_idle(u32 buddy) {
    return mem_read32(STEPS_NOW) - unit::last_busy(buddy) >= STEPS_TO_IDLE && !unit::carries(buddy) && !unit::in_hand(buddy) &&
           !unit::vehicle(buddy) && !(unit::state_flags(buddy) & (unit::STUNNED | unit::LOOKS_ABOUT));
}

void stand(const Part& p) {
    if (unit::busy(p.buddy, p.part)) {               // it has just stopped
        unit::last_busy.set(p.buddy, mem_read32(STEPS_NOW));
        unit::busy.set(p.buddy, p.part, 0);
    } else if (may_idle(p.buddy)) {
        call_own(p.c, p.buddy, own_routine::IDLE_MOVE);
    } else {
        unit::walk.set(p.buddy, p.part, 0);
        unit::clip.set(p.buddy, p.part, 0);
        unit::busy_next.set(p.buddy, p.part, 0);
        unit::frame_first.set(p.buddy, p.part, NO_FRAME);
        unit::frame_last.set(p.buddy, p.part, NO_FRAME);
    }
    unit::frame.set(p.buddy, p.part, unit::frame_first(p.buddy, p.part));
}

// Stopped in the middle of a step, some gaits have a last one. (The game gives it no last frame of its own: it keeps the
// one the walk had.)
bool step_out(const Part& p) {
    const u32 its_gait = unit::walk(p.buddy, p.part);
    if (!its_gait || !(gait::flags(its_gait) & gait::STEPS_OUT) || unit::frame(p.buddy, p.part) >= gait::last(its_gait)) return false;
    unit::frame_first.set(p.buddy, p.part, gait::end(its_gait));
    unit::frame.set(p.buddy, p.part, gait::end(its_gait));
    unit::busy_next.set(p.buddy, p.part, activity::RUN);
    return true;
}

void do_nothing(const Part& p) {
    if (step_out(p)) return;
    if (p.part == unit::UPPER && has_arms_full(p.buddy)) stand_laden(p);
    else if (p.part == unit::UPPER && p.weapon) stand_with_weapon(p);
    else stand(p);
}

// ---------------------------------------------------------------- walking
bool flies(CPU* c, u32 buddy) {
    const u32 type = unit_type::number(unit::type(buddy));
    if (type != SUPERBUDDY && type != OTHER_SUPERBUDDY) return false;
    return unit::y(buddy) < (s32)call_game(c, ROUTINE_GROUND_HEIGHT, unit::x.at(buddy));   // up is negative
}

// Its back moves with its hands, or with its legs in one way of running
void share_out_back(u32 buddy) {
    const u32 back = 1u << (unit::back_bone(buddy) & 31);
    const bool with_legs = unit::gait_number(buddy) == unit::LEGS_LEAD_GAIT;
    const u32 upper = unit::bones(buddy, unit::UPPER), legs = unit::bones(buddy, unit::LEGS);
    unit::bones.set(buddy, unit::UPPER, with_legs ? upper & ~back : upper | back);
    unit::bones.set(buddy, unit::LEGS, with_legs ? legs | back : legs & ~back);
}

void run(const Part& p) {
    unit::clip.set(p.buddy, p.part, 0);
    const u32 now = unit::walk(p.buddy, p.part);
    const u32 with_weapon = p.part == unit::UPPER && p.weapon ? weapon_type::walk(p.weapon) : 0;
    if (with_weapon) {
        if (now == with_weapon && unit::frame(p.buddy, p.part) >= gait::first(with_weapon)) walk_another_round(p, with_weapon);
        else begin_walk(p, with_weapon);
        return;
    }
    share_out_back(p.buddy);
    u32 number = unit::gait_number(p.buddy);
    if (flies(p.c, p.buddy)) number = has_arms_full(p.buddy) ? GAIT_FLYING_LADEN : GAIT_FLYING;
    const u32 its_gait = find_gait(p.moves, number, 0);
    if (now == its_gait && unit::busy(p.buddy, p.part) == activity::RUN) walk_another_round(p, its_gait);
    else begin_walk(p, its_gait);
}

// One round after another of a gait that is all there is of this activity
void walk_with(const Part& p, u32 the_gait, u32 the_activity) {
    if (unit::busy(p.buddy, p.part) != the_activity) {
        begin_walk(p, the_gait);
        return;
    }
    unit::walk.set(p.buddy, p.part, the_gait);
    walk_another_round(p, the_gait);
}

void walk_backwards(const Part& p) {
    unit::clip.set(p.buddy, p.part, 0);
    const u32 with_weapon = p.part == unit::UPPER && p.weapon ? weapon_type::walk(p.weapon) : 0;
    if (!with_weapon) {
        walk_with(p, find_gait(p.moves, GAIT_BACKWARDS, 0), activity::BACKWARDS);
        return;
    }
    // The game asks this the wrong way round, running does not: with a weapon each round of a walk backwards begins anew
    const bool walks_otherwise = unit::walk(p.buddy, p.part) != with_weapon;
    if (walks_otherwise && unit::frame(p.buddy, p.part) >= gait::first(with_weapon)) walk_another_round(p, with_weapon);
    else begin_walk(p, with_weapon);
}

void run_laden(const Part& p) {
    unit::clip.set(p.buddy, p.part, 0);
    const u32 number = flies(p.c, p.buddy) ? GAIT_FLYING_LADEN : GAIT_LADEN;
    walk_with(p, find_gait(p.moves, number, 0), activity::RUN_LADEN);
}

// ---------------------------------------------------------------- stepping aside
// One move for both sides, the other way round for the right; with its hands full only its legs make it
void step_left(const Part& p) {
    if (p.part == unit::UPPER && has_arms_full(p.buddy)) keep_load_up(p);
    else if (const u32 held = p.part == unit::UPPER ? clip_of_held_weapon(p) : 0) play(p, held);
    else play(p, p.clip_at(0, moveset::BRAKE));
}

// (With a weapon the game does not clear its walk here, as it does everywhere else.)
void step_right(const Part& p) {
    if (p.part == unit::UPPER && has_arms_full(p.buddy)) keep_load_up(p);
    else if (const u32 held = p.part == unit::UPPER ? clip_of_held_weapon(p) : 0) show_clip(p, held);
    else play_backwards(p, p.clip_at(0, moveset::BRAKE));
}

// ---------------------------------------------------------------- the other activities
bool leaps_with_whole_body(u32 buddy) {
    const u32 type = unit_type::number(unit::type(buddy));
    return type == NINJA || type == OTHER_NINJA;
}

void jump(const Part& p) {
    const u32 held = p.part == unit::UPPER ? clip_of_held_weapon(p) : 0;
    const bool from_thing = unit::body_flags(p.buddy) & unit::ON_THING;
    if (held && !leaps_with_whole_body(p.buddy)) play(p, held);
    else play(p, p.clip_at(from_thing ? JUMP_FROM_THING : JUMP_FROM_GROUND, moveset::JUMP));
}

void stand_with_load(const Part& p) {
    if (p.part == unit::LEGS || !unit::holds_up(p.buddy)) {
        play(p, p.clip_at(LADEN_IN_ARMS, moveset::LADEN));
        return;
    }
    // Meant as in stand_laden_overhead, but the game asks for a frame both before the move and after it, which none is,
    // and then takes the last frame of the legs' move
    const u32 the_clip = p.clip_at(LADEN_OVERHEAD, moveset::LADEN);
    const s16 now = unit::frame(p.buddy, p.part), first = clip::first(the_clip), last = clip::last(the_clip);
    unit::walk.set(p.buddy, p.part, 0);
    unit::clip.set(p.buddy, p.part, the_clip);
    set_frames(p, now < first && now > last ? first : clip::last(unit::clip(p.buddy, unit::LEGS)), last);
}

// Each of these three is two clips, the second when the first has been shown
void move_with_load(const Part& p, u32 which) {
    const u32 begins = which == activity::LADEN_1 ? LADEN_1_BEGINS : which == activity::LADEN_2 ? LADEN_2_BEGINS : LADEN_3_BEGINS;
    u32 the_clip = p.clip_at(begins, moveset::LADEN);
    if (unit::frame(p.buddy, p.part) == clip::last(the_clip)) the_clip = p.clip_at(begins + 1, moveset::LADEN);
    play(p, the_clip);
}

void strike(const Part& p, u32 which) {
    play(p, p.clip_at(which == activity::BLOW_2 ? 1 : which == activity::KICK ? 2 : 0, moveset::KICK));
}

void shoot(const Part& p) {
    if (p.weapon) {
        play(p, weapon_type::shoot(p.weapon));
        return;
    }
    unit::walk.set(p.buddy, p.part, 0);
    unit::clip.set(p.buddy, p.part, 0);
    unit::busy_next.set(p.buddy, p.part, 0);
    unit::frame.set(p.buddy, p.part, unit::frame_first(p.buddy, p.part));
}

void begin_activity(const Part& p, u32 what) {
    switch (what) {
    case 0: case activity::IDLE: do_nothing(p); return;
    case activity::RUN: run(p); return;
    case activity::BACKWARDS: walk_backwards(p); return;
    case activity::TO_LEFT: step_left(p); return;
    case activity::TO_RIGHT: step_right(p); return;
    case activity::JUMP: jump(p); return;
    case activity::LIFT: play(p, p.clip_at(LADEN_LIFTS, moveset::LADEN)); return;
    case activity::STAND_LADEN: stand_with_load(p); return;
    case activity::RUN_LADEN: run_laden(p); return;
    case activity::SHOOT: shoot(p); return;
    }
    if (what & activity::LADEN_MOVES) move_with_load(p, what);
    else if (what & activity::BLOWS) strike(p, what);
    else unit::frame.set(p.buddy, p.part, unit::frame_first(p.buddy, p.part));
}

// ---------------------------------------------------------------- before what is asked
// Some clips go round until something else is asked
bool repeats(u32 buddy, u32 part) {
    const u32 now = unit::clip(buddy, part);
    if (!now || !(clip::flags(now) & clip::REPEATS) || unit::busy_next(buddy, part)) return false;
    if (unit::vehicle(buddy) || unit::state_flags(buddy) & unit::STUNNED) return false;
    unit::frame.set(buddy, part, clip::first(now));
    unit::busy_next.set(buddy, part, unit::busy(buddy, part));
    return true;
}

bool is_on_lookout(u32 the_clip) { return the_clip && clip::flags(the_clip) & clip::LOOKOUT; }

// While its player looks about, so does it: again when it has done so, and once another way at the end
void look_about(const Part& p) {
    const u32 now = unit::clip(p.buddy, p.part), looks = p.clip_at(LOOKOUT_LOOKS, moveset::LOOKOUT);
    unit::last_busy.set(p.buddy, mem_read32(STEPS_NOW));
    const bool has_looked = now == looks && unit::frame(p.buddy, p.part) == unit::frame_last(p.buddy, p.part);
    if (looks && (!is_on_lookout(now) || has_looked)) idle_with_whole_body(p.buddy, looks);
}

void choose_gait_number(CPU* c, u32 buddy) {
    if (unit::grabbed(buddy)) unit::gait_number.set(buddy, unit::HOLDING_GAIT);
    const u32 in_hand = unit::in_hand(buddy);
    if (in_hand && unit_type::number(unit::type(buddy)) == WALKS_BY_WEAPON)
        unit::gait_number.set(buddy, call_game(c, ROUTINE_WEAPON_READY, in_hand) != 0);
}

// The move of one part of it is over, or is cut short: the one for what it is asked to do next
void choose_move(CPU* c, u32 buddy, u32 part) {
    const u32 in_hand = unit::in_hand(buddy);
    const Part p = {c, buddy, part, unit_type::moves(unit::type(buddy)), in_hand && !unit::grabbed(buddy) ? weapon::type(in_hand) : 0};
    unit::forwards.set(buddy, part, 1);
    choose_gait_number(c, buddy);
    if (repeats(buddy, part)) return;
    if (unit::state_flags(buddy) & unit::LOOKS_ABOUT) {
        look_about(p);
        return;
    }
    const u32 now = unit::clip(buddy, part);
    if (is_on_lookout(now) && now == p.clip_at(LOOKOUT_LOOKS, moveset::LOOKOUT)) {
        idle_with_whole_body(buddy, p.clip_at(LOOKOUT_ENDS, moveset::LOOKOUT));
        return;
    }
    begin_activity(p, unit::busy_next(buddy, part));
}

void go_to_next(CPU* c, u32 buddy, u32 part) {
    choose_move(c, buddy, part);
    unit::busy.set(buddy, part, unit::busy_next(buddy, part));
    unit::busy_next.set(buddy, part, 0);
}

// ---------------------------------------------------------------- moves that are cut short
void end_lookout_of_player(CPU* c, u32 buddy) {
    const u32 now = unit::clip(buddy, unit::UPPER);
    if (!now || unit::control(buddy) != unit::BY_PLAYER || !is_on_lookout(now) || unit::state_flags(buddy) & unit::LOOKS_ABOUT) return;
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::frame.set(buddy, part, clip::last(now));
        unit::clip.set(buddy, part, 0);
        unit::busy.set(buddy, part, 0);
    }
    for (u32 part = 0; part < unit::PARTS; part++) choose_move(c, buddy, part);
}

// What it carried is gone: no more moves with it, except the few that end by themselves
void end_laden_moves(CPU* c, u32 buddy) {
    if (has_arms_full(buddy) || unit::busy(buddy, unit::UPPER) & (activity::LIFT | activity::LADEN_MOVES)) return;
    for (u32 part = 0; part < unit::PARTS; part++)
        if (unit::busy(buddy, part) & activity::LADEN) go_to_next(c, buddy, part);
}

// With a weapon and nothing to do its hands stay within the clip that holds it: outside it they start it again
void keep_frame_in_clip(u32 buddy) {
    const u32 now = unit::clip(buddy, unit::UPPER);
    if (unit::busy(buddy, unit::UPPER) || !now) return;
    const s16 first = clip::first(now), last = unit::frame_last(buddy, unit::UPPER);
    const s16 frame = unit::frame(buddy, unit::UPPER);
    if (frame < first || frame > last) unit::frame.set(buddy, unit::UPPER, first);
}

// Its legs run and are not asked to any more: they stop at once, unless they are taking their last step already, and its
// hands with them -> whether they did
bool end_run(CPU* c, u32 buddy) {
    const u32 keeps_running = activity::RUN | activity::ATTACKS_ABOVE;
    if (unit::busy(buddy, unit::LEGS) != activity::RUN || unit::busy_next(buddy, unit::LEGS) & keeps_running) return false;
    if (unit::frame(buddy, unit::LEGS) >= gait::end(unit::walk(buddy, unit::LEGS))) return false;
    go_to_next(c, buddy, unit::LEGS);
    if (unit::busy(buddy, unit::UPPER) != activity::RUN) return true;
    if (unit::busy_next(buddy, unit::UPPER) == activity::RUN) unit::busy_next.set(buddy, unit::UPPER, 0);
    go_to_next(c, buddy, unit::UPPER);
    return true;
}

// Some activities do not wait for the end of the move before them
void begin_what_cannot_wait(CPU* c, u32 buddy) {
    const u32 not_standing = activity::LADEN & ~activity::STAND_LADEN;
    if (!end_run(c, buddy) && unit::busy(buddy, unit::LEGS) == activity::STAND_LADEN && unit::busy_next(buddy, unit::LEGS) & not_standing)
        go_to_next(c, buddy, unit::LEGS);
    if (!(unit::busy(buddy, unit::UPPER) & activity::ATTACKS_ABOVE) && unit::busy_next(buddy, unit::UPPER) & activity::ATTACKS_ABOVE)
        go_to_next(c, buddy, unit::UPPER);
    if (unit::busy(buddy, unit::LEGS) != activity::KICK && unit::busy_next(buddy, unit::LEGS) == activity::KICK)
        go_to_next(c, buddy, unit::LEGS);
}

// ---------------------------------------------------------------- one frame
void take_pose(CPU* c, u32 buddy, u32 part) {
    const u32 its_clip = unit::clip(buddy, part), its_gait = unit::walk(buddy, part);
    if (!unit::bones(buddy, part) || (!its_clip && !its_gait)) return;
    const u32 file = its_clip ? clip::poses(its_clip) : gait::poses(its_gait);
    c->r[6] = figure::bones(unit::skeleton(buddy));
    c->r[7] = unit::bones(buddy, part);
    call_game(c, ROUTINE_POSE, mem_read32(POSE_FILES + 4 * file), (u16)unit::frame(buddy, part));
    unit::last_busy.set(buddy, mem_read32(STEPS_NOW));
}

bool frame_goes_on(u32 buddy, u32 part) {
    const s16 frame = unit::frame(buddy, part), last = unit::frame_last(buddy, part);
    const bool forwards = unit::forwards(buddy, part);
    if (frame == last || forwards != (frame < last)) return false;
    unit::frame.set(buddy, part, (s16)(forwards ? frame + 1 : frame - 1));
    return true;
}

void move_part(CPU* c, u32 buddy, u32 part) {
    take_pose(c, buddy, part);
    if (!frame_goes_on(buddy, part)) go_to_next(c, buddy, part);
    if ((s16)powerup_slot(buddy, TOY_PHREAK) == TOY_PHREAK) frame_goes_on(buddy, part);
}

// ---------------------------------------------------------------- what is asked
// One part is to do this. When it is all that is asked, the other part does it too -> whether it is
bool ask(u32 buddy, u32 part, u32 what, u32 all) {
    unit::busy_next.set(buddy, part, what);
    if (what != all) return false;
    unit::busy_next.set(buddy, part == unit::UPPER ? unit::LEGS : unit::UPPER, what);
    return true;
}

// The first of these bits that is asked, 0 none
u32 first_of(u32 asked, std::initializer_list<u32> bits) {
    for (const u32 bit : bits)
        if (asked & bit) return bit;
    return 0;
}

// -> whether that was all
bool ask_blows(u32 buddy, u32 asked, u32 all) {
    const u32 blow = first_of(asked, {activity::BLOW_1, activity::BLOW_2});
    if (blow && ask(buddy, unit::UPPER, blow, all)) return true;
    if (!(asked & activity::KICK)) return false;
    if (!leaps_with_whole_body(buddy)) return ask(buddy, unit::LEGS, activity::KICK, all);
    unit::busy_next.set(buddy, unit::LEGS, activity::KICK);
    unit::busy_next.set(buddy, unit::UPPER, activity::KICK);
    return false;
}

constexpr u32 ANY_WAY = activity::RUN | activity::BACKWARDS | activity::TO_LEFT | activity::TO_RIGHT;

// Its hands shoot; its legs too unless they have a way to go -> whether that was all
bool ask_shot(u32 buddy, u32 asked) {
    if (!(asked & activity::SHOOT)) return false;
    unit::busy_next.set(buddy, unit::UPPER, activity::SHOOT);
    if (asked & ANY_WAY) return false;
    unit::busy_next.set(buddy, unit::LEGS, activity::SHOOT);
    return true;
}

bool ask_legs(u32 buddy, u32 asked, u32 all) {
    const u32 way = first_of(asked, {activity::RUN, activity::BACKWARDS, activity::TO_LEFT, activity::TO_RIGHT});
    const bool kick_goes_first = way == activity::RUN && unit::busy_next(buddy, unit::LEGS) == activity::KICK;
    if (way && !kick_goes_first && ask(buddy, unit::LEGS, way, all)) return true;
    if (asked & activity::JUMP && ask(buddy, unit::LEGS, activity::JUMP, all)) return true;
    return asked & activity::RUN_LADEN && ask(buddy, unit::LEGS, activity::RUN_LADEN, all);
}

void ask_hands(u32 buddy, u32 asked, u32 all) {
    if (const u32 what = first_of(asked, {activity::LIFT, activity::LADEN_1, activity::LADEN_2, activity::LADEN_3})) {
        ask(buddy, unit::UPPER, what, all);
    } else if (asked == activity::STAND_LADEN) {     // only when nothing else is left
        unit::busy_next.set(buddy, unit::UPPER, activity::STAND_LADEN);
        unit::busy_next.set(buddy, unit::LEGS, activity::STAND_LADEN);
    }
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80095F4C (a kind of unit's moves, a place, a category) -> the clip there
bool unit_find_clip(CPU* c) {
    c->r[2] = find_clip(c->r[4], c->r[5] & 0xFFFF, c->r[6] & 0xFFFF);
    return true;
}

// ENG 80095FC8 (a kind of unit's moves, a place, which of the two sorts) -> the gait there, 0 none
bool unit_find_gait(CPU* c) {
    c->r[2] = find_gait(c->r[4], c->r[5] & 0xFFFF, c->r[6] & 0xFFFF);
    return true;
}

// ENG 8005B5FC (unit, unit::UPPER or LEGS): the move for what that part of it is asked to do next
bool unit_choose_move(CPU* c) {
    choose_move(c, c->r[4], c->r[5] & 0xFF);
    return true;
}

// ENG 8005C614 (unit): one step of its moves: its bones take the pose of the frame, the frame goes on
bool unit_animate(CPU* c) {
    const u32 buddy = c->r[4];
    if (!figure::bones(unit::skeleton(buddy))) return true;
    const u32 in_hand = unit::in_hand(buddy);
    end_lookout_of_player(c, buddy);
    const u32 doing = unit::busy(buddy, unit::UPPER);
    if (in_hand && doing & activity::LADEN) weapon::flags.set(in_hand, weapon::flags(in_hand) & ~weapon::SHOWN);
    end_laden_moves(c, buddy);
    if (in_hand && !(doing & (activity::LADEN | activity::JUMP))) keep_frame_in_clip(buddy);
    begin_what_cannot_wait(c, buddy);
    for (u32 part = 0; part < unit::PARTS; part++) move_part(c, buddy, part);
    return true;
}

// ENG 8005DB3C (unit, activity in 16 bits): what it is to do from this step on, one thing for each part of its body
bool unit_ask_moves(CPU* c) {
    const u32 buddy = c->r[4], all = c->r[5] & 0xFFFF;
    u32 asked = all;
    if (leaps_with_whole_body(buddy) && asked & activity::KICK) asked &= ~(activity::RUN | activity::BACKWARDS);
    if (ask_blows(buddy, asked, all) || ask_shot(buddy, asked) || ask_legs(buddy, asked, all)) return true;
    const u32 seen_to = ANY_WAY | activity::BLOWS | activity::SHOOT | activity::JUMP | activity::RUN_LADEN;
    ask_hands(buddy, asked & ~seen_to, all);
    return true;
}

// ENG 800626C8 (unit): it stands with nothing to do, in the first of its idle moves
bool unit_stand_idle(CPU* c) {
    const u32 buddy = c->r[4];
    begin_idle(buddy, moveset::chain(unit_type::moves(unit::type(buddy)), moveset::IDLE));
    unit::last_busy.set(buddy, mem_read32(STEPS_NOW));
    return true;
}

// ENG 8005CB50 (unit): the same in any of its idle moves; one it is in already goes on, and on foot so does a move that repeats
bool unit_idle_move(CPU* c) {
    const u32 buddy = c->r[4], now = unit::clip(buddy, unit::UPPER);
    if (now && clip::flags(now) & clip::REPEATS && !unit::vehicle(buddy)) return true;
    unit::last_busy.set(buddy, mem_read32(STEPS_NOW));
    for (u32 part = 0; part < unit::PARTS; part++) unit::walk.set(buddy, part, 0);
    if (now && clip::flags(now) & clip::IDLE) return true;

    const u32 moves = unit_type::moves(unit::type(buddy)), number = call_game(c, ROUTINE_RANDOM);
    const u32 idle_moves = moveset::clips(moves, moveset::IDLE);
    begin_idle(buddy, idle_moves ? find_clip(moves, number % idle_moves, moveset::IDLE) : 0);
    return true;
}

// ENG 80059784 (unit): with its load up over its head, its hands are there at once
bool unit_hands_overhead(CPU* c) {
    const u32 buddy = c->r[4], UP = 1;
    if (unit::holds_up(buddy) != UP) return true;
    const u32 the_clip = find_clip(unit_type::moves(unit::type(buddy)), LADEN_OVERHEAD, moveset::LADEN);
    unit::clip.set(buddy, unit::UPPER, the_clip);
    unit::walk.set(buddy, unit::UPPER, 0);
    unit::busy.set(buddy, unit::UPPER, activity::LADEN_3);
    const s16 last = clip::last(the_clip);
    unit::frame.set(buddy, unit::UPPER, last);
    unit::frame_first.set(buddy, unit::UPPER, last);
    unit::frame_last.set(buddy, unit::UPPER, last);
    c->r[6] = figure::bones(unit::skeleton(buddy));
    c->r[7] = unit::bones(buddy, unit::UPPER);
    call_game(c, ROUTINE_POSE, mem_read32(POSE_FILES + 4 * clip::poses(the_clip)), (u16)last);
    return true;
}
