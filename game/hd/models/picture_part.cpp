// picture_part.cpp - see picture_part.h
#include "picture_part.h"
#include "game/renderer/texpack.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {

u32 rgba_at(const PicturePart& which, int across, int down) {
    return texpack::rgba_of_texel(thing_pictures::row(which.colours)[thing_pictures::dot(which.picture, across, down)]);
}

// The square of 64 dots of its sheet that it lies in, by which a picture in its place is found (texpack.h), or itself if it lies in
// more than one. Such a square has one large picture or four small ones, and then the small ones beside it are in the name too
PicturePart square_of(const PicturePart& which) {
    constexpr int SQUARE = 64;
    const thing_pictures::Picture& its = thing_pictures::picture(which.picture);
    const int from_left = (int)its.left % SQUARE, from_top = (int)its.top % SQUARE;   // of its square
    const auto square = [](int dot, int from) { return (int)std::floor((float)(dot + from) / SQUARE); };
    const int column = square(which.left, from_left), row = square(which.top, from_top);
    if (column != square(which.right, from_left) || row != square(which.bottom, from_top)) return which;
    PicturePart whole = which;
    whole.left = column * SQUARE - from_left;
    whole.top = row * SQUARE - from_top;
    whole.right = whole.left + SQUARE - 1;
    whole.bottom = whole.top + SQUARE - 1;
    return whole;
}

// Its dots, with its edge going on for so many more on each side
std::vector<u32> dots_of(const PicturePart& square, int more) {
    std::vector<u32> dots;
    for (int y = square.top - more; y <= square.bottom + more; y++)
        for (int x = square.left - more; x <= square.right + more; x++)
            dots.push_back(rgba_at(square, std::clamp(x, square.left, square.right), std::clamp(y, square.top, square.bottom)));
    return dots;
}

const texpack::Image* instead_of(const PicturePart& square) {
    if (!texpack::active()) return nullptr;
    const int wide = square.right - square.left + 1, high = square.bottom - square.top + 1;
    const u64 hash = texpack::hash(dots_of(square, texpack::PAD).data(), wide + 2 * texpack::PAD, high + 2 * texpack::PAD);
    if (const texpack::Image* found = texpack::find(hash)) return found;
    texpack::dump(hash, dots_of(square, 0).data(), wide, high);
    return nullptr;
}

} // namespace

bool has_picture_instead(const PicturePart& which) { return instead_of(square_of(which)) != nullptr; }

std::shared_ptr<HdPicture> cut_out(const PicturePart& which) {
    const PicturePart square = square_of(which);
    auto picture = std::make_shared<HdPicture>();
    if (const texpack::Image* instead = instead_of(square)) {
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
    picture->rgba = dots_of(which, 0);
    return picture;
}

u64 hash_of_picture_part(const PicturePart& which) {
    u64 hash = 1469598103934665603ull;
    const auto add = [&](u64 word) { hash = (hash ^ word) * 1099511628211ull; };
    for (const u32 number : {texpack::generation(), thing_pictures::battle(), which.picture}) add(number);
    for (const int edge : {which.left, which.top, which.right, which.bottom}) add((u32)edge);
    for (const u16 colour : thing_pictures::row(which.colours)) add(colour);
    return hash;
}
