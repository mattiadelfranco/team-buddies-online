// shots_step.cpp - the rewrite, family OURS_SHOTS: the step of a shot that a weapon fired, from its weapon to its end, and
// that end: the explosion, the crater, the sound.
// Some of the game's shots have something of their own here; they are known by their row in the disc's PROJECTILES.BIN.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "shots.h"
#include "region.h"
#include <algorithm>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_RAY = ra(0x8010AC74u);           // (a ray): not 0 while it goes on
const u32 ROUTINE_BURST = ra(0x8010CBE8u);         // (a shot): the shots and the puddle it leaves at its end
const u32 ROUTINE_SHOW_TRAIL = ra(0x80085BF4u);    // (a shot): the smoke behind it, for a type that has some
const u32 ROUTINE_SHOW_END = ra(0x80085A38u);      // (a shot): the flash of its end
const u32 ROUTINE_ENTER_SECTOR = ra(0x80075994u);  // (a thing, 0): it is in the list of the sector it is over now
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);     // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_BURST_OF_LIGHT = ra(0x800871F0u); // (a small effect, how it looks, -> its place, its size, 0)
const u32 ROUTINE_MAKE_CRATER = ra(0x800AC1F0u);   // (-> a place, how wide, how deep, how much it hurts)
const u32 ROUTINE_SOUND = ra(0x8004033Cu);         // (which of a weapon's sounds, -> a place, how loud, the weapon)
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);     // (a body, where its middle comes)
const u32 ROUTINE_POINTS_AT = ra(0x800725A4u);     // (a record, a thing): the record is to hear when the thing ends
// ours, each of them a routine of the game's too
const u32 ROUTINE_TAKE_PLACE = ra(0x80106E34u);
const u32 ROUTINE_MAKE_BLAST = ra(0x8010DF64u);    // (where, whether the battle is to know of it)
const u32 ROUTINE_FOLLOW_VELOCITY = ra(0x8010A1D4u);
const u32 ROUTINE_BURN_FUSE = ra(0x80108BE8u);     // (a shot): 0 when the fuse is over
const u32 ROUTINE_STOP = ra(0x8010A6D8u);
const u32 ROUTINE_GAIN_SPEED = ra(0x8010A050u);
const u32 ROUTINE_MEET_GROUND = ra(0x80108C54u);
const u32 ROUTINE_SEEK = ra(0x801091C0u);
const u32 ROUTINE_STAY_ON_MAP = ra(0x80109E78u);   // (a shot): 0 when it was stopped at the edge
const u32 ROUTINE_PLACE_BODY = ra(0x8010B7E0u);
const u32 ROUTINE_LEAVE_FIRE = ra(0x8010C2E4u);

const u32 SHOTS_LIST = ra(0x801198F8u);
const u32 STEP_NOW = ra(0x800BDF98u);              // the battle's steps so far

// ---- the shots with something of their own
constexpr u32 ARMAGEDDON = 7;                      // the barrel that ends at once
constexpr u32 LIGHT_18 = 18, LIGHT_63 = 63;        // of the pulse rifle and the pulse cannon: they end in a burst of light
constexpr u32 ORB_19 = 19, ORB_42 = 42;            // of the two orb guns: they glow, stronger and weaker
constexpr u32 FIRE_23 = 23, FIRE_61 = 61;          // the fireball and the thunderball

bool is_fire(u32 number) { return number == FIRE_23 || number == FIRE_61; }

// the shots whose smoke is seen even as they fall
bool smokes_to_the_end(u32 number) {
    switch (number) {
    case 9: case 43: case 45: case 46: case 69: case 71: return true;
    default: return false;
    }
}

bool falls(u32 the_shot) { return shot::body_flags(the_shot) & shot::FALLS; }
bool has_type_flag(u32 the_shot, u32 flag) { return shot_type::flags(shot::type(the_shot)) & flag; }
bool goes_on(u32 the_shot) { return shot::state(the_shot) & shot::GOING; }
bool range_is_over(u32 the_shot) { return (shot::state(the_shot) & shot::HAS_RANGE) && shot::range_left(the_shot) <= 0; }

// ---- what is seen of it on its way
void show_orb(CPU* c, u32 orb) {
    constexpr u32 LEAST = 0x504020, FLAME_LOOK = 6, BLUE = 0xC00000;   // colours: blue, green, red
    if (const u32 glow = shot::trail(orb)) {
        const s32 spin = shot::spin(orb);
        const u32 phase = (u32)(spin / 64) & 15;            // 16 colours, from green to blue, again and again
        const u32 green = (255 - phase * 16) / 2;
        seen_effect::colour.set(glow, phase << 20 | green << 8 | LEAST);
        seen_effect::size.set(glow, (u16)((sine(spin * 2) >> 5) + 300));
    }
    const u32 colour = (random_number(c) & 127) << 8 | BLUE;
    const u32 size = (random_number(c) & 63) + 70;
    show_flame(c, shot::place.at(orb, 0), FLAME_LOOK, size, colour, QUARTERED);
}

// ---- its step
// What it goes in this step is taken from its range. out: whether it explodes for that
bool use_up_range(u32 the_shot) {
    if (!(shot::state(the_shot) & shot::HAS_RANGE)) return false;
    shot::range_left.set(the_shot, std::max(shot::range_left(the_shot) - shot::speed(the_shot), 0));
    if (shot::range_left(the_shot) > 0) return false;
    if (has_type_flag(the_shot, shot_type::ENDS_WITH_RANGE)) return true;
    set_flag(shot::body_flags, the_shot, shot::FALLS);
    return false;
}

// One that has lost its thrust and explodes at the end of its range. out: whether it is over; with a fuse it waits for that
bool run_down(u32 the_shot) {
    set_reach(the_shot, blast_reach(shot::type(the_shot)));
    set_flag(shot::body_flags, the_shot, shot::FALLS);
    if (shot::state(the_shot) & shot::HAS_FUSE) {
        set_flag(shot::state, the_shot, shot::GOING);
        return false;
    }
    clear_flag(shot::state, the_shot, shot::GOING);
    return true;
}

// its speed and its direction for this step
void steer(CPU* c, u32 the_shot, u32 kind) {
    if (range_is_over(the_shot)) set_flag(shot::body_flags, the_shot, shot::FALLS);
    if (kind != shot_type::SEEKER) call_game(c, ROUTINE_GAIN_SPEED, the_shot);
    call_game(c, ROUTINE_MEET_GROUND, the_shot);
    if (kind == shot_type::SEEKER) call_game(c, ROUTINE_SEEK, the_shot);
}

// one that touched something and is not over: it is thrown back, or falls where it is
void rebound(CPU* c, u32 the_shot) {
    const s32 bounce = shot_type::bounce(shot::type(the_shot));
    if (bounce) {
        shot::velocity.set(the_shot, 0, (s16)-(bounce * shot::velocity(the_shot, 0) >> 12));
        shot::velocity.set(the_shot, 2, (s16)-(bounce * shot::velocity(the_shot, 2) >> 12));
    } else {
        call_game(c, ROUTINE_STOP, the_shot);
    }
    set_flag(shot::body_flags, the_shot, shot::FALLS);
}

// ---- its end
// Who fired it learns where it ended, and when: the computer aims its next shot by it
void tell_shooter(CPU* c, u32 the_shot) {
    u32 who = shot::owner(the_shot);
    if (!who) return;
    const u32 kind = kind_of_thing(c, who);
    if (kind == KIND_VEHICLE) who = vehicle::gunner(who);
    else if (kind != KIND_UNIT && kind != KIND_SEVEN) return;
    if (!who) return;
    const u32 place_at = shot::place.at(the_shot, 0);      // two words, as everywhere the game copies a place
    mem_write32(who + unit::SHOT_ENDED_AT, mem_read32(place_at));
    mem_write32(who + unit::SHOT_ENDED_AT + 4, mem_read32(place_at + 4));
    unit::shot_ended.set(who, mem_read32(STEP_NOW));
}

void show_ball_of_fire(CPU* c, u32 place_at, u32 number) {
    constexpr u32 RED = 0x0000C0, BRIGHTER = 0x7F7F7F;
    const u32 end_mask = number == FIRE_23 ? QUARTERED : BRIGHTER;
    for (u32 i = 0; i < 4; i++) {
        const u32 colour = (random_number(c) & 127) << 8 | RED;
        for (const u32 look : {4u, 6u}) {
            const u32 size = (random_number(c) & 127) + 120;
            show_flame(c, place_at, look, size, colour, end_mask);
        }
    }
}

void show_end(CPU* c, u32 the_shot, u32 number) {
    const u32 place_at = shot::place.at(the_shot, 0);
    if (is_fire(number)) {
        show_ball_of_fire(c, place_at, number);
    } else if (number == LIGHT_18 || number == LIGHT_63) {
        constexpr u32 LOOK = 6, SIZE = 256;
        const u32 light = call_game(c, ROUTINE_NEW_SPARK);
        call_game(c, ROUTINE_MAKE_BURST_OF_LIGHT, {light, LOOK, place_at, SIZE, 0});
    } else {
        call_game(c, ROUTINE_SHOW_END, the_shot);
    }
}

void sound_of_end(CPU* c, u32 the_shot) {
    constexpr u32 SOUND_OF_HIT = 2, LOUDEST = 4095;
    call_game(c, ROUTINE_SOUND, SOUND_OF_HIT, shot::place.at(the_shot, 0), LOUDEST, shot::weapon(the_shot));
}

// the more damage, the deeper; only the strongest shots hurt with it
void make_crater(CPU* c, u32 the_shot, u32 reach) {
    constexpr u32 STRONG = 15, STRONGEST = 30;
    const u32 damage = shot_type::damage(shot::type(the_shot));
    const u32 depth = damage >= STRONGEST ? 3600 : damage >= STRONG ? 3300 : 3000;
    call_game(c, ROUTINE_MAKE_CRATER, shot::place.at(the_shot, 0), reach, depth, damage >= STRONGEST ? damage * 10 : 0);
}

// a shot of its own (make_blast), which hits all that is within reach in its only step
void make_explosion(CPU* c, u32 the_shot, u32 reach) {
    if (game_list::used(SHOTS_LIST) >= shots_most()) return;
    const u32 blast = call_game(c, ROUTINE_MAKE_BLAST, call_game(c, ROUTINE_TAKE_PLACE), 1);
    if (!blast) return;
    call_method(c, shot::routines(blast), LAUNCH, blast, shot::type(the_shot), shot::owner(the_shot));
    call_game(c, ROUTINE_MOVE_BODY, blast + thing::BODY, shot::place.at(the_shot, 0));
    const bool upgraded = shot::state(the_shot) & shot::UPGRADED;
    set_reach(blast, upgraded ? upgraded_reach(reach) : reach);
    if (upgraded) set_flag(shot::state, blast, shot::UPGRADED);
    for (const auto& field : {shot::place, shot::heading})
        for (u32 word = 0; word < 8; word += 4) mem_write32(field.at(blast, 0) + word, mem_read32(field.at(the_shot, 0) + word));
    if (const u32 locked = shot::locked(the_shot)) {
        shot::locked.set(blast, locked);
        call_game(c, ROUTINE_POINTS_AT, blast, locked);
    }
}

void end_with_all(CPU* c, u32 the_shot, u32 number) {
    call_game(c, ROUTINE_BURST, the_shot);
    tell_shooter(c, the_shot);
    show_end(c, the_shot, number);
    const u32 reach = shot_type::reach(shot::type(the_shot));
    if (reach <= SMALLEST_REACH) {
        sound_of_end(c, the_shot);
    } else {
        if (has_type_flag(the_shot, shot_type::MAKES_CRATER)) make_crater(c, the_shot, reach);
        const bool only_ran_out = range_is_over(the_shot) && has_type_flag(the_shot, shot_type::ENDS_WITH_RANGE);
        if (!only_ran_out) sound_of_end(c, the_shot);
        make_explosion(c, the_shot, reach);
    }
    if (shot_type::kind(shot::type(the_shot)) == shot_type::FUSED) clear_flag(shot::state, the_shot, shot::GOING);
}

}

// GAME 80107B3C: a step of a shot.
// in: the shot. out: not 0 while it goes on
u32 step(CPU* c) {
    constexpr u32 SPENT = 10;                      // so little thrust is none
    const u32 the_shot = c->r[4];
    const u32 type = shot::type(the_shot);
    const u32 kind = shot_type::kind(type), number = shot_type::number(type) & 0xFFFF;
    shot::age.set(the_shot, (u16)(shot::age(the_shot) + 1));
    if (shot_type::beam(type)) return 0;           // it struck as it was fired

    if (is_fire(number)) call_game(c, ROUTINE_LEAVE_FIRE, the_shot);
    else if (number == ORB_19 || number == ORB_42) show_orb(c, the_shot);
    if (kind == shot_type::RAY) {
        clear_flag(shot::body_flags, the_shot, shot::UNKNOWN_10);
        return call_game(c, ROUTINE_RAY, the_shot);
    }

    bool over = kind == shot_type::CLUSTER && falls(the_shot) && shot::velocity(the_shot, 1) > 0;
    if (use_up_range(the_shot)) over = true;
    call_game(c, ROUTINE_FOLLOW_VELOCITY, the_shot);
    constexpr u32 FUSE_AT_WORK = shot::HAS_FUSE | shot::FUSE_BURNS;
    const bool fuse_works = (shot::state(the_shot) & FUSE_AT_WORK) == FUSE_AT_WORK;
    const bool fuse_is_over = fuse_works && !call_game(c, ROUTINE_BURN_FUSE, the_shot);
    if (!goes_on(the_shot)) {
        call_game(c, ROUTINE_STOP, the_shot);
        over = true;
    }
    // one that ran down with a fuse goes on, whatever was found so far
    if (shot::thrust(the_shot) <= SPENT && has_type_flag(the_shot, shot_type::ENDS_WITH_RANGE)) over = run_down(the_shot);
    else steer(c, the_shot, kind);

    const bool on_map = call_game(c, ROUTINE_STAY_ON_MAP, the_shot);
    if (on_map) call_method(c, shot::routines(the_shot), MOVE, the_shot);
    else call_game(c, ROUTINE_PLACE_BODY, the_shot);
    const bool has_hit = call_method(c, shot::routines(the_shot), TOUCHES, the_shot);
    if (fuse_is_over || !goes_on(the_shot)) over = true;
    if (has_hit ? has_type_flag(the_shot, shot_type::ENDS_ON_TOUCH) : !on_map) over = true;

    if (smokes_to_the_end(number) || !falls(the_shot)) call_game(c, ROUTINE_SHOW_TRAIL, the_shot);
    if (number == ARMAGEDDON) over = true;
    call_game(c, ROUTINE_ENTER_SECTOR, the_shot, 0);
    if (over) {
        end_with_all(c, the_shot, number);
        return 0;
    }
    if (has_hit) rebound(c, the_shot);
    return 1;
}

}
