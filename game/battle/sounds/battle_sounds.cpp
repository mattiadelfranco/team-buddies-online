// battle_sounds.cpp - which sound of the battle is meant by what the rules ask for, and how loud it is (battle_sounds.h).
//
// An effect is known by the file of the disc it was in and its place there, and ours has its number by that (own_sounds.h). Of a
// voice the rules know who says what, and from a text of ours for how long and how often (sound_texts.h): whether a recording of
// it is heard, and which, each machine sees for itself (game/audio/voice_recordings.h).
#include "battle_sounds.h"
#include "game/battle/memory/game_records.h"
#include "game/data/own_sounds.h"
#include "game/data/sound_numbers.h"
#include "game/data/sound_texts.h"
#include "sound_steps.h"
#include "game/recompiled/region.h"
#include "game/battle/effects/effects.h"
#include "game/battle/effects/marks.h"
#include "game/battle/weapons/shots.h"
#include "game/battle/teams/teams.h"
#include "game/battle/weapons/weapon_set.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <iterator>

namespace {

using shots::random_number;

const u32 BATTLE_END = ra(0x800C0468u);              // (battle_end)

// Once the battle is decided nothing new is heard but the music of its end
bool is_decided() { return battle_end::state(BATTLE_END) & battle_end::OVER; }

s16 at_most_the_loudest(s32 loudness) { return (s16)std::min(loudness, sounds::LOUDEST); }

// ---------------------------------------------------------------- effects

// The disc's files of them. The first one goes on in the second; then there is one for each group of weapons
constexpr u32 OF_BATTLE = 424, MORE_OF_BATTLE = 425, FIRST_OF_MORE = 27, OF_VEHICLES = 426, OF_WEAPONS = 427;

u32 play_effect(u32 file, u32 place, u32 position, s16 loudness) {
    const s32 number = own_sounds::effect_in_place_of(file, place);
    return number == own_sounds::NONE ? 0 : sounds::start((s16)number, position, loudness);
}

// ---------------------------------------------------------------- the sounds of weapons
// Weapons share groups of up to five sounds. A sound is as loud as the others but for these

struct Quieter { u32 group; sounds::WeaponSound sound; u8 share; };   // of 128, or louder
constexpr u8 FULL_SHARE = 128;
constexpr Quieter QUIETER[] = {{0, sounds::SHOT, 64}, {1, sounds::HIT, 64}, {4, sounds::HIT, 64}, {7, sounds::HIT, 64}, {8, sounds::HIT, 27},
                               {10, sounds::SHOT, 85}, {10, sounds::HIT, 65}, {14, sounds::SHOT, 200}, {18, sounds::SHOT, 85}, {18, sounds::HIT, 64},
                               {22, sounds::SHOT, 85}, {22, sounds::HIT, 64}, {46, sounds::HIT, 65}};

u8 share_of_loudness(u32 group, u32 which) {
    for (const Quieter& its : QUIETER)
        if (its.group == group && its.sound == which) return its.share;
    return which == sounds::LOADING ? FULL_SHARE / 2 : FULL_SHARE;
}

// The sounds its group has, a bit each
struct SoundsOfWeapon { u32 group, has; };
SoundsOfWeapon sounds_of_weapon(u32 weapon_number) {
    const u32 group = sound_numbers().group_of_weapon[weapon_set_sounds_of(weapon_number)];
    return {group, sound_texts::sounds_of_group(group)};
}

u32 bits_below(u32 mask, u32 bit) {
    u32 count = 0;
    for (u32 lower = 0; lower < bit; lower++) count += mask >> lower & 1;
    return count;
}

// ---------------------------------------------------------------- the voices of units

const u32 SECONDS_NOW = ra(0x8004A65Cu);             // u16: since the battle began
const u32 SAID_AT = ra(0x80047CCCu);                 // u16 for each people and each of its voices: the second in which it was last said
u32 said_at(u32 people, u32 which) { return SAID_AT + 2 * (people * sound_texts::VOICES + which); }

// What a unit is called up with to fight, and may always say
constexpr u32 FIRST_ANSWER = 37, LAST_ANSWER = 39;

// Its people counts, not its type -> sounds::PEOPLES: it is of none, and says nothing
u32 people_of(u32 speaker) {
    const u32 its_team = unit::team(speaker);
    return its_team ? std::min(sounds::people_of_colour((u16)team::colour(its_team)), sounds::PEOPLES) : sounds::PEOPLES;
}

bool answers_a_player(u32 which, u32 speaker) {
    return team::number(unit::team(speaker)) < mem_read32(PLAYING_TEAMS) - 1 && which >= FIRST_ANSWER && which <= LAST_ANSWER;
}

// How many seconds have to pass before it is said again: the voice's own number, or up to a quarter more
s32 pause_of(u32 which, u32 speaker) {
    constexpr u32 QUARTER = 0x3FF;
    const s32 least = sound_texts::voice(which).pause;
    const s32 more = (s32)(random_number() & QUARTER) * least >> 12;   // drawn for an answer too
    return answers_a_player(which, speaker) ? 0 : least + more;
}

// Some of what a unit says is seen over it as well
void show_sign(CPU* c, u32 which, u32 speaker) {
    const s32 sign = sound_texts::voice(which).sign;
    if (sign >= 0) return;
    constexpr s32 BLEND = 1;
    constexpr s16 HEIGHT = 256;
    marks::begin_over_head(c, effects::take_effect(), {0, speaker + unit::POSITION, BLEND, speaker, HEIGHT, sign});
}

// ---------------------------------------------------------------- as a battle begins

// No one has said anything yet
void forget_what_was_said() {
    const u32 CALLS_DRAWN = ra(0x8004A634u);         // (unit_voice.cpp)
    constexpr u32 LONG_AGO = 32000, WHOLE_BAG = 5, TEAMS = 4;
    for (u32 people = 0; people < sounds::PEOPLES; people++)
        for (u32 which = 0; which < sound_texts::VOICES; which++) mem_write16(said_at(people, which), LONG_AGO);
    for (u32 team = 0; team < TEAMS; team++) mem_write8(CALLS_DRAWN + team, WHOLE_BAG);
}

// What is heard as the objects of a level are switched on and off (mode_objects.cpp), below 0 nothing
void choose_sounds_of_map() {
    const u32 SOUND_ON = ra(0x8004A640u), SOUND_OFF = ra(0x8004A664u);   // s16
    struct SoundsOfMap { u32 map; s16 on, off; };
    constexpr SoundsOfMap SOUNDS_OF_MAPS[] = {{1, 36, 37}, {45, 36, 37}, {19, 34, 34}, {29, 34, 34}, {37, 34, 34}, {7, 32, 33}, {36, 32, 33}};
    SoundsOfMap chosen = {0, -1, -1};
    for (const SoundsOfMap& its : SOUNDS_OF_MAPS)
        if (its.map == setup::map(MATCH_SETUP)) chosen = its;
    mem_write16(SOUND_ON, (u16)chosen.on);
    mem_write16(SOUND_OFF, (u16)chosen.off);
}

}  // namespace

// ---------------------------------------------------------------- what the rules ask for (battle_sounds.h)

void sounds::begin_battle() {
    forget_what_was_said();
    choose_sounds_of_map();
    clear();
}

u32 sounds::play(u32 which, u32 position, s32 loudness) {
    if (is_decided()) return 0;
    if (which < FIRST_OF_MORE) return play_effect(OF_BATTLE, which, position, at_most_the_loudest(loudness));
    return play_effect(MORE_OF_BATTLE, which - FIRST_OF_MORE, position, at_most_the_loudest(loudness));
}

u32 sounds::play_of_vehicle(u32 which, u32 position, s32 loudness) {
    return is_decided() ? 0 : play_effect(OF_VEHICLES, which, position, at_most_the_loudest(loudness));
}

// The third of the sounds a group has is a little higher or lower each time
u32 sounds::play_of_weapon(u32 which, u32 position, u32 weapon_number, s32 loudness) {
    constexpr u32 THIRD = 2;
    constexpr s32 MOST_LOWER = 128;                  // and one less of the same higher, of 4096
    if (is_decided()) return 0;
    const auto [group, has] = sounds_of_weapon(weapon_number);
    if (!(has >> which & 1)) return 0;

    const u32 share = share_of_loudness(group, which);
    s16 loud = at_most_the_loudest(loudness);
    if (share < FULL_SHARE) loud = (s16)((u16)loud * share / FULL_SHARE);

    const u32 place = bits_below(has, which);
    const s32 higher = place == THIRD ? (s32)(random_number() & (2 * MOST_LOWER - 1)) - MOST_LOWER : 0;   // drawn even if it is not heard
    const u32 sound = play_effect(OF_WEAPONS + group, place, position, loud);
    if (sound && higher) played_sound::pitch.set(sound, (s16)(played_sound::pitch(sound) + higher));
    return sound;
}

bool sounds::goes_on(u32 which, u32 weapon_number) {
    const auto [group, has] = sounds_of_weapon(weapon_number);
    if (!(has >> which & 1)) return false;
    const s32 number = own_sounds::effect_in_place_of(OF_WEAPONS + group, bits_below(has, which));
    return number != own_sounds::NONE && own_sounds::effect((u32)number)->repeats();
}

// The pause begins even when no place is free for the sound
u32 sounds::play_voice(CPU* c, u32 which, u32 position, s32 loudness, u32 speaker) {
    if (is_decided() || which >= sound_texts::VOICES || !sound_texts::voice(which).steps) return 0;
    const u32 people = people_of(speaker);
    if (people == PEOPLES) return 0;
    const u16 now = mem_read16(SECONDS_NOW), passed = (u16)(now - mem_read16(said_at(people, which)));
    if (pause_of(which, speaker) >= passed) return 0;

    mem_write16(said_at(people, which), now);
    const u32 sound = start(number_of_voice(people, which), position, at_most_the_loudest(loudness));
    if (sound) show_sign(c, which, speaker);
    return sound;
}

u32 sounds::people_of_colour(u32 colour) {
    return sound_numbers().people_of_colour[team_colours::is_of_port((int)colour) ? team_colours::of((int)colour).alike : (int)colour];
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

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)

// SYS 8003EBF0 (a colour) -> the people
u32 sound_people(CPU* c) { return sounds::people_of_colour(c->r[4]); }
// SYS 8003F408 (a type of shot) -> shot_type::voice
u32 sound_voice_of_shot(CPU* c) { return sounds::voice_of_shot(c->r[4]); }
