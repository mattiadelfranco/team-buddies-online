// audio_output.cpp - the sound's way to the speakers, by SDL3, on every system (platform_common.h).
//
// The device can go and come back, a headset for one: SDL goes on with the system's own choice by itself, and when there is
// none at all this looks for one again every two seconds.
#include "platform_common.h"
#include "game/battle/sounds/heard.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>

namespace {

constexpr int EARS = 2, FRAME_BYTES = EARS * (int)sizeof(s16);

SDL_AudioStream* s_stream;                           // none: nothing is heard
s16 s_block[AUDIO_CHUNK * EARS];                     // what has been pushed and does not fill a block yet,
int s_in_block;                                      // so many frames
double s_speed = 1.0;                                // the stream plays this much faster (platform_audio_step)

bool open_stream() {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    // the device's own buffer: 512 frames (12 ms) instead of SDL's 1024 at 44.1 kHz (the environment's
    // SDL_AUDIO_DEVICE_SAMPLE_FRAMES still wins)
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, EARS, SOUND_RATE};
    s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!s_stream) return false;
    s_speed = 1.0;
    SDL_ResumeAudioStreamDevice(s_stream);
    return true;
}

void look_for_device() {
    constexpr Uint64 BETWEEN_TRIES_MS = 2000;
    static Uint64 next_try = 0;
    const Uint64 now = SDL_GetTicks();
    if (now < next_try) return;
    next_try = now + BETWEEN_TRIES_MS;
    if (open_stream()) plog("audio: output opened\n");
}

void queue_block() {
    const AudioStep step = platform_audio_step(platform_audio_queued());
    if (step.ratio != s_speed && SDL_SetAudioStreamFrequencyRatio(s_stream, (float)step.ratio)) s_speed = step.ratio;
    static const s16 SILENCE[AUDIO_TARGET * EARS] = {};
    if (step.silence) SDL_PutAudioStreamData(s_stream, SILENCE, step.silence * FRAME_BYTES);
    if (step.take) SDL_PutAudioStreamData(s_stream, s_block, sizeof s_block);
}

}  // namespace

int g_dbg_audio_peak;

void audio_output_open() {
    if (hidden_run()) return;                        // silent
    if (open_stream()) plog("audio: %s\n", SDL_GetCurrentAudioDriver());
    else plog("audio: unavailable (%s), running without sound\n", SDL_GetError());
}

void platform_audio_mute(bool is) { if (s_stream) SDL_SetAudioStreamGain(s_stream, is ? 0.0f : 1.0f); }

int platform_audio_queued() { return s_stream ? SDL_GetAudioStreamQueued(s_stream) / FRAME_BYTES : 0; }

void platform_audio_push(const s16* stereo, int frames) {
    for (int i = 0; i < frames * EARS; i++) g_dbg_audio_peak = std::max(g_dbg_audio_peak, std::abs((int)stereo[i]));
    if (hidden_run()) return;
    if (!s_stream) look_for_device();
    if (!s_stream) return;
    for (int i = 0; i < frames; i++) {
        s_block[s_in_block * EARS] = stereo[i * EARS];
        s_block[s_in_block * EARS + 1] = stereo[i * EARS + 1];
        if (++s_in_block < AUDIO_CHUNK) continue;
        s_in_block = 0;
        queue_block();
    }
}
