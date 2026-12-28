// unit_arrive.cpp - the rewrite's units family: a unit's way into the battle. Most are simply there. The first one of a
// player's team may greet (unit_type::GREETS): it hops down onto the ground and dances, and its player steers it only then.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);   // (a unit): if it was launched it is not any more
const u32 ROUTINE_UNIT_IN_VIEW = ra(0x80079E54u);    // (a team) -> its unit that a view follows, 0 none
const u32 ROUTINE_SET_CAMERA = ra(0x800A0AA0u);      // (a view): its camera's distance, on foot or in a vehicle
const u32 ROUTINE_HEIGHT_UNDER = ra(0x800AB6B0u);    // (-> a place) -> the ground's height there
const u32 BATTLE_CLOCK = ra(0x800C048Cu);            // in steps
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 GREETING_VOICE = 31;
constexpr s32 FRAME_OF_VOICE = 6;                    // of its dance
constexpr u32 VIEW_WAITS = 6, DANCE_STEPS = 12;      // steps

void add_flags(const Field<u32>& flags, u32 buddy, u32 more) { flags.set(buddy, flags(buddy) | more); }
void drop_flags(const Field<u32>& flags, u32 buddy, u32 gone) { flags.set(buddy, flags(buddy) & ~gone); }

// It calls out once, as its dance has just begun
void call_out(CPU* c, u32 buddy) {
    const u32 its_clip = unit::clip(buddy, unit::UPPER);
    if (unit::has_shouted(buddy) || !its_clip || !(clip::flags(its_clip) & clip::CELEBRATE)) return;
    if (unit::frame(buddy, unit::UPPER) - (u16)clip::first(its_clip) < FRAME_OF_VOICE) return;
    say(c, buddy, GREETING_VOICE);
    unit::has_shouted.set(buddy, 1);
}

bool greets(u32 buddy) {
    return !unit::vehicle(buddy) && unit_type::flags_68(unit::type(buddy)) & unit_type::GREETS && !setup::tutorial(SETUP) &&
           setup::players(SETUP) != 0;
}

// ---------------------------------------------------------------- the camera meanwhile
// From behind it and above, as in the battle
void look_as_in_battle(CPU* c, u32 watched) {
    constexpr s32 DISTANCE = 4480;
    constexpr u32 ANGLE_SHIFT = 9;                   // from one of camera::VIEWS to an angle
    const u32 its_view = unit::view(watched), its_camera = view::camera(its_view);
    call_game(c, ROUTINE_SET_CAMERA, its_view);
    position::first_half.set(its_camera + camera::FOCUS, position::first_half(watched + unit::POSITION));
    position::second_half.set(its_camera + camera::FOCUS, position::second_half(watched + unit::POSITION));
    camera::back.set(its_camera, DISTANCE);
    camera::up.set(its_camera, -DISTANCE);
    const u32 turn = camera::angle(its_camera) << ANGLE_SHIFT;
    camera::turn.set(its_camera, (s32)turn);
    camera::turn_wanted.set(its_camera, turn);
    follow_in_view(c, its_view, watched);
}

// Its player cannot wait: any button but START, or the stick
bool player_moves(u32 buddy, u32 watched) {
    constexpr u16 ALL_BUT_PAUSE = 0xDFFF;
    const bool presses = unit::state_flags(buddy) & unit::HELPLESS && unit::buttons_pressed(watched) & ALL_BUT_PAUSE;
    return presses || unit::walk_x(watched) || unit::walk_z(watched);
}

void show_arrival(CPU* c, u32 buddy, u32 watched) {
    if (player_moves(buddy, watched)) look_as_in_battle(c, watched);
    else view::wait_steps.set(unit::view(watched), VIEW_WAITS);
}

// ---------------------------------------------------------------- one step after the other
void hop_down(CPU* c, u32 buddy) {
    constexpr s32 ABOVE_GROUND = 256;
    unit::speed_y.set(buddy, (s16)(unit_type::jump(unit::type(buddy)) << 4));
    unit::y.set(buddy, (s16)(call_game(c, ROUTINE_HEIGHT_UNDER, unit::x.at(buddy)) - ABOVE_GROUND));
    if (const s16 facing = team::facing_at_first(unit::team(buddy)); facing >= 0) {
        unit::facing.set(buddy, facing);
        unit::facing_wanted.set(buddy, facing);
    }
    for (u32 part = 0; part < unit::PARTS; part++) unit::busy_next.set(buddy, part, activity::JUMP);
    mind::dances_until.set(buddy + unit::MIND, 0);
    add_flags(unit::state_flags, buddy, unit::HELPLESS);
    add_flags(unit::body_flags, buddy, unit::JUMPED);
    drop_flags(unit::body_flags, buddy, unit::ON_FOOT);
}

bool is_on_ground(CPU* c, u32 buddy) {
    return unit::speed_y(buddy) >= 0 && unit::y(buddy) >= (s32)call_game(c, ROUTINE_HEIGHT_UNDER, unit::x.at(buddy));
}

void set_dance_time(u32 buddy) { mind::dances_until.set(buddy + unit::MIND, mem_read32(BATTLE_CLOCK) + DANCE_STEPS); }

void end_dance(CPU* c, u32 buddy, u32 watched) {
    drop_flags(unit::state_flags, buddy, unit::JUST_BORN | unit::HELPLESS);
    drop_flags(unit::body_flags, buddy, unit::SPUN);
    for (u32 part = 0; part < unit::PARTS; part++) {
        unit::busy.set(buddy, part, 0);
        unit::busy_next.set(buddy, part, 0);
        unit::clip.set(buddy, part, 0);
    }
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    if (watched && mind::dances_until(buddy + unit::MIND) < mem_read32(BATTLE_CLOCK)) give_view_back(c, watched);
}

// -> true: its dance is over
bool dance(CPU* c, u32 buddy, u32 watched, u32 its_dance) {
    const u32 now = unit::clip(buddy, unit::UPPER);
    if (now != its_dance && !mind::dances_until(buddy + unit::MIND)) {
        play_whole_body(buddy, its_dance);
        set_dance_time(buddy);
        return false;
    }
    if (unit::frame(buddy, unit::UPPER) == (u16)clip::last(now)) {
        end_dance(c, buddy, watched);
        return true;
    }
    if (!mind::dances_until(buddy + unit::MIND)) set_dance_time(buddy);
    add_flags(unit::state_flags, buddy, unit::JUST_BORN | unit::HELPLESS);
    add_flags(unit::body_flags, buddy, unit::SPUN);
    return false;
}

void arrive_without_dance(CPU* c, u32 buddy, u32 watched) {
    drop_flags(unit::body_flags, buddy, unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    drop_flags(unit::state_flags, buddy, unit::JUST_BORN);
    if (watched && view::unit(unit::view(watched)) != watched) look_as_in_battle(c, watched);
    drop_flags(unit::state_flags, buddy, unit::HELPLESS);
    add_flags(unit::body_flags, buddy, unit::ON_FOOT);
}

// -> true: it is in the battle
bool greet(CPU* c, u32 buddy) {
    const u32 watched = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(buddy));
    if (watched) show_arrival(c, buddy, watched);
    add_flags(unit::body_flags, buddy, unit::SPUN);
    if (!(unit::state_flags(buddy) & unit::HELPLESS)) {
        hop_down(c, buddy);
        return false;
    }
    if (!is_on_ground(c, buddy)) return false;
    add_flags(unit::body_flags, buddy, unit::ON_FOOT);
    if (const u32 its_dance = find_clip(unit_type::moves(unit::type(buddy)), 0, moveset::CELEBRATE)) return dance(c, buddy, watched, its_dance);
    arrive_without_dance(c, buddy, watched);
    return true;
}

void arrive_at_once(CPU* c, u32 buddy) {
    drop_flags(unit::state_flags, buddy, unit::JUST_BORN | unit::HELPLESS);
    drop_flags(unit::body_flags, buddy, unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    if (const u32 watched = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(buddy))) give_view_back(c, watched);
    say(c, buddy, GREETING_VOICE);
}

}  // namespace

// ENG 800636AC (unit, JUST_BORN): a step of its way into the battle -> 1: it is in it
bool unit_arrive(CPU* c) {
    const u32 buddy = c->r[4];
    call_out(c, buddy);
    const bool all_the_way = greets(buddy);
    if (!all_the_way) arrive_at_once(c, buddy);
    c->r[2] = all_the_way ? greet(c, buddy) : 1;
    return true;
}
