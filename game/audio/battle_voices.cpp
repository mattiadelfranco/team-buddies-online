// battle_voices.cpp - see battle_voices.h.
#include "battle_voices.h"
#include "voice_recordings.h"
#include "game/battle/maths/calculations.h"
#include "game/battle/sounds/battle_sounds.h"
#include "game/battle/sounds/heard.h"
#include "game/battle/sounds/sound_steps.h"
#include "game/battle/weapons/shots.h"
#include "game/console/psx.h"
#include "game/data/own_sounds.h"
#include "game/online/snapshot.h"
#include <algorithm>
#include <cstdlib>

using sounds::is_over;

namespace {

// ---------------------------------------------------------------- how loud, and on which side

struct Ears { s32 left, right; };                    // how loud something is in each, 0 to 0x3FFF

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
Ears loudness_from(u32 position) {
    constexpr s32 NEAR = 4096, DISTANCE_UNIT = 1 << 14, LOUDEST = 0x2FFF * ONE;
    const Place seen = seen_from_camera(position);
    const s32 to_the_right = maths::sine(maths::angle_of(seen.x, seen.z));
    const s32 squared = (s32)((u32)seen.x * (u32)seen.x + (u32)seen.y * (u32)seen.y + (u32)seen.z * (u32)seen.z);
    const s32 loud = LOUDEST / std::max(squared / DISTANCE_UNIT + ONE / 2, NEAR);
    const s32 far_ear = loud * (ONE - std::abs(to_the_right)) / ONE;
    return to_the_right < 0 ? Ears{loud, far_ear} : Ears{far_ear, loud};
}

Ears loudness_of(u32 sound) {
    Ears ears = {LOUDNESS_IN_BOTH, LOUDNESS_IN_BOTH};
    if (!mem_read32(SAME_IN_BOTH_EARS)) ears = loudness_from(sound + played_sound::POSITION);
    const s32 own = played_sound::loudness(sound) * sounds::volume_of(played_sound::number(sound)) >> 12;
    return {(s16)((ears.left * own) >> 12), (s16)((ears.right * own) >> 12)};
}

// ---------------------------------------------------------------- the voices

struct Voice {
    std::shared_ptr<const DiscSound> sound;          // none: it is silent
    s16 number = 0;                                  // which sound that is (sound_steps.h),
    u16 serial = 0;                                  // and which time it is played: a voice says a thing in more ways than one
    u64 at = 0;                                      // which of its values comes next, and
    u32 part = 0;                                    // how much of the way there is behind, in 4096ths
    u32 pitch = 0;                                   // how far it goes for each value that is heard, in the same
    Ears ears{};
};
Voice s_voices[played_sound::COUNT];

std::shared_ptr<const DiscSound> sound_of(const Voice& voice) {
    if (!sounds::is_voice(voice.number)) return own_sounds::effect((u32)voice.number);
    const sounds::SpokenVoice spoken = sounds::voice_numbered(voice.number);
    return voice_recordings::one_of(spoken.people, spoken.which, voice.serial);
}

Voice& voice_of(u32 sound) { return s_voices[played_sound::voice(sound)]; }

// A voice is heard as fast as it was recorded: the rules know nothing of its recording
u32 pitch_of(const Voice& voice, u32 sound) {
    if (sounds::is_voice(voice.number)) return voice.sound ? voice.sound->rate * played_sound::USUAL_PITCH / SOUND_RATE : 0;
    return std::min<u32>((u16)played_sound::pitch(sound), played_sound::HIGHEST_PITCH);
}

// What the rules change while it is heard
void follow(Voice& voice, u32 sound) {
    voice.pitch = pitch_of(voice, sound);
    voice.ears = loudness_of(sound);
}

void start_voice(u32 sound) {
    Voice& voice = voice_of(sound);
    voice = Voice{};
    voice.number = played_sound::number(sound);
    voice.serial = (u16)played_sound::serial(sound);
    voice.sound = sound_of(voice);
    follow(voice, sound);
}

void silence_voice(u32 sound) { voice_of(sound).sound.reset(); }

void carry_out_order(u32 sound) {
    if (played_sound::order(sound) == played_sound::TO_STOP) silence_voice(sound);
    if (is_over(sound)) return;
    if (played_sound::order(sound) >= 0) start_voice(sound);
    follow(voice_of(sound), sound);
}

// What a voice is between the value before and the next. The straight line, or with the setting smooth_sound a curve through
// two more values, for which it has to be one value behind
s32 value_between(const Voice& voice, bool smooth) {
    const DiscSound& sound = *voice.sound;
    const s64 next = (s64)voice.at;
    const s32 before = sound.value_at(next - 1), after = sound.value_at(next);
    if (!smooth) return before + ((after - before) * (s32)voice.part >> 12);
    const float p0 = (float)sound.value_at(next - 3), p1 = (float)sound.value_at(next - 2), p2 = (float)before, p3 = (float)after;
    const float t = (float)voice.part / 4096.0f;
    const float y = p1 + 0.5f * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
    return (s32)std::clamp(y, -32768.0f, 32767.0f);
}

void go_on(Voice& voice) {
    voice.part += voice.pitch * voice.sound->values_for_one;
    voice.at += voice.part / played_sound::USUAL_PITCH;
    voice.part %= played_sound::USUAL_PITCH;
    if (voice.at >= voice.sound->values.size() && !voice.sound->repeats()) voice.sound.reset();
}

}  // namespace

void battle_voices_add(s32* both, int count) {
    const bool smooth = g_settings.smooth_sound;
    for (Voice& voice : s_voices)
        for (int i = 0; i < count && voice.sound; i++) {
            const s32 value = value_between(voice, smooth);
            both[2 * i] += value * voice.ears.left >> 14;
            both[2 * i + 1] += value * voice.ears.right >> 14;
            go_on(voice);
        }
}

void sounds_silence() {
    for (Voice& voice : s_voices) voice = Voice{};
    forget_disc_sounds();
}

// ---------------------------------------------------------------- the machine's half of the step of the sounds (sound_steps.cpp)

void sounds_play() {
    for (u32 place = 0; place < played_sound::COUNT; place++) carry_out_order(sounds::played(place));
}

// ---------------------------------------------------------------- after steps were played again

namespace {

// Two sounds that began in the same step have the same number of steps left
bool is_same(const HeardSounds::Sound& before, const HeardSounds::Sound& now) {
    if (!before.is_heard || !now.is_heard) return before.is_heard == now.is_heard;
    return before.number == now.number && before.steps_left == now.steps_left;
}

HeardSounds::Sound heard_now(u32 sound) {
    return {!is_over(sound), played_sound::number(sound), played_sound::steps_left(sound)};
}

// Whether its beginning is near enough to be heard now. One that repeats can begin at any time
bool can_begin_late(u32 sound) {
    constexpr s32 LATEST = 8;                        // steps, about a quarter of a second
    const u16 left = played_sound::steps_left(sound);
    return left == played_sound::NEVER_ENDS || sounds::steps_of(sound) - left <= LATEST;
}

}  // namespace

HeardSounds sounds_heard() {
    HeardSounds heard;
    for (u32 number = 0; number < played_sound::COUNT; number++) heard.places[number] = heard_now(sounds::played(number));
    return heard;
}

u32 sounds_put_right(const HeardSounds& before) {
    u32 changed = 0;
    for (u32 number = 0; number < played_sound::COUNT; number++) {
        const u32 sound = sounds::played(number);
        const HeardSounds::Sound now = heard_now(sound);
        if (is_same(before.places[number], now)) continue;
        changed++;
        if (now.is_heard && can_begin_late(sound)) start_voice(sound);
        else if (before.places[number].is_heard) silence_voice(sound);
    }
    return changed;
}

// ---------------------------------------------------------------- the snapshot (snapshot.h)

// The sound itself is found again by its number. Another machine may have no recording of a voice, or one in another language
void battle_voices_snap(Snap& s) {
    s.section("VOIC");
    for (Voice& voice : s_voices) {
        bool is_heard = voice.sound != nullptr;
        s.value(is_heard);
        s.value(voice.number);
        s.value(voice.serial);
        s.value(voice.at);
        s.value(voice.part);
        s.value(voice.pitch);
        s.value(voice.ears);
        if (s.loading) voice.sound = s.ok && is_heard ? sound_of(voice) : nullptr;
    }
}
