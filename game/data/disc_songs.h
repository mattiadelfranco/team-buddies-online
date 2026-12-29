// disc_songs.h - what the disc's Buddies sing, as the converter made it: a WAV file each (game_data/music). Songs can be long, so
// it is read while it is played, a piece at a time.
#pragma once
#include "game/recompiled/rec.h"
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

class DiscSong {
public:
    // The disc's file of songs, without its ending, and which of them. false: there is no such song
    bool open(const std::string& file, u32 number);
    int rate() const { return rate_; }                // so many values a second for each ear, 0: none is open
    // The next `count` values for each ear -> how many there were, fewer at its end
    size_t read(s16* left, s16* right, size_t count);
    void go_to(u64 place);                            // so many values after the first

private:
    struct Close { void operator()(FILE* file) const { fclose(file); } };
    std::unique_ptr<FILE, Close> file_;
    int rate_ = 0;
    u32 ears_ = 1;
    std::vector<u8> bytes_;
};
