// battle_items.cpp - the rewrite's battle family: the items, what lies on the ground to be taken (game_records.h, item). An
// item comes from a toy, begins in a place of their list, lies there, blinks when its time is nearly up and is gone. Which
// one is the nearest is asked by the computer's minds.
//
// What becomes of the toy when it comes out is battle_toy_out.cpp's.
#include "game/battle/memory/game_records.h"
#include "game/battle/map/level_parts.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/memory/stack_room.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"

namespace items {
namespace {

const u32 LIST = ra(0x800B5874u);                    // of the places in use (game_list); the items: items_at()
const u32 ITEM_ROUTINES = ra(0x80053534u);           // thing::routines of an item,
const u32 THING_ROUTINES = ra(0x800535F0u);          // and of a thing that is of no type yet

const u32 ROUTINE_LAY_OUT_LIST = ra(0x8007490Cu);    // (a list, how many places)
const u32 ROUTINE_FORGET_ROWS = ra(0x80074834u);     // (a list): it has no rows yet
const u32 ROUTINE_TAKE_PLACE = ra(0x800749C4u);      // (a list) -> the number of the place, which is then in use
const u32 ROUTINE_FREE_PLACE = ra(0x80074A34u);      // (a list, the number of a place)
const u32 ROUTINE_BEGIN_WATCHER = ra(0x80074AB0u);   // (a record): no one watches it
const u32 ROUTINE_BEGIN_BODY = ra(0x8007CBACu);      // (a body)
const u32 ROUTINE_BEGIN_THING = ra(0x800757DCu);     // (a record, whether it is in the battle)
const u32 ROUTINE_END_THING = ra(0x800758DCu);       // (a thing, whether its memory is free again)
const u32 ROUTINE_THING_LEAVES = ra(0x80075964u);    // (a thing): off the ground's square, and no one watches it any more
const u32 ROUTINE_MOVE_THING = ra(0x80075AC8u);      // (a thing): it goes on the way it was going, and stands on the ground
const u32 ROUTINE_TOY_BECOMES = ra(0x80073640u);     // (a record, a toy, for which unit, -> a place) -> whether it is an item
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_EFFECT_AT = ra(0x80084868u);       // (which, -> a place, -> a box or 0)

constexpr u32 FREE_ITS_PLACE = 1;                    // the flags an item ends with
constexpr u32 END_FOR_GOOD = 3;

u32 item_at(u32 place) { return items_at() + place * item::SIZE; }

// ---------------------------------------------------------------- it begins and ends
u32 take_item(CPU* c) {
    if (game_list::used(LIST) >= items_most()) return 0;
    const s16 place = (s16)call_game(c, ROUTINE_TAKE_PLACE, LIST);
    const u32 one = item_at((u32)place);
    item::list_place.set(one, place);
    return one;
}

void begin_item(CPU* c, u32 one) {
    call_game(c, ROUTINE_BEGIN_THING, one, true);
    thing::routines.set(one, ITEM_ROUTINES);
    item::flags.set(one, 0);
    thing::body_flags.set(one, thing::body_flags(one) | thing::IN_BATTLE);
}

// -> the item, 0 when the toy became something else
u32 item_from_toy(CPU* c, u32 a_toy, u32 who, u32 place) {
    const u32 one = take_item(c);
    if (!one) return 0;
    begin_item(c, one);
    c->r[6] = who;
    c->r[7] = place;
    if (call_game(c, ROUTINE_TOY_BECOMES, one, a_toy)) return one;
    call_own(c, one, own_routine::END, END_FOR_GOOD);
    return 0;
}

// Bells are fetched in some missions of the story alone
bool may_lie_here(u32 a_toy) {
    return toy::row(a_toy) != toy::BELL || (setup::story(MATCH_SETUP) && setup::bells(MATCH_SETUP));
}

// ---------------------------------------------------------------- a step of it
constexpr u16 BLINKS_FROM = 75;                      // when it has fewer steps left than that

void show(u32 one, bool shown) {
    const u32 others = thing::body_flags(one) & ~thing::IN_BATTLE;
    thing::body_flags.set(one, shown ? others | thing::IN_BATTLE : others);
}

// -> whether its time is up
bool blinks_out(u32 one) {
    constexpr u16 HIDDEN_STEPS = 2;                  // two steps shown, two not
    const u16 left = item::steps_left(one);
    if (left >= BLINKS_FROM) return false;
    if (!left) return true;
    show(one, !(left & HIDDEN_STEPS));
    return false;
}

void one_step_less(u32 one) { item::steps_left.set(one, (u16)(item::steps_left(one) - 1)); }

// It blinks faster and faster, and ends a little higher up in a puff. -> whether it has
bool taken_away(CPU* c, u32 one) {
    constexpr u16 STEPS = 100, HALF = 50, QUARTER = 25;
    constexpr u16 SELDOM = 11, OFTEN = 3, EVERY_OTHER = 1;   // it is marked at the steps that have all these bits
    constexpr s16 UP = 150;
    constexpr u32 PUFF = 8;
    if (item::steps_left(one) > STEPS) item::steps_left.set(one, STEPS);
    one_step_less(one);
    const u16 left = item::steps_left(one);
    const u16 bits = left < QUARTER ? EVERY_OTHER : left < HALF ? OFTEN : SELDOM;
    const u16 others = item::flags(one) & ~item::BLINKS;
    item::flags.set(one, (left & bits) == bits ? others | item::BLINKS : others);
    if (left) return false;
    item::y.set(one, (s16)(item::y(one) - UP));
    c->r[6] = 0;
    call_game(c, ROUTINE_EFFECT_AT, PUFF, one + item::POSITION);
    return true;
}

bool weapon_step(CPU* c, u32 one) {
    constexpr u32 TURN = 32;
    if (item::flags(one) & item::GIVES_WEAPON) thing::facing.set(one, (u16)((thing::facing(one) + TURN) & ANGLE_MASK));
    if (!item::speed_y(one)) item::push.set(one, 0);
    if (item::flags(one) & item::TAKEN) return taken_away(c, one);
    if (!(item::flags(one) & item::WEARS_OFF)) return false;
    one_step_less(one);
    return blinks_out(one);
}

// The power-ups with a picture of their own float over the ground: they are drawn towards that height
void float_up_and_down(CPU* c, u32 one) {
    constexpr s32 OVER_GROUND = 64, SPEED_SHIFT = 3;
    const s32 height = ground_height(c, one + item::POSITION);
    item::speed_y.set(one, (s16)(item::speed_y(one) + height - (item::y(one) + OVER_GROUND)));
    item::y.set(one, (s16)(item::y(one) + (item::speed_y(one) >> SPEED_SHIFT)));
}

bool powerup_step(CPU* c, u32 one) {
    if (item::state(one) & item::LANDED) item::push.set(one, 0);
    if (item::steps_left(one) != item::FOR_EVER) one_step_less(one);
    const bool is_over = blinks_out(one);
    const u32 row = toy::row(item::type(one));
    const bool floats = row != toy::HEART && row != toy::AMMUNITION && row != toy::BELL;
    if (floats && !(item::state(one) & item::IN_AIR)) float_up_and_down(c, one);
    return is_over;
}

// -> whether it is gone
bool step(CPU* c, u32 one) {
    bool is_over = false;
    const u32 kind = toy::kind(item::type(one));
    if (kind == toy::WEAPON) is_over = weapon_step(c, one);
    if (kind == toy::POWERUP) is_over = powerup_step(c, one);
    call_game(c, ROUTINE_MOVE_THING, one);
    return is_over;
}

// ---------------------------------------------------------------- the nearest
struct Nearest { u32 one, distance; };               // its square; NOWHERE when there is none
constexpr u32 NOWHERE = ~0u;

u32 distance_squared(u32 place, u32 one) {
    const u32 its_place = one + item::POSITION;
    return length_squared({shots::apart(position::x(its_place), position::x(place)), shots::apart(position::y(its_place), position::y(place)),
                           shots::apart(position::z(its_place), position::z(place))});
}

// Of those that count(item, how far), and never a bell
template <class Counts> Nearest nearest(u32 place, Counts counts) {
    Nearest found = {0, NOWHERE};
    for (u32 number = game_list::first(LIST); number != game_list::END; number = game_list::next(LIST, number)) {
        const u32 one = item_at(number), distance = distance_squared(place, one);
        if (distance >= found.distance || toy::row(item::type(one)) == toy::BELL) continue;
        if (counts(one, distance)) found = {one, distance};
    }
    return found;
}

// The sorts of items a mind looks for, a bit each. Among the power-ups a heart is number 0; the game compares that number with
// the heart's row among all toys, so that a heart and ammunition always count as other power-ups.
enum Sort : u32 { SORT_AMMUNITION = 1, SORT_HEART = 2, SORT_WEAPON = 4, SORT_OTHER_POWERUP = 8 };
u32 sort_of(u32 one) {
    const u32 a_toy = item::type(one);
    if (toy::kind(a_toy) == toy::WEAPON) return SORT_WEAPON;
    if (toy::kind(a_toy) != toy::POWERUP) return 0;
    if (toy::number(a_toy) == toy::HEART) return SORT_HEART;
    return toy::number(a_toy) == toy::AMMUNITION ? SORT_AMMUNITION : SORT_OTHER_POWERUP;
}

// ---------------------------------------------------------------- those the level lays down
void lay_down(CPU* c, u32 a_toy, u32 place) {
    switch (toy::kind(a_toy)) {
    case toy::BUDDY: return;
    case toy::VEHICLE:
        if (setup::players(MATCH_SETUP)) call_game(c, ROUTINE_NEW_VEHICLE, toy::number(a_toy), place);
        return;
    default:
        item_from_toy(c, a_toy, 0, place);
    }
}

}  // namespace

// ENG 80073498 (): once, when the game's code for battles is loaded: the list has no rows yet, and all are items, of
// which none is there
void prepare(CPU* c) {
    constexpr u32 PLACES_OF_GAME = 48;
    call_game(c, ROUTINE_FORGET_ROWS, LIST);
    for (u32 place = 0; place < PLACES_OF_GAME; place++) {
        const u32 one = item_at(place);
        call_game(c, ROUTINE_BEGIN_WATCHER, one);
        thing::routines.set(one, THING_ROUTINES);
        call_game(c, ROUTINE_BEGIN_BODY, one + thing::BODY);
        thing::routines.set(one, ITEM_ROUTINES);
    }
}

// ENG 800729B0 () -> 1, always: a battle is being prepared, and none lies there
u32 lay_out_list(CPU* c) {
    call_game(c, ROUTINE_LAY_OUT_LIST, LIST, item_places());
    return 1;
}

// ENG 80071650 (): the weapons and the vehicles that the level has lying there from the start
void lay_down_the_levels(CPU* c) {
    const u32 BLACK_KINDS = ra(0x800B57F4u);         // u8 for each toy the level may name: the pile that gives it
    const u32 TOYS_OF_PILES = ra(0x8011A328u);       // -> the toy each pile gives (battle_toy)
    if (setup::has(MATCH_SETUP, battle_trait::BARE_GROUND)) return;
    const u32 part = part_of_level(c, level_part::LYING_TOYS), count = level_part::count(part);
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    for (u32 i = 0; i < count; i++) {
        const u32 record = part + level_part::RECORDS + i * lying_toy::SIZE;
        position::first_half.set(place, position::first_half(record));
        position::second_half.set(place, position::second_half(record));
        const u32 pile = mem_read8(BLACK_KINDS + (s32)lying_toy::which(record));
        position::y.set(place, (s16)ground_height(c, place));
        lay_down(c, mem_read32(battle_toy(TOYS_OF_PILES + 4 * hidden_toy_place(record, pile))), place);
    }
}

// ENG 800729E0 (a toy, for which unit or 0, -> a place) -> the item; 0: there was no room, or the toy became something else
u32 put(CPU* c) {
    const u32 a_toy = c->r[4], who = c->r[5], place = c->r[6];
    if (game_list::used(LIST) >= items_most() || !a_toy || !may_lie_here(a_toy)) return 0;
    return item_from_toy(c, a_toy, who, place);
}

// ENG 800735E4 (an item, flags): it ends, and with FREE_ITS_PLACE its place is free again
void end(CPU* c) {
    const u32 one = c->r[4], flags = c->r[5];
    thing::routines.set(one, ITEM_ROUTINES);
    call_game(c, ROUTINE_THING_LEAVES, one);
    call_game(c, ROUTINE_END_THING, one, false);
    if (flags & FREE_ITS_PLACE) call_game(c, ROUTINE_FREE_PLACE, LIST, (u32)(s32)item::list_place(one));
}

// ENG 80073BDC (an item): it is hit. A power-up that has been there for a while goes up in smoke
void hit(CPU* c) {
    constexpr u16 SAFE_ABOVE = 350;                  // steps left
    constexpr u32 CLOUDS = 3;
    constexpr Cloud SMOKE = {3, 150, 0x808080, 0x060606, 0};
    const u32 one = c->r[4];
    const u16 left = item::steps_left(one);
    if (toy::kind(item::type(one)) != toy::POWERUP || left > SAFE_ABOVE) return;   // FOR_EVER is above it too
    for (u32 i = 0; i < CLOUDS; i++) show_cloud(c, call_game(c, ROUTINE_NEW_EFFECT), one + item::POSITION, 0, SMOKE);
    call_own(c, one, own_routine::END, END_FOR_GOOD);
}

// What the others ask of anything they meet (thing::Routine), answered for an item
// ENG 80073548 () -> what sort of record it is
u32 tell_kind(CPU*) { return KIND_TOY; }

// ENG 80073550 () -> what the computer takes it for
u32 tell_sort(CPU*) { return thing::ITEM; }

// ENG 80073FDC () -> how much of its warmth it keeps: it has none
u32 tell_warmth_kept(CPU*) { return 0; }

// ENG 80072AC4 (): a step of all that lies there
void step_all(CPU* c) {
    // the one after it is read last: what an item does in its step can add others
    for (u32 number = game_list::first(LIST); number != game_list::END; number = game_list::next(LIST, number)) {
        const u32 one = item_at(number);
        if (step(c, one)) call_own(c, one, own_routine::END, END_FOR_GOOD);
    }
}

// ENG 80072C18 (-> where to write it, -> a place, further than this, nearer than that or 0 for no limit) -> how far the
// nearest is, NOWHERE when there is none, and then nothing is written; distances are squares
u32 nearest_between(CPU* c) {
    const u32 answer_at = c->r[4], place = c->r[5], least = c->r[6], most = c->r[7];
    const Nearest found = nearest(place, [&](u32, u32 distance) { return distance > least && (!most || distance < most); });
    if (found.one) mem_write32(answer_at, found.one);
    return found.distance;
}

// ENG 80072D5C (-> a place, Sort: a bit for each) -> the nearest of those, 0 none
u32 nearest_of_sorts(CPU* c) {
    const u32 place = c->r[4], sorts = c->r[5];
    return nearest(place, [&](u32 one, u32) { return (sort_of(one) & sorts) != 0; }).one;
}

}  // namespace items
