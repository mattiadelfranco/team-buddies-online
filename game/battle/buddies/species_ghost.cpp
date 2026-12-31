// species_ghost.cpp - the ghost that comes in place of a team's last Buddy. It looks for
// someone who is just arriving or dying and takes that body.
#include "species.h"
#include "game/battle/effects/effects.h"
#include "game/battle/memory/unit_places.h"
#include "game/battle/physics/bodies.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/weapons.h"

namespace species {
namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 END_FLAGS = ra(0x800BDF7Cu);                // how the battle ends
const u32 SETUP = ra(0x8004B394u);                    // how the match was set up (setup)

constexpr u32 IN_REACH = 0x3FFFF;                     // of a body, squared: a little over a square of ground

// Its own arrival, until it is there; then the next of the player's team that arrives does not greet
void arrive(CPU* c, u32 ghost) {
    if (!(unit::state_flags(ghost) & unit::JUST_BORN) || !type_of_unit(ghost).arrive(c, ghost)) return;
    const u32 type = unit::type(ghost);
    unit_type::flags_68.set(type, unit_type::flags_68(type) & ~unit_type::GREETS);
}

// It is seen when it shoots, and fades again. The game takes a step off its count for the time it comes in sight, for no reason known
void fade(CPU* c, u32 ghost) {
    constexpr u16 INVISIBLE_FROM = 120;
    if (!weapons::may_fire(c, unit::in_hand(ghost))) {
        const u16 unseen = unit::unseen_steps(ghost);
        unit::unseen_steps.set(ghost, unseen - 1);
        bodies::come_in_sight(c, ghost);
        unit::unseen_steps.set(ghost, unseen);
    }
    if (unit::unseen_steps(ghost) >= INVISIBLE_FROM && !is_in_the_dark(ghost)) set_flag(unit::effect_flags, ghost, unit::OUT_OF_SIGHT);
}

void show_outcome(CPU* c, u32 ghost) {
    constexpr u32 SHOWS_OUTCOME = 0x2000;
    if (mem_read32(END_FLAGS) & SHOWS_OUTCOME) unit_show_outcome(c, ghost);
}

// -> a new Buddy of the same type as the one it found, 0 none. Of one that is dying the body stays; one that is arriving
// must be at the first frame of its jump out of the crate, and is gone
u32 take_body(CPU* c, u32 found) {
    const u16 type = (u16)type_number(found);
    if (!(unit::state_flags(found) & unit::JUST_BORN)) return new_buddy(c, type);
    const u32 its_clip = unit::clip(found, unit::UPPER);
    const bool jumps_out = its_clip && clip::flags(its_clip) == clip::JUMP &&
                           unit::frame(found, unit::UPPER) == unit::frame_first(found, unit::UPPER);
    if (!jumps_out) return 0;
    const u32 buddy = new_buddy(c, type);
    end_for_good(c, found);
    return buddy;
}

void give_to_team(u32 buddy, u32 its_team) {
    teams::add_member(its_team, buddy);
    unit_set_team(buddy, its_team);
    team::lost.set(its_team, 0);
    unit::colour.set(buddy, (u16)team::colour(its_team));
    unit::own_colour.set(buddy, (u16)team::colour(its_team));
}

void show_ring(CPU* c, u32 ghost) {
    constexpr u32 PUFFS = 16, APART = 4096 / PUFFS;
    constexpr s32 DRIFTS_UP = -3;
    constexpr Cloud PUFF = {13, 300, 0x207000, 0x0C0C0C, 0};
    const StackRoom room(c, 2 * position::SIZE);
    const u32 place = room.address(), speed = room.at(position::SIZE);
    for (u32 left = PUFFS; left > 0; left--) {
        const Flat way = direction_at(left * APART);
        const Vector drift = {way.x >> 7, DRIFTS_UP, way.z >> 7};
        shots::write_vector(speed, drift);
        shots::copy_place(place, ghost + unit::POSITION);
        position::x.set(place, (s16)(position::x(place) + drift.x));
        position::z.set(place, (s16)(position::z(place) + drift.z));
        show_cloud(effects::take_effect(), place, speed, PUFF);
    }
}

// The new Buddy stands where the body was, and the ghost is no more
void come_back(CPU* c, u32 ghost) {
    const auto [found, way_squared] = unit_places::nearest_buddy(unit::x.at(ghost), unit::JUST_BORN | unit::DYING, ghost);
    if (!found || way_squared > IN_REACH) return;
    const u32 buddy = take_body(c, found);
    if (!buddy) return;
    clear_flag(unit::state_flags, buddy, unit::JUST_BORN);
    type_of_unit(ghost).die(c, ghost);
    give_to_team(buddy, unit::team(ghost));
    // the game does this without a view too, and then writes at the start of the memory, where nothing is
    if (const u32 its_view = unit::view(ghost)) view::wants_next.set(its_view, 1);
    shots::copy_place(buddy + unit::POSITION, found + unit::POSITION);
    show_ring(c, ghost);
}

}  // namespace

void ghost_step(CPU* c, u32 ghost) {
    if (!is_dying(ghost)) {
        arrive(c, ghost);
        fade(c, ghost);
        if (unit::effect_flags(ghost) & unit::TELEPORTS) {
            unit_round(c, ghost);
            return;
        }
    }
    if (is_dying(ghost)) {
        type_of_unit(ghost).dying_step(c, ghost);
        return;
    }
    show_outcome(c, ghost);
    unit_round(c, ghost);
    come_back(c, ghost);
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void ghost_step(CPU* c) { ghost_step(c, c->r[4]); }    // ENG 80067044

}  // namespace species
