// unit_bump.cpp - the rewrite's units family: what a unit's body is in after its step. It comes to stand on that thing
// or is put back beside it, and lands on another unit's head to that one's harm.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_TOUCHED_BODIES = ra(0x8006CD34u);  // (kinds of thing, a body, -> where to list the bodies it is in, 1) -> how many
const u32 ROUTINE_BACK_IN_PLACE = ra(0x80076970u);   // (a unit): if it was launched it is not any more
const u32 ROUTINE_UNIT_IN_VIEW = ra(0x80079E54u);    // (a team) -> its unit that a view follows, 0 none
const u32 ROUTINE_OPEN_CRATE = ra(0x800E6CB4u);      // (a crate, who opened it)
const u32 ROUTINE_SET_TOUCHED = ra(0x80075788u);     // (a unit, a thing or 0): unit::touched, with its ties
const u32 ROUTINE_ROLL_OVER = ra(0x800787D4u);       // (a unit, whom it comes down on): the push both take from it
const u32 ROUTINE_SLIDE_OFF = ra(0x8009205Cu);       // (scenery, -> a place on it, -> the speed to add to, -> the speed it has)
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (x, z) -> the angle of that direction
const u32 ROUTINE_EDGE_AT = ra(0x80080F24u);         // (a body, an angle) -> how far its edge is from its middle that way
const u32 ROUTINE_BODY_FOLLOWS = ra(0x80081BE8u);    // (a unit): its body goes where it is
const u32 ROUTINE_TIE = ra(0x800725A4u), ROUTINE_UNTIE = ra(0x80074B50u); // (who points, at what)
const u32 ROUTINE_PUT_DOWN_AT = ra(0x800ABA10u);     // (a unit, -> the place its load would come down at)
const u32 ROUTINE_TOP_OF_PAD = ra(0x800E9AC8u);      // (a stacking pad, -> a place over it) -> how high what lies there reaches

// ---------------------------------------------------------------- the game's numbers
constexpr u32 PUMPED_FULL = 3072;                    // of unit::swollen: anything that pricks bursts it
constexpr u32 DEADLY = 999;                          // more than any unit's life
constexpr u32 ENDS_OPENED = 3;                       // how a crate goes
constexpr u32 OPENED_VOICE = 34, SQUASHED_VOICE = 54;
constexpr u32 ROLLER = 31;                           // a type of unit that rolls over the others
constexpr u32 BULKY = 5, BULKY_PLACED = 39, OTHER_ROLLER = 38;   // types it does not
constexpr s16 BOUNCE_UPWARDS = -8960;
constexpr s32 BOUNCE_SPEED = 35;                     // in 64ths of a direction's 4096
constexpr s32 GAP = 2;                               // left between two bodies
constexpr u32 NEXT_TRY = 512;                        // an eighth of a turn
constexpr u32 WHAT_STANDS = 1u << KIND_UNIT | 1u << KIND_CRATE | 1u << KIND_VEHICLE | 1u << KIND_SCENERY;

void drop_state(u32 buddy, u32 flags) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flags); }

// The bodies a unit's body is in, in the order the game finds them. The list is on the game's stack while this lives.
class Touched {
public:
    Touched(CPU* c, u32 buddy) : cpu_(c), buddy_(buddy) {
        c->r[29] -= TOUCHES_MOST * 4;
        list_ = c->r[29];
        look();
    }
    ~Touched() { cpu_->r[29] += TOUCHES_MOST * 4; }
    Touched(const Touched&) = delete;
    void look() {                                    // once more, from where it is now
        cpu_->r[6] = list_;
        cpu_->r[7] = 1;
        count_ = call_game(cpu_, ROUTINE_TOUCHED_BODIES, WHAT_STANDS, buddy_ + unit::BODY);
    }
    u32 count() const { return count_; }
    u32 operator[](u32 index) const { return mem_read32(list_ + index * 4); }

private:
    CPU* cpu_;
    u32 buddy_, list_ = 0, count_ = 0;
};

bool is_its_own(u32 buddy, u32 thing) {
    return thing == unit::carries(buddy) || thing == unit::grabbed(buddy) || thing == unit::held_by(buddy);
}

// The last of what it touches counts, whatever else it is in. Pumped up to the full it does not feel scenery, unless
// that pricks
struct Bump { u32 body; bool bursts; };              // 0: nothing but what it carries or what holds it
Bump find_bump(CPU* c, u32 buddy, const Touched& touched) {
    Bump bump{0, false};
    for (u32 i = 0; i < touched.count(); i++) {
        const u32 thing = body::thing(touched[i]);
        if (unit::swollen(buddy) >= PUMPED_FULL && kind_of(c, thing) == KIND_SCENERY) {
            if (scenery_type::flags(scenery::type(thing)) & scenery_type::PRICKS) return {touched[i], true};
        } else if (!is_its_own(buddy, thing)) {
            bump.body = touched[i];
        }
    }
    return bump;
}

// ---------------------------------------------------------------- on its way into the battle
// Whatever it comes down on, but for another unit, it has arrived
void arrive_on(CPU* c, u32 buddy, u32 thing) {
    if (!(unit::state_flags(buddy) & unit::JUST_BORN) || kind_of(c, thing) == KIND_UNIT) return;
    drop_state(buddy, unit::JUST_BORN | unit::HELPLESS);
    unit::body_flags.set(buddy, (unit::body_flags(buddy) | unit::ON_FOOT) & ~unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    const u32 followed = call_game(c, ROUTINE_UNIT_IN_VIEW, unit::team(buddy));
    if (followed) give_view_back(c, followed);
}

// A mission's black crate opens for whoever touches it
bool opens_black_crate(CPU* c, u32 buddy, u32 thing) {
    if (kind_of(c, thing) != KIND_CRATE || !(crate::flags(thing) & crate::BLACK)) return false;
    call_game(c, ROUTINE_OPEN_CRATE, thing, buddy);
    call_own(c, thing, own_routine::END, ENDS_OPENED);
    say(c, buddy, OPENED_VOICE);
    return true;
}

// ---------------------------------------------------------------- on top of it
s16 top_of(u32 of_body) {
    const s32 middle = (u16)body::y(of_body);
    switch (body::shape(of_body)) {
    case body::BALL: return (s16)(middle - body::radius(of_body));
    case body::PILLAR: return (s16)(middle - body::pillar_height(of_body) / 2);
    case body::BOX: return (s16)(middle - body::box_height(of_body) / 2);
    }
    return 0;
}

bool is_squashed(u32 buddy, u32 other) {
    if (team::number(unit::team(other)) == team::number(unit::team(buddy))) return false;
    const u32 number = (u16)unit_type::number(unit::type(other));
    return number != BULKY && number != BULKY_PLACED && number != ROLLER && number != OTHER_ROLLER;
}

// It bounces off the head of another, which is hit if it is of another team
void bounce_off(CPU* c, u32 buddy, u32 other) {
    if (unit::team(other) != unit::team(buddy)) call_own(c, other, own_routine::HIT, buddy);
    unit::body_flags.set(buddy, unit::body_flags(buddy) | unit::SPUN | unit::IN_AIR);
    if (unit_type::number(unit::type(buddy)) == ROLLER) {
        call_game(c, ROUTINE_ROLL_OVER, buddy, other);
        if (is_squashed(buddy, other)) say(c, buddy, SQUASHED_VOICE);
    }
    const Flat ahead = direction_at(unit::walk_angle(buddy));
    unit::speed_y.set(buddy, BOUNCE_UPWARDS);
    unit::push.set(buddy, 0);
    unit::speed_x.set(buddy, (s16)(ahead.x * BOUNCE_SPEED >> 6));
    unit::speed_z.set(buddy, (s16)(ahead.z * BOUNCE_SPEED >> 6));
}

void stand_on(CPU* c, u32 buddy, u32 thing) {
    unit::body_flags.set(buddy, ((unit::body_flags(buddy) & ~unit::IN_AIR) | unit::ON_THING) & ~unit::SPUN);
    call_game(c, ROUTINE_BACK_IN_PLACE, buddy);
    const u32 before = unit::stands_on(buddy);
    unit::speed_y.set(buddy, 0);
    if (before) call_game(c, ROUTINE_UNTIE, buddy, before);
    call_game(c, ROUTINE_TIE, buddy, thing);
    unit::stands_on.set(buddy, thing);
    if (kind_of(c, thing) != KIND_SCENERY || !(scenery::flags(thing) & scenery::SLOPING)) return;
    c->r[6] = unit::thrown_x.at(buddy);
    c->r[7] = unit::speed_x.at(buddy);
    call_game(c, ROUTINE_SLIDE_OFF, thing, unit::x.at(buddy));
}

// ---------------------------------------------------------------- beside it
bool is_on_map(s16 x, s16 z) {
    return position::x(MAP_LEAST) < x && x < position::x(MAP_MOST) && position::z(MAP_LEAST) < z && z < position::z(MAP_MOST);
}

// It comes to touch the thing from the side it is on; where that is off the map, from the next side that is not
void put_beside(CPU* c, u32 buddy, u32 other_body) {
    clear_vector(unit::thrown_x.at(buddy));
    u32 angle = call_game(c, ROUTINE_ANGLE_OF, (u32)(unit::x(buddy) - body::x(other_body)), (u32)(unit::z(buddy) - body::z(other_body)));
    const u32 its_way = (u32)(s32)(s16)angle;
    s32 apart = (s32)call_game(c, ROUTINE_EDGE_AT, other_body, its_way);
    apart += (s32)call_game(c, ROUTINE_EDGE_AT, buddy + unit::BODY, its_way) + GAP;
    do {
        const Flat way = direction_at(angle);
        unit::x.set(buddy, (s16)(body::x(other_body) + (product(way.x, apart) >> 12)));
        unit::z.set(buddy, (s16)(body::z(other_body) + (product(way.z, apart) >> 12)));
        angle += NEXT_TRY;
    } while (!is_on_map(unit::x(buddy), unit::z(buddy)));
}

void meet(CPU* c, u32 buddy, u32 other_body) {
    const u32 thing = body::thing(other_body);
    call_game(c, ROUTINE_SET_TOUCHED, buddy, thing);
    if (top_of(other_body) < position::y(buddy + unit::LAST_PLACE)) return put_beside(c, buddy, other_body);
    unit::y.set(buddy, top_of(other_body) - 1);
    if (kind_of(c, thing) == KIND_UNIT) bounce_off(c, buddy, thing);
    else stand_on(c, buddy, thing);
}

// Where it has been put it may be in something else: then it does not go anywhere in this step
void stay_if_in_the_way(CPU* c, u32 buddy, Touched& touched, u32 met) {
    call_game(c, ROUTINE_BODY_FOLLOWS, buddy);
    touched.look();
    bool blocked = false;
    for (u32 i = 0; i < touched.count(); i++)
        if (body::thing(touched[i]) != unit::carries(buddy) && touched[i] != met) blocked = true;
    if (!blocked) return;
    unit::x.set(buddy, position::x(buddy + unit::LAST_PLACE));
    unit::z.set(buddy, position::z(buddy + unit::LAST_PLACE));
}

}  // namespace

// Part of the turn of a unit whose last step took it somewhere. True: it was pumped up and has burst
bool bump_into_things(CPU* c, u32 buddy) {
    Touched touched(c, buddy);
    if (!touched.count()) {
        if (const u32 before = unit::stands_on(buddy)) call_game(c, ROUTINE_UNTIE, buddy, before);
        unit::stands_on.set(buddy, 0);
        return false;
    }
    const Bump bump = find_bump(c, buddy, touched);
    if (bump.bursts) {
        call_own(c, buddy, own_routine::TAKE_HARM, DEADLY);
        return true;
    }
    if (!bump.body) return false;
    const u32 thing = body::thing(bump.body);
    arrive_on(c, buddy, thing);
    const bool opened = opens_black_crate(c, buddy, thing);
    if (!opened) meet(c, buddy, bump.body);
    stay_if_in_the_way(c, buddy, touched, opened ? 0 : bump.body);
    return false;
}

// Over its own stacking pad a unit holds its load where that would come down, not in its hands (unit_place_load)
void hold_load_over_pad(CPU* c, u32 buddy) {
    if (!unit::carries(buddy)) return;
    const u32 held_at = buddy + unit::CARRIED_AT;
    c->r[29] -= position::SIZE;
    const u32 place = c->r[29];
    clear_vector(place);
    call_game(c, ROUTINE_PUT_DOWN_AT, buddy, place);
    const u32 its_pad = team::pad(unit::team(buddy));
    const s32 from_x = position::x(place) - pad::x(its_pad), from_z = position::z(place) - pad::z(its_pad);
    if (from_x > 0 && from_x < (u16)pad::width(its_pad) && from_z > 0 && from_z < (u16)pad::depth(its_pad)) {
        position::y.set(place, (s16)call_game(c, ROUTINE_TOP_OF_PAD, its_pad, place));
        mem_write32(held_at, mem_read32(place));
        mem_write32(held_at + 4, mem_read32(place + 4));
    } else {
        clear_vector(held_at);
    }
    c->r[29] += position::SIZE;
}
