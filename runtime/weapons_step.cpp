// weapons_step.cpp - the rewrite, family OURS_WEAPONS: what every weapon of the battle does in a step. It counts down to
// its next shot, shoots if it was asked to, keeps its sound going where its owner is and finds where its muzzle is now.
//
// Two waits stand before a shot: `countdown`, set by each shot, and `pause`, set by the last one of a burst. The pause
// begins to run when the countdown is over.
//
// Each routine here stands for one of the game's (recomp/weapons.inc) and leaves the same memory.
#include "weapons.h"

namespace weapons {
using namespace shots;

namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_GIVE_AMMO = ra(0x80077BD4u);    // (a unit or a vehicle, how much)
const u32 ROUTINE_MOVE_SOUND = ra(0x8003E494u);   // (a sound, a place): it is heard from there now
const u32 ROUTINE_ENTER_SECTOR = ra(0x80075994u); // (a thing, 0): it is in the list of the sector it is over now
const u32 ROUTINE_STEP = ra(0x80105518u);         // (a weapon): `step` below. 0: it is to end
const u32 ROUTINE_FIRE = ra(0x80104C8Cu);         // (a weapon): weapons_fire.cpp. 1: it has shot
const u32 ROUTINE_PLACE_MUZZLE = ra(0x80106218u); // (a weapon): weapons_aim.cpp, as the next two
const u32 ROUTINE_PULL_IN = ra(0x80106758u);
const u32 ROUTINE_SHOW_READY = ra(0x80106B44u);

void count_down(const Field<u16>& steps, u32 the_weapon) {
    if (steps(the_weapon)) steps.set(the_weapon, (u16)(steps(the_weapon) - 1));
}

void move_sound(CPU* c, u32 the_weapon) {
    call_game(c, ROUTINE_MOVE_SOUND, weapon::long_sound(the_weapon), weapon::owner(the_weapon) + unit::POSITION);
}

// The Armageddon barrel is not fired. Once it is set off it hums for its countdown, and then shoots by itself.
void step_of_armageddon(CPU* c, u32 the_weapon) {
    const u32 type = weapon::type(the_weapon);
    set_flag(weapon::flags, the_weapon, weapon::SHOWN);
    if (weapon::pause(the_weapon)) return;
    if (weapon::fires(the_weapon)) {
        weapon::long_sound.set(the_weapon, play_sound(c, SOUND_OF_SHOT, the_weapon));
        weapon::fires.set(the_weapon, 0);
        weapon::pause.set(the_weapon, 0);
        weapon::countdown.set(the_weapon, (u16)(weapon_type::between_bursts(type) + weapon_type::between_shots(type)));
    }
    if (weapon::countdown(the_weapon)) {
        count_down(weapon::countdown, the_weapon);
        if (!weapon::countdown(the_weapon)) {
            call_game(c, ROUTINE_GIVE_AMMO, weapon::owner(the_weapon), weapon_type::ammo_a_shot(type));
            call_game(c, ROUTINE_FIRE, the_weapon);
        }
    }
    if (weapon::long_sound(the_weapon)) move_sound(c, the_weapon);
}

// Its long sound follows its owner, and fades once there is no ammunition or it has to wait
void step_of_sound(CPU* c, u32 the_weapon) {
    constexpr s32 SOFTER_IN_A_STEP = 150;
    const u32 sound = weapon::long_sound(the_weapon), owner = weapon::owner(the_weapon);
    if (!sound) return;
    if (weapon::sound_ends(the_weapon)) {
        const s16 loudness = (s16)(played_sound::loudness(sound) - SOFTER_IN_A_STEP);
        if (loudness > 0) {
            played_sound::loudness.set(sound, loudness);
        } else {
            stop_sound(c, the_weapon);
            weapon::sound_ends.set(the_weapon, 0);
            weapon::long_sound.set(the_weapon, 0);
            return;
        }
    }
    move_sound(c, the_weapon);
    if (!owner || !unit::ammo(owner) || weapon::pause(the_weapon)) weapon::sound_ends.set(the_weapon, 1);
}

void step_of_waits(CPU* c, u32 the_weapon) {
    if (!weapon::countdown(the_weapon)) {
        count_down(weapon::pause, the_weapon);
        return;
    }
    count_down(weapon::countdown, the_weapon);
    if (weapon::pause(the_weapon) && !weapon::countdown(the_weapon)) play_sound(c, SOUND_OF_LOADING, the_weapon);
}

bool waits_for_move(u32 the_weapon) { return weapon_type::flags(weapon::type(the_weapon)) & weapon_type::WAITS_FOR_MOVE; }

// Whether who walks with it has come to the frame of its move at which the shot leaves. With the power-up Phreak its moves
// are twice as fast, and so are the weapon's waits; as a frame may then be passed over, the one after it will do.
bool move_has_come_so_far(u32 the_weapon) {
    const u32 owner = weapon::owner(the_weapon);
    const s32 shot_frame = weapon_type::shot_frame(weapon::type(the_weapon));
    const auto is_at = [&](s32 frame) { return unit::frame(owner, unit::UPPER) == frame; };
    if (!has_powerup(owner, toy::PHREAK)) return is_at(shot_frame);
    count_down(weapon::countdown, the_weapon);
    count_down(weapon::pause, the_weapon);
    return is_at(shot_frame) || is_at(shot_frame + 1);
}

// it makes another move by now, and is not about to begin the one it shoots with
bool move_was_dropped(u32 owner) {
    const u32 move = unit::clip(owner, unit::UPPER);
    return move && (clip::flags(move) & clip::SHOOT) != clip::SHOOT && unit::busy_next(owner, unit::UPPER) != activity::SHOOT;
}

void end_burst(CPU* c, u32 the_weapon) {
    const u32 type = weapon::type(the_weapon), owner = weapon::owner(the_weapon);
    if (weapon::shots_of_burst(the_weapon) != weapon_type::burst(type)) return;
    if (unit::ammo(owner) < weapon_type::ammo_a_shot(type)) return;
    weapon::shots_of_burst.set(the_weapon, 0);
    const bool frozen = unit::body_flags(owner) & unit::IN_ICE;
    const u32 pause = weapon_type::between_bursts(type) * (frozen ? 2 : 1);
    weapon::pause.set(the_weapon, powerup_reload(owner, (u16)pause));   // the port's own power-ups
    if (person_of_owner(c, the_weapon) == WALKS && has_powerup(owner, toy::GUN_FRENZY))
        weapon::pause.set(the_weapon, (u16)(weapon::pause(the_weapon) / 2));
}

// on foot it is seen; one on a vehicle is a part of the vehicle's picture
void show_as_owner(CPU* c, u32 the_weapon) {
    if (!weapon::owner(the_weapon)) return;
    const u32 kind = kind_of_owner(c, the_weapon);
    if (kind == KIND_UNIT) set_flag(weapon::flags, the_weapon, weapon::SHOWN);
    else if (kind == KIND_VEHICLE) clear_flag(weapon::flags, the_weapon, weapon::SHOWN);
}

}

// GAME 801030CC: the step of all the weapons of the battle. One that says it is over ends.
void step_all(CPU* c) {
    for (u32 place = game_list::first(LIST); place != game_list::END; place = game_list::next(LIST, place)) {
        const u32 the_weapon = mem_read32(RECORDS_AT) + place * weapon::SIZE;
        if (!call_game(c, ROUTINE_STEP, the_weapon)) call_method(c, weapon::routines(the_weapon), END, the_weapon, END_FOR_GOOD);
    }
}

// GAME 80105518: the step of one.
// in: the weapon. out: 1, it goes on
u32 step(CPU* c) {
    const u32 the_weapon = c->r[4], owner = weapon::owner(the_weapon);
    if (number_of(the_weapon) == ARMAGEDDON_BARREL && owner) {
        step_of_armageddon(c, the_weapon);
        return 1;
    }
    step_of_sound(c, the_weapon);
    step_of_waits(c, the_weapon);

    bool may_leave = true;
    if (owner && person_of_owner(c, the_weapon) == WALKS) {
        may_leave = move_has_come_so_far(the_weapon);
        if (weapon::fires(the_weapon) && waits_for_move(the_weapon) && move_was_dropped(owner)) weapon::fires.set(the_weapon, 0);
    }
    if (weapon::fires(the_weapon) && (may_leave || !waits_for_move(the_weapon)) && call_game(c, ROUTINE_FIRE, the_weapon))
        weapon::fires.set(the_weapon, 0);
    end_burst(c, the_weapon);
    weapon::waits.set(the_weapon, (u16)(weapon::countdown(the_weapon) + weapon::pause(the_weapon)));

    show_as_owner(c, the_weapon);
    call_game(c, ROUTINE_PLACE_MUZZLE, the_weapon);
    call_game(c, ROUTINE_PULL_IN, the_weapon);
    if (weapon::pause(the_weapon) == 1 && number_of(the_weapon) == BOSS_WEAPON) call_game(c, ROUTINE_SHOW_READY, the_weapon);
    call_game(c, ROUTINE_ENTER_SECTOR, the_weapon, 0);
    return 1;
}

}
