// shots_contact.cpp - the rewrite, family OURS_SHOTS: what a shot touches as it flies, whom a blow, an explosion and a
// puddle touch, and the steps of these three. None of the three flies: a blow goes with the hand or the foot that
// strikes, an explosion lasts one step, and a puddle lies on the ground until it has burnt out (what each is:
// shots_life.cpp).
//
// Each routine here stands for one of the game's (recomp/shots.inc) and leaves the same memory.
#include "game/battle/buddies/units.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/memory/lists.h"
#include "game/battle/physics/physics.h"
#include "game/recompiled/region.h"
#include "shots.h"
#include <algorithm>
#include <cstdlib>

namespace shots {
namespace {

// ---- the game's routines used here, with what they take
const u32 ROUTINE_FIND_TOUCHED = ra(0x8006CA58u); // (kinds of thing, a body, where to list them): how many things it touches
const u32 ROUTINE_FIND_TARGET = ra(0x8005A480u);  // (a unit, how far, how near, to each side, kinds, 0, 0): a thing or 0
const u32 ROUTINE_SHAKE = ra(0x8005E174u);        // (who strikes, who is struck): what the blow of its type does besides
const u32 ROUTINE_MOVE_BODY = ra(0x80080EF4u);    // (a body, where its middle comes)
const u32 ROUTINE_GROUND_HEIGHT = ra(0x800AB6B0u); // (-> a place)
const u32 ROUTINE_GROUND_KIND = ra(0x800AC6C4u);  // (-> a place)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);    // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_SPARK = ra(0x80087574u);   // (a small effect, from where, to where, its size, ...)
const u32 ROUTINE_SHOW = ra(0x80084868u);         // (which of the ready-made effects, -> a place, -> a direction or 0)

constexpr u32 ONE_TURN_MASK = 4095;

constexpr u32 kind_bit(ThingKind kind) { return 1u << kind; }
constexpr u32 UNITS_AND_CRATES = kind_bit(KIND_UNIT) | kind_bit(KIND_CRATE);
constexpr u32 ALL_THINGS = UNITS_AND_CRATES | kind_bit(KIND_TOY) | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY);

// The things a shot's body touches, in the order the game finds them. The list is on the game's stack while this lives.
class Touched {
public:
    Touched(CPU* c, u32 kinds, u32 the_shot) : cpu_(c), stack_(c->r[29]) {
        c->r[29] -= TOUCHES_MOST * 4;
        list_ = c->r[29];
        count_ = call_game(c, ROUTINE_FIND_TOUCHED, kinds, the_shot + thing::BODY, list_);
    }
    ~Touched() { cpu_->r[29] = stack_; }
    Touched(const Touched&) = delete;
    u32 count() const { return count_; }
    u32 operator[](u32 index) const { return mem_read32(list_ + index * 4); }

private:
    CPU* cpu_;
    u32 stack_, list_ = 0, count_ = 0;
};

void hit(CPU* c, u32 one, u32 the_shot) { call_own(c, one, IS_HIT, the_shot); }
bool touch(CPU* c, u32 the_shot) { return call_own(c, the_shot, TOUCH, HIT_THEM); }
void go_on(CPU* c, u32 the_shot) { call_own(c, the_shot, MOVE); }
bool stunned(u32 one) { return unit::state_flags(one) & unit::STUNNED; }

// Two words, as the game copies a place: the two bytes after its three numbers go with it
struct PlaceWords { u32 first, second; };
PlaceWords words_at(u32 address) { return {mem_read32(address), mem_read32(address + 4)}; }
void write_words(u32 address, const PlaceWords& words) {
    mem_write32(address, words.first);
    mem_write32(address + 4, words.second);
}

// ---- a blow
// the part of the striker's mesh that the blow goes with: its hand, its foot
u32 striking_part(u32 blow) {
    const u32 shown = unit::skeleton(shot::owner(blow));
    return mesh::parts(model::mesh(figure::model(shown))) + shot::striking_bone(blow) * mesh_part::SIZE;
}

// What a type of unit (its row of BUDDIES.BIN) hits with a blow. The others hit units and crates.
struct BlowOfType {
    u32 kinds;
    bool spares_at_first;                         // see blow_touches
};
BlowOfType blow_of_type(u32 type) {
    switch (type) {
    case 17: case 20: return {UNITS_AND_CRATES | kind_bit(KIND_VEHICLE) | kind_bit(KIND_SCENERY), false};
    case 31: case 38: return {UNITS_AND_CRATES | kind_bit(KIND_VEHICLE), false};
    case 33: case 37: return {UNITS_AND_CRATES | kind_bit(KIND_SCENERY), true};
    default: return {UNITS_AND_CRATES, false};
    }
}
// those whose blow does something of its own to a unit instead of only hurting it (ROUTINE_SHAKE)
bool shakes_units(u32 type) {
    return type == 0 || type == 5 || type == 31 || type == 36 || type == 38 || type == 39;
}
bool strikes_sparks(u32 type) { return type == 31 || type == 38; }

void show_sparks(CPU* c, u32 blow, u32 struck) {
    for (const u32 size : {125u, 50u}) {
        const u32 effect = call_game(c, ROUTINE_NEW_SPARK);
        constexpr u32 LASTS = 2, STAYS = 0;       // STAYS: it does not follow what it starts from
        call_game(c, ROUTINE_MAKE_SPARK,
                  {effect, shot::place.at(blow, 0), struck + thing::BODY + body::POSITION, size, LASTS, STAYS});
    }
}

// A blow on a unit. out: whether the unit is spared the blow itself, because it was grabbed out of another's hands
bool strike_unit(CPU* c, u32 striker, u32 struck) {
    if (shakes_units(unit_type::number(unit::type(striker)))) call_game(c, ROUTINE_SHAKE, striker, struck);
    if (!stunned(struck) || !unit::held_by(struck)) return false;
    grab(c, striker, struck);
    return true;
}

bool scenery_takes_blows(u32 one) {
    if (scenery::flags(one) & scenery::WRECKED) return false;
    return scenery_type::flags(scenery::type(one)) & scenery_type::SHEDS_LEAVES;
}

// a blow that missed may still grab a stunned unit right in front of who strikes
void grab_in_front(CPU* c, u32 striker) {
    constexpr u32 REACH = 1024, TO_EACH_SIDE = 1000;
    constexpr u32 WALKERS = kind_bit(KIND_UNIT) | kind_bit(KIND_SEVEN) | kind_bit(KIND_EIGHT);
    const u32 found = call_game(c, ROUTINE_FIND_TARGET, {striker, REACH, REACH, TO_EACH_SIDE, WALKERS, 0, 0});
    if (found && stunned(found)) grab(c, striker, found);
}

// ---- a puddle
constexpr u32 WATER = 3, GROUND_KIND_MASK = 31;
constexpr u32 SHOW_STEAM = 18, SHOW_SMOKE = 20;   // of ROUTINE_SHOW

bool burns(u32 puddle) { return shot_type::temperature(shot::type(puddle)) > 0; }
s32 steps_left(u32 puddle) { return shot_type::fuse(shot::type(puddle)) - shot::age(puddle); }

// A puddle that is not down yet. One that comes to the edge of the map turns back, and slides on slowly.
void fall(CPU* c, u32 puddle) {
    constexpr s16 SLIDE = 3;
    set_flag(shot::body_flags, puddle, shot::FALLS);
    if (stay_on_map(c, puddle)) {
        shot::speed.set(puddle, std::max<s16>(shot::speed(puddle), 1));
        go_on(c, puddle);
        return;
    }
    const Vector velocity = get(shot::velocity, puddle);
    set(shot::velocity, puddle, {-velocity.x, velocity.y, -velocity.z});
    if (velocity.y == 0) {
        shot::velocity.set(puddle, 1, SLIDE);
        shot::speed.set(puddle, SLIDE);
    }
}

// Where the next flame is, at random within the puddle: written on the stack. out: its address
u32 place_for_flame(CPU* c, u32 puddle, const PlaceWords& middle) {
    const s32 direction = (s32)(random_number() & ONE_TURN_MASK);
    const s32 radius = physics::radius_of(puddle + thing::BODY);
    const s32 away = radius * (s32)(random_number() & ONE_TURN_MASK) >> 12;
    const u32 at = c->r[29] - SCRATCH;
    write_words(at, middle);
    const Vector from = vector_at(at);
    write_vector(at, {from.x + (away * maths::sine(direction) >> 12), from.y,
                      from.z + (away * maths::cosine(direction) >> 12)});
    return at;
}

// red to yellow for one that burns, blue to light blue for one that freezes; it gets smaller in the puddle's last steps
void show_puddle_flame(CPU* c, u32 puddle, u32 at) {
    constexpr u32 BURNING = 0x0000C0, FREEZING = 0xC00000, LOOK = 6;
    const u32 green = random_number() & 127;
    const u32 colour = (burns(puddle) ? BURNING : FREEZING) | green << 8;
    const s32 left = steps_left(puddle);
    const s32 size = left < 16 ? 64 : left <= 100 ? left * 4 : 400;
    show_flame(c, at, LOOK, (u32)size, colour, QUARTERED);
}

// a step of a puddle on the ground: it hits what stands in it and shows a flame
void burn(CPU* c, u32 puddle) {
    constexpr s32 GLOW_LASTS_LONGER = 10;
    const PlaceWords middle = words_at(shot::place.at(puddle, 0));
    const u32 glow = shot::trail(puddle);
    if (glow) seen_effect::size.set(glow, (u16)((steps_left(puddle) + GLOW_LASTS_LONGER) * 4));

    const u32 reach = shot_type::reach(shot::type(puddle));
    shot::reach.set(puddle, (u16)reach);
    shot::reach_squared.set(puddle, reach * reach);
    shot::age.set(puddle, (u16)(shot::age(puddle) + 1));
    touch(c, puddle);

    const u32 flame_at = place_for_flame(c, puddle, middle);
    show_puddle_flame(c, puddle, flame_at);
    if (!burns(puddle)) show_puddle_flame(c, puddle, flame_at);   // ice shows two
}

// ---- a shot against what it flies into
// the height of a body's upper end; up is negative
s32 top_of(u32 the_body) {
    switch (body::shape(the_body)) {
    case body::BALL: return (s16)(body::y(the_body) - body::radius(the_body));
    case body::PILLAR: return (s16)(body::y(the_body) - body::pillar_height(the_body) / 2);
    case body::BOX: return (s16)(body::y(the_body) - body::box_height(the_body) / 2);
    default: return 0;
    }
}

// What a shot goes through: for its first steps who fired it and what that had locked on, and always the vehicle its
// owner sits in
bool goes_through(CPU* c, u32 the_shot, u32 one) {
    constexpr u32 JUST_FIRED = 26;                 // steps
    const u32 who = shot::owner(the_shot);
    if ((one == who || one == shot::spares(the_shot)) && shot::age(the_shot) < JUST_FIRED) return true;
    return who && kind_of_thing(c, who) == KIND_UNIT && kind_of_thing(c, one) == KIND_VEHICLE && unit::vehicle(who) == one;
}

// It lies on top of a thing, or jumps off it as it would off the ground
void land_on(u32 the_shot, u32 the_body) {
    shot::place.set(the_shot, 1, (s16)(top_of(the_body) - 1));
    const s32 thrown_back = shot::velocity(the_shot, 1) * shot_type::bounce(shot::type(the_shot));
    shot::velocity.set(the_shot, 1, (s16)(-abs(thrown_back) >> 12));
}

}

// What a shot touches where it is. One without an explosion hits it here; the others at their end.
bool shot_touches(CPU* c, u32 the_shot) {
    const Touched touched(c, ALL_THINGS, the_shot);
    bool has_touched = false;
    u32 lands_on = 0;                              // -> the body of the last thing it came down on
    for (u32 i = 0; i < touched.count(); i++) {
        const u32 one = touched[i];
        if (goes_through(c, the_shot, one)) continue;
        const u32 type = shot::type(the_shot);
        if (shot_type::reach(type) <= SMALLEST_REACH && (shot_type::flags(type) & shot_type::ENDS_ON_TOUCH)) hit(c, one, the_shot);
        has_touched = true;
        const u32 its_body = one + thing::BODY;
        if (top_of(its_body) >= shot::last_place(the_shot, 1)) lands_on = its_body;   // it was above it a step ago
    }
    if (!has_touched) return false;
    if (shot::state(the_shot) & shot::HAS_FUSE) set_flag(shot::state, the_shot, shot::FUSE_BURNS);
    set_flag(shot::body_flags, the_shot, shot::FALLS);
    if (lands_on) land_on(the_shot, lands_on);
    return true;
}

// The damage a blow does: its striker's own. An upgraded one does 5 more.
u32 blow_damage(u32 blow) {
    constexpr u32 WITHOUT_STRIKER = 2, MORE_WHEN_UPGRADED = 5;
    const u32 striker = shot::owner(blow);
    const u32 usual = striker ? unit_type::blow_damage(unit::type(striker)) : WITHOUT_STRIKER;
    return (shot::state(blow) & shot::UPGRADED ? usual + MORE_WHEN_UPGRADED : usual) & 0xFF;
}

// A unit strikes a blow.
void strike(CPU* c, u32 blow, u32 striker, u32 bone_number, s16 which_move) {
    shot::type.set(blow, 0);
    shot::owner.set(blow, striker);
    shot::striking_bone.set(blow, bone_number & 0xFFFF);
    shot::striking_move.set(blow, which_move);
    call_own(c, blow, FIRST_PLACE);
    set_flag(shot::state, blow, shot::GOING);
    lists::start_to_watch(blow, shot::owner(blow));
}

// The size of a blow and where it begins: a ball as wide as the hand or the foot that strikes. The bone's
// turn is not looked at yet, only where the striker stands and faces; the first step puts it right.
void first_place(CPU* c, u32 blow) {
    const u32 striker = shot::owner(blow);
    const u32 part = striking_part(blow);
    s32 widest = 0;
    for (u32 i = 0; i < 3; i++) widest = std::max(widest, abs((s16)(mesh_part::low_corner(part, i) - mesh_part::high_corner(part, i))));
    const u32 reach = (u32)widest / 2;
    shot::shape.set(blow, shot::SPHERE);
    shot::reach.set(blow, (u16)reach);
    shot::reach_squared.set(blow, reach * reach);

    const Vector middle = turned_around(get(mesh_part::middle, part), unit::facing(striker));
    const u32 place_at = shot::place.at(blow, 0);
    write_words(place_at, words_at(mesh_part::middle.at(part, 0)));
    write_vector(place_at, {middle.x + unit::x(striker), middle.y + unit::y(striker), middle.z + unit::z(striker)});
    call_game(c, ROUTINE_MOVE_BODY, blow + thing::BODY, place_at);
}

// A blow moves with the bone that strikes. One that leaves the map ends where it was.
void move_blow(CPU* c, u32 blow) {
    const u32 striker = shot::owner(blow);
    const u32 place_at = shot::place.at(blow, 0);
    const PlaceWords before = words_at(place_at);
    write_words(shot::last_place.at(blow, 0), before);

    const u32 the_bone = figure::bones(unit::skeleton(striker)) + shot::striking_bone(blow) * bone::SIZE;
    const Vector bone_place = {bone::place(the_bone, 0), bone::place(the_bone, 1), bone::place(the_bone, 2)};
    const Vector in_unit = turned(bone::turn, the_bone, get(mesh_part::middle, striking_part(blow)), bone_place);
    set(shot::place, blow, turned(unit::turned, striker, in_unit, {unit::x(striker), unit::y(striker), unit::z(striker)}));

    const Vector place = get(shot::place, blow);
    if (abs(place.x) > (s32)MAP_HX || abs(place.z) > (s32)MAP_HZ) {
        clear_flag(shot::state, blow, shot::GOING);
        write_words(place_at, before);
    }
    call_game(c, ROUTINE_MOVE_BODY, blow + thing::BODY, place_at);
}

// A step of a blow. It ends when it has hit, or with the move of who strikes.
bool step_blow(CPU* c, u32 blow) {
    if (!shot::owner(blow)) return false;
    const bool has_hit = touch(c, blow);
    const u32 striker = shot::owner(blow);
    const u32 its_move = (u32)(s32)shot::striking_move(blow);
    if (has_hit || unit::frame(striker, its_move) == unit::frame_last(striker, its_move)) {
        clear_flag(shot::state, blow, shot::GOING);
        const bool person = call_own(c, striker, PERSON) == 1;
        if (person && !unit::grabbed(striker)) grab_in_front(c, striker);
    } else if (shot::state(blow) & shot::GOING) {
        go_on(c, blow);
    }
    return (shot::state(blow) & shot::GOING) != 0;
}

// A blow hits what it touches. What that is depends on the type of who strikes.
// (A mistake of the game's, kept: whether a thing is spared is decided anew for a unit, a crate and a toy, but a vehicle,
// and a piece of scenery that takes no blows, are spared if the thing before them in the list was.)
bool blow_touches(CPU* c, u32 blow, bool hit_them) {
    const u32 striker = shot::owner(blow);
    BlowOfType its = {UNITS_AND_CRATES, false};
    if (striker && kind_of_thing(c, striker) == KIND_UNIT) its = blow_of_type(unit_type::number(unit::type(striker)));

    const Touched touched(c, its.kinds, blow);
    if (!hit_them) return false;
    bool has_hit = false;
    bool spared = its.spares_at_first;
    for (u32 i = 0; i < touched.count(); i++) {
        const u32 one = touched[i];
        if (one == shot::owner(blow)) continue;
        switch (kind_of_thing(c, one)) {
        case KIND_UNIT:
            spared = strike_unit(c, striker, one);
            break;
        case KIND_VEHICLE:
            if (strikes_sparks(unit_type::number(unit::type(striker)))) show_sparks(c, blow, one);
            break;
        case KIND_SCENERY:
            if (scenery_takes_blows(one)) spared = false;
            break;
        default:
            spared = false;
        }
        if (spared) continue;
        has_hit = true;
        hit(c, one, blow);
    }
    return has_hit;
}

// The third sort of blow, on what it touches: a stunned unit is grabbed, and no one of the own team is hurt.
bool third_blow_touches(CPU* c, u32 blow, bool hit_them) {
    const Touched touched(c, UNITS_AND_CRATES, blow);
    if (!hit_them) return false;
    bool has_touched = false;
    for (u32 i = 0; i < touched.count(); i++) {
        const u32 one = touched[i];
        if (one == shot::owner(blow)) continue;
        has_touched = true;
        bool own_team = false;
        if (kind_of_thing(c, one) == KIND_UNIT) {
            if (stunned(one)) grab(c, shot::owner(blow), one);
            own_team = team::number(unit::team(one)) == team::number(unit::team(shot::owner(blow)));
        }
        if (!own_team) hit(c, one, blow);
    }
    return has_touched;
}

// The only step of an explosion: it hits all it touches.
void step_blast(CPU* c, u32 blast) { touch(c, blast); }

// An explosion or a puddle hits all it touches, whoever it is, but for the one thing in `locked`.
void blast_touches(CPU* c, u32 blast, bool hit_them) {
    const Touched touched(c, ALL_THINGS, blast);
    if (!hit_them) return;
    for (u32 i = 0; i < touched.count(); i++) {
        const u32 one = touched[i];
        if (one != shot::spares(blast)) hit(c, one, blast);
    }
}

// A step of a puddle. It falls to the ground and burns there, or freezes, until its time is over; water
// puts a fire out at once.
bool step_puddle(CPU* c, u32 puddle) {
    const u32 place_at = shot::place.at(puddle, 0);
    const s32 ground = (s32)call_game(c, ROUTINE_GROUND_HEIGHT, place_at);
    if (shot::place(puddle, 1) < ground) {        // up is negative
        fall(c, puddle);
    } else if (burns(puddle) && (call_game(c, ROUTINE_GROUND_KIND, place_at) & GROUND_KIND_MASK) == WATER) {
        call_game(c, ROUTINE_SHOW, SHOW_STEAM, place_at, 0);
        return false;
    } else {
        burn(c, puddle);
    }
    if (steps_left(puddle) > 0) return true;
    if (burns(puddle)) call_game(c, ROUTINE_SHOW, SHOW_SMOKE, place_at, 0);
    return false;
}

// ---------------------------------------------------------------- still called by their addresses (recomp/shots.inc)
u32 shot_touches(CPU* c) { return shot_touches(c, c->r[4]); }                                   // GAME 8010B484
u32 blow_damage(CPU* c) { return blow_damage(c->r[4]); }                                        // GAME 8010D2F4
void strike(CPU* c) { strike(c, c->r[4], c->r[5], c->r[6], (s16)c->r[7]); }                     // GAME 8010D334
void first_place(CPU* c) { first_place(c, c->r[4]); }                                           // GAME 8010D39C
u32 step_blow(CPU* c) { return step_blow(c, c->r[4]); }                                         // GAME 8010D5A0
void move_blow(CPU* c) { move_blow(c, c->r[4]); }                                               // GAME 8010D704
u32 sort_of_blow(CPU*) { return (u32)BlowSort::FIRST; }                                         // GAME 8010D8F0
u32 blow_touches(CPU* c) { return blow_touches(c, c->r[4], c->r[5] == HIT_THEM); }              // GAME 8010D8F8
void spark(CPU* c) { show_sparks(c, c->r[4], c->r[5]); }                                        // GAME 8010DC0C
u32 sort_of_second_blow(CPU*) { return (u32)BlowSort::SECOND; }                                 // GAME 8010DD18
u32 third_blow_touches(CPU* c) { return third_blow_touches(c, c->r[4], c->r[5] == HIT_THEM); }  // GAME 8010DDA8
u32 sort_of_third_blow(CPU*) { return (u32)BlowSort::THIRD; }                                   // GAME 8010DF08
u32 step_blast(CPU* c) { step_blast(c, c->r[4]); return 0; }                                    // GAME 8010E010
u32 blast_touches(CPU* c) { blast_touches(c, c->r[4], c->r[5] == HIT_THEM); return 0; }         // GAME 8010E04C
u32 step_puddle(CPU* c) { return step_puddle(c, c->r[4]); }                                     // GAME 8010E298

}
