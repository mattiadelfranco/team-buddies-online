// sounds.cpp - see sounds.h.
#include "sounds.h"
#include "ui_backend.h"
#include <SDL3/SDL.h>
#include <cstdint>

namespace {
struct Sound {
    SDL_AudioSpec spec = {};
    Uint8* data = nullptr;
    Uint32 size = 0;
};
Sound s_sounds[SOUND_COUNT];
SDL_AudioStream* s_out;
bool s_tried;

// the device, and the three files as SDL reads them; false on a PC without sound
bool ready() {
    if (s_tried) return s_out != nullptr;
    s_tried = true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return false;
    static const char* const kNames[SOUND_COUNT] = {"sound_move", "sound_choose", "sound_back"};
    for (int i = 0; i < SOUND_COUNT; i++) {
        size_t size = 0;
        const unsigned char* file = ui::detail::art_file(kNames[i], size);
        if (file) SDL_LoadWAV_IO(SDL_IOFromConstMem(file, size), true, &s_sounds[i].spec, &s_sounds[i].data, &s_sounds[i].size);
    }
    // one voice, in the first file's form: a sound of another form is turned into it as it is put
    const SDL_AudioSpec spec = s_sounds[0].data ? s_sounds[0].spec : SDL_AudioSpec{SDL_AUDIO_S16, 1, 44100};
    s_out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (s_out) SDL_ResumeAudioStreamDevice(s_out);
    return s_out != nullptr;
}
} // namespace

void sound_play(UiSound which, float volume) {
    if (volume <= 0 || which < 0 || which >= SOUND_COUNT || !ready()) return;
    const Sound& s = s_sounds[which];
    if (!s.data) return;
    SDL_ClearAudioStream(s_out); // the newest alone: moves that follow fast do not pile up
    SDL_SetAudioStreamFormat(s_out, &s.spec, nullptr);
    SDL_SetAudioStreamGain(s_out, volume);
    SDL_PutAudioStreamData(s_out, s.data, (int)s.size);
    SDL_FlushAudioStream(s_out);
}

void sounds_stop() {
    if (s_out) SDL_DestroyAudioStream(s_out);
    s_out = nullptr;
    for (Sound& s : s_sounds) { SDL_free(s.data); s.data = nullptr; }
}
