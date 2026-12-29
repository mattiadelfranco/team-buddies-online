// menu_music.cpp - see menu_music.h.
#include "menu_music.h"
#include "game/hd/ground/hd_world.h"
#include "shared/mp3.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace {
const int kRate = 44100, kBlock = 1024;
const int kHold = kRate / 2;               // the drive goes back to the start of its track: the song goes on
const float kIn = 1.f / (kRate / 200);     // 5 ms: no click
const float kNext = 1.f / (kRate / 10);    // to another song
const float kOut = 1.f / (kRate / 4);      // to anything else

struct Song {
    const char* file;
    float gain;                            // as loud as the track it stands for (EBU R128, measured on both)
    bool tried = false;
    Mp3 mp3;
    std::vector<s16> l, r;
    size_t at = 0;

    bool ready() {
        if (tried) return mp3.is_open();
        tried = true;
        std::vector<u8> bytes;
        if (FILE* f = fopen(hd_file(file).c_str(), "rb")) {
            u8 part[65536];
            for (size_t n; (n = fread(part, 1, sizeof part, f)) > 0;) bytes.insert(bytes.end(), part, part + n);
            fclose(f);
        }
        if (mp3.open(bytes) && mp3.rate() != kRate) mp3.close();
        plog(mp3.is_open() ? "music: %s\n" : "music: %s is missing or not a 44.1 kHz MP3, the disc's track plays\n", file);
        return mp3.is_open();
    }
    void rewind() { mp3.rewind(); l.clear(); r.clear(); at = 0; }
    void next(float level, s32& outl, s32& outr) {
        if (at == l.size()) {
            l.resize(kBlock);
            r.resize(kBlock);
            mp3.read(l.data(), r.data(), kBlock); // from the top again after its end
            at = 0;
        }
        outl += (s32)(l[at] * gain * level);
        outr += (s32)(r[at] * gain * level);
        at++;
    }
};
Song s_songs[] = {{"music-menu.mp3", 1.07f}, {"music-worlds.mp3", 1.4f}};

MenuSong s_on = SONG_NONE, s_want = SONG_NONE; // what is heard, what should be
float s_level;                                 // its fade, 0-1
int s_quiet;                                   // frames since the drive left the track
} // namespace

void menu_music_frame(MenuSong of, bool given, s32& l, s32& r) {
    if (given) {
        s_quiet = 0;
        if (of != SONG_NONE && !s_songs[of - 1].ready()) of = SONG_NONE;
        s_want = of;
        if (of != SONG_NONE) l = r = 0; // the disc's own track
    } else if (of != SONG_NONE) {
        s_quiet = 0; // its track goes on, in silence: the song does too
    } else if (s_want != SONG_NONE && ++s_quiet > kHold) {
        s_want = SONG_NONE;
    }
    if (s_on != s_want) {
        s_level -= s_want == SONG_NONE ? kOut : kNext;
        if (s_on == SONG_NONE || s_level <= 0) {
            s_level = 0;
            s_on = s_want;
            if (s_on != SONG_NONE) s_songs[s_on - 1].rewind();
        }
    } else if (s_level < 1) {
        s_level = std::min(s_level + kIn, 1.f);
    }
    if (s_on != SONG_NONE) s_songs[s_on - 1].next(s_level, l, r);
}

void menu_music_silence() {
    s_on = s_want = SONG_NONE;
    s_level = 0;
}
