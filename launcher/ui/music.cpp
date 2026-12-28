// music.cpp - see music.h.
#include "music.h"
#include "shared/mp3.h"
#include "ui_backend.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace {
const int kFrames = 4096;              // decoded at once
const float kIn = 0.03f, kOut = 0.08f; // the fades' steps, one every kStep
const auto kStep = std::chrono::milliseconds(20);

std::thread s_thread;
std::mutex s_mutex;              // over what is wanted
std::condition_variable s_wake;
bool s_play, s_quit;
float s_volume;
std::atomic<bool> s_can{true};

SDL_AudioStream* open_song(Mp3& song) {
    size_t size = 0;
    const unsigned char* file = ui::detail::art_file("song", size);
    if (!file || !song.open(std::vector<uint8_t>(file, file + size))) return nullptr;
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, song.rate()};
    return SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
}

void run() { // from the first play on
    Mp3 song;
    SDL_AudioStream* out = open_song(song);
    if (!out) { s_can = false; return; }
    const int ahead = song.rate() * 4; // bytes ready to be heard: a second
    std::vector<int16_t> l(kFrames), r(kFrames), both(kFrames * 2);
    float level = 0;             // the fade, 0-1
    bool on = false;             // the sound device runs
    std::unique_lock<std::mutex> lock(s_mutex);
    while (!s_quit) {
        const bool play = s_play;
        const float volume = s_volume;
        if (!play && level <= 0) { // nothing to do until something changes
            if (on) SDL_PauseAudioStreamDevice(out);
            on = false;
            s_wake.wait(lock, [] { return s_quit || s_play; });
            continue;
        }
        lock.unlock();
        level = std::clamp(level + (play ? kIn : -kOut), 0.0f, 1.0f);
        SDL_SetAudioStreamGain(out, level * volume);
        while (SDL_GetAudioStreamQueued(out) < ahead) {
            song.read(l.data(), r.data(), kFrames); // from the top again after its end
            for (int i = 0; i < kFrames; i++) { both[i * 2] = l[i]; both[i * 2 + 1] = r[i]; }
            if (!SDL_PutAudioStreamData(out, both.data(), kFrames * 4)) break;
        }
        if (!on) on = SDL_ResumeAudioStreamDevice(out);
        lock.lock();
        s_wake.wait_for(lock, kStep, [] { return s_quit; });
    }
    lock.unlock();
    SDL_DestroyAudioStream(out);
}
} // namespace

void music_want(bool play, float volume) {
    if (!s_can || (!play && !s_thread.joinable())) return;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        if (s_play == play && s_volume == volume) return;
        s_play = play;
        s_volume = volume;
    }
    s_wake.notify_one();
    if (s_thread.joinable()) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) s_thread = std::thread(run);
    else s_can = false;
}

bool music_can() { return s_can; }

void music_stop() {
    if (!s_thread.joinable()) return;
    {
        std::lock_guard<std::mutex> l(s_mutex);
        s_quit = true;
    }
    s_wake.notify_one();
    s_thread.join();
}
