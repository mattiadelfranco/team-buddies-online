// music.cpp - see music.h.
#include "music.h"
#include "plat.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

namespace {
const int kSector = 2352, kRate = 37800;
const int kTogether = 8;              // sectors read at once: TEAMBUDM.XA holds 8 songs, a sector of each in turn
const int kAhead = kRate * 4;         // bytes ready to be heard: a second
const float kIn = 0.03f, kOut = 0.08f; // the fades' steps, one every kStep
const auto kStep = std::chrono::milliseconds(20);

uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// The song in the disc image: channel 0 of TEAMBUDM.XA, XA-ADPCM in stereo
class Song {
public:
    ~Song() { close(); }
    void close() {
        if (f_) fclose(f_);
        f_ = nullptr;
    }
    bool open(const std::wstring& track) {
        close();
        if (track.empty() || !(f_ = plat::open_file(track, "rb"))) return false;
        if (find("TEAMBUDM.XA;1")) { rewind(); return true; }
        close();
        return false;
    }
    // the next bit of it, from the top again after its end; false: the disc can no longer be read
    bool next(std::vector<int16_t>& out) {
        out.clear();
        for (uint32_t read = 0; out.empty(); read += kTogether) {
            if (read > sectors_) return false; // all of it, and no song
            if (at_ >= sectors_) rewind();
            const uint32_t n = std::min<uint32_t>(kTogether, sectors_ - at_);
            uint8_t raw[kTogether * kSector];
            if (!sector(lba_ + at_, raw, n)) return false;
            at_ += n;
            for (uint32_t i = 0; i < n; i++) {
                const uint8_t* s = raw + i * kSector;
                if (s[17] != 0 || !(s[18] & 4) || (s[19] & 0x3F) != 1) continue; // another song, or not 37800 Hz stereo 4-bit
                decode(s + 24, out);
                if (s[18] & 0x81) { at_ = sectors_; break; } // its last
            }
        }
        return true;
    }

private:
    FILE* f_ = nullptr;
    uint32_t lba_ = 0, sectors_ = 0, at_ = 0;
    int old_[2][2] = {};

    void rewind() { at_ = 0; memset(old_, 0, sizeof old_); }
    bool sector(uint32_t lba, uint8_t* to, uint32_t n) {
        return !fseek(f_, (long)lba * kSector, SEEK_SET) && fread(to, kSector, n, f_) == n;
    }
    bool find(const char* name) { // in the root folder
        uint8_t s[kSector];
        const uint8_t* d = s + 24;
        if (!sector(16, s, 1) || memcmp(d + 1, "CD001", 5)) return false;
        const uint32_t dir = le32(d + 158), size = std::min<uint32_t>(le32(d + 166), 1 << 20);
        for (uint32_t k = 0; k * 2048 < size; k++) {
            if (!sector(dir + k, s, 1)) return false;
            for (int o = 0; o + 33 < 2048 && d[o]; o += d[o]) {
                const size_t n = d[o + 32];
                if (n != strlen(name) || o + 33 + n > 2048 || memcmp(d + o + 33, name, n)) continue;
                lba_ = le32(d + o + 2);
                sectors_ = le32(d + o + 10) / 2048;
                return lba_ < 1000000 && sectors_ > 0 && sectors_ < 1000000;
            }
        }
        return false;
    }
    // the runtime's (cdrom.cpp, xa_decode), for this one format
    void decode(const uint8_t* data, std::vector<int16_t>& out) {
        static const int K0[4] = {0, 60, 115, 98}, K1[4] = {0, 0, -52, -55};
        for (int g = 0; g < 18; g++, data += 128) {
            for (int u = 0; u < 8; u += 2) { // left and right
                const size_t to = out.size();
                out.resize(to + 56);
                for (int ch = 0; ch < 2; ch++) {
                    const uint8_t head = data[4 + u + ch];
                    const int shift = (head & 15) > 12 ? 9 : head & 15, filter = head >> 4 & 3;
                    int &o1 = old_[ch][0], &o2 = old_[ch][1];
                    for (int j = 0; j < 28; j++) {
                        int v = (int16_t)((data[16 + j * 4 + u / 2] >> (ch * 4) & 15) << 12) >> shift;
                        v = std::clamp(v + ((o1 * K0[filter] + o2 * K1[filter] + 32) >> 6), -32768, 32767);
                        o2 = o1;
                        o1 = v;
                        out[to + j * 2 + ch] = (int16_t)v;
                    }
                }
            }
        }
    }
};

std::thread s_thread;
std::mutex s_mutex;              // over what is wanted
std::condition_variable s_wake;
std::wstring s_track;
bool s_play, s_quit;
float s_volume;
std::atomic<bool> s_can{true};

void run() {
    Song song;
    std::wstring track;          // the one song has, or could not be read from
    SDL_AudioStream* out = nullptr;
    std::vector<int16_t> pcm;
    float level = 0;             // the fade, 0-1
    bool on = false;             // the sound device runs
    std::unique_lock<std::mutex> l(s_mutex);
    while (!s_quit) {
        if (s_play && s_track != track) {
            track = s_track;
            l.unlock();
            if (out) SDL_ClearAudioStream(out);
            const bool ok = song.open(track);
            if (ok && !out) {
                const SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, kRate};
                out = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
            }
            s_can = ok && out;
            level = 0;
            l.lock();
            continue;
        }
        const bool play = s_play && s_can;
        const float volume = s_volume;
        if (!play && level <= 0) { // nothing to do until something changes
            if (on) SDL_PauseAudioStreamDevice(out);
            on = false;
            s_wake.wait(l, [&] { return s_quit || (s_play && (s_can || s_track != track)); });
            continue;
        }
        l.unlock();
        level = std::clamp(level + (play ? kIn : -kOut), 0.0f, 1.0f);
        SDL_SetAudioStreamGain(out, level * volume);
        while (SDL_GetAudioStreamQueued(out) < kAhead) {
            if (!song.next(pcm)) { s_can = false; level = 0; break; }
            if (!SDL_PutAudioStreamData(out, pcm.data(), (int)(pcm.size() * sizeof pcm[0]))) break;
        }
        if (!on && s_can) on = SDL_ResumeAudioStreamDevice(out);
        l.lock();
        s_wake.wait_for(l, kStep, [] { return s_quit; });
    }
    l.unlock();
    if (out) SDL_DestroyAudioStream(out);
}
} // namespace

void music_want(const std::wstring& track, bool play, float volume) {
    play = play && !track.empty();
    if (!s_thread.joinable()) {
        static bool tried;
        if (!play || tried) return;
        tried = true;
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) { s_can = false; return; }
        s_thread = std::thread(run);
    }
    std::lock_guard<std::mutex> l(s_mutex);
    if (s_play == play && s_volume == volume && (!play || s_track == track)) return;
    if (play && s_track != track) s_can = true; // another disc: it may have the song
    s_play = play;
    s_volume = volume;
    if (play) s_track = track;
    s_wake.notify_one();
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
