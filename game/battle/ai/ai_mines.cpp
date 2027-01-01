// ai_mines.cpp - a computer's Buddy with land mines (ai_mines.h): when it thinks of them, where it goes, and how it lays one.
#include "ai.h"
#include "ai_mines.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/weapons/weapons.h"
#include <algorithm>

namespace ai {
namespace mines {
namespace {

using maths::Vector, terrain::SQUARE;

constexpr u32 ANGLES = 4096, EIGHTH_TURN = ANGLES / 8, ONE_SHIFT = 12;

// From who throws one to where it comes down, on level ground (weapons.txt, its shot_speed and tilt)
constexpr s32 THROW = 1600;

constexpr s32 NEAR = 7 * SQUARE;                    // an enemy so near may well be coming for it
constexpr s32 UPON_IT = THROW + SQUARE / 4;         // a mine would come down behind its back

s32 off(s32 a, s32 b) { return (s16)map_sub16((u32)a, (u32)b); }
Flat way_to(u32 from, u32 to) { return {off(thing::x(to), thing::x(from)), off(thing::z(to), thing::z(from))}; }
bool is_within(u32 a, u32 b, s32 distance) {
    const Flat way = way_to(a, b);
    return (u32)dot(way, way) <= (u32)(distance * distance);
}

bool can_lay(u32 buddy) {
    const u32 held = unit::in_hand(buddy);
    if (!held || !weapons::is_laid(held) || unit::ammo(buddy) < weapon_type::ammo_a_shot(weapon::type(held))) return false;
    return unit::control(buddy) == unit::BY_COMPUTER && !unit::vehicle(buddy) && !unit_carries(buddy);
}

// One of a player's team waits for what that says, unless it may do as it likes
bool goes_its_own_way(u32 buddy) {
    const u32 its_team = unit::team(buddy);
    if (team::free_build(its_team)) return true;
    bool has_player = false;
    each_member(its_team, [&](u32 member) {
        has_player = unit::control(member) == unit::BY_PLAYER;
        return !has_player;
    });
    return !has_player;
}

// Once in so long each thinks of a new place: to look for one takes a while, and two do not go for the same
bool is_its_moment(u32 buddy) {
    const u32 THOUGHT = 40, EVERY = 50;             // thousandths of a second; thoughts
    return (now() / THOUGHT + 7 * teams::place_of_member(unit::team(buddy), buddy)) % EVERY == 0;
}

u32 nearest_enemy(CPU* c, u32 buddy) {
    const u32 its_team = unit::team(buddy);
    return nearest_of_teams(c, buddy, its_team + team::ENEMIES, its_team + team::ENEMY_LIST, ANY_SORT);
}

bool take_place(const Job& job, const std::optional<Vector>& place) {
    if (!place) return false;
    const StackRoom room(job.c, position::SIZE);
    clear_place(room.address());
    shots::write_vector(room.address(), *place);
    set_point(job.of_mind, room.address());
    walk_past(job.of_mind, 0);
    return true;
}

} // namespace

Flat direction_to_throw(Flat way) { return direction_at((maths::angle_of(way.x, way.z) + EIGHTH_TURN / 2) % ANGLES / EIGHTH_TURN * EIGHTH_TURN); }
Vector way_thrown(Flat direction) { return {direction.x * THROW >> ONE_SHIFT, 0, direction.z * THROW >> ONE_SHIFT}; }

// ------------------------------------------------------------------ what the senses ask
bool has_time_to_lay(CPU* c, u32 buddy) {
    return can_lay(buddy) && is_its_moment(buddy) && goes_its_own_way(buddy) && where_to_lay(c, buddy);
}

Danger danger_for(CPU* c, u32 buddy) {
    if (!can_lay(buddy)) return NO_DANGER;
    const u32 enemy = nearest_enemy(c, buddy);
    if (!enemy || !is_within(buddy, enemy, NEAR) || type_of_armed(enemy).hidden_from(enemy, buddy, false)) return NO_DANGER;
    if (is_within(buddy, enemy, UPON_IT)) return goes_its_own_way(buddy) ? IS_UPON_IT : NO_DANGER;
    return is_free_before(buddy, enemy) ? COMES_NEAR : NO_DANGER;
}

// ------------------------------------------------------------------ the places
bool take_place_to_lay(const Job& job) { return take_place(job, where_to_lay(job.c, job.buddy)); }

// The farthest from its enemy it can walk to, and of those rather one towards its base
bool take_place_away_from_enemy(const Job& job) {
    const s32 AWAY = 5 * SQUARE;
    const u32 enemy = nearest_enemy(job.c, job.buddy);
    if (!enemy || !goes_its_own_way(job.buddy)) return false;
    const Flat from_enemy = way_to(enemy, job.buddy);
    const u32 its_pad = team::pad(unit::team(job.buddy));
    const Flat home = its_pad ? way_between(flat_at(place_of(job.buddy)), flat_at(its_pad + pad::POSITION)) : Flat{0, 0};
    const StackRoom place(job.c, position::SIZE);
    std::optional<Vector> best;
    s32 best_score = 0;
    for (u32 heading = 0; heading < ANGLES; heading += EIGHTH_TURN) {
        const Flat direction = direction_at(heading);
        const s32 x = thing::x(job.buddy) + (direction.x * AWAY >> ONE_SHIFT), z = thing::z(job.buddy) + (direction.z * AWAY >> ONE_SHIFT);
        const Vector there = {x, terrain::height_at(x, z), z};
        shots::write_vector(place.address(), there);
        if (!on_the_map(place.address()) || kind_of_ground(place.address()) & GROUND_IS_A_WALL || terrain::is_too_steep(there.x, there.z)) continue;
        const Flat unit_way = {direction.x >> 6, direction.z >> 6};
        const s32 score = 2 * dot(unit_way, direction_of(from_enemy)) + dot(unit_way, direction_of(home));
        if (best && score <= best_score) continue;
        best = there;
        best_score = score;
    }
    return take_place(job, best);
}

} // namespace mines

// ------------------------------------------------------------------ it lays one
namespace {

// Which way it throws it from where it stands
enum LayOrder : u32 { BEFORE_ENEMY = 676, AWAY_FROM_BASE = 678 };

// It turns that way, throws, and is done when the mine has left its hands
struct LayMine final : Goal {
    using Goal::Goal;
    void begin(CPU*, u32 made, u32 order, u32 of_mind) const override {
        const s16 LONG_ENOUGH = 60;                 // thoughts: it may have thrown one just before
        goal_begin(made, order, of_mind);
        goal::time.set(made, LONG_ENOUGH);
    }
    bool is_possible(const Job& job) const override { return mines::can_lay(job.buddy) || is_done(job); }
    bool is_done(const Job& job) const override {
        const std::vector<u32> all = shots::all_of_kind(shot_type::MINE);
        return std::any_of(all.begin(), all.end(), [&](u32 one) { return shot::owner(one) == job.buddy && !shot::steps_lain(one); });
    }
    bool act(const Job& job) const override { return always_done(job, turn_and_throw); }

private:
    static Flat way_for(const Job& job) {
        if (job.order() == BEFORE_ENEMY)
            if (const u32 enemy = mines::nearest_enemy(job.c, job.buddy)) return mines::way_to(job.buddy, enemy);
        const u32 its_pad = team::pad(unit::team(job.buddy));
        return its_pad ? mines::way_to(its_pad, job.buddy) : facing_of(job.buddy);
    }
    static void turn_and_throw(const Job& job) {
        const Flat way = mines::direction_to_throw(way_for(job));
        const StackRoom ahead(job.c, position::SIZE);
        write_place(ahead.address(), thing::x(job.buddy) + way.x / 8, 0, thing::z(job.buddy) + way.z / 8);
        if (faces_place(job.buddy, ahead.address())) return press(job.buddy, unit::FIRE_BUTTON);
        walk_along(job.buddy, way);
        unit::effect_flags.set(job.buddy, unit::effect_flags(job.buddy) | unit::KEEP_PUSH);
    }
};

constexpr u32 MARK_OF_OURS = 1;                     // the disc has no such goal: no address of a table of its is as low

} // namespace

const Goal& LAY_MINE = LayMine{MARK_OF_OURS};

} // namespace ai
