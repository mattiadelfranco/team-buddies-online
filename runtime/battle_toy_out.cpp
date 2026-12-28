// battle_toy_out.cpp - the rewrite's battle family: what becomes of a toy that comes out of a crate or that the level lays
// down. A weapon or a power-up lies on the ground as an item. A vehicle or a Buddy takes its place in the battle at once,
// and when there is no room for it power-ups fly out instead. And which small power-ups a loose crate hides.
#include "game_records.h"
#include "stack_room.h"
#include "teams.h"
#include "units.h"

namespace {

const u32 ROUTINE_RANDOM = ra(0x800209DCu);
const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu);        // (along x, along z): the angle of that direction
const u32 ROUTINE_TOY = ra(0x8007409Cu);             // (toy::row) -> the toy
const u32 ROUTINE_TELL_NAME = ra(0x800744E8u);       // (a toy, whether as a hint): shows a player its name, the first time only
const u32 ROUTINE_TOY_COMES_OUT = ra(0x800704B4u);   // (a toy, for which unit, -> a place) -> the item it is, 0 none
const u32 ROUTINE_NEW_FIGURE = ra(0x800ADA68u);      // () -> a figure
const u32 ROUTINE_SHOW_MODEL = ra(0x800ADAD8u);      // (a figure, a group of models, which of them)
const u32 ROUTINE_NEW_VEHICLE = ra(0x800F23F4u);     // (its number, -> a place) -> a vehicle that stands there
const u32 ROUTINE_NEW_BUDDY = ra(0x80070E48u);       // (a type) -> a new unit of the teams
const u32 ROUTINE_SET_CAMERA_MODE = ra(0x800A1F9Cu); // (a camera, camera::mode)
constexpr u32 WEAPON_MODELS = 4;                     // a group of models
constexpr u32 KEEPS_ITS_KIND = 52;                   // unit_type::number: a team of these gets more of them, whatever the toy

const u32 VEHICLE_LIST = ra(0x8011736Cu);            // of the vehicles in the battle, and of the guns they have
const u32 GUN_LIST = ra(0x801198D8u);
constexpr u32 GUNS_OF_A_VEHICLE = 2;                 // at most

// A toy on its way out of a crate
struct Toy {
    u32 toy;
    u32 item;                                        // the record it has as long as it is not known what it becomes
    u32 who;                                         // the unit that opened the crate, 0 no one
    u32 place;                                       // -> where it comes out
};

void copy_position(u32 to, u32 from) {
    position::first_half.set(to, position::first_half(from));
    position::second_half.set(to, position::second_half(from));
}

// Small power-ups fly out all round, each higher than the one before
void scatter_powerups(CPU* c, u32 place, u32 count) {
    constexpr u32 FULL_CIRCLE = 4096;
    constexpr u16 SPEED = 30;
    constexpr s32 FIRST_RISE = 75, RISE_MORE = 32, RISE_UNIT = 64;
    const u32 first_angle = call_game(c, ROUTINE_RANDOM);
    for (u32 i = 0; i < count; i++) {
        const u32 which = call_game(c, ROUTINE_RANDOM) & 1 ? toy::FIRST_POWERUP : toy::FIRST_POWERUP + 1;
        const u32 toy = call_game(c, ROUTINE_TOY, which);
        c->r[6] = place;
        const u32 one = call_game(c, ROUTINE_TOY_COMES_OUT, toy, 0);
        if (!one) continue;
        thing::heading.set(one, (u16)((first_angle + i * FULL_CIRCLE / count) & ANGLE_MASK));
        item::push.set(one, SPEED);
        item::speed_y.set(one, (s16)(-(FIRST_RISE + RISE_MORE * (s32)i) * RISE_UNIT));
    }
}

// ---------------------------------------------------------------- what stays on the ground
void lie_down(const Toy& it, u16 steps) {
    constexpr u16 RADIUS = 128;
    const u32 its_body = it.item + thing::BODY;
    body::shape.set(its_body, body::BALL);
    body::radius.set(its_body, RADIUS);
    body::radius_squared.set(its_body, RADIUS * RADIUS);
    item::steps_left.set(it.item, steps);
    copy_position(it.item + item::POSITION, it.place);
}

void weapon_lies(CPU* c, const Toy& it) {
    constexpr u16 STEPS = 200;
    lie_down(it, STEPS);
    const u32 its_figure = call_game(c, ROUTINE_NEW_FIGURE);
    figure::model.set(its_figure, 0);
    figure::bones.set(its_figure, 0);
    c->r[6] = toy::number(it.toy) & 0xFFFF;
    call_game(c, ROUTINE_SHOW_MODEL, its_figure, WEAPON_MODELS);
    thing::skeleton.set(it.item, its_figure);
    item::flags.set(it.item, item::GIVES_WEAPON);
}

void powerup_lies(CPU* c, const Toy& it) {
    constexpr u16 STEPS = 400;
    lie_down(it, STEPS);
    thing::skeleton.set(it.item, 0);
    if (toy::row(it.toy) != toy::BELL) return;
    item::steps_left.set(it.item, item::FOR_EVER);
    const u32 colour = call_game(c, ROUTINE_RANDOM) & item::BELL_COLOUR;
    item::flags.set(it.item, (u16)(item::flags(it.item) | colour));
}

// ---------------------------------------------------------------- a vehicle
bool room_for_vehicle() {
    return game_list::used(VEHICLE_LIST) < vehicles_most() && game_list::used(GUN_LIST) + GUNS_OF_A_VEHICLE < guns_most();
}

void vehicle_comes(CPU* c, const Toy& it) {
    constexpr u32 POWERUPS_INSTEAD = 12;
    if (!room_for_vehicle()) return scatter_powerups(c, it.place, POWERUPS_INSTEAD);
    turret_joins(call_game(c, ROUTINE_NEW_VEHICLE, toy::number(it.toy), it.place), it.who);
    if (it.who && unit::control(it.who) == unit::BY_PLAYER) call_game(c, ROUTINE_TELL_NAME, it.toy, 0);
}

// ---------------------------------------------------------------- a Buddy
u32 new_member(CPU* c, const Toy& it, u32 a_team) {
    const bool keeps = unit_type::number(unit::type(it.who)) == KEEPS_ITS_KIND;
    const u32 one = call_game(c, ROUTINE_NEW_BUDDY, keeps ? KEEPS_ITS_KIND : toy::number(it.toy) & 0xFFFF);
    copy_position(one + thing::POSITION, it.place);
    join_team(c, a_team, one);
    show_colour_of(one, a_team);
    set_control(c, one, unit::BY_COMPUTER);
    return one;
}

// Half a square away from the place, so that the new one has room
void step_back_from(CPU* c, u32 one, u32 place) {
    constexpr u32 STEP_SHIFT = 4;                    // 4096 >> 4 is 256, and 512 are a square
    const u32 angle = call_game(c, ROUTINE_ANGLE_OF, (u32)(thing::x(one) - position::x(place)), (u32)(thing::z(one) - position::z(place)));
    const Flat away = direction_at(angle);
    thing::x.set(one, (s16)(thing::x(one) + (away.x >> STEP_SHIFT)));
    thing::z.set(one, (s16)(thing::z(one) + (away.z >> STEP_SHIFT)));
}

// In a mission the view of who opened the crate turns to one that greets, and does not follow the opener meanwhile
void look_at_new_member(CPU* c, u32 opener, u32 one) {
    if (unit::control(opener) != unit::BY_PLAYER || !(unit_type::flags_68(unit::type(one)) & unit_type::GREETS)) return;
    if (!setup::has(MATCH_SETUP, battle_trait::IS_MISSION)) return;
    call_game(c, ROUTINE_SET_CAMERA_MODE, view::camera(unit::view(opener)), camera::LOOKS_AT_FACE);
    follow_in_view(c, unit::view(opener), one);
}

void buddy_comes(CPU* c, const Toy& it) {
    constexpr u32 POWERUPS_INSTEAD = 4;
    if (!it.who) return;
    const u32 a_team = unit::team(it.who);
    if (!team_room(team::number(a_team), team::alive(a_team))) return scatter_powerups(c, it.place, POWERUPS_INSTEAD);
    const u32 one = new_member(c, it, a_team);
    step_back_from(c, it.who, it.place);
    if (setup::tutorial(MATCH_SETUP)) return;
    look_at_new_member(c, it.who, one);
    if (team::number(a_team) < setup::players(MATCH_SETUP)) call_game(c, ROUTINE_TELL_NAME, it.toy, 0);
}

// -> whether it stays on the ground, in the record that was made ready for it
bool comes_out(CPU* c, const Toy& it) {
    item::state.set(it.item, item::state(it.item) | item::IN_AIR);
    item::type.set(it.item, it.toy);
    item::flags.set(it.item, 0);
    switch (toy::kind(it.toy)) {
    case toy::POWERUP: powerup_lies(c, it); return true;
    case toy::WEAPON: weapon_lies(c, it); return true;
    case toy::VEHICLE: vehicle_comes(c, it); return false;
    case toy::BUDDY: buddy_comes(c, it); return false;
    default: return true;
    }
}

// ---------------------------------------------------------------- the toys that a loose crate hides
constexpr s32 WHOLE = 4096;                          // of a share
const u32 ROUTINE_HEALTH_SHARE = ra(0x800768E4u);    // (a thing) -> how much of its life is left, of 4096
const u32 ROUTINE_TOY_OF_PILE = ra(0x800EA494u);     // (which pile, whether the second of its two) -> the toy
const u32 POWERUPS = ra(0x800BFEF4u);                // -> powerup_row for each

// What the unit that opened it is short of: the shares by which a heart or ammunition is drawn
struct Needs { u32 life, ammunition; };

Needs needs_of(CPU* c, u32 who) {
    constexpr u32 FULL_LOAD = 500, AMMUNITION_COUNTS = 4;
    const u32 life = (u32)(WHOLE - (s32)call_game(c, ROUTINE_HEALTH_SHARE, who));
    return {life, unit::in_hand(who) ? (FULL_LOAD - unit::ammo(who)) * AMMUNITION_COUNTS : 0};
}

// A heart or ammunition, the more likely the more it is needed
u32 draw_hidden_toy(CPU* c, const Needs& needs) {
    constexpr u32 HIDDEN_PILE = (u32)-2, EVEN_CHANCE = 250;   // so much for each, whatever is needed
    const u32 drawn = call_game(c, ROUTINE_RANDOM) % (needs.life + needs.ammunition + 2 * EVEN_CHANCE);
    return call_game(c, ROUTINE_TOY_OF_PILE, HIDDEN_PILE, drawn >= needs.life + EVEN_CHANCE);
}

// What it needs after this heart. The game means what is still missing and works out what it will have: a unit that is not
// badly hurt seems to need hearts more than ever once there is one.
u32 needs_after_heart(u32 who, u32 a_heart) {
    constexpr u32 BY_ZERO = ~0u;                     // what the console answers when no one opened the crate, and `who` is 0
    const s32 life = unit::life(who);
    if (!life) return BY_ZERO;
    const u32 row = mem_read32(POWERUPS) + toy::number(a_heart) * powerup_row::SIZE;
    const u32 will_have = (u32)(s16)(life - unit::hurt(who)) + powerup_row::amount(row);
    return will_have * (u32)WHOLE / (u32)life;
}

// The first of them lies in the middle, the others round it
void hidden_toys_come_out(CPU* c, u32 who, u32 middle, u32 count) {
    constexpr u32 FIRST_ANGLE = 512, AWAY_SHIFT = 4, BADLY_HURT = WHOLE / 2;
    const u32 between = count < 2 ? (u32)WHOLE : (u32)WHOLE / (count - 1);
    Needs needs = needs_of(c, who);
    const StackRoom room(c, position::SIZE);
    const u32 place = room.address();
    for (u32 left = count; left-- > 0;) {
        const u32 a_toy = draw_hidden_toy(c, needs);
        copy_position(place, middle);
        if (left) {
            const Flat away = direction_at(FIRST_ANGLE + left * between);
            position::x.set(place, (s16)(position::x(place) + (away.x >> AWAY_SHIFT)));
            position::z.set(place, (s16)(position::z(place) + (away.z >> AWAY_SHIFT)));
        }
        if (toy::row(a_toy) == toy::HEART && needs.life < BADLY_HURT) needs.life = needs_after_heart(who, a_toy);
        c->r[6] = place;
        call_game(c, ROUTINE_TOY_COMES_OUT, a_toy, who);
    }
}

}  // namespace

// ENG 800731E8 (the unit that opened it, -> a place, how many): the toys a loose crate hides
void battle_hidden_toys_out(CPU* c) { hidden_toys_come_out(c, c->r[4], c->r[5], c->r[6]); }

// ENG 80073640 (an item's record, a toy, the unit that opened the crate or 0, -> a place) -> 1: the item stays; 0: the
// toy is no item, and who called gives the record back
bool battle_toy_out(CPU* c) {
    const Toy it = {c->r[5], c->r[4], c->r[6], c->r[7]};
    c->r[2] = comes_out(c, it);
    return true;
}
