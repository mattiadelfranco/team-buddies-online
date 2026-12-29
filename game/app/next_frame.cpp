// next_frame.cpp - see game/battle/match/next_frame.h
#include "game/battle/match/next_frame.h"
#include "frame_checks.h"
#include "game/audio/battle_sound.h"
#include "game/battle/sounds/heard.h"
#include "game/console/psx.h"

u64 g_dbg_frames;                                    // how many there have been since the game started

namespace {

// How much sound a frame lasts, in whole samples: what is left of one goes to the next frame
class SamplesOfFrame {
public:
    int next() {
        left_ += FRAME_CYCLES;
        const u64 samples = left_ / CYCLES_OF_SAMPLE;
        left_ %= CYCLES_OF_SAMPLE;
        return (int)samples;
    }

private:
    static constexpr u64 CYCLES_OF_SAMPLE = CONSOLE_HZ / SOUND_RATE;
    static_assert(CONSOLE_HZ % SOUND_RATE == 0);
    u64 left_ = 0;
};
SamplesOfFrame s_sound;

bool s_starts_again;

void start_again_if_asked() {
    if (!s_starts_again) return;
    s_starts_again = false;
    throw SoftReset{};
}

}  // namespace

void machine_request_reset() { s_starts_again = true; }

void frames_start_again() {
    g_dbg_frames = 0;
    s_sound = {};
}

void next_frame() {
    g_dbg_frames++;
    frame_checks();
    gpu_vblank();
    battle_sound_play(s_sound.next());
    start_again_if_asked();
}
