// unit_voice.cpp - what a unit says, one thing at a time, and what it calls out to the others: a taunt, a boast.
#include "game/battle/match/battle.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/maths/random_numbers.h"
#include "game/battle/teams/teams.h"
#include "game/battle/match/battle.h"
#include "units.h"
#include <iterator>

namespace {

const u32 CLOCK = ra(0x800BDF9Cu);                   // the battle's, for when something happened
const u32 LAST_CHEER = ra(0x800B29E8u);              // for each team, what that clock said when one of it last cheered

const u32 STEPS_NOW = ra(0x800BDF98u);               // the steps of the rules since the battle began
const u32 SETUP = ra(0x8004B394u);                   // how the match was set up (setup)
const u32 CALLS_DRAWN = ra(0x8004A634u);             // for each team, how many of its bag of calls it has drawn, a byte
const u32 CALL_BAGS = ra(0x8004A644u);               // and those bags, a byte for each call
const u32 LAST_CALL = ra(0x8004A67Cu);               // -> the sound of the last call of anyone (played_sound), 0 none yet,
const u32 LAST_CALL_WHICH = ra(0x8004A66Cu);         // and its serial

constexpr u32 CHEER = 31;                            // on its way into the battle: one of a team says it for all that arrive with it
constexpr u32 TEAMS_THAT_WAIT = 4;                   // the game keeps no more than so many of those times: of a team beyond, all cheer

// -> false: another of its team has just done it
bool may_cheer(u32 buddy) {
    const u32 number = team::number(unit::team(buddy));
    if (number >= TEAMS_THAT_WAIT) return true;
    const u32 last = LAST_CHEER + 4 * number, now = mem_read32(CLOCK);
    if (mem_read32(last) == now) return false;
    mem_write32(last, now);
    return true;
}

// Its last sound may be over, and another in its place by now
bool is_speaking(u32 buddy) {
    const u32 said = unit::said(buddy);
    return said && played_sound::pitch(said) != played_sound::OVER && (u16)played_sound::serial(said) == unit::said_which(buddy);
}

// ---------------------------------------------------------------- calls to the others
// Five kinds, the higher ones for a moment that fits them. Not every people has a voice for each: what it cannot say gives
// way to one of the kinds below it, by chance
constexpr u32 CALLS = 5, NAMES_AN_ENEMY = 4;
constexpr u32 FIRST_CALL_VOICE = 1;                  // of the other four kinds, one after the other,
constexpr u32 FIRST_NAME_VOICE = 6;                  // and of the names of the peoples

// Nobody calls while another's call is heard. The game takes a serial above 32767 for that of another sound
bool someone_calls() {
    const u32 last = mem_read32(LAST_CALL);
    return last && played_sound::pitch(last) != played_sound::OVER && played_sound::serial(last) == (s32)mem_read16(LAST_CALL_WHICH);
}

void note_call(u32 said) {
    mem_write32(LAST_CALL, said);
    mem_write16(LAST_CALL_WHICH, (u16)played_sound::serial(said));
}

// Every kind comes once before any comes again. Port change: there are bags for four teams, and what the game took for those
// of the others is the battle's clock and what the sound keeps, which it shuffled. A team without a bag has the first kind
u32 draw_call(u32 number) {
    if (number >= TEAMS_BY_GAME) return 0;
    const u32 bag = CALL_BAGS + number * CALLS;
    u32 next = (mem_read8(CALLS_DRAWN + number) + 1) & 0xFF;
    if (next >= CALLS) {
        next = 0;
        battle::shuffle(bag, CALLS);
    }
    const u32 kind = mem_read8(bag + next);
    mem_write8(CALLS_DRAWN + number, (u8)next);
    return kind;
}

u32 random_of(u32 count) { return (maths::random_number() & 0xFF) * count >> 8; }

u32 say_name(CPU* c, u32 buddy, u32 colour) {
    return say(c, buddy, sounds::people_of_colour(colour) + FIRST_NAME_VOICE);
}

// -> its sound, 0: it has none of these voices, or it is saying something else
u32 call_without_name(CPU* c, u32 buddy, u32 kind) {
    while (kind > 0 && kind < NAMES_AN_ENEMY) {
        if (const u32 said = say(c, buddy, FIRST_CALL_VOICE + kind)) return said;
        kind = kind > 1 ? random_of(kind) : 0;
    }
    return say(c, buddy, FIRST_CALL_VOICE);
}

// Any team but its own, by chance: its own gives way to the next
u32 colour_of_some_enemy(u32 own_number) {
    const u32 teams = setup::teams(SETUP);
    u32 number = random_of(teams);
    if (number == own_number) number = number == teams - 1 ? 0 : number + 1;
    return colour_of_team(number);
}

}  // namespace

// A taunt for all to hear
void unit_taunt(CPU* c, u32 buddy) {
    const u32 number = team::number(unit::team(buddy));
    if (someone_calls()) return;
    u32 kind = draw_call(number), said = 0;
    if (kind == NAMES_AN_ENEMY) {
        said = say_name(c, buddy, colour_of_some_enemy(number));
        if (!said) kind = random_of(NAMES_AN_ENEMY);
    }
    if (!said) said = call_without_name(c, buddy, kind);
    if (said) note_call(said);
}

// It boasts of a hit; colour: of whom it hit, but not too often
void unit_boast(CPU* c, u32 buddy, u32 colour) {
    constexpr u32 STEPS_SHIFT = 5, LEAST_PAUSE = 11, MORE_AT_MOST = 7;   // the pause counts 32 steps for one
    if (someone_calls()) return;
    const u32 its_team = unit::team(buddy), now = (u16)(mem_read32(STEPS_NOW) >> STEPS_SHIFT);
    const u32 pause = (u16)(now - (u16)team::last_boast(its_team));
    if ((maths::random_number() & MORE_AT_MOST) + LEAST_PAUSE >= pause) return;
    team::last_boast.set(its_team, (s16)now);
    u32 kind = draw_call(team::number(its_team)), said = 0;
    if (kind == NAMES_AN_ENEMY) {
        said = say_name(c, buddy, colour);
        if (!said) kind = random_of(NAMES_AN_ENEMY);
    }
    note_call(said ? said : call_without_name(c, buddy, kind));
}

// What it has to say of a kill; with: what it killed with, shot_type::voice
void unit_boast_of_death(CPU* c, u32 buddy, u32 with) {
    constexpr u32 VOICES[] = {14, 16, 17, 18, 19, 15}, ANY_WEAPON = 0;
    if (with < std::size(VOICES) && say(c, buddy, VOICES[with])) return;
    say(c, buddy, ANY_WEAPON);
}

// place: -> where that is heard from, 0: where it stands -> its sound, 0: it says nothing, or is still speaking
u32 unit_say(CPU* c, u32 buddy, u32 sound, u32 loudness, u32 place) {
    if (sound == CHEER && !may_cheer(buddy)) return 0;
    if (is_speaking(buddy)) return 0;
    const u32 said = sounds::play_voice(c, sound, place ? place : unit::x.at(buddy), (s16)loudness, buddy);
    unit::said.set(buddy, said);
    unit::said_which.set(buddy, (u16)played_sound::serial(said));
    return said;
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void unit_taunt(CPU* c) { unit_taunt(c, c->r[4]); }   // ENG 8005EAC8
u32 unit_say(CPU* c) { return unit_say(c, c->r[4], c->r[5], c->r[6], c->r[7]); }   // ENG 8005D884
void unit_boast_of_death(CPU* c) { unit_boast_of_death(c, c->r[4], (u8)c->r[5]); }   // ENG 80061B20
void unit_boast(CPU* c) { unit_boast(c, c->r[4], (u16)c->r[6]); }   // ENG 8006173C: r5 is a voice that is not used
