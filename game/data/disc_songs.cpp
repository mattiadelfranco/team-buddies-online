// disc_songs.cpp - see disc_songs.h. Only the WAV files that converter/wav.cpp writes are read: their values begin at one place.
#include "disc_songs.h"
#include "disc_voices.h"
#include "converter/game_data.h"

namespace {
constexpr size_t HEADER_BYTES = 44, EARS = 22, RATE = 24, VALUE_BYTES = sizeof(s16);
}

bool DiscSong::open(const std::string& file, u32 number) {
    *this = DiscSong{};
    const std::string path = disc_voices::path_of(game_data::song_name(file, number));
    if (path.empty()) return false;
    file_.reset(fopen(path.c_str(), "rb"));
    u8 header[HEADER_BYTES];
    if (!file_ || fread(header, 1, sizeof header, file_.get()) != sizeof header) {
        file_.reset();
        return false;
    }
    ears_ = header[EARS];
    rate_ = header[RATE] | header[RATE + 1] << 8 | header[RATE + 2] << 16;
    return true;
}

size_t DiscSong::read(s16* left, s16* right, size_t count) {
    bytes_.resize(count * ears_ * VALUE_BYTES);
    const size_t got = fread(bytes_.data(), ears_ * VALUE_BYTES, count, file_.get());
    const auto value = [&](size_t place) { return (s16)(bytes_[place * VALUE_BYTES] | bytes_[place * VALUE_BYTES + 1] << 8); };
    for (size_t i = 0; i < got; i++) {
        left[i] = value(i * ears_);
        right[i] = value(i * ears_ + ears_ - 1);
    }
    return got;
}

void DiscSong::go_to(u64 place) { fseek(file_.get(), (long)(HEADER_BYTES + place * ears_ * VALUE_BYTES), SEEK_SET); }
