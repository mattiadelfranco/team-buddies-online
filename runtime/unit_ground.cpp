// unit_ground.cpp - the rewrite's units family: what the ground under a unit's feet does to it, shows and sounds like.
#include "game_records.h"
#include "units.h"

namespace {

// ---------------------------------------------------------------- the game's routines and places used here
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_SHOW = ra(0x80084868u);            // (which of the ready-made effects, -> a place, -> a direction or 0)
const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);      // () -> the record of a new effect, 0 when there are too many
const u32 ROUTINE_SHOW_CLOUD = ra(0x80086228u);      // (an effect, -> where, -> its speed or 0, which look, size, 3, colour, colour at its end)
const u32 ROUTINE_WARM = ra(0x80076714u);            // (a thing, degrees, 0): halfway from its warmth to that;
                                                     // (a thing, 64ths of a degree, 1): so much is added
const u32 ROUTINE_SHOW_AGAIN = ra(0x800779A8u);      // (a thing): it was invisible and comes in sight in a ring of puffs
const u32 ROUTINE_RANDOM = ra(0x80020984u);
const u32 FEET_DOWN = ra(0x8005196Cu);               // in which frames of a walk each foot comes down, three rows (foot_row)
const u32 LAVA_TEMPERATURE = ra(0x800B57F0u);        // in degrees
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)

namespace foot_row {
constexpr u32 SIZE = 6, ROWS = 3;
constexpr Field<s16> walks{0};                       // for which of the walks (activity)
constexpr Field<s16> one{2}, other{4};               // frames
}

// ---------------------------------------------------------------- the game's numbers
// kinds of ground (unit::ground), named after what they do; the game has only numbers
constexpr u32 LAWN = 1, WATER = 2, MUD = 3, LAVA = 4, SAND = 5, OTHER_SAND = 6, POISON = 7;
constexpr s16 TOY_FISHY = 80;                        // the power-up for wet ground
constexpr u32 SHOW_DROPS = 5, SHOW_DUST = 6, SHOW_WAVES = 16, SHOW_STEAM = 18;   // ready-made effects
constexpr u32 STEP_LOUDNESS = 1024;
constexpr u32 MUD_STEP = 15, OTHER_MUD_STEP = 16, SAND_STEP = 17, OTHER_SAND_STEP = 18;  // sounds
constexpr u32 LAVA_SOUND = 19, LAVA_LOUDNESS = 3000;
constexpr s32 BURNS = 50 * 64;                       // above this warmth it is on fire,
constexpr s32 WATER_COOLS = -128, MUD_COOLS = -256;  // which these put out, so much in a step
constexpr s32 WAVES_ABOVE = 100;                     // how far over its feet
constexpr u32 SPARKS_OFF_THING = 5;

bool is_off_ground(u32 buddy) { return unit::body_flags(buddy) & (unit::IN_AIR | unit::JUMPED); }
bool moves(u32 buddy) { return unit::speed_x(buddy) || unit::speed_y(buddy) || unit::speed_z(buddy); }
bool burns(u32 buddy) { return unit::warmth(buddy) > BURNS; }
u32 random_below(CPU* c, u32 power_of_two) { return call_game(c, ROUTINE_RANDOM) & (power_of_two - 1); }

void show_at_feet(CPU* c, u32 buddy, u32 effect) {
    c->r[6] = 0;
    call_game(c, ROUTINE_SHOW, effect, unit::x.at(buddy));
}

void cool(CPU* c, u32 buddy, s32 by) {
    c->r[6] = 1;
    call_game(c, ROUTINE_WARM, buddy, (u32)by);
}

// Each foot has its sound, in the frame it comes down in
void sound_steps(CPU* c, u32 buddy, s16 one_foot, s16 other_foot) {
    const u32 walk = unit::busy(buddy, unit::LEGS);
    for (u32 i = 0; i < foot_row::ROWS; i++) {
        const u32 row = FEET_DOWN + i * foot_row::SIZE;
        if (!(walk & (u32)(s32)foot_row::walks(row))) continue;
        const s16 frame = unit::frame(buddy, unit::LEGS);
        const bool is_one = frame == foot_row::one(row);
        if (!is_one && frame != foot_row::other(row)) return;
        c->r[6] = STEP_LOUDNESS;
        call_game(c, ROUTINE_SOUND, (u32)(s32)(is_one ? one_foot : other_foot), unit::x.at(buddy));
        return;
    }
}

// Only the Fishy power-up leaves drops on dry ground
void on_lawn(CPU* c, u32 buddy) {
    if ((s16)powerup_slot(buddy, TOY_FISHY) != TOY_FISHY || is_off_ground(buddy) || !moves(buddy)) return;
    if (random_below(c, 4) == 0) show_at_feet(c, buddy, SHOW_DROPS);
}

// On some maps this kind of ground is not wet, and puts no fire out
bool is_really_water() {
    const u32 map = setup::map(SETUP);
    return map != 36 && (map < 8 || map >= 12);
}

void in_water(CPU* c, u32 buddy) {
    if (is_off_ground(buddy)) return;
    if (is_really_water() && burns(buddy)) {
        if (random_below(c, 4) == 0) show_at_feet(c, buddy, SHOW_STEAM);
        cool(c, buddy, WATER_COOLS);
    }
    if (!moves(buddy)) return;
    unit::y.set(buddy, (s16)(unit::y(buddy) - WAVES_ABOVE));   // the place is handed over by where it is kept
    show_at_feet(c, buddy, SHOW_WAVES);
    unit::y.set(buddy, (s16)(unit::y(buddy) + WAVES_ABOVE));
}

void in_mud(CPU* c, u32 buddy) {
    sound_steps(c, buddy, MUD_STEP, OTHER_MUD_STEP);
    if (unit::body_flags(buddy) & unit::ON_THING) {
        for (u32 i = 0; i < SPARKS_OFF_THING; i++) show_at_feet(c, buddy, SHOW_DROPS);
        return;
    }
    if (is_off_ground(buddy)) return;
    if (moves(buddy)) show_at_feet(c, buddy, SHOW_DROPS);
    if (burns(buddy)) {
        if (random_below(c, 2)) show_at_feet(c, buddy, SHOW_STEAM);
        cool(c, buddy, MUD_COOLS);
    }
    call_game(c, ROUTINE_SHOW_AGAIN, buddy);
}

void on_sand(CPU* c, u32 buddy) {
    if (!moves(buddy) || is_off_ground(buddy)) return;
    show_at_feet(c, buddy, SHOW_DUST);
    sound_steps(c, buddy, SAND_STEP, OTHER_SAND_STEP);
}

bool walks_through_lava(u32 buddy) {
    const u32 number = unit_type::number(unit::type(buddy));
    return number == 31 || number == 38 || number == 52;
}

void burn_feet(CPU* c, u32 buddy) {
    unit::struck_by.set(buddy, 0);
    c->r[6] = 0;
    call_game(c, ROUTINE_WARM, buddy, mem_read32(LAVA_TEMPERATURE));
    if (unit::state_flags(buddy) & unit::IN_LAVA) return;
    c->r[6] = LAVA_LOUDNESS;
    call_game(c, ROUTINE_SOUND, LAVA_SOUND, unit::x.at(buddy));
    unit::state_flags.set(buddy, unit::state_flags(buddy) | unit::IN_LAVA);
}

constexpr u32 PUFF = 6;                              // a look of a cloud
u32 cloud_size(CPU* c) { return 70 + random_below(c, 64); }

// Red with more or less green, a quarter as bright at its end
void show_flame(CPU* c, u32 buddy) {
    constexpr u32 RED = 0xC0, DARK = 0x3F30;
    const u32 colour = RED + (random_below(c, 128) << 8);
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    show_cloud(c, effect, unit::x.at(buddy), 0, {PUFF, cloud_size(c), colour, colour >> 2 & DARK});
}

void show_poison(CPU* c, u32 buddy) {
    constexpr u32 PURPLE = 0x306030, DARK_PURPLE = 0x0C180C;
    constexpr Field<u8> look{19};                    // of an effect
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    const u32 shown = show_cloud(c, effect, unit::x.at(buddy), 0, {PUFF, cloud_size(c), PURPLE, DARK_PURPLE});
    if (shown) look.set(shown, 2);
}

// Poison burns as lava does. In lava it cries out once; the game forgets at every step that it did in poison, and so it does
// there at every step
void in_lava(CPU* c, u32 buddy, bool is_poison) {
    if (is_off_ground(buddy)) return;
    if (!walks_through_lava(buddy)) burn_feet(c, buddy);
    if (is_poison) show_poison(c, buddy);
    else show_flame(c, buddy);
}

// The game shows clouds and signs with one routine: the sixth of its arguments is only a sign's
u32 show_effect(CPU* c, u32 effect, u32 place, u32 speed, u32 icon, const Cloud& cloud) {
    constexpr u32 FIFTH = 16, SIXTH = 20, SEVENTH = 24, EIGHTH = 28, ROOM = 8;   // on the stack, the last two in room of our own
    c->r[29] -= ROOM;
    const u32 stack = c->r[29] - STACK_FOR_CALL;
    mem_write32(stack + FIFTH, cloud.size);
    mem_write32(stack + SIXTH, icon);
    mem_write32(stack + SEVENTH, cloud.colour);
    mem_write32(stack + EIGHTH, cloud.last_colour);
    c->r[6] = speed;
    c->r[7] = cloud.look;
    const u32 shown = call_game(c, ROUTINE_SHOW_CLOUD, effect, place);
    c->r[29] += ROOM;
    return shown;
}

}  // namespace

u32 show_cloud(CPU* c, u32 effect, u32 place, u32 speed, const Cloud& cloud) {
    constexpr u32 NO_ICON = 3;                       // what the game gives with every cloud
    return show_effect(c, effect, place, speed, NO_ICON, cloud);
}

void show_sign(CPU* c, u32 place, u32 icon, u32 movement, u32 last_colour) {
    constexpr u32 SIGN_SIZE = 256, WHITE = 0xFFFFFF;
    const u32 effect = call_game(c, ROUTINE_NEW_EFFECT);
    show_effect(c, effect, place, 0, icon, {movement, SIGN_SIZE, WHITE, last_colour});
}

// ---------------------------------------------------------------- the routines
// ENG 800549FC (unit, the sound of one foot, of the other): its steps are heard
bool unit_sound_steps(CPU* c) {
    sound_steps(c, c->r[4], (s16)c->r[5], (s16)c->r[6]);
    return true;
}

// ENG 80054AEC (unit): one step on the ground it is on; not all of them are felt or seen
bool unit_feel_ground(CPU* c) {
    const u32 buddy = c->r[4];
    switch (unit::ground(buddy)) {
    case LAWN: on_lawn(c, buddy); break;
    case WATER: in_water(c, buddy); break;
    case MUD: in_mud(c, buddy); break;
    case LAVA: in_lava(c, buddy, false); break;
    case POISON: in_lava(c, buddy, true); break;
    case SAND: case OTHER_SAND: on_sand(c, buddy); break;
    }
    return true;
}
