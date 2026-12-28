// shots_target.cpp - the rewrite, family OURS_SHOTS: what a shot that seeks goes for, and what the ground does to a shot
// that touches it.
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "shots.h"
#include "region.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_SECTOR_OF = ra(0x8006C3B8u);     // (-> a place, 0): -> its sector, 0 off the map
const u32 ROUTINE_SECTORS_AROUND = ra(0x8006C948u); // (-> a sector, -> a list): how many it put there: it and those next to it
const u32 ROUTINE_IS_ALLY = ra(0x800799C0u);       // (a team, a unit): 1 if the unit is in a team on its side
const u32 ROUTINE_SQUARE_ROOT = ra(0x80023180u);   // (a number)
const u32 ROUTINE_RANDOM = ra(0x800209DCu);        // (): 0 to 32767
const u32 ROUTINE_POINTS_AT = ra(0x800725A4u);     // (a record, a thing): the record is to hear when the thing ends
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 ROUTINE_IS_STEEP = ra(0x800A9858u);      // (x, z): 1 where the square of ground is too steep to go up
const u32 ROUTINE_END_LAUNCH = ra(0x80076970u);    // (a thing): it is no longer on its way through the air, if it was
const u32 ROUTINE_SHOW = ra(0x80084868u);          // (which of the ready-made effects, -> a place, -> a direction or 0)
const u32 ROUTINE_FOLLOW_VELOCITY = ra(0x8010A1D4u); // (a shot): follow_velocity
const u32 ROUTINE_STOP = ra(0x8010A6D8u);          // (a shot): stop

const u32 MAP_NUMBER = ra(0x8004B394u) + 6;        // 16 bits: which map the battle is on
const u32 FIRST_TEAM = ra(0x800BAC58u);

constexpr u32 NEVER_A_TARGET = 34;                 // the type of unit that no search finds
constexpr u32 SMALLEST_REACH = 64;                 // no explosion is smaller

// Room on the game's stack for as long as this lives
class StackRoom {
public:
    StackRoom(CPU* c, u32 bytes) : cpu_(c), before_(c->r[29]) { c->r[29] -= bytes; }
    ~StackRoom() { cpu_->r[29] = before_; }
    StackRoom(const StackRoom&) = delete;
    u32 address() const { return cpu_->r[29]; }

private:
    CPU* cpu_;
    u32 before_;
};

// ---- what a shot seeks
// The best found so far. The lower the score the better: near, and straight ahead
struct Found {
    u32 thing;                                     // 0 none
    u32 score;
};
constexpr u32 WORST_SCORE = 0x7FFFFFFF;

bool on_side_of(CPU* c, u32 owner, u32 one) {
    const u32 who = kind_of_thing(c, owner) == KIND_VEHICLE ? vehicle::gunner(owner) : owner;
    if (!who) return false;
    return unit::team(one) == unit::team(who) || call_game(c, ROUTINE_IS_ALLY, unit::team(who), one);
}

// (Of the units only: a shot may well go for its own side's base. The game has the lines that would spare it, but it
// asks first whether the thing is a unit, so they never run.)
bool is_spared(CPU* c, u32 the_shot, u32 one, u32 kind) {
    // the one shot that never seeks this one type of unit
    constexpr u32 SPARING_SHOT = 77, SPARED_UNIT = 52;
    const u32 type = shot::type(the_shot);
    const u32 owner = shot::owner(the_shot);
    if (kind == KIND_UNIT && owner && !shot_type::beam(type) && on_side_of(c, owner, one)) return true;
    if (one == owner || one == shot::shooter(the_shot)) return true;
    return (shot_type::number(type) & 0xFFFF) == SPARING_SHOT && kind == KIND_UNIT &&
           unit_type::number(unit::type(one)) == SPARED_UNIT;
}

// from a shot to the middle of a thing
Vector way_to(u32 the_shot, u32 one) {
    const Vector here = get(shot::place, the_shot);
    const u32 its_body = one + thing::BODY;
    // map_sub16: a big map is wider than 16 bits. The port has it for y and z only, not for x
    return {(s16)(body::x(its_body) - here.x), (s16)map_sub16((u32)body::y(its_body), (u32)here.y),
            (s16)map_sub16((u32)body::z(its_body), (u32)here.z)};
}

// whether something that far off a shot's heading is within what it finds; ahead: 4096 straight ahead, 0 square to it
bool in_cone(u32 type, s32 ahead) {
    if (shot_type::seeks_aside(type)) return ahead >= -1;
    return ahead >= cosine(shot_type::seek_cone(type));
}

// How well a thing suits a shot, or WORST_SCORE if it is out of what the shot finds
u32 score_of(CPU* c, u32 the_shot, u32 one) {
    const u32 type = shot::type(the_shot);
    const Vector way = way_to(the_shot, one);
    const s32 distance_squared = way.x * way.x + way.y * way.y + way.z * way.z;
    if (distance_squared == 0) return WORST_SCORE;
    const u32 direction_at = c->r[29] - SCRATCH;
    write_direction(c, way, direction_at);
    const s32 ahead = along(vector_at(direction_at), get(shot::heading, the_shot));
    if (!in_cone(type, ahead)) return WORST_SCORE;
    const s32 distance = (s32)call_game(c, ROUTINE_SQUARE_ROOT, (u32)distance_squared);
    if (distance > shot_type::seek_distance(type)) return WORST_SCORE;
    return (u32)(distance + (ONE - ahead) * 4);
}

bool may_be_sought(CPU* c, u32 the_shot, u32 one) {
    const u32 kind = kind_of_thing(c, one);
    if ((s16)(thing::life(one) - thing::hurt(one)) <= 0) return false;
    if (kind == KIND_UNIT && unit_type::number(unit::type(one)) == NEVER_A_TARGET) return false;
    return !is_spared(c, the_shot, one, kind);
}

// first: the first thing of a sector's list, 0 none
Found best_of_list(CPU* c, u32 the_shot, u32 first, Found best) {
    for (u32 one = first; one; one = thing::next_in_sector(one)) {
        if (!may_be_sought(c, the_shot, one)) continue;
        const u32 score = score_of(c, the_shot, one);
        if (score < best.score) best = {one, score};
    }
    return best;
}

// Units and vehicles. A ray also goes for scenery, and for a crate if it finds nothing else
Found best_of_sector(CPU* c, u32 the_shot, u32 the_sector, Found best) {
    best = best_of_list(c, the_shot, sector::first(the_sector, KIND_UNIT), best);
    best = best_of_list(c, the_shot, sector::first(the_sector, KIND_VEHICLE), best);
    if (shot_type::kind(shot::type(the_shot)) != shot_type::RAY) return best;
    best = best_of_list(c, the_shot, sector::first(the_sector, KIND_SCENERY), best);
    if (best.thing) return best;
    return best_of_list(c, the_shot, sector::first(the_sector, KIND_CRATE), best);
}

// ---- a shot on the ground
// the size of its explosion, half as wide again from an upgraded weapon
void take_reach(u32 the_shot) {
    u32 reach = std::max<u32>(shot_type::reach(shot::type(the_shot)), SMALLEST_REACH);
    if (shot::state(the_shot) & shot::UPGRADED) reach = (reach + reach / 2) & 0xFFFF;
    shot::reach.set(the_shot, (u16)reach);
    shot::reach_squared.set(the_shot, reach * reach);
}

// its next step is its last (burn_fuse)
void end_fuse(u32 the_shot) {
    shot::fuse_left.set(the_shot, 0);
    set_flag(shot::state, the_shot, shot::HAS_FUSE | shot::FUSE_BURNS);
}

s32 speed_along_heading(u32 the_shot) { return along(get(shot::heading, the_shot), get(shot::velocity, the_shot)); }

// A shot that seeks and still has range follows the ground, and ends where that is too steep. One that comes straight
// down is sent up a little.
void follow_ground(CPU* c, u32 the_shot) {
    constexpr s32 UP_AT_FIRST = -10, UP = -1;      // up is negative
    const Vector velocity = get(shot::velocity, the_shot);
    const bool goes_on = velocity.x || velocity.z;
    shot::velocity.set(the_shot, 1, (s16)(goes_on ? 0 : velocity.y ? UP : UP_AT_FIRST));
    shot::speed.set(the_shot, (s16)speed_along_heading(the_shot));
    shot::place.set(the_shot, 1, (s16)call_game(c, ROUTINE_GROUND_HEIGHT, shot::place.at(the_shot, 0)));

    const Vector place = get(shot::place, the_shot);
    if (call_game(c, ROUTINE_IS_STEEP, (u32)place.x, (u32)place.z)) shot::speed.set(the_shot, 0);
    call_game(c, ROUTINE_FOLLOW_VELOCITY, the_shot);
    if (!shot::speed(the_shot)) clear_flag(shot::state, the_shot, shot::GOING);
}

// Takes a shot that is deep in the ground back along its last step, to about where it went in: the step is halved again
// and again. out: how high the ground is there
s32 back_to_surface(CPU* c, u32 the_shot) {
    constexpr s32 NEAR_ENOUGH = 50, SHORTEST_PIECE = 100;   // of the height; of the step, in 4096ths
    const Vector place = get(shot::place, the_shot), velocity = get(shot::velocity, the_shot);
    const u32 tried_at = c->r[29] - SCRATCH;
    s32 in_ground = 0, above = ONE, ground, depth;          // how much of the step back is too little, and how much too much
    do {
        const s32 back = (in_ground + above) >> 1;
        write_vector(tried_at, {place.x - (velocity.x * back >> 12), place.y - (velocity.y * back >> 12),
                                place.z - (velocity.z * back >> 12)});
        ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, tried_at);
        depth = vector_at(tried_at).y - ground;
        (depth > 0 ? in_ground : above) = back;
    } while (abs(depth) >= NEAR_ENOUGH && above - in_ground >= SHORTEST_PIECE);
    // the game copies two words: the two bytes after the place come from its stack, and here they are always zero
    const u32 place_at = shot::place.at(the_shot, 0);
    write_vector(place_at, vector_at(tried_at));
    mem_write16(place_at + 6, 0);
    return ground;
}

void turn_up(u32 the_shot) {
    constexpr s32 MOST_ASIDE = 127;                // an angle: 11 degrees
    const u32 type = shot::type(the_shot);
    const s32 down = shot::velocity(the_shot, 1);
    shot::velocity.set(the_shot, 1, (s16)(-(down * shot_type::bounce(type)) >> 12));
    if (shot_type::flags(type) & shot_type::BOUNCES_ASIDE)
        set(shot::velocity, the_shot, turned_around(get(shot::velocity, the_shot), shot::spin(the_shot) & MOST_ASIDE));
}

// A shot goes on for as long as it keeps an eighth of its top speed, upwards as well
bool bounces_on(u32 the_shot) {
    const s32 least = std::max(shot_type::top_speed(shot::type(the_shot)) / 8, 3);
    return abs(shot::velocity(the_shot, 1)) > least && shot::speed(the_shot) > least;
}

void bounce(CPU* c, u32 the_shot) {
    turn_up(the_shot);
    call_game(c, ROUTINE_FOLLOW_VELOCITY, the_shot);
    if (shot::speed(the_shot) >= shot::thrust(the_shot)) {
        const s32 speed = speed_along_heading(the_shot);
        shot::thrust.set(the_shot, (u16)speed);
        shot::speed.set(the_shot, (s16)speed);
    }
    set_flag(shot::body_flags, the_shot, shot::BOUNCED);
    clear_flag(shot::body_flags, the_shot, shot::UNKNOWN_200);
    call_game(c, ROUTINE_END_LAUNCH, the_shot);
    if (bounces_on(the_shot)) return;
    call_game(c, ROUTINE_STOP, the_shot);
    if (shot_type::flags(shot::type(the_shot)) & shot_type::ENDS_ON_GROUND) end_fuse(the_shot);
}

// a shot that does not bounce: it lies there until its fuse is over, or this is its end
void land(CPU* c, u32 the_shot) {
    constexpr u32 SHOW_DUST = 15;                  // of ROUTINE_SHOW
    call_game(c, ROUTINE_SHOW, SHOW_DUST, shot::place.at(the_shot, 0), 0);
    call_game(c, ROUTINE_STOP, the_shot);
    if (shot::state(the_shot) & shot::HAS_FUSE) set_flag(shot::state, the_shot, shot::GOING);
    else clear_flag(shot::state, the_shot, shot::GOING);
    if (!(shot_type::flags(shot::type(the_shot)) & shot_type::ENDS_ON_GROUND)) return;
    end_fuse(the_shot);
    take_reach(the_shot);
}

}

// GAME 801085F8: the best thing for a shot to go for among those of one list, if it is better than what was found so far.
// in: the shot, the first thing of the list, the best so far (0 none), where its score is. out: the best now, and its score
u32 best_in_list(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 first = c->r[5];
    const u32 score_at = c->r[7];
    const Found best = best_of_list(c, the_shot, first, {c->r[6], mem_read32(score_at)});
    mem_write32(score_at, best.score);
    return best.thing;
}

// GAME 80108AB0: the same among all the things of a sector that a shot can go for.
// in: the shot, the sector, the best so far (0 none), where its score is. out: the best now, and its score
u32 best_in_sector(CPU* c) {
    const u32 the_shot = c->r[4];
    const u32 the_sector = c->r[5];
    const u32 score_at = c->r[7];
    const Found best = best_of_sector(c, the_shot, the_sector, {c->r[6], mem_read32(score_at)});
    mem_write32(score_at, best.score);
    return best.thing;
}

// GAME 80108B4C: the best thing for a shot to go for in its sector and the ones around it.
// in: the shot. out: the thing, 0 none
u32 find_prey(CPU* c) {
    constexpr u32 MOST_SECTORS = 9;
    const u32 the_shot = c->r[4];
    const u32 its_sector = call_game(c, ROUTINE_SECTOR_OF, shot::place.at(the_shot, 0));
    if (!its_sector) return 0;
    const StackRoom list(c, MOST_SECTORS * 4);
    const s32 sectors = (s32)call_game(c, ROUTINE_SECTORS_AROUND, its_sector, list.address());
    Found best = {0, WORST_SCORE};
    for (s32 i = 0; i < sectors; i++) best = best_of_sector(c, the_shot, mem_read32(list.address() + (u32)i * 4), best);
    return best.thing;
}

// GAME 8010D160: what a shot of the vehicle of choose_prey goes for when it finds nothing: the first Buddy of the first
// team, the player. One time in four only if the Buddy is not too far.
// in: the shot. out: the Buddy, or 0
u32 player_as_prey(CPU* c) {
    constexpr u32 FULL_ROUND_MASK = 4095, ONE_IN_FOUR = 1024;
    const u32 the_shot = c->r[4];
    const u32 player = team::units(FIRST_TEAM, 0);
    if (!player) return 0;
    if ((call_game(c, ROUTINE_RANDOM) & FULL_ROUND_MASK) >= ONE_IN_FOUR) return player;
    const Vector here = get(shot::place, the_shot);
    // map_sub16: a big map is wider than 16 bits. The port has it for x only, not for z
    const s32 x = (s16)map_sub16((u32)unit::x(player), (u32)here.x), z = (s16)(unit::z(player) - here.z);
    const u32 distance = shot_type::seek_distance(shot::type(the_shot));
    return (u32)(x * x + z * z) > distance * distance ? 0 : player;
}

// GAME 8010852C: a shot chooses what it goes for.
// in: the shot. out: the thing, 0 none
u32 choose_prey(CPU* c) {
    constexpr u32 MAP_OF_THE_BOSS = 30, BOSS = 81; // the one vehicle whose shots never give up on the player
    const u32 the_shot = c->r[4];
    const u32 owner = shot::owner(the_shot);
    if (!owner) return 0;
    u32 prey = find_prey(c);
    if (!prey && mem_read16(MAP_NUMBER) == MAP_OF_THE_BOSS && kind_of_thing(c, owner) == KIND_VEHICLE &&
        vehicle::number(owner) == BOSS)
        prey = call_game(c, ra(0x8010D160u), the_shot);
    if (prey) call_game(c, ROUTINE_POINTS_AT, the_shot, prey);
    return prey;
}

// GAME 80108C54: what the ground does to a shot after its step. In the air nothing; one that is in the ground comes back to
// its surface, and there it follows it, bounces, lies or ends, each kind in its way.
// in: the shot
void meet_ground(CPU* c) {
    constexpr s32 DEEP = 51;
    const u32 the_shot = c->r[4];
    const u32 type = shot::type(the_shot);
    s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, shot::place.at(the_shot, 0));
    if (shot_type::bounce(type) && shot::speed(the_shot) >= shot::thrust(the_shot))
        set_flag(shot::body_flags, the_shot, shot::FALLS);
    const s32 depth = shot::place(the_shot, 1) - ground;    // up is negative
    if (depth <= 0) return;

    if (shot_type::kind(type) == shot_type::SEEKER && shot::range_left(the_shot) > 0) {
        follow_ground(c, the_shot);
        return;
    }
    if (depth >= DEEP) ground = back_to_surface(c, the_shot);
    shot::place.set(the_shot, 1, (s16)ground);
    if (shot::state(the_shot) & shot::HAS_FUSE) set_flag(shot::state, the_shot, shot::FUSE_BURNS);
    if (shot_type::bounce(type)) bounce(c, the_shot);
    else land(c, the_shot);
}

}
