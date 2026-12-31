// species_buddies.cpp - what cyborgs, ninjas, medics and the Buddies that sneak do in a way
// of their own. All the rest they do as a plain Buddy.
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/models/figures.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/teams/teams.h"
#include "species.h"

namespace species {
namespace {


constexpr shots::BlowSort NINJAS_BLOW = shots::BlowSort::SECOND, MEDICS_BLOW = shots::BlowSort::THIRD;
constexpr u32 MEDIC_OF_A_TEAM = 3;                    // the type; the other medics are the story's

// A blow of a kind that the battle always has a place for: how many shots there are does not count
void throw_own_blow(CPU* c, u32 one, shots::BlowSort sort, u32 bone, u32 its_part) {
    const u32 blow = shots::make_blow(c, shots::take_place(), true, sort);
    if (blow) shots::strike(c, blow, one, bone, (s16)its_part);
}

// Where a flash begins or ends: so far from a place, one random way along x, along z,
Flat scattered() {
    const Flat way = direction_at(random_number());
    return {(way.x >> 5) + (way.x >> 6), (way.z >> 5) + (way.z >> 6)};    // up to 192: more than a third of a square
}

// ---------------------------------------------------------------- a cyborg arrives
// Flashes rise around it while its first move goes on
void flash_as_it_forms(CPU* c, u32 cyborg) {
    constexpr s32 STEPS_WITH_FLASHES = 32, ONE_FLASH_IN = 4, RISES = 8;    // steps, steps, and how far up in each
    constexpr u32 SIZE = 75, LOOK = effects::JUMPS_2;
    const s32 step = unit::frame(cyborg, unit::UPPER) - unit::frame_first(cyborg, unit::UPPER);
    if ((step & (ONE_FLASH_IN - 1)) != 1 || step >= STEPS_WITH_FLASHES) return;
    const StackRoom room(c, 2 * position::SIZE);
    const u32 from = room.address(), to = room.at(position::SIZE);
    shots::copy_place(from, cyborg + unit::POSITION);
    shots::copy_place(to, cyborg + unit::POSITION);
    const Flat aside = scattered();
    position::x.set(to, (s16)(position::x(to) + aside.x));
    position::z.set(to, (s16)(position::z(to) + aside.z));
    for (const u32 end : {from, to}) position::y.set(end, (s16)(position::y(end) - step * RISES));
    show_spark(from, to, SIZE, LOOK);
}

}  // namespace

void view_goes_back(CPU* c, u32 followed) {
    constexpr s32 FAR_BEHIND = 4480, FAR_ABOVE = -4480;
    constexpr u32 VIEW_APART = 512;                   // the angle between two of camera::VIEWS
    const u32 its_view = unit::view(followed);
    give_view_back(c, followed);
    const u32 its_camera = view::camera(its_view);
    shots::copy_place(its_camera + camera::FOCUS, followed + unit::POSITION);
    camera::back.set(its_camera, FAR_BEHIND);
    camera::up.set(its_camera, FAR_ABOVE);
    camera::turn.set(its_camera, (s32)(camera::angle(its_camera) * VIEW_APART));
    camera::turn_wanted.set(its_camera, camera::angle(its_camera) * VIEW_APART);
}

void view_goes_back_from(CPU* c, u32 arrived, u32 followed) {
    if (view::unit(unit::view(followed)) == arrived) view_goes_back(c, followed);
}

// The view of its team, if it showed it arriving, goes back to whom the player steers
static void view_leaves_arrived(CPU* c, u32 arrived) {
    if (const u32 followed = teams::member_in_view(unit::team(arrived))) view_goes_back_from(c, arrived, followed);
}

// It forms out of flashes. The game means to shake the view once it is there, but only while it is still helpless, which it
// no longer is: that never happens, and is left out here
bool cyborg_arrive(CPU* c, u32 cyborg) {
    if (unit_arrive(c, cyborg)) {
        view_leaves_arrived(c, cyborg);
        return true;
    }
    set_flag(unit::state_flags, cyborg, unit::JUST_BORN | unit::HELPLESS);
    set_flag(unit::body_flags, cyborg, unit::SPUN);
    flash_as_it_forms(c, cyborg);
    return false;
}

// With little life left it gives off flashes, the larger the less it has.
// With more, the game forgets that it was just hurt instead of when the last flash was: that count goes on where it was
void cyborg_hurt_step(CPU* c, u32 cyborg) {
    constexpr s32 LITTLE_LIFE = 100;
    constexpr u16 STEPS_BETWEEN = 8;
    constexpr s32 LARGEST = 31, HEIGHT_MASK = 0xFF;
    constexpr u32 LOOK = effects::JUMPS_2;
    const s32 left = life_left(cyborg);
    if (left >= LITTLE_LIFE) return unit::hurt_shown.set(cyborg, 0);
    unit::pain_steps.set(cyborg, unit::pain_steps(cyborg) + 1);
    if (unit::pain_steps(cyborg) <= STEPS_BETWEEN) return;
    unit::pain_steps.set(cyborg, 0);

    const StackRoom room(c, position::SIZE);
    const u32 to = room.address();
    shots::copy_place(to, cyborg + unit::POSITION);
    const Flat aside = scattered();
    position::x.set(to, (s16)(unit::x(cyborg) + aside.x));
    position::z.set(to, (s16)(unit::z(cyborg) + aside.z));
    position::y.set(to, (s16)(unit::y(cyborg) - (s32)(random_number() & HEIGHT_MASK)));
    show_spark(body::x.at(cyborg + unit::BODY), to, (u16)((LARGEST - (left >> 2)) * 3), LOOK);
}

// ---------------------------------------------------------------- a ninja
// Whether it has picked up the crate in front of it, or struck one it cannot carry
bool ninja_lift(CPU* c, u32 ninja) {
    if (unit_lift_crate(c, ninja)) return true;
    u32 crate = 0;
    if (!first_crate_ahead(c, ninja, [](u32) { return true; }, crate)) return false;
    const u32 blow = shots::make_blow(c, shots::take_place(), true, NINJAS_BLOW);
    shots::strike(c, blow, ninja, unit::striking_bones(ninja, 0), unit::UPPER);
    type_of_thing(crate).be_hit(c, crate, blow);
    say(c, ninja, HURTS_ANOTHER);
    return true;
}

// Both hands, both hands again, both feet. For the kick only the second foot strikes: the first has done so when the ninja
// jumped (ninja_hop)
u32 ninja_strike(CPU* c, u32 ninja) {
    constexpr u32 BLOWS = 3, KICK = 2;
    constexpr u32 MOVES[BLOWS] = {activity::BLOW_1, activity::BLOW_2, activity::KICK};
    constexpr u32 SWISH = 28;
    if (is_late_for_next_blow(ninja) || unit::next_blow(ninja) >= BLOWS) unit::next_blow.set(ninja, 0);
    const u32 which = unit::next_blow(ninja);
    const Bones bones = which == KICK ? feet_of(ninja) : hands_of(ninja);
    const u32 its_part = which == KICK ? unit::LEGS : unit::UPPER;
    sounds::play(SWISH, unit::x.at(ninja));
    hide_weapon(ninja);
    unit::not_hit_steps.set(ninja, unit::not_hit_steps(ninja) + 1);
    if (which != KICK) throw_own_blow(c, ninja, NINJAS_BLOW, bones.first, its_part);
    throw_own_blow(c, ninja, NINJAS_BLOW, bones.second, its_part);
    go_on_to_next_blow(ninja);
    return MOVES[which];
}

// It jumps with a kick
u32 ninja_hop(CPU* c, u32 ninja) {
    unit_jump(ninja);
    throw_blow(c, ninja, feet_of(ninja).second, unit::LEGS);
    return activity::KICK;
}

// Its hands leave a trail where they went in the last step
bool ninja_arrive(CPU* c, u32 ninja) {
    constexpr u32 PLACE = 8, ANSWER = 16;             // of what write_pose_of_bone writes
    constexpr u32 SIZE = 150, LOOK = 6;
    if (unit_arrive(c, ninja)) return true;
    const s32 frame = unit::frame(ninja, unit::UPPER);
    if (!unit::clip(ninja, unit::UPPER) || frame <= unit::frame_first(ninja, unit::UPPER)) return false;

    const StackRoom room(c, 2 * ANSWER);
    const u32 before = room.address(), now = room.at(ANSWER);
    const u32 animation = animation_of(ninja);
    for (u32 hand = 0; hand < unit::hands.count; hand++) {
        figures::write_pose_of_bone(animation, (u16)(frame - 1), unit::striking_bones(ninja, hand), before);
        figures::write_pose_of_bone(animation, (u16)frame, unit::striking_bones(ninja, hand), now);
        for (const u32 place : {before + PLACE, now + PLACE})
            shots::write_vector(place, shots::turned(unit::turned, ninja, shots::vector_at(place), shots::vector_at(ninja + unit::POSITION)));
        show_spark(before + PLACE, now + PLACE, SIZE, LOOK);
    }
    return false;
}

// ---------------------------------------------------------------- a medic
namespace {

// Whom it holds and who is not on its side it pumps up; its own it heals
void treat(CPU* c, u32 medic, u32 held) {
    constexpr u32 PUMPED_MOST = 4096, PUMPS = 600;
    constexpr s32 HEALS = 10;
    const s32 share = type_number(medic) == MEDIC_OF_A_TEAM ? 2 : 1;      // half as strong as the story's
    if (unit::team(held) == unit::team(medic) || teams::unit_is_ally(unit::team(held), medic)) {
        bodies::heal(held, HEALS / share);
        say(c, medic, EFFORT);
        return;
    }
    const u32 swollen = (u16)(unit::swollen(held) + PUMPS / share);
    unit::swollen.set(held, (u16)(swollen > PUMPED_MOST ? PUMPED_MOST : swollen));
    say(c, medic, HURTS_ANOTHER);
}

}  // namespace

// It strikes with both hands, or treats whom it holds
u32 medic_strike(CPU* c, u32 medic) {
    constexpr u32 PUMPING = 40;
    constexpr s32 PUMPING_LOUDNESS = 3400;
    const u32 held = unit::grabbed(medic);
    if (held) {
        treat(c, medic, held);
        if (!unit::long_sound(medic)) unit::long_sound.set(medic, sounds::play(PUMPING, unit::x.at(medic), PUMPING_LOUDNESS));
    } else {
        const Bones hands = hands_of(medic);
        for (const u32 hand : {hands.first, hands.second}) throw_own_blow(c, medic, MEDICS_BLOW, hand, unit::UPPER);
    }
    hide_weapon(medic);
    unit::not_hit_steps.set(medic, unit::not_hit_steps(medic) + 1);
    note_time_of_blow(medic);
    return held ? activity::BLOW_2 : activity::BLOW_1;
}

// The sound of its treatment ends when it holds no one; the game forgets which sound that was just before it stops it, so
// that it plays to its end
void medic_step(CPU* c, u32 medic) {
    constexpr u32 NO_SOUND = 0;
    unit_turn(c, medic);
    if (unit::grabbed(medic) || !unit::long_sound(medic)) return;
    unit::long_sound.set(medic, 0);
    sounds::stop(NO_SOUND);
}

// ---------------------------------------------------------------- one that sneaks
// Nobody sees it arrive
bool sneak_arrive(CPU* c, u32 sneak) {
    constexpr u16 HALF_WAY_TO_INVISIBLE = 60;         // of unit::unseen_steps
    if (!unit_arrive(c, sneak)) {
        unit::unseen_steps.set(sneak, HALF_WAY_TO_INVISIBLE);
        set_flag(unit::effect_flags, sneak, unit::OUT_OF_SIGHT);
        return false;
    }
    bodies::come_in_sight(c, sneak);
    view_leaves_arrived(c, sneak);
    return true;
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
u32 cyborg_arrive(CPU* c) { return cyborg_arrive(c, c->r[4]); }    // ENG 80065358
void cyborg_hurt_step(CPU* c) { cyborg_hurt_step(c, c->r[4]); }    // ENG 8006566C
u32 ninja_lift(CPU* c) { return ninja_lift(c, c->r[4]); }          // ENG 80065890
u32 ninja_strike(CPU* c) { return ninja_strike(c, c->r[4]); }      // ENG 800659B0
u32 ninja_hop(CPU* c) { return ninja_hop(c, c->r[4]); }            // ENG 80065B88
u32 ninja_arrive(CPU* c) { return ninja_arrive(c, c->r[4]); }      // ENG 80065C0C
u32 medic_strike(CPU* c) { return medic_strike(c, c->r[4]); }      // ENG 80065F28
void medic_step(CPU* c) { medic_step(c, c->r[4]); }                // ENG 80066144
u32 sneak_arrive(CPU* c) { return sneak_arrive(c, c->r[4]); }      // ENG 80066268

}  // namespace species
