// ai_team_orders.cpp - the goals with which a mind gives an order, to itself or to its team (sorts 5, 23, 46, 118, 160,
// 167-170, 175, 176, 235, 236, 239 and 240; ai.h). Each is over with its first bit.
//
// The Buddy a player steers has a mind too: that is how the player's orders reach the others.
#include "game/data/mind_numbers.h"
#include "ai.h"
#include "game/battle/effects/effects.h"
#include "game/battle/effects/marks.h"
#include "game/battle/buddies/species_types.h"
#include "game/battle/buddies/units.h"
#include "game/battle/effects/effect_types.h"
#include "game/battle/input/input_routines.h"
#include "game/battle/teams/teams.h"
#include <iterator>
#include <limits>

namespace ai {
namespace {

constexpr u32 LOUDEST = 4095;
constexpr u32 LOOK_FOR_A_PLACE = 145;               // the order when no one is left to help
constexpr s32 VOTE_OF_AN_ORDER = 75;                // the points an order from someone is held with

// ------------------------------------------------------------------ to itself
// What a unit in some states looks like it is at: one of the flags LOOK_OF_A_JOB covers in its state_flags
constexpr u32 LOOK_OF_A_JOB = 0x00780000;
u32 look_in_state(u32 state) {
    switch (state) {
    case 46: case 112: case 113: case 115: case 131: return 0x00080000;
    case 45: return 0x00100000;
    case 106: return 0x00200000;
    case 75: return 0x00400000;
    default: return 0;
    }
}

// These orders have a number with them, where others have their time
u32 number_with_it(const Job& job) { return order_row::time(goal::order_row(job.of_goal)); }

// GAME 800D94CC: into another state, whose number is with the order
void change_state(const Job& job) {
    const u32 state = number_with_it(job);
    const u32 other_flags = unit::state_flags(job.buddy) & ~LOOK_OF_A_JOB;
    unit::gait_number.set(job.buddy, 0);
    unit::state_flags.set(job.buddy, other_flags | look_in_state(state));
    mind::attitude_given.set(job.of_mind, 0);
    enter_state(job.buddy + unit::MIND, state, VOTE_OF_AN_ORDER);
}

// Of some of its state_flags only the one with the order stays
void show_instead(const Job& job, u32 flags) {
    unit::state_flags.set(job.buddy, (unit::state_flags(job.buddy) & ~flags) | number_with_it(job));
}

// GAME 800DE8C8: over its capsule
void show_sign(const Job& job) {
    const u32 SIGNS = 0x00070000;                   // SAYS_HURT, SAYS_NO_AMMO and one between them
    show_instead(job, SIGNS);
}

// GAME 800DE994
void show_look(const Job& job) { show_instead(job, LOOK_OF_A_JOB); }

// GAME 800D9DE4: the state it is in becomes the attitude it was given, as if from outside
void keep_attitude(const Job& job) { mind::attitude_given.set(job.of_mind, mind::state(job.buddy + unit::MIND)); }

// GAME 800D9E8C
void drop_attitude(const Job& job) { mind::attitude_given.set(job.of_mind, 0); }

// GAME 800D967C: the number with the order is that of what it says
void say(const Job& job) {
    const auto& sounds = mind_numbers().sounds_to_say;
    const u32 which = (u16)number_with_it(job), sound = which < std::size(sounds) ? sounds[which] : 0;
    type_of_unit(job.buddy).say(job.c, job.buddy, sound, LOUDEST);
}

// ------------------------------------------------------------------ to whom it goes with
// Another member of the computer's that no one has given an attitude yet
bool is_free(u32 member, u32 buddy) {
    return member != buddy && unit::control(member) != unit::BY_PLAYER && !mind::attitude_given(member + unit::MIND);
}

// GAME 800D97D4: the first such member, 0 none
u32 free_member(u32 buddy) {
    u32 found = 0;
    each_member(unit::team(buddy), [&](u32 member) {
        if (is_free(member, buddy)) found = member;
        return !found;
    });
    return found;
}

// Ours, for an order given with the pointer: the nearest to a place of the other members that are alive and `would_go`, 0 none
template <class WouldGo> u32 nearest_member(u32 buddy, const maths::Vector& place, WouldGo would_go) {
    u32 found = 0;
    s64 least = std::numeric_limits<s64>::max();
    each_member(unit::team(buddy), [&](u32 member) {
        if (member == buddy || unit::state_flags(member) & unit::GONE || !would_go(member)) return true;
        const maths::Vector at = shots::vector_at(member + unit::POSITION);
        const s64 x = at.x - place.x, z = at.z - place.z, distance = x * x + z * z;
        if (distance < least) {
            least = distance;
            found = member;
        }
        return true;
    });
    return found;
}

// Where an order of the Buddy's is about: its enemy, or else the point it has in mind, or else where it stands
maths::Vector place_of_order(const Job& job) {
    if (job.enemy) return shots::vector_at(job.enemy + thing::POSITION);
    return shots::vector_at(has_point(job.of_mind) ? job.of_mind + mind::POINT : job.buddy + unit::POSITION);
}

// The member that goes: by the pointer's order if the Buddy gives one, or else the game's own choice
u32 member_to_go_with(const Job& job) {
    const auto pointed = pointer_orders::choose(job.buddy);
    if (!pointed) return free_member(job.buddy);
    const bool with_weapon = job.enemy && pointed->about && ai_order_takes_weapon(job.buddy, (ThingKind)(pointed->about - 1), job.enemy);
    return ai_member_for_pointer(job.buddy, pointed->whom, pointed->member, job.enemy, place_of_order(job), with_weapon);
}

struct GoWithFreeMember final : Goal {
    using Goal::Goal;
    bool act(const Job& job) const override;
};

// GAME 800D98A8: with no one to go with it makes a smaller goal, and is to be started again when that is over
bool GoWithFreeMember::act(const Job& job) const {
    const u32 member = member_to_go_with(job);
    if (!member) {
        goal_make(job.c, job.of_goal, LOOK_FOR_A_PLACE);
        goal_to_start_again(job.of_goal);
        return true;
    }
    watch(job.of_mind, mind::friend_unit, member);
    return goal_finish_well(job.c, job.of_goal);
}

// ------------------------------------------------------------------ to its team
// The mark over what an order is about: a new one takes the place of the last
void mark_enemy(const Job& job, u32 order) {
    const s16 HEIGHT = 256;
    const u32 its_team = unit::team(job.buddy);
    const u32 last_mark = team::order_mark(its_team);
    if (last_mark) effects::type_of_effect(last_mark).end(job.c, last_mark, true);
    const u32 mark = effects::take_effect();
    marks::begin_over_head(job.c, mark, {its_team, job.enemy + thing::POSITION, effects::HIDES_WHAT_IS_BEHIND, job.enemy, HEIGHT, (s32)order});
    team::order_mark.set(its_team, mark);
    type_of_thing(job.enemy).point_out(job.c, job.enemy, order, 0);
    teams::count_order(its_team, order);
}

// Only a player is shown what the order is about
void show_order(const Job& job, u32 order) {
    if (unit::control(job.buddy) == unit::BY_PLAYER && job.enemy) mark_enemy(job, order);
}

void tell(const Job& job, u32 whom, u32 order) {
    unit_give_order(job.c, job.buddy, whom, order, (u32)VOTE_OF_AN_ORDER);
}

// GAME 800D9B30 (with 800D997C): to its friend, and to all who sit in a vehicle with that one
void order_friend(const Job& job) {
    const u32 order = number_with_it(job);
    show_order(job, order);
    if (!mind::friend_unit(job.of_mind)) return;
    tell(job, mind::friend_unit(job.of_mind), order);
    const u32 whose_friend = mind::friend_unit(job.of_mind);
    const u32 its_vehicle = unit::vehicle(whose_friend);
    if (!its_vehicle) return;
    for (u32 seat = 0; seat < vehicle::MOST_SEATS; seat++) {
        const u32 rider = vehicle::seats(its_vehicle, seat);
        if (rider && rider != whose_friend && rider != job.buddy) tell(job, rider, order);
    }
}

// GAME 800DEB98
void order_others(const Job& job, u32 order) {
    each_member(unit::team(job.buddy), [&](u32 member) {
        if (member != job.buddy) tell(job, member, order);
        return true;
    });
}

// GAME 800D9BD0 (with 800D9C20)
void order_team(const Job& job) {
    const u32 order = number_with_it(job);
    show_order(job, order);
    order_others(job, order);
}

// To take over what the one who gives it has in mind: its enemy, its crate... (sort 7, ai_turn.cpp, which does nothing for 163)
enum TakeOver : u32 { MY_ENEMY = 157, MY_CRATE = 159, MY_ITEM = 161, MY_163 = 163, MY_VEHICLE = 178, MY_THING_248 = 567, WHERE_I_GO = 616 };

// The order for its friend, by the one it carries out itself, 0 none
u32 order_for_friend(u32 number) {
    switch (number) {
    case 131: return WHERE_I_GO;
    case 156: return MY_ENEMY;
    case 158: return MY_CRATE;
    case 160: return MY_ITEM;
    case 162: return MY_163;
    case 176: return MY_VEHICLE;
    case 565: return MY_THING_248;
    default: return 0;
    }
}

// GAME 800DEA74
void have_friend_take_over(const Job& job) {
    const u32 order = order_for_friend(job.order());
    if (order) tell(job, mind::friend_unit(job.of_mind), order);
}

struct OthersTakeOver final : Goal {
    TakeOver what;
    constexpr OthersTakeOver(u32 its_mark, TakeOver its_order) : Goal(its_mark), what(its_order) {}
    bool act(const Job& job) const override {
        return over_at_once(job, [this](const Job& at_work) { order_others(at_work, what); });
    }
};

} // namespace

const Goal& CHANGE_STATE = OneDeed<change_state>{ra(0x800C52FCu)};
const Goal& SAY_SOMETHING = OneDeed<say>{ra(0x800C529Cu)};
const Goal& SHOW_SIGN = OneDeed<show_sign>{ra(0x800C583Cu)};
const Goal& SHOW_LOOK = OneDeed<show_look>{ra(0x800C57DCu)};
const Goal& KEEP_ATTITUDE = OneDeed<keep_attitude>{ra(0x800C53BCu)};
const Goal& DROP_ATTITUDE = OneDeed<drop_attitude>{ra(0x800C535Cu)};
const Goal& ORDER_FRIEND = OneDeed<order_friend>{ra(0x800C547Cu)};
const Goal& ORDER_TEAM = OneDeed<order_team>{ra(0x800C541Cu)};
const Goal& GO_WITH_FREE_MEMBER = GoWithFreeMember{ra(0x800C54DCu)};
const Goal& FRIEND_TAKES_OVER = OneDeedWhenPossible<have_friend_take_over, has_friend>{ra(0x800C5ADCu)};
const Goal& OTHERS_TAKE_ENEMY = OthersTakeOver{ra(0x800C5A7Cu), MY_ENEMY};
const Goal& OTHERS_TAKE_CRATE = OthersTakeOver{ra(0x800C59BCu), MY_CRATE};
const Goal& OTHERS_TAKE_ITEM = OthersTakeOver{ra(0x800C595Cu), MY_ITEM};
const Goal& OTHERS_TAKE_163 = OthersTakeOver{ra(0x800C5A1Cu), MY_163};
const Goal& OTHERS_TAKE_THING_248 = OthersTakeOver{ra(0x800C589Cu), MY_THING_248};

} // namespace ai

bool ai_order_takes_weapon(u32 buddy, ThingKind kind, u32 about) {
    const u32 its_team = unit::team(buddy);
    switch (kind) {
    case KIND_VEHICLE: return teams::vehicle_is_enemy(its_team, about);
    case KIND_SCENERY: return !(scenery::flags(about) & scenery::BASE) || teams::base_is_enemy(its_team, about);
    default: return false;
    }
}

// Who goes when a Buddy's player gives an order with the pointer (pointer_orders.cpp): the member the player chose; or the member
// the order is about, who is told himself; or the free member nearest to its place, and with none free the nearest that hears.
// with_weapon: the nearest of those that can fire, as the others would not go
u32 ai_member_for_pointer(u32 buddy, pointer_order::Whom whom, u32 member, u32 about, const maths::Vector& place, bool with_weapon) {
    const u32 its_team = unit::team(buddy);
    const auto can_go = [&](u32 one) { return one && one != buddy && !(unit::state_flags(one) & unit::GONE) && unit_hears_orders(one); };
    const auto can_do = [&](u32 one) { return unit_hears_orders(one) && (!with_weapon || ai_unit_has_a_shot(one)); };
    if (whom == pointer_order::MEMBER) {
        const u32 chosen = member < team::UNIT_PLACES ? team::units(its_team, member) : 0;
        return can_go(chosen) ? chosen : 0;
    }
    bool about_member = false;
    ai::each_member(its_team, [&](u32 one) {
        about_member = one == about;
        return !about_member;
    });
    if (about_member && can_go(about)) return about;
    const u32 free = ai::nearest_member(buddy, place, [&](u32 one) { return ai::is_free(one, buddy) && can_do(one); });
    return free ? free : ai::nearest_member(buddy, place, can_do);
}

// ------------------------------------------------------------------ as the game called them, with their arguments in the registers (game/tests)
using namespace ai;

u32 ai_state_act(CPU* c) { return CHANGE_STATE.act({c, c->r[4]}); }                                               // GAME 800D94CC
u32 ai_say_act(CPU* c) { return SAY_SOMETHING.act({c, c->r[4]}); }                                                // GAME 800D967C
u32 ai_free_member_act(CPU* c) { return GO_WITH_FREE_MEMBER.act({c, c->r[4]}); }                                  // GAME 800D98A8
u32 ai_order_friend_act(CPU* c) { return ORDER_FRIEND.act({c, c->r[4]}); }                                        // GAME 800D9B30
u32 ai_order_team_act(CPU* c) { return ORDER_TEAM.act({c, c->r[4]}); }                                            // GAME 800D9BD0
u32 ai_keep_attitude_act(CPU* c) { return KEEP_ATTITUDE.act({c, c->r[4]}); }                                      // GAME 800D9DE4
u32 ai_drop_attitude_act(CPU* c) { return DROP_ATTITUDE.act({c, c->r[4]}); }                                      // GAME 800D9E8C
u32 ai_sign_act(CPU* c) { return SHOW_SIGN.act({c, c->r[4]}); }                                                   // GAME 800DE8C8
u32 ai_look_act(CPU* c) { return SHOW_LOOK.act({c, c->r[4]}); }                                                   // GAME 800DE994
u32 ai_tell_friend_act(CPU* c) { return FRIEND_TAKES_OVER.act({c, c->r[4]}); }                                    // GAME 800DEA74
u32 ai_others_take_enemy_act(CPU* c) { return OTHERS_TAKE_ENEMY.act({c, c->r[4]}); }                              // GAME 800DECB8
u32 ai_others_take_crate_act(CPU* c) { return OTHERS_TAKE_CRATE.act({c, c->r[4]}); }                              // GAME 800DED50
u32 ai_others_take_item_act(CPU* c) { return OTHERS_TAKE_ITEM.act({c, c->r[4]}); }                                // GAME 800DEDE8
u32 ai_others_take_163_act(CPU* c) { return OTHERS_TAKE_163.act({c, c->r[4]}); }                                  // GAME 800DEF18
u32 ai_others_take_vehicle_act(CPU* c) { return OthersTakeOver(ra(0x800C58FCu), MY_VEHICLE).act({c, c->r[4]}); }  // GAME 800DEE80: no order has it
u32 ai_others_take_thing_248_act(CPU* c) { return OTHERS_TAKE_THING_248.act({c, c->r[4]}); }                      // GAME 800DEFB0
