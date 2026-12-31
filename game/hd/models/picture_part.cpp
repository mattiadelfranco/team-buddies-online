// picture_part.cpp - see picture_part.h
#include "picture_part.h"
#include "game/battle/map/ground_look.h"
#include "game/renderer/texpack.h"
#include "shared/ground/pad_names.h"
#include "shared/ground/tile_look.h"
#include "shared/picture_names.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>
#include <vector>

namespace {

u16 colour_at(const PicturePart& which, int across, int down) {
    return thing_pictures::row(which.colours)[thing_pictures::dot(which.picture, across, down)];
}
u32 rgba_at(const PicturePart& which, int across, int down) { return picture_names::rgba_of(colour_at(which, across, down)); }

bool is_among(Dots dots, u16 colour) {
    constexpr u16 SEEN_THROUGH = 0x8000;
    return dots == Dots::ALL || (dots == Dots::HALF_SEEN) == ((colour & SEEN_THROUGH) != 0);
}

// The square of 64 dots of its sheet that it lies in, by which a picture in its place is found (texpack.h), or itself if it lies in
// more than one. Such a square has one large picture or four small ones, and then the small ones beside it are in the name too
PicturePart square_of(const PicturePart& which) {
    constexpr int SQUARE = 64;
    const thing_pictures::Picture& its = thing_pictures::picture(which.picture);
    const int from_left = (int)its.place.left % SQUARE, from_top = (int)its.place.top % SQUARE;   // of its square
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

int wide(const PicturePart& which) { return which.right - which.left + 1; }
int high(const PicturePart& which) { return which.bottom - which.top + 1; }

// Of the picture of a pad that is a team's, 0: it is not one that has a name of its own
u64 name_as_pad(const PicturePart& square) {
    const std::optional<int> colour = terrain::colour_of_pad(square.colours);
    if (!colour || wide(square) != ground::TILE || high(square) != ground::TILE) return 0;
    ground::TileDots dots;
    for (int y = 0; y < ground::TILE; y++)
        for (int x = 0; x < ground::TILE; x++) dots[(size_t)y][(size_t)x] = thing_pictures::dot(square.picture, square.left + x, square.top + y);
    return ground::name_of_pad(dots, *colour);
}

// What a picture in its place is named by
u64 name_of(const PicturePart& square) {
    if (const u64 name = name_as_pad(square)) return name;
    return picture_names::hash(dots_of(square, picture_names::PAD).data(), wide(square) + 2 * picture_names::PAD, high(square) + 2 * picture_names::PAD);
}

const texpack::Image* instead_of(const PicturePart& square) {
    if (!texpack::active()) return nullptr;
    const u64 hash = name_of(square);
    if (const texpack::Image* found = texpack::find(hash)) return found;
    texpack::dump(hash, dots_of(square, 0).data(), wide(square), high(square));
    return nullptr;
}

// Where a dot of the disc's is not among those, there is none
void leave_only(Dots dots, const PicturePart& which, HdPicture& picture) {
    const int wide = which.right - which.left + 1, high = which.bottom - which.top + 1;
    for (int y = 0; y < picture.h; y++)
        for (int x = 0; x < picture.w; x++)
            if (!is_among(dots, colour_at(which, which.left + x * wide / picture.w, which.top + y * high / picture.h))) picture.rgba[(size_t)y * picture.w + x] = 0;
}

std::shared_ptr<HdPicture> whole_cut_out(const PicturePart& which) {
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

// ---------------------------------------------------------------- what is kept, by the hash of all that decides how a part looks
struct Kept {
    std::optional<bool> has_instead, blends;
    std::array<std::optional<std::shared_ptr<const HdPicture>>, 3> cut_outs;   // by which dots (Dots)
};
Kept& kept(const PicturePart& which) {
    static std::unordered_map<u64, Kept> s_kept;
    static u32 s_battle = 0, s_generation = 0;
    if (s_battle != thing_pictures::battle() || s_generation != texpack::generation()) {
        s_battle = thing_pictures::battle();
        s_generation = texpack::generation();
        s_kept.clear();
    }
    return s_kept[hash_of_picture_part(which)];
}

} // namespace

bool has_picture_instead(const PicturePart& which) {
    if (!texpack::active()) return false;
    std::optional<bool>& answer = kept(which).has_instead;
    if (!answer) answer = instead_of(square_of(which)) != nullptr;
    return *answer;
}

bool blends_with_ground(const PicturePart& which) {
    if (!has_picture_instead(which)) return false;
    std::optional<bool>& answer = kept(which).blends;
    if (!answer) answer = texpack::is_blended(name_of(square_of(which)));
    return *answer;
}

std::shared_ptr<HdPicture> cut_out(const PicturePart& which, Dots dots) {
    const std::shared_ptr<HdPicture> picture = whole_cut_out(which);
    if (dots == Dots::ALL) return picture;
    leave_only(dots, which, *picture);
    const bool is_empty = std::all_of(picture->rgba.begin(), picture->rgba.end(), [](u32 rgba) { return !rgba; });
    return is_empty ? nullptr : picture;
}

std::shared_ptr<const HdPicture> kept_cut_out(const PicturePart& which, Dots dots) {
    std::optional<std::shared_ptr<const HdPicture>>& cut = kept(which).cut_outs[(size_t)dots];
    if (!cut) cut = cut_out(which, dots);
    return *cut;
}

u64 hash_of_picture_part(const PicturePart& which) {
    u64 hash = 1469598103934665603ull;
    const auto add = [&](u64 word) { hash = (hash ^ word) * 1099511628211ull; };
    for (const u32 number : {texpack::generation(), thing_pictures::battle(), which.picture}) add(number);
    for (const int edge : {which.left, which.top, which.right, which.bottom}) add((u32)edge);
    for (const u16 colour : thing_pictures::row(which.colours)) add(colour);
    return hash;
}
