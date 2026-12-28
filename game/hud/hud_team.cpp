// hud_team.cpp - what the battle's HUD shows of a player's team, read from the game's records.
//
// The game has a box of its own at the top right of a view (ENG 8007BAA4), a capsule for each member and what the team builds,
// which the port does not show. What stands here is what that routine and ENG 8007C79C decide: when there is a box, who is in
// it and what is said of each. Everything here only reads.
#include "hud_team.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/items/powerup_set.h"
#include "game/recompiled/rec.h"
#include "game/battle/teams/teams.h"
#include <algorithm>

namespace {

const u32 BATTLE_CLOCK = ra(0x800C048Cu);
const u32 BOXES_OFF = ra(0x800BC12Cu);               // not 0: the game shows no box. Nothing is known to set it
constexpr int MOST_PODS = 32;                        // more than a team has: a list out of order must not go round for ever

// ---------------------------------------------------------------- is there a box

// Four missions have the health of a big enemy there instead
bool shows_enemies_instead() {
    const u32 map = setup::map(MATCH_SETUP);
    return map == 4 || map == 14 || map == 22 || map == 30;
}

bool has_box(u32 a_view, u32 its_camera) {
    if (!a_view || mem_read32(BOXES_OFF) || shows_enemies_instead()) return false;
    const u32 mode = camera::mode(its_camera), followed = view::unit(a_view);
    if (mode == camera::LOOKS_AT_PLACE || mode == camera::LOOKS_AT_FACE || !followed) return false;
    return unit_type::number(unit::type(followed)) != unit_type::BUDDY_GHOST;
}

// ---------------------------------------------------------------- the sign over a capsule

bool is_at_work(u32 in_hand) {
    constexpr u32 JUST_NOW = 12;                     // steps
    return in_hand && (weapon::waits(in_hand) || mem_read32(BATTLE_CLOCK) - weapon::last_shot(in_hand) < JUST_NOW);
}

// What it said last is still to be heard
bool is_speaking(u32 one) {
    const u32 said = unit::said(one);
    return said && played_sound::pitch(said) != played_sound::OVER && played_sound::serial(said) == unit::said_which(one);
}

HdIcon sign_of_work(u32 one) {
    if (unit::carries(one)) return HD_CARRY;
    if (is_speaking(one)) return HD_ORDER;           // "yes": it has been given an order
    if (is_at_work(unit::in_hand(one))) return HD_HAMMER;
    if (const u32 in = unit::vehicle(one)) return vehicle_type::species(vehicle::type(in)) == vehicle::TURRET ? HD_TURRET : HD_CAR;
    return HD_NONE;
}

// What a member needs goes before what it does; the one that the player steers has its life and ammunition elsewhere
HdIcon sign_of(u32 one, bool steered) {
    constexpr int LITTLE_LIFE = 20, LITTLE_AMMO = 10;
    if (!steered) {
        const u32 flags = unit::state_flags(one);
        if (flags & unit::SAYS_HURT || unit::life(one) - unit::hurt(one) <= LITTLE_LIFE) return HD_CROSS;
        if (flags & unit::SAYS_NO_AMMO || unit::ammo(one) <= LITTLE_AMMO) return HD_LOW_AMMO;
    }
    return sign_of_work(one);
}

// The surprises all show the question mark, whatever they turned out to be
int toy_shown(u32 one) {
    const s16 own = unit::powerup(one);
    const int toy = own >= 0 && powerup_sign_shows(unit::powerup_ticks(one)) ? own : powerup_toy_shown(one);
    const int looks_like = powerup_look(toy);
    return looks_like >= FIRST_SURPRISE && looks_like <= LAST_SURPRISE ? QUESTION_MARK : toy;
}

// ---------------------------------------------------------------- a capsule

TeamPod pod_of(u32 a_team, u32 place, bool steered) {
    const u32 one = team::units(a_team, place);
    const int life = unit::life(one), left = life - unit::hurt(one);
    TeamPod pod;
    pod.place = (int)place;
    pod.toy = toy_shown(one);
    pod.picture.team = (int)team::colour(a_team);
    pod.picture.full = life > 0 ? std::clamp((float)left / (float)life, 0.f, 1.f) : 0;
    pod.picture.steered = steered;
    pod.picture.hit = unit::flashes(one) == 1;
    pod.picture.badge = sign_of(one, steered);
    return pod;
}

// A member that dies keeps its capsule for a moment, then that goes up in a puff
constexpr int PUFF_BEGINS = 5, PUFF_ENDS = 9;        // steps since it died
int steps_dying(u32 one) { return unit::state_flags(one) & unit::DYING ? unit::blink_steps(one) : 0; }

TeamPod puff_of(u32 a_team, int steps) {
    TeamPod pod;
    pod.picture.team = (int)team::colour(a_team);
    pod.picture.puff = std::min(1.f, (float)(steps - PUFF_BEGINS) / (float)(PUFF_ENDS - PUFF_BEGINS));
    return pod;
}

// The first of the team's list is the rightmost
std::vector<TeamPod> pods_of(u32 a_team, u32 steered) {
    std::vector<TeamPod> pods;
    const u32 list = a_team + team::members.offset;
    for (u32 place = game_list::first(list); place != game_list::END && (int)pods.size() < MOST_PODS; place = game_list::next(list, place)) {
        const u32 one = team::units(a_team, place);
        if (!one) break;
        const int steps = steps_dying(one);
        if (steps < PUFF_BEGINS) pods.push_back(pod_of(a_team, place, one == steered));
        else if (steps < PUFF_ENDS || !pods.empty()) pods.push_back(puff_of(a_team, steps));   // the others stay where they are
    }
    std::reverse(pods.begin(), pods.end());
    return pods;
}

}  // namespace

TeamBox team_box_of(u32 a_view, u32 its_camera) {
    TeamBox box;
    if (!has_box(a_view, its_camera)) return box;
    const u32 steered = view::unit(a_view), a_team = unit::team(steered);
    if (!a_team) return box;
    box.pods = pods_of(a_team, steered);
    box.building = (int)team::build_item(a_team);
    box.free_build = team::free_build(a_team) != 0;
    return box;
}
