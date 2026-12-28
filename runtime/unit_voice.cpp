// unit_voice.cpp - the rewrite's units family: what a unit says, one thing at a time.
#include "game_records.h"
#include "units.h"

namespace {

const u32 ROUTINE_START_SOUND = ra(0x8003FEF4u);     // (which, -> where, how loud, who says it) -> it (played_sound)
const u32 CLOCK = ra(0x800BDF9Cu);                   // the battle's, for when something happened
const u32 LAST_CHEER = ra(0x800B29E8u);              // for each team, what that clock said when one of it last cheered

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

}  // namespace

// ENG 8005D884 (unit, which sound, how loud, -> where, 0: where it stands) -> 0: it says nothing, for it is still speaking
bool unit_say(CPU* c) {
    const u32 buddy = c->r[4], sound = c->r[5], loudness = c->r[6], place = c->r[7];
    c->r[2] = 0;
    if (sound == CHEER && !may_cheer(buddy)) return true;
    if (is_speaking(buddy)) return true;
    c->r[6] = (u32)(s32)(s16)loudness;
    c->r[7] = buddy;
    const u32 said = call_game(c, ROUTINE_START_SOUND, (u32)(s32)(s16)sound, place ? place : unit::x.at(buddy));
    unit::said.set(buddy, said);
    unit::said_which.set(buddy, (u16)played_sound::serial(said));
    return true;
}
