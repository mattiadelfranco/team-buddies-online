// menu_music.cpp - see menu_music.h.
#include "menu_music.h"
#include "hd_world.h"
#include "mp3.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace {
const int kRate = 44100, kBlock = 1024;
const int kHold = kRate / 2;               // the drive goes back to the start of its track: the song goes on
const float kIn = 1.f / (kRate / 200);     // 5 ms: no click
const float kNext = 1.f / (kRate / 10);    // to another song
const float kOut = 1.f / (kRate / 4);      // to anything else

struct Song {
    const char* file;
    float gain;                            // as loud as the track it stands for, or, in the levels, as all of them are on average
    bool of_levels = true;                 // the newer game's file, not this program's
    bool once = false;                     // silent after its end, as its track is
    bool tried = false;
    Mp3 mp3;
    std::vector<s16> l, r;
    size_t at = 0;

    std::string path() const {
        if (!of_levels) return hd_file(file);
        const std::string own = g_base_dir + "sounds" + PATH_SEP + file; // a build from the sources; a release has them in maker/
        FILE* f = fopen(own.c_str(), "rb");
        if (f) fclose(f);
        return f ? own : g_base_dir + "maker" + PATH_SEP + file;
    }
    bool ready() {
        if (tried) return mp3.is_open();
        tried = true;
        std::vector<u8> bytes;
        if (FILE* f = fopen(path().c_str(), "rb")) {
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
            if (once) {
                const size_t got = mp3.read_once(l.data(), r.data(), kBlock);
                std::fill(l.begin() + got, l.end(), (s16)0);
                std::fill(r.begin() + got, r.end(), (s16)0);
            } else {
                mp3.read(l.data(), r.data(), kBlock); // from the top again after its end
            }
            at = 0;
        }
        outl += (s32)(l[at] * gain * level);
        outr += (s32)(r[at] * gain * level);
        at++;
    }
};
const float kLevels = 1.5f;
Song s_songs[] = {                         // in the order of MenuSong
    {"music-menu.mp3", 1.23f, false}, {"music-worlds.mp3", 1.4f, false}, {"music-credits.mp3", 1.4f, false},
    {"vr-training.mp3", kLevels}, {"special-levels.mp3", kLevels},
    {"last-seconds.mp3", kLevels, true, true}, {"victory.mp3", kLevels, true, true}, {"defeat.mp3", kLevels, true, true},
    {"battle-hill.mp3", kLevels}, {"country-vile.mp3", kLevels}, {"a-nile-ation.mp3", kLevels}, {"flock-rocking-bleats.mp3", kLevels},
    {"sub-zero-hero.mp3", kLevels}, {"chinese-burn.mp3", kLevels}, {"inflammable-cannibals.mp3", kLevels}, {"luna.mp3", kLevels},
};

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
