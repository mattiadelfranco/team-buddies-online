// picture_places.cpp - see picture_places.h
#include "picture_places.h"

using disc_pictures::Picture, disc_pictures::Place;

namespace {

constexpr u32 FOUR = 4;                              // rooms of a size in one of the next larger

// A large room's first dot
Place place_of_large(u32 number) {
    constexpr Place FIRST = {2560, 0};
    constexpr u32 SIDE = 128, IN_ROW = 12, BESIDE_THE_OTHERS = 20;
    // The files' own places begin where the 21st would: from there on they are below all the sheets of the console
    constexpr u32 BELOW_ALL = 512;
    const bool is_beside = number < BESIDE_THE_OTHERS;
    const u32 place = is_beside ? number : number - BESIDE_THE_OTHERS;
    return {FIRST.left + place % IN_ROW * SIDE, (is_beside ? FIRST.top : BELOW_ALL) + place / IN_ROW * SIDE};
}

// The first, the one to its right, the one below it, the last
Place quarter(u32 number, u32 side) { return {(number & 1) * side, (number >> 1 & 1) * side}; }

} // namespace

u32 PicturePlaces::take(Room room) {
    const bool none_begun = next_[room] % FOUR == 0;
    if (room != LARGE && none_begun) next_[room] = take((Room)(room - 1)) * FOUR;
    return next_[room]++;
}

Place PicturePlaces::place_of(const Picture& its) {
    const auto is = [&](u32 width, u32 height) { return its.width == width && its.height == height; };
    if (is(32, 32) || is(32, 16)) {
        const u32 number = take(SMALL);
        const Place large = place_of_large(number / FOUR / FOUR), middle = quarter(number / FOUR % FOUR, 64), small = quarter(number % FOUR, 32);
        return {large.left + middle.left + small.left, large.top + middle.top + small.top};
    }
    if (is(64, 64)) {
        const u32 number = take(MIDDLE);
        const Place large = place_of_large(number / FOUR), middle = quarter(number % FOUR, 64);
        return {large.left + middle.left, large.top + middle.top};
    }
    return is(128, 128) ? place_of_large(take(LARGE)) : its.place;
}
