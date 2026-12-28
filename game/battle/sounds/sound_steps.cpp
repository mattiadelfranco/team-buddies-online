// sound_steps.cpp - the sounds being played: which there are, how long they last, and what the sound chip is told of them.
//
// The rules of a battle start sounds, move them and stop them, and they ask whether one is still being played: a Buddy
// does not speak while it is still speaking, and a sound that finds no place free is not played. In the game a sound is
// over when the sound chip says that its voice is silent. That is the sound chip's time and not the battle's: it is
// another step on a slower machine, and another one when online play goes back and plays some steps again. Here the
// number of steps a sound lasts is worked out when it starts, from its sample, and counted. It is a field of the sound's
// own record, in the game's memory, where a snapshot of the battle (snapshot.h) finds it.
//
// The step of the sounds has two halves. sounds_count is the rules' half: it tells the hardware nothing, and of the sound
// chip it reads only what the loading of the battle put there, the samples and the envelopes' settings, never what the
// voices do now. sounds_play is the machine's: it reads what the first half left and changes nothing the rules read.
// Steps that are played again need only the first; what they order is then not heard.
#include "sound_steps.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/weapons/shots.h"
#include <algorithm>
#include <cstdlib>

using shots::call_game;
using shots::StackRoom;

namespace {

const u32 LOADED_SOUNDS = ra(0x80049E60u);           // the sounds of the battle (loaded_sound), by their number
const u32 NEXT_SERIAL = ra(0x8004A678u);             // u16
const u32 BATTLE_STEPS = ra(0x800C048Cu);            // how many steps the battle has had
const u32 BATTLE_SECONDS = ra(0x8004A65Cu);          // u16: the same in seconds, by which a Buddy knows when it spoke last

constexpr u32 STEPS_A_SECOND = 25;
constexpr u32 SAMPLES_A_STEP = SPU_RATE / STEPS_A_SECOND;

u32 place_of(u32 number) { return PLAYED_SOUNDS + number * played_sound::SIZE; }
u32 loaded_sound_of(u32 number) { return LOADED_SOUNDS + number * loaded_sound::SIZE; }

template <class Action> void for_each_place(Action act) {
    for (u32 number = 0; number < played_sound::COUNT; number++) act(place_of(number));
}

bool is_over(u32 sound) { return played_sound::pitch(sound) == played_sound::OVER; }
bool is_to_start(u32 sound) { return played_sound::to_start(sound) >= 0; }
bool is_free(u32 sound) { return is_over(sound) && !is_to_start(sound); }

// -> the first free place, 0 when all are taken
u32 free_place() {
    for (u32 number = 0; number < played_sound::COUNT; number++)
        if (is_free(place_of(number))) return place_of(number);
    return 0;
}

// ---------------------------------------------------------------- the rules' half of the step

// How many steps a sound that starts now lasts; a step that has begun counts. Its pitch stays the same while it is played
u16 steps_of(u32 sound) {
    const u32 loaded = loaded_sound_of((u32)played_sound::number(sound));
    const u32 samples = spu_samples_until_silent(played_sound::voice(sound), loaded_sound::sample(loaded), (u16)played_sound::pitch(sound));
    if (samples == SPU_NEVER_SILENT) return played_sound::NEVER_ENDS;
    const u32 steps = samples / SAMPLES_A_STEP + (samples % SAMPLES_A_STEP != 0);
    return (u16)std::min<u32>(steps, played_sound::NEVER_ENDS - 1);
}

void count_step_of(u32 sound) {
    const u16 left = played_sound::steps_left(sound);
    if (is_over(sound) || left == played_sound::NEVER_ENDS) return;
    if (left > 1) played_sound::steps_left.set(sound, left - 1);
    else played_sound::pitch.set(sound, played_sound::OVER);
}

// What the rules asked of a sound since the last step becomes the order for the sound chip
void take_order(u32 sound) {
    if (is_to_start(sound)) {
        played_sound::number.set(sound, played_sound::to_start(sound));
        played_sound::steps_left.set(sound, steps_of(sound));
    } else {
        count_step_of(sound);
    }
    played_sound::order.set(sound, played_sound::to_start(sound));
    played_sound::to_start.set(sound, played_sound::NOTHING);
}

// ---------------------------------------------------------------- the machine's half: the console's sound library

const u32 LIBRARY_SET_CHIP = ra(0x80024788u);        // (sound_chip_order)
const u32 LIBRARY_START_VOICE = ra(0x80024B08u);     // (voice_order)
const u32 LIBRARY_SWITCH_VOICES = ra(0x80024B38u);   // (0 off, a bit for each voice)
const u32 LIBRARY_SET_LOUDNESS = ra(0x800253F8u);    // (the voice, left, right)
const u32 ROUTINE_MUSIC_STEP = ra(0x8003E568u);      // the CD's: it looks whether the piece is over and begins it again

const u32 EFFECTS_AND_MUSIC = ra(0x80047972u);       // s16: how loud the sound chip is as a whole
const u32 MUSIC_LOUDNESS = ra(0x8004CF54u);          // s16: as the player set it
constexpr s32 CD_LOUDNESS_UNIT = 8;                  // of the sound chip's, for one of the setting's

void set_loudness_of_chip(CPU* c) {
    using namespace sound_chip_order;
    const StackRoom room(c, SIZE);
    const u32 chip = room.address();
    const s16 whole = (s16)mem_read16(EFFECTS_AND_MUSIC), music = (s16)((s16)mem_read16(MUSIC_LOUDNESS) * CD_LOUDNESS_UNIT);
    which.set(chip, LOUDNESS | LOUDNESS_KIND | CD_LOUDNESS | CD_REVERB | CD_HEARD);
    left.set(chip, whole);
    right.set(chip, whole);
    loudness_kinds.set(chip, 0);
    cd_left.set(chip, music);
    cd_right.set(chip, music);
    cd_reverb.set(chip, 0);
    cd_heard.set(chip, 1);
    call_game(c, LIBRARY_SET_CHIP, chip);
}

struct Ears { s32 left, right; };                    // how loud something is in each

constexpr s32 ONE = 4096;                            // of the sines, the camera's directions and the shares below
const u32 SAME_IN_BOTH_EARS = ra(0x8004A638u);       // not 0: more than one player looks on, each from elsewhere
constexpr s32 LOUDNESS_IN_BOTH = 24575;              // three quarters of the most

// Where the camera is and how it looks, as the drawing left it: 3 x 3 directions, then what is added
constexpr u32 CAMERA = 0x1F800384u, CAMERA_MOVES = CAMERA + 20;

struct Place { s32 x, y, z; };

Place seen_from_camera(u32 position) {
    s32 seen[3];
    for (u32 row = 0; row < 3; row++) {
        s64 sum = (s64)(s32)mem_read32(CAMERA_MOVES + row * 4) * ONE;
        for (u32 column = 0; column < 3; column++)
            sum += (s16)mem_read16(CAMERA + (row * 3 + column) * 2) * (s16)mem_read16(position + column * 2);
        seen[row] = (s32)(sum >> 12);
    }
    return {seen[0], seen[1], seen[2]};
}

// The nearer the louder, up to a distance under which it stays the same; the ear on the other side hears less
Ears loudness_from(CPU* c, u32 position) {
    constexpr s32 NEAR = 4096, DISTANCE_UNIT = 1 << 14, LOUDEST = 0x2FFF * ONE, ANGLES = 4096;
    const u32 ROUTINE_ANGLE_OF = ra(0x80022E5Cu), SINE_AND_COSINE = ra(0x80014E9Cu);
    const Place seen = seen_from_camera(position);
    const u32 angle = call_game(c, ROUTINE_ANGLE_OF, (u32)seen.x, (u32)seen.z) % ANGLES;
    const s32 to_the_right = (s16)mem_read16(SINE_AND_COSINE + angle * 4);
    const s32 squared = (s32)((u32)seen.x * (u32)seen.x + (u32)seen.y * (u32)seen.y + (u32)seen.z * (u32)seen.z);
    const s32 loud = LOUDEST / std::max(squared / DISTANCE_UNIT + ONE / 2, NEAR);
    const s32 far_ear = loud * (ONE - std::abs(to_the_right)) / ONE;
    return to_the_right < 0 ? Ears{loud, far_ear} : Ears{far_ear, loud};
}

Ears loudness_of(CPU* c, u32 sound) {
    Ears ears = {LOUDNESS_IN_BOTH, LOUDNESS_IN_BOTH};
    if (!mem_read32(SAME_IN_BOTH_EARS)) ears = loudness_from(c, sound + played_sound::POSITION);
    const s32 own = played_sound::loudness(sound);
    return {(s16)((ears.left * own) >> 12), (s16)((ears.right * own) >> 12)};
}

void start_voice(CPU* c, u32 sound, const Ears& ears) {
    using namespace voice_order;
    const StackRoom room(c, SIZE);
    const u32 start = room.address();
    voices.set(start, 1u << played_sound::voice(sound));
    which.set(start, LOUDNESS | LOUDNESS_KIND | PITCH | SAMPLE);
    left.set(start, (s16)ears.left);
    right.set(start, (s16)ears.right);
    loudness_kinds.set(start, 0);
    voice_order::pitch.set(start, played_sound::pitch(sound));
    voice_order::sample.set(start, loaded_sound::sample(loaded_sound_of((u32)played_sound::number(sound))));
    call_game(c, LIBRARY_START_VOICE, start);
}

void silence_voice(CPU* c, u32 sound) { call_game(c, LIBRARY_SWITCH_VOICES, 0, 1u << played_sound::voice(sound)); }

void carry_out_order(CPU* c, u32 sound) {
    if (played_sound::order(sound) == played_sound::TO_STOP) silence_voice(c, sound);
    if (is_over(sound)) return;
    const Ears ears = loudness_of(c, sound);
    if (played_sound::order(sound) >= 0) start_voice(c, sound, ears);
    call_game(c, LIBRARY_SET_LOUDNESS, (u32)played_sound::voice(sound), (u32)ears.left, (u32)ears.right);
}

}  // namespace

// ---------------------------------------------------------------- the step

void sounds_count() {
    mem_write16(BATTLE_SECONDS, (u16)(mem_read32(BATTLE_STEPS) / STEPS_A_SECOND));
    for_each_place(take_order);
}

void sounds_play(CPU* c) {
    set_loudness_of_chip(c);
    for_each_place([c](u32 sound) { carry_out_order(c, sound); });
    call_game(c, ROUTINE_MUSIC_STEP);
}

// SYS 8003DEC4: the step of the sounds, the last thing in each step of a battle and in each picture of the menus
void sounds_step(CPU* c) {
    sounds_count();
    sounds_play(c);
}

// ---------------------------------------------------------------- after steps were played again (sound_steps.h)

namespace {

// Two sounds that began in the same step have the same number of steps left
bool is_same(const HeardSounds::Sound& before, const HeardSounds::Sound& now) {
    if (!before.is_heard || !now.is_heard) return before.is_heard == now.is_heard;
    return before.number == now.number && before.steps_left == now.steps_left && before.pitch == now.pitch;
}

HeardSounds::Sound heard_now(u32 sound) {
    return {!is_over(sound), played_sound::number(sound), played_sound::pitch(sound), played_sound::steps_left(sound)};
}

// Whether its beginning is near enough to be heard now. One that repeats can begin at any time
bool can_begin_late(u32 sound) {
    constexpr s32 LATEST = 8;                        // steps, about a quarter of a second
    const u16 left = played_sound::steps_left(sound);
    return left == played_sound::NEVER_ENDS || steps_of(sound) - left <= LATEST;
}

}  // namespace

HeardSounds sounds_heard() {
    HeardSounds heard;
    for (u32 number = 0; number < played_sound::COUNT; number++) heard.places[number] = heard_now(place_of(number));
    return heard;
}

u32 sounds_put_right(CPU* c, const HeardSounds& before) {
    u32 changed = 0;
    for (u32 number = 0; number < played_sound::COUNT; number++) {
        const u32 sound = place_of(number);
        const HeardSounds::Sound now = heard_now(sound);
        if (is_same(before.places[number], now)) continue;
        changed++;
        if (now.is_heard && can_begin_late(sound)) start_voice(c, sound, loudness_of(c, sound));
        else if (before.places[number].is_heard) silence_voice(c, sound);
    }
    return changed;
}

// ---------------------------------------------------------------- the list as a whole

// SYS 8003E204: nothing is played, as a battle or the menus are loaded and when a battle is left
void sounds_clear(CPU*) {
    for (u32 number = 0; number < played_sound::COUNT; number++) {
        const u32 sound = place_of(number);
        for (u32 at = 0; at < played_sound::SIZE; at += sizeof(u32)) mem_write32(sound + at, 0);
        played_sound::voice.set(sound, (s16)number);
        played_sound::pitch.set(sound, played_sound::OVER);
        played_sound::to_start.set(sound, played_sound::NOTHING);
        played_sound::order.set(sound, played_sound::NOTHING);
        played_sound::number.set(sound, played_sound::NOTHING);
    }
}

// SYS 8003E238: the game's step begins with it, and so do a battle and the menus, once the list was emptied. Only those
// two call it here; there is no sound yet that could be over
void sounds_prepare(CPU* c) { set_loudness_of_chip(c); }

// SYS 8003F35C: nothing is heard any more, from the turn's own step of the sounds on, which comes after it. A pause begins
// with it, and the picture of a battle that has ended asks for it in every turn. The game made that step here as well: a
// sound would then be counted twice in one turn
void sounds_mute(CPU*) {
    for_each_place([](u32 sound) {
        played_sound::loudness_kept.set(sound, played_sound::loudness(sound));
        played_sound::loudness.set(sound, 0);
    });
}

// SYS 8003F3B4: the pause is over, and the next turn's step lets them be heard
void sounds_unmute(CPU*) {
    for_each_place([](u32 sound) { played_sound::loudness.set(sound, played_sound::loudness_kept(sound)); });
}

// ---------------------------------------------------------------- one sound

// SYS 8003E2F8 (the number of a loaded sound, its position, how loud) -> the sound, 0 when it is not loaded or no place is
// free. The next step starts it
void sound_start(CPU* c) {
    const s16 number = (s16)c->r[4], loudness = (s16)c->r[6];
    const u32 loaded = loaded_sound_of((u32)number), position = c->r[5];
    const u32 sound = loaded_sound::sample(loaded) ? free_place() : 0;
    c->r[2] = sound;
    if (!sound) return;
    const u16 serial = mem_read16(NEXT_SERIAL);
    mem_write16(NEXT_SERIAL, serial + 1);
    for (u32 at = 0; at < 6; at += 2) mem_write16(sound + played_sound::POSITION + at, mem_read16(position + at));
    played_sound::pitch.set(sound, loaded_sound::pitch(loaded));
    played_sound::loudness.set(sound, loudness);
    played_sound::to_start.set(sound, number);
    played_sound::serial.set(sound, (s16)serial);
}

// SYS 8003E494 (the sound, its new position)
void sound_move(CPU* c) {
    const u32 sound = c->r[4], position = c->r[5];
    for (u32 at = 0; at < 6; at += 2) mem_write16(sound + played_sound::POSITION + at, mem_read16(position + at));
}

// SYS 8003E4B4 (the sound): it is over at once for the rules, and the next step silences its voice, unless another sound
// has taken its place by then
void sound_stop(CPU* c) {
    const u32 sound = c->r[4];
    played_sound::pitch.set(sound, played_sound::OVER);
    played_sound::to_start.set(sound, played_sound::TO_STOP);
}
