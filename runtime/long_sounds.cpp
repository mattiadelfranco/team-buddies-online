// long_sounds.cpp - sounds of a battle that repeat until they are stopped, and how loud the player wants all of them.
// The game ends the sound of a weapon only when its button is let go, its burst is over or the ammunition ends: who got out or
// died while shooting left it going. Three weapons with a sound that repeats are not among those it knows to have a
// long one, so that each shot started one more, for ever: they also took the 24 places there are for sounds.
// The game multiplied a sound by the volume of the options as it began; here that is done as it is heard, at every step, so
// that a volume turned down counts for what is playing too. The patches (recomp/region_pal.inc) make the game
// start every sound as if the volume was full.
#include "psx.h"
#include "rec.h"
#include "region.h"
#include <algorithm>
#include <iterator>

namespace {
const u32 EFFECTS_VOLUME = ra(0x8004CF56u), VOICES_VOLUME = ra(0x8004CF58u);   // s16, of 4096: the options'
const u32 SOUND_PLACE = 0, PLACES = 24;               // u16: which place of the list of sounds a sound has
const u32 WEAPON_FIRES = 216, WEAPON_HOLDS = 248;     // it is to shoot now; the unit it has hold of, 0 none
const u32 WEAPON_WAITS = 260;                         // u16: the steps before it may shoot again
const u32 REPEATING_WITHOUT_MARK[] = {29, 48, 81};    // 48: the Death Ray turret; 81: the boss's, that sucks units in

bool s_is_voice[PLACES];                              // what the units say has a volume of its own

bool& is_voice(u32 sound) { return s_is_voice[mem_read16(sound + SOUND_PLACE) % PLACES]; }
}

void sound_begins(u32 sound) { is_voice(sound) = false; }

void sound_says(u32 sound) {
    if (sound) is_voice(sound) = true;
}

u32 sound_loudness(u32 sound, u32 own) {
    return (u32)((s32)own * (s16)mem_read16(is_voice(sound) ? VOICES_VOLUME : EFFECTS_VOLUME) >> 12);
}

u32 weapon_sound_repeats(u32 number) {
    return std::find(std::begin(REPEATING_WITHOUT_MARK), std::end(REPEATING_WITHOUT_MARK), number) != std::end(REPEATING_WITHOUT_MARK);
}

// It could shoot and no one asks it to: who fired let go of it, got out, died or shoots with another
u32 weapon_at_rest(u32 weapon) {
    return !mem_read16(weapon + WEAPON_WAITS) && !mem_read32(weapon + WEAPON_FIRES) && !mem_read32(weapon + WEAPON_HOLDS);
}
