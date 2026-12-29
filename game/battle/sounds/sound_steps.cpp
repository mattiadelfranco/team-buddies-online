// sound_steps.cpp - the sounds being played: which there are, how long they last, and what is to be heard of them.
//
// The rules of a battle start sounds, move them and stop them, and they ask whether one is still being played: a Buddy
// does not speak while it is still speaking, and a sound that finds no place free is not played. In the game a sound is
// over when the sound chip says that its voice is silent. That is the sound chip's time and not the battle's: it is
// another step on a slower machine, and another one when online play goes back and plays some steps again. Here the
// number of steps a sound lasts is worked out when it starts, from its sample, and counted. It is a field of the sound's
// own record, in the game's memory, where a snapshot of the battle (snapshot.h) finds it.
//
// The step of the sounds has two halves. sounds_count is the rules' half: it asks the machine nothing. sounds_play is the
// machine's (game/audio/battle_voices.cpp): it reads what the first half left and changes nothing the rules read. Steps that
// are played again need only the first; what they order is then not heard.
#include "sound_steps.h"
#include "battle_sounds.h"
#include "heard.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include <algorithm>

using sounds::is_over;

namespace {

const u32 NEXT_SERIAL = ra(0x8004A678u);             // u16
const u32 BATTLE_STEPS = ra(0x800C048Cu);            // how many steps the battle has had
const u32 BATTLE_SECONDS = ra(0x8004A65Cu);          // u16: the same in seconds, by which a Buddy knows when it spoke last

constexpr u32 STEPS_A_SECOND = 25;
constexpr u32 SAMPLES_A_STEP = SOUND_RATE / STEPS_A_SECOND;

template <class Action> void for_each_place(Action act) {
    for (u32 number = 0; number < played_sound::COUNT; number++) act(sounds::played(number));
}

bool is_to_start(u32 sound) { return played_sound::to_start(sound) >= 0; }
bool is_free(u32 sound) { return is_over(sound) && !is_to_start(sound); }

// -> the first free place, 0 when all are taken
u32 free_place() {
    for (u32 number = 0; number < played_sound::COUNT; number++)
        if (is_free(sounds::played(number))) return sounds::played(number);
    return 0;
}

// ---------------------------------------------------------------- the rules' half of the step

void count_step_of(u32 sound) {
    const u16 left = played_sound::steps_left(sound);
    if (is_over(sound) || left == played_sound::NEVER_ENDS) return;
    if (left > 1) played_sound::steps_left.set(sound, left - 1);
    else played_sound::pitch.set(sound, played_sound::OVER);
}

// What the rules asked of a sound since the last step becomes the order for what is heard
void take_order(u32 sound) {
    if (is_to_start(sound)) {
        played_sound::number.set(sound, played_sound::to_start(sound));
        played_sound::steps_left.set(sound, sounds::steps_of(sound));
    } else {
        count_step_of(sound);
    }
    played_sound::order.set(sound, played_sound::to_start(sound));
    played_sound::to_start.set(sound, played_sound::NOTHING);
}

}  // namespace

// Its pitch stays the same while it is played, but for an engine's (tune), which repeats: so many of its values go by, in 4096ths, for each that is heard
u16 sounds::steps_of(u32 sound) {
    const u32 length = loaded_sound::length(loaded((u32)played_sound::number(sound)));
    const u32 pitch = std::min<u32>((u16)played_sound::pitch(sound), played_sound::HIGHEST_PITCH);
    if (length == loaded_sound::ENDLESS || !pitch) return played_sound::NEVER_ENDS;
    const u64 heard = ((u64)length * played_sound::USUAL_PITCH + pitch - 1) / pitch;
    return (u16)std::min<u64>((heard + SAMPLES_A_STEP - 1) / SAMPLES_A_STEP, played_sound::NEVER_ENDS - 1);
}

// ---------------------------------------------------------------- the step

void sounds_count() {
    mem_write16(BATTLE_SECONDS, (u16)(mem_read32(BATTLE_STEPS) / STEPS_A_SECOND));
    for_each_place(take_order);
}

void sounds::step() {
    sounds_count();
    sounds_play();
}

// ---------------------------------------------------------------- the list as a whole

void sounds::clear() {
    for (u32 number = 0; number < played_sound::COUNT; number++) {
        const u32 sound = sounds::played(number);
        for (u32 at = 0; at < played_sound::SIZE; at += sizeof(u32)) mem_write32(sound + at, 0);
        played_sound::voice.set(sound, (s16)number);
        played_sound::pitch.set(sound, played_sound::OVER);
        played_sound::to_start.set(sound, played_sound::NOTHING);
        played_sound::order.set(sound, played_sound::NOTHING);
        played_sound::number.set(sound, played_sound::NOTHING);
    }
}

void sounds::end() {
    sounds_silence();
    clear();
}

// The turn's own step of the sounds comes after it. The game made that step here as well: a sound would then be counted twice in
// one turn
void sounds::mute() {
    for_each_place([](u32 sound) {
        played_sound::loudness_kept.set(sound, played_sound::loudness(sound));
        played_sound::loudness.set(sound, 0);
    });
}

void sounds::unmute() {
    for_each_place([](u32 sound) { played_sound::loudness.set(sound, played_sound::loudness_kept(sound)); });
}

// ---------------------------------------------------------------- one sound

namespace {
void set_position(u32 sound, u32 position) {
    constexpr u32 THREE_NUMBERS = 6;
    for (u32 at = 0; at < THREE_NUMBERS; at += sizeof(u16))
        mem_write16(sound + played_sound::POSITION + at, mem_read16(position + at));
}
}  // namespace

// The next step starts it. One that found no room is not heard. Port change: the game knew that by its empty place in the
// list; past the end of a full list it took what stands there in its memory for a sound
u32 sounds::play_loaded(s32 number, u32 position, s16 loudness) {
    if (number < 0 || (u32)number >= loaded_count()) return 0;
    const u32 sound = free_place();
    if (!sound) return 0;
    const u32 loaded = sounds::loaded((u32)number);
    const u16 serial = mem_read16(NEXT_SERIAL);
    mem_write16(NEXT_SERIAL, serial + 1);
    set_position(sound, position);
    played_sound::pitch.set(sound, loaded_sound::pitch(loaded));
    played_sound::loudness.set(sound, loudness);
    played_sound::to_start.set(sound, (s16)number);
    played_sound::serial.set(sound, (s16)serial);
    return sound;
}

void sounds::move(u32 sound, u32 position) { set_position(sound, position); }

void sounds::tune(u32 sound, s16 pitch) {
    if (!is_over(sound)) played_sound::pitch.set(sound, pitch);
}

// It is over at once for the rules, and the next step silences its voice, unless another sound has taken its place by then
void sounds::stop(u32 sound) {
    played_sound::pitch.set(sound, played_sound::OVER);
    played_sound::to_start.set(sound, played_sound::TO_STOP);
}

// ---- as the game called them, with their arguments in the registers (game/tests)
void sounds_step(CPU*) { sounds::step(); }           // SYS 8003DEC4
void sounds_clear(CPU*) { sounds::clear(); }         // SYS 8003E204
void sounds_end(CPU*) { sounds::end(); }             // SYS 8003E454
void sounds_mute(CPU*) { sounds::mute(); }           // SYS 8003F35C
void sounds_unmute(CPU*) { sounds::unmute(); }       // SYS 8003F3B4
