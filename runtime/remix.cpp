// remix.cpp - the player's own versions of the game's songs (remix.h).
#include "remix.h"
#include "mp3.h"
#include "psx.h"
#include "region.h"
#include "settings.h"
#include <algorithm>
#include <cstdio>
#include <mutex>

// the disc's songs, by file and channel: the name of the MP3 that replaces each
static const char* const SONGS[2][8] = {
    // TEAMBUDM.XA. 7: The Rong Brothers, Ewe Fiend, Boss-A-Nova
    {"menu", "win", "lose", "last-seconds", "credits", "vr-training", "get-ready", "rong-brothers"},
    // TEAMBUDG.XA, the battles: a song is shared by the maps of a world, the name is the first one's
    {"battle-hill", "piggy-in-the-middle", "a-nile-ation", "flock-rocking-bleats", "sub-zero-hero", "chinese-burn",
     "inflammable-cannibals", "gang-star"},
};
static bool plays_once(int song) { return song >= 1 && song <= 3; }   // win, lose, last-seconds: the others start again

static const int RATE = 44100;
// How long a remix goes on by itself after a sector of its song, in frames. The sectors come every 53 ms. At the end of
// the disc's song the game takes up to 3 seconds to notice, stops the drive and up to 5 more to start it again: the
// remix does not stop there.
static const int KEEP = RATE / 2, KEEP_AT_END = RATE * 15;

static const u32 MUSIC_ON = ra(0x8004796Cu);   // u8: 1 from the game's start of a song to its stop, also while it starts it again

static u32 s_lba[2], s_sectors[2];
static std::mutex s_mtx;      // what follows: the sound thread reads it too
static Mp3 s_mp3;
static int s_song = -1;       // the song s_mp3 was looked for (file * 8 + channel), -1 none
static bool s_on, s_ended;    // it plays; the disc's song came to its end
static bool s_reading;        // the drive has not been stopped since the song's last sector
static int s_left;            // the frames it may still play
static double s_phase;        // between the last two frames of the file, when its rate is not RATE
static s16 s_prev[2], s_next[2];

void remix_init() {
    static const char* const FILES[2] = {"TEAMBUDM.XA", "TEAMBUDG.XA"};
    for (int i = 0; i < 2; i++) {
        u32 size = 0;
        s_sectors[i] = cd_find_file(FILES[i], s_lba[i], size) ? (size + 2047) / 2048 : 0;
    }
}

static std::vector<u8> read_song(int song) {
    std::vector<u8> bytes;
    const char* env = getenv("TB_REMIX");
    const std::string dir = env && *env ? std::string(env) : g_base_dir + "remix";
    const std::string path = dir + "/" + SONGS[song / 8][song % 8] + ".mp3";
    if (FILE* f = fopen(path.c_str(), "rb")) {
        u8 buf[65536];
        for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0 && bytes.size() < (64u << 20);) bytes.insert(bytes.end(), buf, buf + n);
        fclose(f);
    }
    return bytes;
}

static void rewind_song() {
    s_mp3.rewind();
    s_phase = 1;
    s_prev[0] = s_prev[1] = s_next[0] = s_next[1] = 0;
}

bool remix_sector(u32 lba, u8 channel, bool last) {
    int file = -1;
    for (int i = 0; i < 2; i++) if (lba >= s_lba[i] && lba - s_lba[i] < s_sectors[i]) file = i;
    if (file < 0 || channel > 7 || !g_settings.remix) { remix_off(); return false; }
    const int song = file * 8 + channel;
    // The game takes some songs of TEAMBUDM.XA (VR training) for longer than they are and reads on into the next file,
    // where another song is on the channel: a remix goes on instead, until the game starts its song again
    if (std::lock_guard<std::mutex> lk(s_mtx); s_on && s_ended && s_reading && song != s_song) return true;
    const bool first = lba - s_lba[file] < 8;   // the channels take turns: the first sector of this one
    std::lock_guard<std::mutex> lk(s_mtx);
    if (song != s_song || (first && !s_on && !s_mp3.is_open())) {   // (a file put there since is found at the song's next start)
        s_on = s_ended = false;
        s_song = song;
        s_mp3.close();
        const std::vector<u8> bytes = read_song(song);
        if (!bytes.empty()) {
            const bool ok = s_mp3.open(bytes);
            plog("remix: %s.mp3 %s\n", SONGS[file][channel], ok ? "plays in place of the disc's song" : "can't be read, the disc's song plays");
        }
        rewind_song();
    } else if (first && !(s_on && s_ended && !plays_once(song))) {
        rewind_song();   // the game starts the song (when the disc's one only came round, the remix goes on)
    }
    if (!s_mp3.is_open()) return false;
    if (first) s_ended = false;
    if (last) s_ended = true;
    s_on = s_reading = true;
    s_left = s_ended ? KEEP_AT_END : KEEP;
    return true;
}

void remix_pause() {
    std::lock_guard<std::mutex> lk(s_mtx);
    s_reading = false;
    // at the end of the disc's song, not of this one: it goes on while the game starts the song again, or to its own end
    if (!(s_on && s_ended && (plays_once(s_song) || mem_read8(MUSIC_ON)))) s_on = false;
}

void remix_off() {
    std::lock_guard<std::mutex> lk(s_mtx);
    s_on = false;
}

void remix_mix(s16* out, int frames) {
    std::lock_guard<std::mutex> lk(s_mtx);
    if (!s_on) return;
    const bool once = plays_once(s_song);
    if (!(s_ended && (once || s_reading))) {   // (a song that plays once goes on to its own end, however long)
        frames = std::min(frames, s_left);
        s_left -= frames;
        if (!s_left) s_on = false;
    }
    const double step = (double)s_mp3.rate() / RATE;
    for (int i = 0; i < frames; i++) {
        for (; s_phase >= 1; s_phase -= 1) {
            for (int c = 0; c < 2; c++) s_prev[c] = s_next[c];
            s_mp3.read(&s_next[0], &s_next[1], 1, !once);
        }
        for (int c = 0; c < 2; c++) {
            const double v = s_prev[c] + (s_next[c] - s_prev[c]) * s_phase;
            out[i * 2 + c] = (s16)std::clamp((int)out[i * 2 + c] + (int)v, -32768, 32767);
        }
        s_phase += step;
    }
}
