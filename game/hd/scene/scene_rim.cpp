// scene_rim.cpp - the earth under the rim of a virtual map (scene_rim.h): along each of the map's four sides an upright strip, from
// the ground's rim down to one depth. It is seen only from outside, as the game draws it only to a camera there.
#include "scene_rim.h"
#include "game/battle/map/ground.h"
#include "game/hd/ground/hd_world.h"
#include "game/hd/models/level_picture.h"
#include "game/renderer/texpack.h"
#include "shared/tbmap.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>

namespace scene {
namespace {

using maths::Vector, terrain::Cell, terrain::SQUARE;

const u32 WEST = ra(0x800C04FCu), NORTH = ra(0x800C0504u), EAST = ra(0x800C0510u), SOUTH = ra(0x800C0518u);   // s16: the edges of the map
constexpr s32 BOTTOM = SQUARE;                 // how deep the strip goes; down is more
constexpr s32 SQUARES_ACROSS = 4;              // so many squares of the rim show the whole width of the picture, which then begins again

// ---------------------------------------------------------------- where the rim is
// One of the map's sides: from its corner with the least x and z along x or z
struct Side {
    Cell first;
    bool goes_along_x;
    s32 squares;
    Vector outwards;                           // 4096 long
    bool is_seen_backwards;                    // to who stands outside it goes from right to left
    Cell corner(s32 number) const { return goes_along_x ? Cell{first.column + number, first.row} : Cell{first.column, first.row + number}; }
};

std::array<Side, 4> sides_of_map() {
    constexpr s32 OUT = 4096;
    const auto edge = [](u32 at) { return (s32)(s16)mem_read16(at); };
    const Cell first = terrain::square_with(edge(WEST), edge(NORTH)), last = terrain::square_with(edge(EAST), edge(SOUTH));
    const s32 across = last.column - first.column, along = last.row - first.row;
    return {{{first, true, across, {0, 0, -OUT}, false},
             {{first.column, last.row}, true, across, {0, 0, OUT}, true},
             {first, false, along, {-OUT, 0, 0}, true},
             {{last.column, first.row}, false, along, {OUT, 0, 0}, false}}};
}

s32 height_at(Cell corner) { return ground_corner_point::height(terrain::corner(corner)); }

// How bright a side is in the level's light, of 255. The lamps are white on all maps, so one of the three colours tells it
u8 brightness_of(const Side& side) {
    constexpr u32 AS_IT_IS = 128;              // of a colour of the game's that leaves a picture as it is
    const u32 green = maths::lit(AS_IT_IS << 8, side.outwards, terrain::lights_of_level()) >> 8 & 255;
    return (u8)std::min(green * 255 / AS_IT_IS, 255u);
}

// ---------------------------------------------------------------- its picture
// A level's picture for it is a square whose last rows lie below the strip
constexpr LevelPictureName NAME = 0x1a02d7ff151e615b;
constexpr int ROWS = 64, ROWS_SHOWN = 60;

std::shared_ptr<const HdPicture> picture_of_level() {
    const std::shared_ptr<HdPicture> picture = level_picture(NAME);
    if (!picture) return nullptr;
    picture->h = std::max(1, picture->h * ROWS_SHOWN / ROWS);
    picture->rgba.resize((size_t)picture->w * picture->h);
    picture->repeats = true;
    return picture;
}

// The port's drawing of it; plain earth where the file is missing
std::shared_ptr<const HdPicture> read_drawing() {
    constexpr u32 LARGEST_SIDE = 4096, PLAIN_EARTH = 0xFF38587E;   // red lowest
    std::ifstream file(hd_file("fascia-vr.png"), std::ios::binary);
    const std::vector<u8> png((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    tbmap::Image image;
    if (!png.empty() && tbmap::png_read(png.data(), png.size(), image, LARGEST_SIDE))
        return std::make_shared<HdPicture>(HdPicture{(int)image.w, (int)image.h, std::move(image.rgba), true});
    plog("hd rim: no fascia-vr.png, one colour instead\n");
    return std::make_shared<HdPicture>(HdPicture{1, 1, {PLAIN_EARTH}, true});
}

std::shared_ptr<const HdPicture> picture_to_show() {
    static const std::shared_ptr<const HdPicture> drawing = read_drawing();
    const std::shared_ptr<const HdPicture> of_level = picture_of_level();
    return of_level ? of_level : drawing;
}

// ---------------------------------------------------------------- the strip
// How far down the picture a height of the rim is, 0 to 1. The picture keeps its place in the world: it ends at the strip's bottom,
// and above its top it does not go on
float down_picture(s32 height) {
    constexpr float FROM_TOP = 51, PICTURE_HIGH = 60, HEIGHT_OF_DOT = 64;   // in rows of the picture, which are so high
    return std::clamp((FROM_TOP + (float)height / HEIGHT_OF_DOT) / PICTURE_HIGH, 0.f, 1.f);
}

HdBodyPoint point_of(Cell corner, s32 height, float across, float down, u8 brightness) {
    constexpr float WHOLE = 32767;             // of the picture's width or height
    constexpr u8 ONCE = 1;
    const float at[3] = {(float)(corner.column * SQUARE - (s32)MAP_HX), (float)height, (float)(corner.row * SQUARE - (s32)MAP_HZ)};
    const float no_direction[3] = {};
    const s16 on_picture[2] = {(s16)std::lround(across * WHOLE), (s16)std::lround(down * WHOLE)};
    HdBodyPoint point = solid_textured_point(at, no_direction, on_picture, brightness, ONCE);
    point.slot |= SOLID_DARK;                  // no light of the camera's: the side is as bright as that all over
    return point;
}

void add_square(HdSolid& strip, const Side& side, s32 number, u8 brightness) {
    const u32 first = (u32)strip.points.size();
    for (const s32 end : {0, 1}) {
        const Cell corner = side.corner(number + end);
        const float across = (float)(number % SQUARES_ACROSS + end) / SQUARES_ACROSS;
        const s32 height = height_at(corner);
        strip.points.push_back(point_of(corner, height, across, down_picture(height), brightness));
        strip.points.push_back(point_of(corner, BOTTOM, across, 1, brightness));
    }
    enum { RIM, BELOW, NEXT_RIM, NEXT_BELOW };
    if (side.is_seen_backwards) for (const u32 corner : {RIM, NEXT_RIM, BELOW, BELOW, NEXT_RIM, NEXT_BELOW}) strip.order.push_back(first + corner);
    else for (const u32 corner : {RIM, BELOW, NEXT_RIM, NEXT_RIM, BELOW, NEXT_BELOW}) strip.order.push_back(first + corner);
}

void make_strip(HdSolid& strip, const std::array<Side, 4>& sides) {
    strip.points.clear();
    strip.order.clear();
    strip.picture = picture_to_show();
    strip.one_sided = true;
    for (const Side& side : sides)
        for (s32 number = 0; number < side.squares; number++) add_square(strip, side, number, brightness_of(side));
    strip.versions = {{0, 0, 0, (u32)strip.order.size(), 0}};
    strip.done();
}

// All that the strip is made of: another map, another picture, or a rim that an explosion has lowered, and it is made anew
std::vector<u64> all_it_is_made_of(const std::array<Side, 4>& sides) {
    std::vector<u64> all = {texpack::generation()};
    for (const Side& side : sides) {
        for (const s32 number : {side.first.column, side.first.row, side.squares, (s32)brightness_of(side)}) all.push_back((u64)number);
        for (s32 number = 0; number <= side.squares; number++) all.push_back((u64)height_at(side.corner(number)));
    }
    return all;
}

} // namespace

void add_earth_under_rim(Drawing& drawing) {
    static HdSolid strip;
    static std::vector<u64> made_of;
    if (!hd_back_own()) return;
    const std::array<Side, 4> sides = sides_of_map();
    std::vector<u64> now = all_it_is_made_of(sides);
    if (now != made_of) {
        make_strip(strip, sides);
        made_of = std::move(now);
    }
    drawing.solid({}, place_at({0, 0, 0}), strip);
}

}
