// shots_step.cpp - the step of a shot that a weapon fired, from its weapon to its end, and
// that end: the explosion, the crater, the sound.
// Some of the game's shots have something of their own here; they are known by their row in the disc's PROJECTILES.BIN,
// and one of a weapon set by the row it is taken for (known_as).
//
// Each routine here stands for one of the game's and leaves the same memory.
#include "game/battle/memory/lists.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/recompiled/region.h"
#include "game/battle/effects/effects.h"
#include "game/battle/physics/physics.h"
#include "game/battle/map/ground.h"
#include "shots.h"
#include <algorithm>

namespace shots {
namespace {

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
void show_orb(u32 orb) {
    constexpr u32 LEAST = 0x504020, BLUE = 0xC00000;                   // colours: blue, green, red
    if (const u32 glow = shot::trail(orb)) {
        const s32 spin = shot::spin(orb);
        const u32 phase = (u32)(spin / 64) & 15;            // 16 colours, from green to blue, again and again
        const u32 green = (255 - phase * 16) / 2;
        seen_effect::colour.set(glow, phase << 20 | green << 8 | LEAST);
        seen_effect::size.set(glow, (u16)((sine(spin * 2) >> 5) + 300));
    }
    const u32 colour = (random_number() & 127) << 8 | BLUE;
    const u32 size = (random_number() & 63) + 70;
    show_flame(shot::place.at(orb, 0), effects::SPLASH, size, colour, QUARTERED);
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
    if (kind != shot_type::SEEKER) gain_speed(the_shot);
    meet_ground(c, the_shot);
    if (kind == shot_type::SEEKER) seek(c, the_shot);
}

// one that touched something and is not over: it is thrown back, or falls where it is
void rebound(u32 the_shot) {
    const s32 bounce = shot_type::bounce(shot::type(the_shot));
    if (bounce) {
        shot::velocity.set(the_shot, 0, (s16)-(bounce * shot::velocity(the_shot, 0) >> 12));
        shot::velocity.set(the_shot, 2, (s16)-(bounce * shot::velocity(the_shot, 2) >> 12));
    } else {
        stop(the_shot);
    }
    set_flag(shot::body_flags, the_shot, shot::FALLS);
}

// A mine that touched something goes back from it and straight down: it is not to hang on the side of a tree
void drop_beside(u32 mine) {
    for (const u32 axis : {0u, 2u}) shot::place.set(mine, axis, shot::last_place(mine, axis));
    place_body(mine);
    set(shot::velocity, mine, {0, std::max<s32>(shot::velocity(mine, 1), 0), 0});
    set_flag(shot::body_flags, mine, shot::FALLS);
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

void show_ball_of_fire(u32 place_at, u32 number) {
    constexpr u32 RED = 0x0000C0, BRIGHTER = 0x7F7F7F;
    const u32 loss_mask = number == FIRE_23 ? QUARTERED : BRIGHTER;
    for (u32 i = 0; i < 4; i++) {
        const u32 colour = (random_number() & 127) << 8 | RED;
        for (const u32 kind : {effects::EVERY_WAY, effects::SPLASH}) {
            const u32 size = (random_number() & 127) + 120;
            show_flame(place_at, kind, size, colour, loss_mask);
        }
    }
}

void show_end(CPU* c, u32 the_shot) {
    const u32 number = known_as(shot::type(the_shot), ShotAspect::END_EFFECT);
    const u32 place_at = shot::place.at(the_shot, 0);
    if (is_fire(number)) {
        show_ball_of_fire(place_at, number);
    } else if (number == LIGHT_18 || number == LIGHT_63) {
        constexpr u32 SIZE = 256;
        effects::make_burst_at(effects::take_small_effect(), effects::SHORT_6, place_at, SIZE, 0);
    } else {
        effects::show_end(c, the_shot);
    }
}

// the more damage, the darker; only the strongest shots leave a hole
void make_crater(u32 the_shot, u32 reach) {
    constexpr u32 STRONG = 15, STRONGEST = 30;
    const u32 damage = shot_type::damage(shot::type(the_shot));
    const s32 dark = damage >= STRONGEST ? 3600 : damage >= STRONG ? 3300 : 3000;
    terrain::make_crater(get(shot::place, the_shot), (s32)reach, dark, damage >= STRONGEST ? (s32)damage * 10 : 0);
}

// a shot of its own (make_blast), which hits all that is within reach in its only step
void make_explosion(CPU* c, u32 the_shot, u32 reach) {
    if (game_list::used(SHOTS_LIST) >= SHOT_COUNT) return;
    const u32 blast = make_blast(c, take_place(), true);
    if (!blast) return;
    launch_blast(blast, shot::type(the_shot), shot::owner(the_shot));
    physics::put_middle_at(blast + thing::BODY, shot::place.at(the_shot, 0));
    const bool upgraded = shot::state(the_shot) & shot::UPGRADED;
    set_reach(blast, upgraded ? upgraded_reach(reach) : reach);
    if (upgraded) set_flag(shot::state, blast, shot::UPGRADED);
    for (const auto& field : {shot::place, shot::heading})
        for (u32 word = 0; word < 8; word += 4) mem_write32(field.at(blast, 0) + word, mem_read32(field.at(the_shot, 0) + word));
    if (const u32 locked = shot::spares(the_shot)) {
        shot::spares.set(blast, locked);
        lists::start_to_watch(blast, locked);
    }
}

}

void explode(CPU* c, u32 the_shot) {
    burst(c, the_shot);
    tell_shooter(c, the_shot);
    show_end(c, the_shot);
    const u32 reach = shot_type::reach(shot::type(the_shot));
    if (reach <= SMALLEST_REACH) {
        play_sound(sounds::HIT, the_shot);
    } else {
        if (has_type_flag(the_shot, shot_type::MAKES_CRATER)) make_crater(the_shot, reach);
        const bool only_ran_out = range_is_over(the_shot) && has_type_flag(the_shot, shot_type::ENDS_WITH_RANGE);
        if (!only_ran_out) play_sound(sounds::HIT, the_shot);
        make_explosion(c, the_shot, reach);
    }
    if (shot_type::kind(shot::type(the_shot)) == shot_type::FUSED) clear_flag(shot::state, the_shot, shot::GOING);
}

// A step of a shot.
bool step(CPU* c, u32 the_shot) {
    constexpr u32 SPENT = 10;                      // so little thrust is none
    const u32 type = shot::type(the_shot);
    const u32 kind = shot_type::kind(type), trail = known_as(type, ShotAspect::TRAIL);
    shot::age.set(the_shot, (u16)(shot::age(the_shot) + 1));
    if (shot_type::beam(type)) return false;           // it struck as it was fired

    if (is_fire(trail)) leave_fire(c, the_shot);
    else if (trail == ORB_19 || trail == ORB_42) show_orb(the_shot);
    if (kind == shot_type::RAY) {
        clear_flag(shot::body_flags, the_shot, shot::SHOWN);
        return step_ray(c, the_shot);
    }

    bool over = kind == shot_type::CLUSTER && falls(the_shot) && shot::velocity(the_shot, 1) > 0;
    if (use_up_range(the_shot)) over = true;
    follow_velocity(the_shot);
    constexpr u32 FUSE_AT_WORK = shot::HAS_FUSE | shot::FUSE_BURNS;
    const bool fuse_works = (shot::state(the_shot) & FUSE_AT_WORK) == FUSE_AT_WORK;
    const bool fuse_is_over = fuse_works && !burn_fuse(the_shot);
    if (!goes_on(the_shot)) {
        stop(the_shot);
        over = true;
    }
    // one that ran down with a fuse goes on, whatever was found so far
    if (shot::thrust(the_shot) <= SPENT && has_type_flag(the_shot, shot_type::ENDS_WITH_RANGE)) over = run_down(the_shot);
    else steer(c, the_shot, kind);

    const bool on_map = stay_on_map(c, the_shot);
    if (on_map) move(c, the_shot);
    else place_body(the_shot);
    const bool has_hit = shot_touches(c, the_shot);
    if (fuse_is_over || !goes_on(the_shot)) over = true;
    if (has_hit ? has_type_flag(the_shot, shot_type::ENDS_ON_TOUCH) : !on_map) over = true;

    if (smokes_to_the_end(trail) || !falls(the_shot)) effects::show_smoke(c, the_shot);
    if (known_as(type, ShotAspect::BEHAVIOUR) == ARMAGEDDON) over = true;
    physics::change_sector(c, the_shot);
    if (over) {
        explode(c, the_shot);
        return false;
    }
    if (has_hit) {
        if (kind == shot_type::MINE) drop_beside(the_shot);
        else rebound(the_shot);
    }
    return true;
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
u32 step(CPU* c) { return step(c, c->r[4]); }  // GAME 80107B3C

}
