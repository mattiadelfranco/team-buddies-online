// online_bot.cpp - test harness, see online_bot.h: what the bot wants to do, and the buttons it holds for that.
// It steers one Buddy, as a player does; the computer plays the others of its team. It keeps one errand at a time:
//   without a weapon   takes one that lies about; or opens what is stacked on its team's pad; or brings a crate there
//   with one           goes after the nearest enemy and shoots, moving from side to side
// TB_BOT=1 lets it play, TB_BOT=log also writes each errand to the log.
#ifdef TB_BOT
#include "online_bot.h"
#include "game/battle/map/ground.h"
#include "game/battle/match/battle_program.h"
#include "game/platform/platform_common.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"
#include "game/battle/camera/view_camera.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <random>
#include <string>

namespace bot {
namespace {

// ---------------------------------------------------------------- the game's places used here, only read
const u32 BATTLE_STATE = ra(0x800BDF8Cu);            // 1: running
const u32 ITEMS_IN_USE = ra(0x800B5874u);            // game_list; the items: items_at()

// ---------------------------------------------------------------- how it plays. Times are in frames, distances in map units
constexpr int THINKS_EVERY = 20;                     // what it does next and which way, three times a second: as fast as a person
constexpr int GIVES_UP_AFTER = 12 * 60;              // on an errand that comes to nothing,
constexpr int FORGETS_AFTER = 15 * 60;               // and may try the same again then
constexpr s32 TURNS_BY = 90;                         // the most its aim turns in a frame: half round in 0.4 s
constexpr s32 AIMED = 160;                           // it shoots when its aim is no further off than this
constexpr int SHOOTS_FOR = 50, RESTS_FOR = 40;       // in turns, so that a person can live through it
constexpr s32 SHOOTS_FROM = 6000;                    // the most, with a weapon that has no limit
constexpr s32 ARM = 200;                             // from how far it strikes with its hands
constexpr s32 HEART_WITHIN = 5000;                   // it goes so far for one when it is badly hurt

int s_now = 0;                                       // frames of this battle
std::minstd_rand s_chance(std::random_device{}());   // its own: the game's random numbers are the match's
int chance(int below) { return (int)(s_chance() % (u32)below); }

Vector place_of(u32 thing) { return {thing::x(thing), thing::y(thing), thing::z(thing)}; }

// ---------------------------------------------------------------- the pad
struct Hands {
    u16 buttons = 0;                                 // in the game's own bits (unit::FIRE_BUTTON ...)
    s32 walks = -1, aims = -1;                       // the angles in the world, -1 none
};

// Which button of the pad does what is for the view to say
u16 pad_buttons(u32 view, u16 buttons_of_game) {
    constexpr u32 BUTTONS_OF_GAME = 14;
    u16 buttons = 0;
    for (u32 i = 0; i < BUTTONS_OF_GAME; i++)
        if (buttons_of_game >> i & 1) buttons |= mem_read16(view::buttons(view) + i * sizeof(u16));
    return buttons;
}

// One way of the stick pushed by a share of all it can be: near its middle the game takes no notice (view_controller.cpp)
u8 pushed(double share) {
    constexpr double MIDDLE = 128, NOTHING_UNTIL = 48, MOST = 127;
    if (std::fabs(share) < 0.02) return (u8)MIDDLE;
    return (u8)std::lround(MIDDLE + std::copysign(NOTHING_UNTIL + std::fabs(share) * (MOST - NOTHING_UNTIL), share));
}

void press(PadState& pad, u32 view, const Hands& hands) {
    constexpr double TO_RADIANS = 3.14159265358979 / 2048;
    constexpr u16 AT_REST = 0x8080;
    pad.buttons = pad_buttons(view, hands.buttons);
    pad.lx = pad.ly = pad.rx = pad.ry = 0x80;
    if (hands.walks >= 0) {                          // the game turns the stick by where the camera is
        const double angle = (hands.walks - camera::angles(view::camera(view), 1)) * TO_RADIANS;
        pad.lx = pushed(std::sin(angle));
        pad.ly = pushed(-std::cos(angle));
    }
    if (hands.aims >= 0) {                           // as a mouse does (battle_mouse.cpp)
        const u16 word = (u16)(mouse_aim_at(hands.aims) ^ AT_REST);
        pad.rx = (u8)(word >> 8);
        pad.ry = (u8)word;
    }
}

// ---------------------------------------------------------------- what it sees
bool is_there(u32 unit) { return unit && !(unit::state_flags(unit) & unit::GONE); }
u32 seen_as(u32 unit) { return unit::vehicle(unit) ? unit::vehicle(unit) : unit; }   // who drives is where the vehicle is

// It has something to shoot with
bool is_armed(u32 me) {
    const u32 weapon = unit::in_hand(me);
    return weapon && unit::ammo(me) >= weapon_type::ammo_a_shot(weapon::type(weapon));
}

s32 shoots_from(u32 me) {
    if (!is_armed(me)) return ARM;
    const u32 type = weapon::type(unit::in_hand(me)), range = shot_type::range(weapon_type::shot(type));
    const u32 reach = weapon_type::reach(type) ? (u32)weapon_type::reach(type) : range;
    return reach ? std::min((s32)reach, SHOOTS_FROM) : SHOOTS_FROM;
}

std::map<u32, int> s_given_up;                       // what came to nothing, and when it can be tried again
bool worth_trying(u32 thing) {
    const auto found = s_given_up.find(thing);
    return found == s_given_up.end() || found->second < s_now;
}

// The nearest thing of those that `each` goes through; `each` calls its argument with every one that will do
template <class Each> u32 nearest(const Vector& to, s32 within, Each each) {
    u32 best = 0;
    each([&](u32 thing) {
        const s32 away = distance(to, place_of(thing));
        if (away < within && worth_trying(thing)) best = thing, within = away;
    });
    return best;
}
constexpr s32 ANYWHERE = 0x7FFFFFFF;

u32 nearest_enemy(u32 me) {
    const u32 its_team = unit::team(me);
    u32 enemy = 0;
    s32 best = ANYWHERE;
    for (u32 i = 0; i < team::enemies.count; i++) {
        const u32 other = team::enemies(its_team, i);
        for (u32 place = 0; other && place < team::UNIT_PLACES; place++) {
            const u32 unit = team::units(other, place);
            if (!is_there(unit) || unit::effect_flags(unit) & unit::OUT_OF_SIGHT) continue;
            const s32 away = distance(place_of(me), place_of(seen_as(unit)));
            if (away < best) best = away, enemy = unit;
        }
    }
    return enemy;
}

template <class Wanted> u32 nearest_item(u32 me, s32 within, Wanted wanted) {
    return nearest(place_of(me), within, [&](auto will_do) {
        for (u32 i = game_list::first(ITEMS_IN_USE); i != game_list::END; i = game_list::next(ITEMS_IN_USE, i)) {
            const u32 item = items_at() + i * item::SIZE;
            if (!(item::flags(item) & item::TAKEN) && wanted(item::type(item))) will_do(item);
        }
    });
}

template <class Wanted> u32 nearest_crate(u32 me, Wanted wanted) {
    return nearest(place_of(me), ANYWHERE, [&](auto will_do) {
        for (u32 i = 0; i < crates_most(); i++) {
            const u32 crate = crates_at() + i * crate::SIZE;
            const bool in_use = crate::sides(crate) != crate::NO_CRATE && !(crate::state(crate) & (crate::LOOSE | crate::CARRIED | crate::IN_VEHICLE));
            const bool plain = !(crate::flags(crate) & (crate::PARACHUTE | crate::BLACK | crate::STAYS | crate::OVER));
            if (in_use && plain && wanted(crate)) will_do(crate);
        }
    });
}

u32 crates_in(u32 pile) {
    const u32 sides = crate::sides(pile);
    return (sides & 3) * (sides >> 2 & 3) * (sides >> 4 & 3);
}

// Its pad's first square with room, the lower layer first. -> false: there is none
bool free_square(u32 its_pad, Vector& middle) {
    constexpr u32 LAYERS = 2;                        // the game stacks no higher
    if (!its_pad || pad::off(its_pad)) return false;
    const u32 columns = pad::width(its_pad) / terrain::SQUARE, rows = pad::depth(its_pad) / terrain::SQUARE;
    for (u32 square = 0; square < LAYERS * pad::LAYER; square++) {
        const u32 column = square % pad::SIDE, row = square % pad::LAYER / pad::SIDE;
        if (column >= columns || row >= rows || pad::places(its_pad, square)) continue;
        middle = {pad::x(its_pad) + (s32)column * terrain::SQUARE + terrain::HALF_SQUARE, 0,
                  pad::z(its_pad) + (s32)row * terrain::SQUARE + terrain::HALF_SQUARE};
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- what it wants
enum class Does { NOTHING, LEAVE_VEHICLE, TAKE, LIFT, STACK, PUT_DOWN, OPEN, FIGHT };
const char* const NAMES[] = {"nothing", "leave the vehicle", "take", "lift", "stack", "put down", "open", "fight"};

struct Errand {
    Does does = Does::NOTHING;
    u32 thing = 0;                                   // what it is about
    Vector at = {0, 0, 0};                           // where that is,
    s32 near = 0;                                    // and how near it has to be to do it
};

constexpr s32 WALKS_INTO = 40, LIFTS_FROM = 330, STACKS_FROM = 330, OPENS_FROM = 420;
u32 s_pile = 1;                                      // it opens a pile of so many crates or more: small and big weapons, by chance

Errand choose(u32 me) {
    if (unit::vehicle(me)) return {Does::LEAVE_VEHICLE, unit::vehicle(me), place_of(me), ANYWHERE};
    const u32 its_pad = team::pad(unit::team(me)), enemy = nearest_enemy(me);
    const bool badly_hurt = unit::hurt(me) * 2 > unit::life(me);
    const auto fight = [&]() -> Errand { return {Does::FIGHT, enemy, place_of(seen_as(enemy)), shoots_from(me)}; };

    if (const u32 load = unit::carries(me)) {
        Vector square;
        const bool can_stack = !(is_armed(me) && enemy) && !(crate::flags(load) & crate::STAYS) && free_square(its_pad, square);
        if (can_stack) return {Does::STACK, load, square, STACKS_FROM};
        return {Does::PUT_DOWN, load, place_of(me), ANYWHERE};
    }
    if (badly_hurt)
        if (const u32 heart = nearest_item(me, HEART_WITHIN, [](u32 toy) { return toy::number(toy) == toy::HEART; }))
            return {Does::TAKE, heart, place_of(heart), WALKS_INTO};
    if (is_armed(me) && enemy) return fight();
    if (const u32 weapon = nearest_item(me, ANYWHERE, [](u32 toy) { return toy::kind(toy) == toy::WEAPON; }))
        return {Does::TAKE, weapon, place_of(weapon), WALKS_INTO};

    const auto own_pile = [&](u32 least) {
        return nearest_crate(me, [&](u32 crate) {
            const u32 on = crate::on_pad(crate);
            return on != crate::NO_PAD && pad_at(on) == its_pad && crates_in(crate) >= least;
        });
    };
    if (const u32 pile = own_pile(s_pile)) return {Does::OPEN, pile, place_of(pile), OPENS_FROM};
    // with no room on its pad, or none left of it, it opens the crates where they lie
    Vector square;
    const bool can_stack = free_square(its_pad, square);
    if (const u32 crate = nearest_crate(me, [](u32 crate) { return crate::sides(crate) == crate::SINGLE && crate::on_pad(crate) == crate::NO_PAD; }))
        return can_stack ? Errand{Does::LIFT, crate, place_of(crate), LIFTS_FROM} : Errand{Does::OPEN, crate, place_of(crate), OPENS_FROM};
    if (const u32 pile = own_pile(1)) return {Does::OPEN, pile, place_of(pile), OPENS_FROM};
    if (enemy) return fight();
    return {};
}

// ---------------------------------------------------------------- how it does it
Ground s_ground;
Errand s_errand;
int s_errand_began = 0;
Vector s_next_place;                                 // where it walks first on its way
bool s_in_view = false;                              // nothing stands between it and its enemy
s32 s_aim = 0;                                       // where it aims, which follows what it wants to aim at
int s_side = 1, s_side_until = 0;                    // it moves to this side of its enemy until then
Vector s_stood_at;                                   // where it was, to notice that it gets nowhere,
int s_stood_since = 0, s_frees_itself_until = 0, s_frees_itself_to = 0;   // and how it then gets free

bool only_now_and_then(int frames, int of) { return s_now % of < frames; }   // a button pressed again and again

// How the battle goes, for the log
void tell_score(u32 me) {
    std::string all;
    for (u32 number = 0; number < TEAM_PLACES; number++) {
        const u32 one = team_at(number);
        if (!team::pad(one)) continue;
        all += " " + std::to_string(number) + (one == unit::team(me) ? " (its own): " : ": ") + std::to_string(team::alive(one));
        if (pad::off(team::pad(one))) all += " without a base";
    }
    const Vector at = place_of(me);
    plog("bot: at %d %d, walks to %d %d for %d %d%s\n", at.x, at.z, s_next_place.x, s_next_place.z, s_errand.at.x, s_errand.at.z,
         s_in_view ? ", in view" : "");
    plog("bot: %d s, Buddies alive in each team:%s\n", s_now / 60, all.c_str());
}

void think(u32 me) {
    constexpr int TELLS_EVERY = 10 * 60;
    static const bool tells = !strcmp(getenv("TB_BOT"), "log");
    if (tells && s_now % TELLS_EVERY < THINKS_EVERY) tell_score(me);
    const Errand errand = choose(me);
    if (errand.does != s_errand.does || errand.thing != s_errand.thing) {
        if (s_errand.does == Does::OPEN) s_pile = 1u << chance(3);
        s_errand_began = s_now;
        if (tells) plog("bot: %s, %d away, life %d of %d, ammunition %d\n", NAMES[(int)errand.does], distance(place_of(me), errand.at),
                        unit::life(me) - unit::hurt(me), unit::life(me), unit::ammo(me));
    }
    s_errand = errand;
    if (errand.does != Does::FIGHT && s_now - s_errand_began > GIVES_UP_AFTER) s_given_up[errand.thing] = s_now + FORGETS_AFTER;
    s_ground.look();
    s_next_place = s_ground.first_step(place_of(me), errand.at, errand.near);
    s_in_view = s_ground.straight(place_of(me), errand.at) || distance(place_of(me), errand.at) < ARM * 2;
}

void aim(Hands& hands, s32 wanted) {
    const s32 off = ((wanted - s_aim + 2048) & 4095) - 2048;
    s_aim = (s_aim + std::clamp(off, -TURNS_BY, TURNS_BY)) & 4095;
    hands.aims = s_aim;
}
bool is_aimed(s32 wanted) { return std::abs(((wanted - s_aim + 2048) & 4095) - 2048) < AIMED; }

// It walks, and when it does not come forward it jumps off to one side
void walk(Hands& hands, u32 me, s32 angle) {
    constexpr int NOTICES_AFTER = 45, FREES_ITSELF_FOR = 30;
    constexpr s32 COMES_FORWARD = 90, TO_THE_SIDE = 900;
    if (s_now - s_stood_since > NOTICES_AFTER) {
        if (distance(place_of(me), s_stood_at) < COMES_FORWARD) {
            s_frees_itself_until = s_now + FREES_ITSELF_FOR;
            s_frees_itself_to = chance(2) ? TO_THE_SIDE : -TO_THE_SIDE;
        }
        s_stood_at = place_of(me);
        s_stood_since = s_now;
    }
    hands.walks = angle;
    if (s_now >= s_frees_itself_until) return;
    hands.walks = (angle + s_frees_itself_to) & 4095;
    if (only_now_and_then(6, 15)) hands.buttons |= unit::JUMP_BUTTON;
}

void fight(Hands& hands, u32 me) {
    const Vector here = place_of(me), enemy = place_of(seen_as(s_errand.thing));
    const s32 away = distance(here, enemy), most = shoots_from(me), to_enemy = angle_to(here, enemy);
    const bool armed = is_armed(me), can_hit = away < most && s_in_view;
    if (away < most * 5 / 4) aim(hands, to_enemy);
    if (can_hit && is_aimed(to_enemy)) {
        if (armed && only_now_and_then(SHOOTS_FOR, SHOOTS_FOR + RESTS_FOR)) hands.buttons |= unit::FIRE_BUTTON;
        if (!armed && only_now_and_then(4, 24)) hands.buttons |= unit::ACT_BUTTONS;
    }
    if (!can_hit || away > most * 3 / 4) return walk(hands, me, angle_to(here, away < ARM * 2 ? enemy : s_next_place));
    if (!armed) return;
    // near enough: from side to side round its enemy, back a little when it is very near
    constexpr s32 QUARTER = 1024, BACKWARDS = 500, VERY_NEAR = 700;
    if (s_now >= s_side_until) {
        s_side = chance(2) ? 1 : -1;
        s_side_until = s_now + 40 + chance(80);
    }
    walk(hands, me, (to_enemy + s_side * (QUARTER + (away < VERY_NEAR ? BACKWARDS : 0))) & 4095);
}

// Everything else is done at a place, with a press of one button
void do_at_place(Hands& hands, u32 me, u16 button) {
    const Vector here = place_of(me);
    if (distance(here, s_errand.at) > s_errand.near) return walk(hands, me, angle_to(here, s_next_place));
    const s32 to_it = angle_to(here, s_errand.at);
    aim(hands, to_it);
    if (is_aimed(to_it) && only_now_and_then(4, 24)) hands.buttons |= button;
}

Hands play(u32 me) {
    Hands hands;
    switch (s_errand.does) {
    case Does::NOTHING: break;
    case Does::FIGHT: fight(hands, me); break;
    case Does::TAKE: walk(hands, me, angle_to(place_of(me), s_next_place)); break;
    case Does::LIFT: do_at_place(hands, me, unit::USE_BUTTON); break;
    case Does::OPEN: do_at_place(hands, me, unit::ACT_BUTTONS); break;
    case Does::STACK: do_at_place(hands, me, unit::USE_BUTTON); break;
    case Does::PUT_DOWN: if (only_now_and_then(4, 24)) hands.buttons = unit::USE_BUTTON; break;
    case Does::LEAVE_VEHICLE: if (only_now_and_then(4, 24)) hands.buttons = unit::ACT_BUTTONS; break;
    }
    if (hands.aims < 0 && hands.walks >= 0) s_aim = hands.walks;   // it looks where it walks
    return hands;
}

bool in_battle() {
    return mem_read32(BATTLE_STATE) == 1 && battle_is_loaded() && !netplay_warping() && !battle_over();
}

}
}

// platform_common.cpp, once a frame: what the player at this machine presses is in g_pads, nobody else has seen it yet
void online_bot_input() {
    using namespace bot;
    static const bool plays = getenv("TB_BOT") != nullptr;
    if (!plays) return;
    if (!in_battle()) {
        s_now = 0;
        s_errand = {};
        s_errand_began = s_stood_since = s_frees_itself_until = s_side_until = 0;
        s_given_up.clear();
        return;
    }
    const int player = netplay_active() ? netplay_local_slot() : 0;
    const u32 me = unit_of_player(player), view = view_link::view(view_link_of_player(player));
    if (!is_there(me) || unit::state_flags(me) & unit::JUST_BORN) return;
    if (s_now++ % THINKS_EVERY == 0) think(me);
    press(g_pads[0], view, play(me));
}
#endif
