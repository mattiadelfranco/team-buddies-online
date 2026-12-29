// battle_sounds.cpp - which sound of the battle is meant by what the rules ask for, and how loud it is (battle_sounds.h).
//
// A battle loads the sounds it needs, one after the other, and each asker knows them by a number of its own: these are the
// disc's tables that lead from the one to the other. Those of the voices and the weapons are filled as a battle is loaded.
#include "battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/weapon_set.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <iterator>

namespace {

using shots::random_number;

const u32 EFFECTS_VOLUME = ra(0x8004CF56u);          // s16, of 4096: how loud the player wants the sounds,
const u32 VOICES_VOLUME = ra(0x8004CF58u);           // and what the units say
const u32 BATTLE_END = ra(0x800C0468u);              // (battle_end)

// Once the battle is decided nothing new is heard but the music of its end
bool is_decided() { return battle_end::state(BATTLE_END) & battle_end::OVER; }

s16 volume(u32 setting) { return (s16)mem_read16(setting); }

s16 loudness_of_effect(s32 loudness) {
    const s16 whole = volume(EFFECTS_VOLUME);
    return loudness < sounds::LOUDEST ? (s16)(whole * loudness >> 12) : whole;
}

// ---------------------------------------------------------------- sounds by their number

const u32 BATTLE_SOUNDS = ra(0x80047C88u);           // a byte for each: which loaded sound it is
const u32 VEHICLE_SOUNDS = ra(0x80047CB4u);          // the same

u32 play_from(u32 list, u32 which, u32 position, s32 loudness) {
    if (is_decided()) return 0;
    return sounds::play_loaded(mem_read8(list + which), position, loudness_of_effect(loudness));
}

// ---------------------------------------------------------------- the sounds of weapons
// Weapons share groups of up to five sounds. A battle loads only those that its weapons have, one after the other

namespace weapon_sounds {                            // a group
constexpr u32 SIZE = 2;
constexpr Field<u8> first{0};                        // which loaded sound the first of them is
constexpr Field<u8> has{1};                          // a bit for each of the five
}
const u32 GROUP_OF_WEAPON = ra(0x80047890u);         // a byte for each weapon
const u32 WEAPON_SOUNDS = ra(0x80047A14u);           // (weapon_sounds)
const u32 WEAPON_LOUDNESS = ra(0x80047AC8u);         // five bytes for each group, of 128
constexpr u32 SOUNDS_OF_GROUP = 5, FULL_SHARE = 128;

u32 bits_below(u32 mask, u32 bit) {
    u32 count = 0;
    for (u32 lower = 0; lower < bit; lower++) count += mask >> lower & 1;
    return count;
}

// ---------------------------------------------------------------- the voices of units

const u32 VERSUS = ra(0x8004D934u);                  // not 0: teams that players set up; 0: the tutorial
const u32 VOICE_SET_OF = ra(0x8004880Cu);            // s16 for each speaker: which set of voices it has, below 0 none
const u32 VOICES = ra(0x80047CCCu);                  // for each set all the voices (voice_of_set)
const u32 VOICE_HABITS = ra(0x80048898u);            // for each voice (voice_habit)
const u32 FIRST_VOICE = ra(0x8004A674u);             // u16: the number of the first loaded sound that is a voice
const u32 SECONDS_NOW = ra(0x8004A65Cu);             // u16: since the battle began
const u32 SAID_AT = ra(0x80047988u);                 // u16 for each loaded voice: the second in which it was last said,
const u32 ANYTHING_SAID_AT = ra(0x8004A668u);        // and any of them
const u32 PEOPLES = ra(0x80047978u);                 // a byte for each of the disc's colours of a team: its people

// What a unit is called up with to fight, and may always say
constexpr u32 FIRST_ANSWER = 37, LAST_ANSWER = 39;

u32 type_of(u32 unit) { return unit_type::number(unit::type(unit)); }

// The ghost of a species speaks as the species does
u32 type_in_life(u32 type) {
    constexpr u32 FIRST_GHOST = 36, LIVING[] = {0, 33, 31, 5, 4, 3, 1, 2};
    const u32 ghost = type - FIRST_GHOST;
    return ghost < std::size(LIVING) ? LIVING[ghost] : type;
}

// In the tutorial the teams that play against the player's, the first, have no more to say than this
bool may_say_in_tutorial(u32 which, u32 speaker) {
    constexpr u32 ONE_THAT_TALKS = 52;               // a type of unit
    constexpr u32 PLAYERS_TEAM = 0;
    constexpr u32 ALWAYS_SAID[] = {32, 44, 45, 46}, FIRST_OF_LESSONS = 61;
    const u32 its_team = unit::team(speaker);
    if (!its_team || type_of(speaker) == ONE_THAT_TALKS) return true;
    const u32 number = team::number(its_team);
    if (number == PLAYERS_TEAM || number >= mem_read32(PLAYING_TEAMS)) return true;
    return which >= FIRST_OF_LESSONS || std::find(std::begin(ALWAYS_SAID), std::end(ALWAYS_SAID), which) != std::end(ALWAYS_SAID);
}

// -> its row of VOICE_SET_OF: in teams that players set up the people counts, not the type
u32 row_of_speaker(u32 speaker) {
    constexpr u32 FIRST_PEOPLE = 62;
    if (mem_read32(VERSUS)) return FIRST_PEOPLE + sounds::people_of_colour((u16)team::colour(unit::team(speaker)));
    return type_in_life(type_of(speaker));
}

// -> the voice (voice_of_set), 0: this unit has none for it
u32 voice_of(u32 which, u32 speaker) {
    if (!mem_read32(VERSUS) && !may_say_in_tutorial(which, speaker)) return 0;
    const s32 set = (s16)mem_read16(VOICE_SET_OF + 2 * row_of_speaker(speaker));
    if (set < 0) return 0;
    const u32 voice = VOICES + ((u32)set * voice_of_set::COUNT + which) * voice_of_set::SIZE;
    return voice_of_set::is_loaded(voice) ? voice : 0;
}

bool answers_a_player(u32 which, u32 speaker) {
    const u32 its_team = unit::team(speaker);
    return its_team && team::number(its_team) < mem_read32(PLAYING_TEAMS) - 1 && which >= FIRST_ANSWER && which <= LAST_ANSWER;
}

// How many seconds have to pass before it is said again: the voice's own number, or up to a quarter more
s32 pause_of(u32 which, u32 speaker) {
    constexpr u32 QUARTER = 0x3FF;
    const s32 least = voice_habit::pause(VOICE_HABITS + which * voice_habit::SIZE);
    const s32 more = (s32)(random_number() & QUARTER) * least >> 12;   // drawn for an answer too
    return answers_a_player(which, speaker) ? 0 : least + more;
}

// Some of what a unit says is seen over it as well
void show_sign(CPU* c, u32 which, u32 speaker) {
    const s32 sign = voice_habit::sign(VOICE_HABITS + which * voice_habit::SIZE);
    if (sign >= 0) return;
    const u32 ROUTINE_NEW_EFFECT = ra(0x80084314u);  // () -> its record, 0 when there are too many
    const u32 ROUTINE_MAKE_MARK = ra(0x8008C87Cu);   // (a record, a team or 0, a place, 1, a thing, how high over it, the sign)
    constexpr u32 NO_TEAM = 0, UNKNOWN_1 = 1, HEIGHT = 256;
    const u32 effect = shots::call_game(c, ROUTINE_NEW_EFFECT);
    shots::call_game(c, ROUTINE_MAKE_MARK, {effect, NO_TEAM, speaker + unit::POSITION, UNKNOWN_1, speaker, HEIGHT, (u32)sign});
}

}  // namespace

// ---------------------------------------------------------------- what the rules ask for (battle_sounds.h)

u32 sounds::play(u32 which, u32 position, s32 loudness) { return play_from(BATTLE_SOUNDS, which, position, loudness); }
u32 sounds::play_of_vehicle(u32 which, u32 position, s32 loudness) { return play_from(VEHICLE_SOUNDS, which, position, loudness); }

// The third of a group's loaded sounds is a little higher or lower each time
u32 sounds::play_of_weapon(u32 which, u32 position, u32 weapon_number, s32 loudness) {
    constexpr u32 THIRD = 2;
    constexpr s32 MOST_LOWER = 128;                  // and one less of the same higher, of 4096
    if (is_decided()) return 0;
    const u32 group = mem_read8(GROUP_OF_WEAPON + weapon_set_sounds_of(weapon_number));
    const u32 its_sounds = WEAPON_SOUNDS + group * weapon_sounds::SIZE;
    if (!(weapon_sounds::has(its_sounds) >> which & 1)) return 0;

    const u32 share = mem_read8(WEAPON_LOUDNESS + group * SOUNDS_OF_GROUP + which);
    s16 loud = loudness_of_effect(loudness);
    if (share < FULL_SHARE) loud = (s16)((u16)loud * share / FULL_SHARE);

    const u32 place = bits_below(weapon_sounds::has(its_sounds), which);
    const s32 higher = place == THIRD ? (s32)(random_number() & (2 * MOST_LOWER - 1)) - MOST_LOWER : 0;   // drawn even if it is not heard
    const u32 sound = play_loaded((s32)(weapon_sounds::first(its_sounds) + place), position, loud);
    if (sound && higher) played_sound::pitch.set(sound, (s16)(played_sound::pitch(sound) + higher));
    return sound;
}

// The pause begins even when no place is free for the sound
u32 sounds::play_voice(CPU* c, u32 which, u32 position, s32 loudness, u32 speaker) {
    if (is_decided()) return 0;
    const u32 voice = voice_of(which, speaker);
    if (!voice) return 0;
    const u32 number = voice_of_set::number(voice);
    const u32 said_at = SAID_AT + 2 * (number - mem_read16(FIRST_VOICE));
    const u16 now = mem_read16(SECONDS_NOW), passed = (u16)(now - mem_read16(said_at));
    if (pause_of(which, speaker) >= passed) return 0;

    mem_write16(said_at, now);
    mem_write16(ANYTHING_SAID_AT, now);
    const u32 sound = play_loaded((s32)number, position, (s16)(volume(VOICES_VOLUME) * loudness >> 12));
    if (sound) show_sign(c, which, speaker);
    return sound;
}

u32 sounds::people_of_colour(u32 colour) {
    return mem_read8(PEOPLES + (team_colours::is_of_port((int)colour) ? team_colours::of((int)colour).alike : (int)colour));
}

u32 sounds::voice_of_shot(u32 type) {
    enum Boast : u32 { OF_FIRE, OF_ICE, OF_ONE_THAT_SEEKS, OF_SMALL_BLAST, OF_BIG_BLAST, OF_FUSE };
    constexpr s32 HOT = 70;
    constexpr u32 BIG = 321;                         // a radius
    if (shot_type::seeks_aside(type)) return OF_ONE_THAT_SEEKS;
    if (shot_type::temperature(type) >= HOT) return OF_FIRE;
    if (shot_type::temperature(type) < 0) return OF_ICE;
    if (shot_type::has_fuse(type)) return OF_FUSE;
    return shot_type::reach(type) < BIG ? OF_SMALL_BLAST : OF_BIG_BLAST;
}

// ---------------------------------------------------------------- for the game's own routines that still run (recomp/sound_steps.inc)

// SYS 800402E0 (which, position, how loud) -> the sound
u32 sound_of_battle(CPU* c) { return sounds::play(c->r[4], c->r[5], (s32)c->r[6]); }
// SYS 800401EC (the same)
u32 sound_of_vehicle(CPU* c) { return sounds::play_of_vehicle(c->r[4], c->r[5], (s32)c->r[6]); }
// SYS 8004033C (which, position, how loud, the weapon's number) -> the sound
u32 sound_of_weapon(CPU* c) { return sounds::play_of_weapon(c->r[4], c->r[5], c->r[7] & 0xFFFF, (s16)c->r[6]); }
// SYS 8003FEF4 (which, position, how loud, who says it) -> the sound
u32 sound_of_voice(CPU* c) { return sounds::play_voice(c, c->r[4] & 0xFFFF, c->r[5], (s16)c->r[6], c->r[7]); }
// SYS 80040278 (a loaded sound, position, how loud) -> the sound. The menus' own sounds, whatever has become of a battle
u32 sound_of_menu(CPU* c) { return sounds::play_loaded((s16)c->r[4], c->r[5], loudness_of_effect((s32)c->r[6])); }
// SYS 8003E2F8 (the same)
void sound_start(CPU* c) { c->r[2] = sounds::play_loaded((s16)c->r[4], c->r[5], (s16)c->r[6]); }
// SYS 8003E494 (the sound, its new position)
void sound_move(CPU* c) { sounds::move(c->r[4], c->r[5]); }
// SYS 8003E4B4 (the sound)
void sound_stop(CPU* c) { sounds::stop(c->r[4]); }
// SYS 8003EBF0 (a colour) -> the people
u32 sound_people(CPU* c) { return sounds::people_of_colour(c->r[4]); }
// SYS 8003F408 (a type of shot) -> shot_type::voice
u32 sound_voice_of_shot(CPU* c) { return sounds::voice_of_shot(c->r[4]); }
