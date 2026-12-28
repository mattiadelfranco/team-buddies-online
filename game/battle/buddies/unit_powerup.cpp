// unit_powerup.cpp - the rewrite's units family: what a power-up does to the unit that takes it. The strength of most is in
// the disc's table of power-ups: seconds for those that last (unit::powerup), points or rounds for the others. A weapon
// set's own power-ups are in powerup_set.cpp.
#include "game/battle/memory/game_records.h"
#include "game/battle/items/powerup_set.h"
#include "game/battle/memory/stack_room.h"
#include "units.h"
#include <algorithm>

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_FIRST_SENSOR = ra(0x800EBC84u), ROUTINE_NEXT_SENSOR = ra(0x800EBCE8u);   // (-> where it keeps count, sensor::Mode) -> it, 0 none
const u32 ROUTINE_COUNT_ITEM = ra(0x800ECCACu);      // (a sensor, an item): that has been taken
const u32 ROUTINE_TOY = ra(0x8007409Cu);             // (toy::row) -> the toy
const u32 ROUTINE_EXPLAIN_TOY = ra(0x800744E8u);     // (a toy, 0): a mission tells its player what that is, the first time
const u32 ROUTINE_ADD_LIFE = ra(0x80075FD0u);        // (a thing, how much)
const u32 ROUTINE_ADD_AMMUNITION = ra(0x80077BD4u);  // (a unit, how much)
const u32 ROUTINE_WARM = ra(0x80076714u);            // (a thing, degrees, 0): halfway from its warmth to that; a cold one becomes a block of ice
const u32 ROUTINE_SET_ATTITUDE = ra(0x800CCD58u);    // (a mind, an attitude, for how many steps)
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud) -> it (played_sound)
const u32 ROUTINE_STOP_SOUND = ra(0x8003E4B4u);
const u32 ROUTINE_IS_IN_VIEW = ra(0x8008E7E8u);      // (-> a place) -> whether a player sees it
const u32 ROUTINE_RANDOM = ra(0x800209DCu);
const u32 ROUTINE_UNTIE = ra(0x80074B50u);           // (who points, at what)
const u32 POWERUP_COUNT = ra(0x800BFEF0u), POWERUPS = ra(0x800BFEF4u);   // the disc's table: -> its rows (powerup_row)
const u32 SURPRISES = ra(0x800B29F8u);               // eight toys, a byte each: what a question mark can turn out to be
const u32 BATTLE_END = ra(0x800C0468u);              // (battle_end)

namespace powerup_row {
constexpr u32 SIZE = 8;
constexpr Field<u32> strength{4};
}

// ---------------------------------------------------------------- the power-ups that toy (game_records.h) does not name
constexpr u32 LIFE = 62, AMMUNITION = 63, ALL_LIFE = 66, ALL_AMMUNITION = 67, OTHER_FRENZY = 71, BASE_LIFE = 72, TELEPORT = 73,
              THIRD_FRENZY = 74, BLOWN_UP = 76, FROZEN = 78;

// ---------------------------------------------------------------- the game's numbers
constexpr u32 LIFE_SOUND = 10, AMMUNITION_SOUND = 9, POWERUP_SOUND = 11, BELL_SOUND = 38;
constexpr u32 SHIELD_SOUND = 22, ENGINE_SOUND = 21, SOUND_THAT_LASTS_LOUDNESS = 2048;
constexpr u32 GLAD_VOICE = 50, SURPRISED_VOICE = 51;
constexpr u32 STEPS_A_SECOND = 25, STEPS_OF_SIGN = 75;   // what does its work at once is still seen over the unit for so long
constexpr u32 AS_MUCH_AS_FITS = 9999;
constexpr s32 COLD = -300;                           // degrees; given twice, for once only goes half the way
constexpr u16 TWICE_AS_BIG = 4096;                   // of unit::swollen
constexpr u32 ATTITUDE_STEPS = 75, PHREAK_ATTITUDE = 2;
constexpr u16 NO_POWERUP = 0xFFFF;

bool is_players(u32 buddy) { return unit::control(buddy) == unit::BY_PLAYER; }

u32 sound_at(CPU* c, u32 thing, u32 sound, u32 loudness = LOUDEST) {
    c->r[6] = loudness;
    return call_game(c, ROUTINE_SOUND, sound, thing + unit::POSITION);
}

void set_attitude(CPU* c, u32 buddy, u32 attitude) {
    c->r[6] = ATTITUDE_STEPS;
    call_game(c, ROUTINE_SET_ATTITUDE, buddy + unit::MIND, attitude);
}

// ---------------------------------------------------------------- one that lasts begins and ends
void stop_its_sound(CPU* c, u32 buddy) {
    if (unit::shield_sound(buddy)) call_game(c, ROUTINE_STOP_SOUND, unit::shield_sound(buddy));
}

void end_powerup(CPU* c, u32 buddy) {
    stop_its_sound(c, buddy);
    unit::shield_sound.set(buddy, 0);
    unit::powerup.set(buddy, (s16)NO_POWERUP);
}

// The computer's go on the attack with it
void feel_strong(CPU* c, u32 buddy) {
    if (unit::control(buddy) != unit::BY_COMPUTER) return;
    set_attitude(c, buddy, mind::ON_THE_ATTACK);
    mind::attitude_given.set(buddy + unit::MIND, mind::ON_THE_ATTACK);
}

void begin_powerup(CPU* c, u32 buddy, u32 its_toy, u16 steps) {
    const s16 before = unit::powerup(buddy);
    if (before >= 0 && (u32)before != its_toy) end_powerup(c, buddy);
    unit::powerup.set(buddy, (s16)its_toy);
    unit::powerup_ticks.set(buddy, steps);
    switch ((s16)its_toy) {
    case toy::SHIELD:
        stop_its_sound(c, buddy);
        unit::shield_sound.set(buddy, sound_at(c, buddy, SHIELD_SOUND, SOUND_THAT_LASTS_LOUDNESS));
        feel_strong(c, buddy);
        break;
    case toy::GUN_FRENZY:
        feel_strong(c, buddy);
        break;
    case toy::JET_PACK: case toy::ROCKET_BOOTS: {    // silent until it flies
        stop_its_sound(c, buddy);
        const u32 engine = sound_at(c, buddy, ENGINE_SOUND, SOUND_THAT_LASTS_LOUDNESS);
        unit::shield_sound.set(buddy, engine);
        played_sound::loudness.set(engine, 0);
        break;
    }
    }
}

// ---------------------------------------------------------------- what is seen of it
constexpr u32 SIGN_OF_WHAT_ONE_GETS = 2, GREY = 0x0F0F0F;   // how a sign moves (show_sign), and what colour it fades to
constexpr u32 SIGN_OF_WHAT_ONE_TOOK = 0, LIGHTER_GREY = 0x1F1F1F;

// All these had a question mark for a picture, and that is what their sign shows, for whoever took them to find out
bool was_a_surprise(u32 its_toy) { return its_toy >= FIRST_SURPRISE && its_toy <= LAST_SURPRISE; }

u32 icon_of_bell(u32 lying) {
    constexpr u32 FIRST_BELL_ICON = 91;              // of the four, one for each colour
    constexpr u32 COLOUR_SHIFT = 8;
    return FIRST_BELL_ICON + ((item::flags(lying) & item::BELL_COLOUR) >> COLOUR_SHIFT);
}

void show_what_it_took(CPU* c, u32 buddy, u32 its_toy, u32 lying) {
    if (!call_game(c, ROUTINE_IS_IN_VIEW, unit::x.at(buddy))) return;
    const u32 pictured = was_a_surprise(its_toy) ? QUESTION_MARK : its_toy;
    const u32 icon = its_toy == toy::BELL ? icon_of_bell(lying) : toy::icon(call_game(c, ROUTINE_TOY, pictured));
    show_sign(c, unit::x.at(buddy), icon, SIGN_OF_WHAT_ONE_TOOK, LIGHTER_GREY);
}

void show_three_hearts(CPU* c, u32 buddy) {
    if (!call_game(c, ROUTINE_IS_IN_VIEW, unit::x.at(buddy))) return;
    for (u32 i = 0; i < 3; i++) show_sign(c, unit::x.at(buddy), toy::icon(call_game(c, ROUTINE_TOY, LIFE)), SIGN_OF_WHAT_ONE_GETS, GREY);
}

// ---------------------------------------------------------------- what they do
// What stands at its team's base gets life
void heal_base(CPU* c, u32 buddy, u32 points) {
    const u32 its_pad = team::pad(unit::team(buddy)), base = its_pad ? pad::base_thing(its_pad) : 0;
    if (!base) return;
    call_game(c, ROUTINE_ADD_LIFE, base, points);
    sound_at(c, buddy, POWERUP_SOUND);
    sound_at(c, base, POWERUP_SOUND);
    say(c, buddy, GLAD_VOICE);
}

void freeze(CPU* c, u32 buddy) {
    unit::speed_x.set(buddy, 0);
    unit::speed_z.set(buddy, 0);
    for (u32 i = 0; i < 2; i++) {
        c->r[6] = 0;
        call_game(c, ROUTINE_WARM, buddy, (u32)COLD);
    }
}

void drop_load(CPU* c, u32 buddy) {
    constexpr u32 PACE = 80;
    constexpr s32 UPWARDS = -60;
    if (!unit::carries(buddy)) return;
    fling_carried(c, buddy, PACE, UPWARDS);
    call_game(c, ROUTINE_UNTIE, buddy, unit::carries(buddy));
    unit::carries.set(buddy, 0);
    unit::holds_up.set(buddy, 0);
}

void blow_up(CPU* c, u32 buddy) {
    drop_load(c, buddy);
    unit::speed_x.set(buddy, 0);
    unit::speed_z.set(buddy, 0);
    unit::thrown_x.set(buddy, 0);
    unit::thrown_z.set(buddy, 0);
    unit::pace.set(buddy, 0);
    say(c, buddy, SURPRISED_VOICE);
    unit::swollen.set(buddy, std::min((u16)(unit::swollen(buddy) + TWICE_AS_BIG), TWICE_AS_BIG));
}

// Only players fetch bells -> false: it stays where it is
bool fetch_bell(CPU* c, u32 buddy) {
    if (!is_players(buddy)) return false;
    sound_at(c, buddy, BELL_SOUND);
    const u32 state = battle_end::state(BATTLE_END);
    battle_end::state.set(BATTLE_END, (state & ~battle_end::BELLS) | ((state + battle_end::A_BELL) & battle_end::BELLS));
    return true;
}

// Those that last as long as the disc says; which sound and which voice go with them
void take_lasting(CPU* c, u32 buddy, u32 its_toy, u32 seconds, u32 sound, u32 voice) {
    if (sound) sound_at(c, buddy, sound);
    if (voice) say(c, buddy, voice);
    begin_powerup(c, buddy, its_toy, (u16)(seconds * STEPS_A_SECOND));
}

// -> false: it does not take it
bool take(CPU* c, u32 buddy, u32 its_toy, u32 strength) {
    switch (its_toy) {
    case LIFE:
        call_game(c, ROUTINE_ADD_LIFE, buddy, strength);
        sound_at(c, buddy, LIFE_SOUND);
        break;
    case AMMUNITION:
        call_game(c, ROUTINE_ADD_AMMUNITION, buddy, (u16)strength);
        sound_at(c, buddy, AMMUNITION_SOUND);
        break;
    case ALL_LIFE:
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        call_game(c, ROUTINE_ADD_LIFE, buddy, AS_MUCH_AS_FITS);
        sound_at(c, buddy, LIFE_SOUND);
        say(c, buddy, GLAD_VOICE);
        break;
    case ALL_AMMUNITION:
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        call_game(c, ROUTINE_ADD_AMMUNITION, buddy, AS_MUCH_AS_FITS);
        sound_at(c, buddy, AMMUNITION_SOUND);
        say(c, buddy, GLAD_VOICE);
        break;
    case BASE_LIFE:
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        heal_base(c, buddy, strength);
        break;
    case TELEPORT:                                   // its next steps do the rest
        say(c, buddy, SURPRISED_VOICE);
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        unit::leaving_steps.set(buddy, 0);
        unit::effect_flags.set(buddy, unit::effect_flags(buddy) | unit::TELEPORTS);
        break;
    case BLOWN_UP:
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        blow_up(c, buddy);
        break;
    case FROZEN:
        begin_powerup(c, buddy, its_toy, STEPS_OF_SIGN);
        freeze(c, buddy);
        say(c, buddy, SURPRISED_VOICE);
        break;
    case toy::GUN_FRENZY: case OTHER_FRENZY: case THIRD_FRENZY:
        take_lasting(c, buddy, toy::GUN_FRENZY, strength, 0, GLAD_VOICE);
        break;
    case toy::FAST_FEET: case toy::SHIELD:
        take_lasting(c, buddy, its_toy, strength, POWERUP_SOUND, 0);
        break;
    case toy::JET_PACK: case toy::ROCKET_BOOTS: case toy::SUPER_VISION:
        take_lasting(c, buddy, its_toy, strength, POWERUP_SOUND, GLAD_VOICE);
        break;
    case toy::PHREAK:
        take_lasting(c, buddy, its_toy, strength, POWERUP_SOUND, GLAD_VOICE);
        if (unit::control(buddy) == unit::BY_COMPUTER) set_attitude(c, buddy, PHREAK_ATTITUDE);
        break;
    case toy::FISHY:
        take_lasting(c, buddy, its_toy, strength, POWERUP_SOUND, SURPRISED_VOICE);
        break;
    case toy::HEAVY_BOOTS:
        take_lasting(c, buddy, its_toy, strength, 0, SURPRISED_VOICE);
        break;
    case toy::BELL:
        return fetch_bell(c, buddy);
    }
    return true;                                     // the others only show their sign
}

// ---------------------------------------------------------------- taking one
// The rules of the level that count what players fetch
void count_for_rules(CPU* c, u32 lying) {
    StackRoom place(c, 8);                           // where the search keeps its count
    for (u32 one = call_game(c, ROUTINE_FIRST_SENSOR, place.address(), sensor::ITEMS); one;
         one = call_game(c, ROUTINE_NEXT_SENSOR, place.address(), sensor::ITEMS))
        call_game(c, ROUTINE_COUNT_ITEM, one, lying);
}

u32 toy_of_surprise(CPU* c) {
    constexpr u32 SURPRISES_BY_GAME = 8;
    return mem_read8(SURPRISES + (call_game(c, ROUTINE_RANDOM) & (SURPRISES_BY_GAME - 1)));
}

u32 strength_of(u32 number) {
    if (number >= mem_read32(POWERUP_COUNT)) return 0;   // a weapon set's own: that has its strengths elsewhere
    return powerup_row::strength(mem_read32(POWERUPS) + number * powerup_row::SIZE);
}

}  // namespace

// ---------------------------------------------------------------- the routines
// ENG 80060760 (unit, an item that is a power-up) -> 1: it has taken it
u32 unit_take_powerup(CPU* c) {
    const u32 buddy = c->r[4], lying = c->r[5];
    if (is_players(buddy)) count_for_rules(c, lying);
    u32 taken = item::type(lying), its_toy = toy::row(taken);
    if (its_toy == QUESTION_MARK) {
        its_toy = toy_of_surprise(c);
        taken = call_game(c, ROUTINE_TOY, its_toy);
    }
    const u32 number = toy::number(taken);
    if (is_players(buddy)) call_game(c, ROUTINE_EXPLAIN_TOY, call_game(c, ROUTINE_TOY, (u16)its_toy), 0);

    const bool has_it = powerup_take_of_set(c, buddy, its_toy) || take(c, buddy, its_toy, strength_of(number));
    if (has_it && its_toy == ALL_LIFE) show_three_hearts(c, buddy);
    else if (has_it) show_what_it_took(c, buddy, its_toy, lying);
    return has_it;
}

// ENG 80060EF0 (unit, a toy, for how many steps): it has this power-up from now on, instead of the one it had
void unit_begin_powerup(CPU* c) {
    begin_powerup(c, c->r[4], c->r[5], (u16)c->r[6]);
}

// ENG 80061020 (unit): it has none any more
void unit_end_powerup(CPU* c) {
    end_powerup(c, c->r[4]);
}
