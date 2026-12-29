// battle_sounds.h - what the rules of a battle ask to be heard: sounds, voices, the sounds of weapons.
//
// A sound that is asked for gets one of the 24 places of the list (game_records.h, played_sound) and begins with the next
// step of the battle (sound_steps.cpp). Its address is the answer, 0 when it is not heard: the battle did not load it, no
// place is free, or the battle is decided. Nothing here asks the machine anything, so every machine of an online battle has
// the same list.
//
// `position` is where in the game's memory the three coordinates of the place it is heard from stand; they are copied.
#pragma once
#include "game/console/psx.h"
#include "sound_routines.h"

namespace sounds {

// How loud a sound is, of 4096, before the player's own setting. From this on that setting alone counts
constexpr s32 LOUDEST = 4095;

// Two lists of sounds, each with its own numbers from 0: the sounds of a battle, and those of its vehicles and special crates
u32 play(u32 which, u32 position, s32 loudness = LOUDEST);
u32 play_of_vehicle(u32 which, u32 position, s32 loudness = LOUDEST);

// One of the few sounds a weapon has of its own; not every weapon has them all
enum WeaponSound : u32 { SHOT = 0, LOADING = 1, HIT = 2, BURST = 4 };
u32 play_of_weapon(u32 which, u32 position, u32 weapon_number, s32 loudness = LOUDEST);

// Something a unit says, in the voice of its people or of its type. Each voice has a pause of its own, longer or shorter by
// chance, in which no one says the same again
u32 play_voice(CPU* c, u32 which, u32 position, s32 loudness, u32 speaker);

void move(u32 sound, u32 position);                  // it is heard from there now
void tune(u32 sound, s16 pitch);                     // it is heard higher or lower now
void stop(u32 sound);

// The people whose colour this is, 0 to 7, in the order of their voices and songs
u32 people_of_colour(u32 colour);
// What who fires a type of shot says of a hit (shot_type::voice)
u32 voice_of_shot(u32 type);

void load(CPU* c);                                   // those this battle needs. None is being played yet
void unload();                                       // a battle is left, and its sounds are not needed any more

// A sound by its number in the list of all that the battle loaded (loaded_sound), with the loudness it has in the end
u32 play_loaded(s32 number, u32 position, s16 loudness);

}
