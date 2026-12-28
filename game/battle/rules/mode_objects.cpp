// mode_objects.cpp - the engine of a match's rules (mode_rules.cpp): the objects of the scenery that a rule switches on or
// off, or paints in the colour of the team that has taken a zone. Some lie on their other side while they are off.
#include "game/battle/memory/game_records.h"
#include "game/battle/teams/teams.h"
#include "game/battle/buddies/units.h"

namespace {

const u32 SOUND_ON = ra(0x8004A640u);                // s16: the sounds of this level, below 0 none
const u32 SOUND_OFF = ra(0x8004A664u);
const u32 ROUTINE_SOUND = ra(0x800402E0u);           // (which, -> where, how loud)
const u32 ROUTINE_MATRIX_OF_ANGLES = ra(0x800B1000u); // (-> three angles, -> where the matrix goes)
const u32 ROUTINE_NEW_SPARK = ra(0x800843E4u);       // () -> room for a small effect, 0 when there is none
const u32 ROUTINE_PUFF = ra(0x80087178u);            // (that room, -> a place, how wide, how much higher)
constexpr u32 LOUDEST = 4095;
constexpr u32 MAP_WITH_PUFFS = 18;                   // on this map what is switched off goes up in smoke
constexpr u32 COLOUR_OF_NO_TEAM = 9;

s16 sound_number(u32 sound) { return (s16)mem_read16(sound); }

void play_at(CPU* c, s16 sound, u32 object) {
    if (sound < 0) return;
    c->r[6] = LOUDEST;
    call_game(c, ROUTINE_SOUND, (u32)(s32)sound, object + thing::POSITION);
}

void turn_over(CPU* c, u32 object) {
    const u16 tilt = (u16)((scenery::tilt(object) + HALF_TURN) & ANGLE_MASK);
    scenery::tilt.set(object, tilt);
    scenery::flags.set(object, scenery::flags(object) | scenery::WRECKED);
    call_game(c, ROUTINE_MATRIX_OF_ANGLES, object + thing::ANGLES, object + thing::turned.offset);
    const s32 height = scenery::height_turned(object);
    thing::y.set(object, (s16)(thing::y(object) + (tilt ? -height : height)));
}

void turn_all_over(CPU* c, u32 some_rule) {
    for (u32 i = 0; i < rule::object_count(some_rule); i++)
        if (const u32 object = rule::objects(some_rule, i)) turn_over(c, object);
}

// The sound of the change, at an object that is not yet as it is to be. The game turns all of the rule's over for each that
// is tilted, not that one alone
void announce(CPU* c, u32 some_rule, u32 object, s16 sound) {
    play_at(c, sound, object);
    if (scenery::tilt(object)) turn_all_over(c, some_rule);
}

void switch_on(CPU* c, u32 some_rule) {
    const s16 sound = sound_number(SOUND_OFF);       // the game has the two the other way round
    for (u32 i = 0; i < rule::object_count(some_rule); i++) {
        const u32 object = rule::objects(some_rule, i);
        if ((scenery::flags(object) & scenery::WRECKED) || scenery::tilt(object)) announce(c, some_rule, object, sound);
        scenery::flags.set(object, scenery::flags(object) & ~scenery::WRECKED);
    }
    rule::objects_off.set(some_rule, 0);
}

void switch_off(CPU* c, u32 some_rule) {
    constexpr u32 PUFF_WIDTH = 5000;
    const s16 sound = sound_number(SOUND_ON);
    for (u32 i = 0; i < rule::object_count(some_rule); i++) {
        const u32 object = rule::objects(some_rule, i);
        if (!(scenery::flags(object) & scenery::WRECKED) || scenery::tilt(object)) announce(c, some_rule, object, sound);
        scenery::flags.set(object, scenery::flags(object) | scenery::WRECKED);
        if (setup::map(MATCH_SETUP) != MAP_WITH_PUFFS) continue;
        const u32 spark = call_game(c, ROUTINE_NEW_SPARK);
        c->r[6] = PUFF_WIDTH;
        c->r[7] = 0;
        call_game(c, ROUTINE_PUFF, spark, object + thing::BODY + body::POSITION);
    }
    rule::objects_off.set(some_rule, 1);
}

// The last of the rule's conditions that waits for a zone to be taken, 0 none: the game then goes on with whatever is at
// the start of the memory
u32 zone_condition(u32 some_rule) {
    for (u32 i = rule::condition_count(some_rule); i-- > 0;) {
        const u32 one = rule::conditions(some_rule, i);
        if (condition::operation(one) == condition::ZONE_JUST_TAKEN) return one;
    }
    return 0;
}

void paint(CPU* c, u32 some_rule) {
    constexpr s16 NOBODY = -1, PLAYER_1 = 0;
    const s16 owner = sensor::owner(condition::sensor_a(zone_condition(some_rule)));
    const u32 colour = owner == NOBODY ? COLOUR_OF_NO_TEAM : team::colour(team_at((u32)(s32)owner));
    const s16 sound = owner == NOBODY ? NOBODY : sound_number(owner == PLAYER_1 ? SOUND_ON : SOUND_OFF);
    for (u32 i = 0; i < rule::object_count(some_rule); i++) {
        const u32 object = rule::objects(some_rule, i);
        if ((u16)scenery::own_colour(object) != colour) play_at(c, sound, object);
        scenery::own_colour.set(object, (s16)colour);
        scenery::shown_colour.set(object, (s16)colour);
    }
}

}  // namespace

void mode_switch_objects(CPU* c) {         // GAME 800EF4F8: a0 a rule
    const u32 some_rule = c->r[4];
    switch (rule::mode(some_rule)) {
    case rule::OBJECTS_ON: return switch_on(c, some_rule);
    case rule::OBJECTS_OFF: return switch_off(c, some_rule);
    case rule::PAINT_OBJECTS: return paint(c, some_rule);
    default: return;
    }
}

void mode_turn_objects(CPU* c) {           // GAME 800EF848: a0 a rule
    turn_all_over(c, c->r[4]);
}
