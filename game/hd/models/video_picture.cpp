// video_picture.cpp - a part of a picture in the console's video memory (video_picture.h)
#include "video_picture.h"
#include "game/renderer/ai_upscale.h"
#include "game/renderer/texpack.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

constexpr int MEMORY_WIDE = 1024, MEMORY_HIGH = 512;

class Reader {
public:
    explicit Reader(const VideoPicture& which)
        : memory_(gpu_vram()), left_((which.page & 15) * 64), top_((which.page >> 4 & 1) * 256), kind_(std::min(which.page >> 7 & 3, 2)),
          palette_(memory_ + (which.palette >> 6 & 511) * MEMORY_WIDE), first_((which.palette & 63) * 16) {}

    int colours() const { return kind_ == IN_16 ? 16 : kind_ == IN_256 ? 256 : 0; }   // of its palette, 0 it has none
    u16 colour(int number) const { return palette_[(first_ + number) & (MEMORY_WIDE - 1)]; }
    int dots_in_word() const { return kind_ == IN_16 ? 4 : kind_ == IN_256 ? 2 : 1; }
    u16 word(int x, int y) const { return memory_[((top_ + y) & (MEMORY_HIGH - 1)) * MEMORY_WIDE + ((left_ + x / dots_in_word()) & (MEMORY_WIDE - 1))]; }
    u32 rgba(int x, int y) const {
        const u16 here = word(x, y);
        const u16 shown = kind_ == IN_16 ? colour(here >> (x & 3) * 4 & 15) : kind_ == IN_256 ? colour(here >> (x & 1) * 8 & 255) : here;
        if (!shown) return 0;
        const auto whole = [&](int shift) { const u32 five = shown >> shift & 31; return five << 3 | five >> 2; };
        return whole(0) | whole(5) << 8 | whole(10) << 16 | 0xFF000000u;
    }
private:
    enum { IN_16, IN_256, IN_ALL };            // how many colours it can have
    const u16* memory_;
    int left_, top_, kind_;
    const u16* palette_;
    int first_;
};

// The square of 64 dots it lies in, by which a picture in its place is found (texpack.h), or itself if it lies in more than one
VideoPicture square_of(const VideoPicture& which) {
    constexpr int SQUARE = 64;
    if (which.left / SQUARE != which.right / SQUARE || which.top / SQUARE != which.bottom / SQUARE) return which;
    VideoPicture square = which;
    square.left = which.left / SQUARE * SQUARE;
    square.top = which.top / SQUARE * SQUARE;
    square.right = square.left + SQUARE - 1;
    square.bottom = square.top + SQUARE - 1;
    return square;
}

// Its dots, with its edge going on for so many more on each side
std::vector<u32> dots_of(const Reader& reader, const VideoPicture& square, int more) {
    std::vector<u32> dots;
    for (int y = square.top - more; y <= square.bottom + more; y++)
        for (int x = square.left - more; x <= square.right + more; x++)
            dots.push_back(reader.rgba(std::clamp(x, square.left, square.right), std::clamp(y, square.top, square.bottom)));
    return dots;
}

const texpack::Image* instead_of(const Reader& reader, const VideoPicture& square) {
    if (!texpack::active()) return nullptr;
    const int wide = square.right - square.left + 1, high = square.bottom - square.top + 1;
    const u64 hash = ai_up::hash(dots_of(reader, square, ai_up::PAD).data(), wide + 2 * ai_up::PAD, high + 2 * ai_up::PAD);
    if (const texpack::Image* found = texpack::find(hash)) return found;
    texpack::dump(hash, dots_of(reader, square, 0).data(), wide, high);
    return nullptr;
}

} // namespace

bool has_picture_instead(const VideoPicture& which) { return instead_of(Reader(which), square_of(which)) != nullptr; }

std::shared_ptr<HdPicture> video_picture(const VideoPicture& which) {
    const Reader reader(which);
    const VideoPicture square = square_of(which);
    auto picture = std::make_shared<HdPicture>();
    if (const texpack::Image* instead = instead_of(reader, square)) {
        const float across = (float)instead->w / (float)(square.right - square.left + 1), down = (float)instead->h / (float)(square.bottom - square.top + 1);
        const int left = (int)((float)(which.left - square.left) * across), top = (int)((float)(which.top - square.top) * down);
        picture->w = std::max(1, (int)((float)(which.right - which.left + 1) * across));
        picture->h = std::max(1, (int)((float)(which.bottom - which.top + 1) * down));
        for (int y = 0; y < picture->h; y++)
            for (int x = 0; x < picture->w; x++)
                picture->rgba.push_back(instead->rgba[(size_t)std::min(top + y, instead->h - 1) * instead->w + std::min(left + x, instead->w - 1)]);
        return picture;
    }
    picture->w = which.right - which.left + 1;
    picture->h = which.bottom - which.top + 1;
    picture->rgba = dots_of(reader, which, 0);
    return picture;
}

u64 video_picture_hash(const VideoPicture& which) {
    const Reader reader(which);
    u64 hash = 1469598103934665603ull;
    const auto add = [&](u64 word) { hash = (hash ^ word) * 1099511628211ull; };
    add(texpack::generation());
    for (int number = 0; number < reader.colours(); number++) add(reader.colour(number));
    for (int y = which.top; y <= which.bottom; y++)
        for (int x = which.left; x <= which.right; x += reader.dots_in_word()) add(reader.word(x, y));
    return hash;
}
