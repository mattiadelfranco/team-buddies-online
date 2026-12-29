// unit_dying.cpp - the rewrite's units family: how a unit that has died goes: it swells and bursts, and its hands fly away.
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_FLASH_STEP = ra(0x800768A0u);      // (thing): one step of its flash after a hit
const u32 ROUTINE_FLASH = ra(0x80076790u);           // (a thing, which, 0): SOOT makes it black for good
const u32 ROUTINE_WARM_STEP = ra(0x80076214u);       // (a thing): its warmth goes on towards that of the place it is in
const u32 ROUTINE_BURST = ra(0x80064678u);           // (a unit): it bursts, in debris or splinters of ice
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // (): the record of a small effect, 0 when there are too many
const u32 ROUTINE_MAKE_BURST_OF_LIGHT = ra(0x800871F0u); // (a small effect, how it looks, -> its place, its size, 0)
const u32 ROUTINE_SHOW = ra(0x80084868u);            // (which of the ready-made effects, -> a place, 0)
const u32 ROUTINE_POSE = ra(0x800ADD90u);            // (a pose file, a frame, -> the first bone's matrix, which bones)
const u32 ROUTINE_FOLLOW_GROUND = ra(0x80075AC8u);   // (a thing): it goes on the way it was going, and stands on the ground there
const u32 ROUTINE_NEW_UNIT = ra(0x800E3650u);        // (): a free place in the list of units
const u32 ROUTINE_BEGIN_UNIT = ra(0x80066F90u);      // (that place, 1: it is in the battle) -> the same, now a ghost
const u32 ROUTINE_SET_TEAM = ra(0x8005469Cu);        // (a unit, a team): it is that team's, and stands on its pad
const u32 ROUTINE_SET_CONTROL = ra(0x80057FB4u);     // (a unit, unit::BY_PLAYER or BY_COMPUTER, 0)
const u32 ROUTINE_EQUIP = ra(0x8005B490u);           // (a unit): what its type comes with
const u32 ROUTINE_JOIN_TEAM = ra(0x80078D34u);       // (a team, a unit): among its members
const u32 ROUTINE_MARK_DEATH = ra(0x800A7BA4u);      // (the colour of a team, -> a place): what comes down where one of it died
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 POSE_FILES = ra(0x800BFFECu);              // -> each pose file in memory
const u32 UNIT_TYPES = ra(0x80119B00u);              // -> the numbers of each type (unit_type)

// ---------------------------------------------------------------- the game's numbers
constexpr u32 GHOST = 34;                            // a type of unit
constexpr u32 SOOT = 5;                              // of ROUTINE_FLASH
constexpr s32 A_DEGREE = 64, COLD = -100 * A_DEGREE; // of unit::warmth
constexpr u32 BURSTS_AT = 7000, SWELLS_IN_A_STEP = 1600, HAS_BURST = 10000;   // of unit::swollen
constexpr u32 LAST_STEP = 125;                       // of unit::blink_steps, which counts the steps since it burst
constexpr u32 SHOW_PUFF = 17, SHOW_SMOKE = 20;
constexpr u32 SMOKES_FROM = 6, SMOKES_UNTIL = 25;    // steps

u32 ending_of(u32 buddy) { return unit::effect_flags(buddy) & unit::ENDING; }
void drop_flag(u32 buddy, u32 flag) { unit::state_flags.set(buddy, unit::state_flags(buddy) & ~flag); }
Space place_of(u32 one) { return {unit::x(one), unit::y(one), unit::z(one)}; }

// ---------------------------------------------------------------- it bursts
void light_up(CPU* c, u32 buddy, u32 look, u32 size) { show_burst_of_light(c, buddy + unit::BODY + body::POSITION, look, size); }

void burst(CPU* c, u32 buddy) {
    call_game(c, ROUTINE_BURST, buddy);
    switch (ending_of(buddy)) {
    case unit::BURNT: light_up(c, buddy, 4, 2000); break;
    case unit::UNSEEN: break;
    default: light_up(c, buddy, 3, 256); break;
    }
    unit::swollen.set(buddy, HAS_BURST);
    drop_flag(buddy, unit::HEAD_SHOWN);
}

void swell_until_it_bursts(CPU* c, u32 buddy) {
    const u32 ending = ending_of(buddy);
    if (ending == unit::IN_PIECES || ending == unit::UNSEEN) {
        drop_flag(buddy, unit::HEAD_SHOWN);
        return;
    }
    if (unit::swollen(buddy) < BURSTS_AT) unit::swollen.set(buddy, (u16)(unit::swollen(buddy) + SWELLS_IN_A_STEP));
    const u32 swollen = unit::swollen(buddy);
    if (swollen >= BURSTS_AT && swollen < HAS_BURST) burst(c, buddy);
}

// ---------------------------------------------------------------- it is gone
bool leaves_a_ghost(u32 buddy) {
    const u32 its_team = unit::team(buddy);
    return setup::has(SETUP, battle_trait::GHOSTS) && team::alive(its_team) == 1 && unit::control(buddy) == unit::BY_PLAYER;
}

// -> false: this team has had all of its ghosts
bool take_ghost(u32 its_team) {
    const s16 left = team::ghosts_left(its_team);
    if (left > 0) team::ghosts_left.set(its_team, left - 1);
    return left != 0;
}

void send_ghost(CPU* c, u32 buddy) {
    const u32 its_team = unit::team(buddy);
    team::lost.set(its_team, 1);
    const u32 ghost = call_game(c, ROUTINE_BEGIN_UNIT, call_game(c, ROUTINE_NEW_UNIT), 1);
    const u32 type = mem_read32(UNIT_TYPES + 4 * GHOST);
    unit::type.set(ghost, type);
    unit::life.set(ghost, (s16)unit_type::life(type));
    call_game(c, ROUTINE_SET_TEAM, ghost, its_team);
    const u16 colour = (u16)team::colour(its_team);
    unit::colour.set(ghost, colour);
    unit::own_colour.set(ghost, colour);
    c->r[6] = 0;
    call_game(c, ROUTINE_SET_CONTROL, ghost, unit::BY_COMPUTER);
    call_own(c, ghost, own_routine::NEW_PICTURE);
    call_game(c, ROUTINE_EQUIP, ghost);
    call_game(c, ROUTINE_JOIN_TEAM, its_team, ghost);
    position::first_half.set(ghost + unit::POSITION, position::first_half(buddy + unit::POSITION));
    position::second_half.set(ghost + unit::POSITION, position::second_half(buddy + unit::POSITION));
}

void leave_battle(CPU* c, u32 buddy) {
    unit::state_flags.set(buddy, (unit::state_flags(buddy) | unit::REMOVED) & ~unit::DYING);
    if (leaves_a_ghost(buddy)) {
        if (take_ghost(unit::team(buddy))) send_ghost(c, buddy);
        return;
    }
    if (unit_type::number(unit::type(buddy)) != GHOST)
        call_game(c, ROUTINE_MARK_DEATH, team::colour(unit::team(buddy)), buddy + unit::POSITION);
}

// Its player goes on with the next Buddy, sooner when there was something to see
void let_player_go_on(u32 buddy, u32 steps) {
    constexpr u32 AFTER = 13, AFTER_UNSEEN = 51;
    if (unit::control(buddy) != unit::BY_PLAYER) return;
    if (steps >= (ending_of(buddy) == unit::UNSEEN ? AFTER_UNSEEN : AFTER)) view::wants_next.set(unit::view(buddy), 1);
}

// ---------------------------------------------------------------- what is seen meanwhile
// Smoke to both of its sides, where its arms were: a puff now and then, and more of it at the end
void smoke(CPU* c, u32 buddy, u32 steps) {
    constexpr s32 HIGHER = 70;
    if (steps != LAST_STEP && (steps < SMOKES_FROM || steps >= SMOKES_UNTIL)) return;
    const Flat facing = direction_at((u32)unit::facing(buddy));
    c->r[29] -= position::SIZE;
    const u32 place = c->r[29];
    position::y.set(place, (s16)(unit::y(buddy) - HIGHER));
    position::second_half.set(place, position::second_half(buddy + unit::POSITION));
    for (const s32 side : {1, -1}) {
        position::x.set(place, (s16)(unit::x(buddy) + side * (facing.z >> 6)));
        position::z.set(place, (s16)(unit::z(buddy) + side * (facing.x >> 6)));
        if (steps != LAST_STEP && maths::random_number() % 8 != 0) continue;
        c->r[6] = 0;
        call_game(c, ROUTINE_SHOW, steps == LAST_STEP ? SHOW_SMOKE : SHOW_PUFF, place);
    }
    c->r[29] += position::SIZE;
}

// The first move of its type goes on by a frame, up to the fifteenth, where it stays
void show_next_frame(CPU* c, u32 buddy) {
    constexpr s32 LAST_FRAME = 15, FIRST_STUCK = 5, NOT_REACHED = 20;
    constexpr u32 ALL_BUT_FIRST = 0x1FE;             // of its nine bones
    s32 frame = (s16)(unit::frame(buddy, unit::UPPER) + 1);
    if ((frame >= FIRST_STUCK && frame < LAST_FRAME) || frame >= NOT_REACHED) frame = LAST_FRAME;
    unit::frame.set(buddy, unit::UPPER, (s16)frame);
    const u32 pose_number = moveset::poses(unit_type::moves(unit::type(buddy)));
    c->r[6] = figure::bones(unit::skeleton(buddy));
    c->r[7] = ALL_BUT_FIRST;
    call_game(c, ROUTINE_POSE, mem_read32(POSE_FILES + 4 * pose_number), (u16)frame);
}

// Where a hand that flies is from the unit, in the unit's own axes; one that has come down is nowhere, and none is drawn
Space flying_hand(u32 buddy, u32 hand) {
    const u32 flying = unit::lost_hands(buddy, hand);
    if (!flying) {
        drop_flag(buddy, unit::ARMS_SHOWN);
        return {0, 0, 0};
    }
    const Space there = place_of(flying), here = place_of(buddy);
    const auto apart = [](s32 to, s32 from) { return (s32)(s16)map_sub16((u32)to, (u32)from); };   // on a big map it could overflow
    const Space way = {apart(there.x, here.x), apart(there.y, here.y), apart(there.z, here.z)};
    return turned(way, direction_at((u32)-unit::facing(buddy)));
}

void put_bone_at(u32 buddy, u32 number, Space place) {
    const u32 its_bone = figure::bones(unit::skeleton(buddy)) + number * bone::SIZE;
    bone::place.set(its_bone, 0, place.x);
    bone::place.set(its_bone, 1, place.y);
    bone::place.set(its_bone, 2, place.z);
}

// Each arm is two bones, a hand and its fingers
void move_hands(u32 buddy) {
    constexpr u32 FIRST_ARM = 5, BONES_OF_AN_ARM = 2;
    const Space hands[] = {flying_hand(buddy, 0), flying_hand(buddy, 1)};
    for (u32 hand = 0; hand < 2; hand++)
        for (u32 i = 0; i < BONES_OF_AN_ARM; i++) put_bone_at(buddy, FIRST_ARM + hand * BONES_OF_AN_ARM + i, hands[hand]);
}

}  // namespace

void show_burst_of_light(CPU* c, u32 place, u32 look, u32 size) {
    constexpr u32 FIFTH = 16;                        // where a routine finds what does not fit in the registers
    const u32 effect = call_game(c, ROUTINE_NEW_SPARK);
    mem_write32(c->r[29] - STACK_FOR_CALL + FIFTH, 0);
    c->r[6] = place;
    c->r[7] = size;
    call_game(c, ROUTINE_MAKE_BURST_OF_LIGHT, effect, look);
}

// ---------------------------------------------------------------- the routine
// ENG 80062AE4 (a unit that is dying): one step of it. After LAST_STEP of them its place in the list is free
void unit_dying_step(CPU* c) {
    const u32 buddy = c->r[4];
    call_game(c, ROUTINE_FLASH_STEP, buddy);
    c->r[6] = 0;
    if (ending_of(buddy) == unit::BURNT) call_game(c, ROUTINE_FLASH, buddy, SOOT);
    if (unit::warmth(buddy) <= COLD) call_game(c, ROUTINE_WARM_STEP, buddy);
    swell_until_it_bursts(c, buddy);
    if (unit::blink_steps(buddy) > LAST_STEP) leave_battle(c, buddy);
    const u32 steps = unit::blink_steps(buddy);
    let_player_go_on(buddy, steps);
    smoke(c, buddy, steps);
    unit::blink_steps.set(buddy, (u16)(steps + 1));
    show_next_frame(c, buddy);
    move_hands(buddy);
    call_game(c, ROUTINE_FOLLOW_GROUND, buddy);
}
