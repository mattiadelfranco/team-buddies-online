// thing_pictures_test.cpp - test harness: the pictures of a battle's things (game/battle/pictures/thing_pictures.h) beside the
// same ones in the console's video memory, dot by dot and colour by colour. It goes when nothing reads them there any more.
#include "game/battle/map/ground_look.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "game/battle/pictures/thing_pictures.h"
#include "game/console/psx.h"
#include "game/hd/ground/hd_tiles.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <unordered_map>
#include <vector>

namespace {

using thing_pictures::Number, thing_pictures::Picture;

const u32 PICTURES = ra(0x80049964u), PICTURE_COUNT = ra(0x8004CCD8u);   // named_picture; u16
const u32 PALETTES = ra(0x8004815Cu);                                    // palette
constexpr u32 NAME_LETTERS = 8, VIDEO_MEMORY_WIDE = 1024;

std::string name_in_memory(u32 record) {
    std::string name;
    for (u32 i = 0; i < NAME_LETTERS && mem_read8(record + i); i++) name += (char)mem_read8(record + i);
    return name;
}

u16 video_memory(u32 x, u32 y) { return gpu_vram_shared()[y * VIDEO_MEMORY_WIDE + x]; }

// Which picture has each word of the video memory: the last one that was put there. Three of those that every battle reads,
// which nothing draws (DEBUG, GOX, YES), lie partly under others: the disc's files give them the same places
class Owners {
public:
    void take(u32 record, u32 words, u32 rows) {
        for (u32 y = 0; y < rows; y++)
            for (u32 x = 0; x < words; x++) owner_[place(record, x, y)] = record;
    }
    bool has(u32 record, u32 word, u32 row) const {
        const auto its = owner_.find(place(record, word, row));
        return its != owner_.end() && its->second == record;
    }

private:
    static u32 place(u32 record, u32 word, u32 row) {
        return ((u32)named_picture::y(record) + row) * VIDEO_MEMORY_WIDE + (u32)named_picture::x(record) + word;
    }
    std::unordered_map<u32, u32> owner_;
};

u32 dots_in_word(u32 record) { return (named_picture::flags(record) & named_picture::DEPTH) == named_picture::COLOURS_16 ? 4 : 2; }

u32 different_dots(const Picture& ours, u32 record, const Owners& owners) {
    const u32 left = (u32)named_picture::x(record), top = (u32)named_picture::y(record), in_word = dots_in_word(record), bits = 16 / in_word;
    u32 different = 0;
    for (u32 y = 0; y < ours.height; y++)
        for (u32 x = 0; x < ours.width; x++) {
            if (!owners.has(record, x / in_word, y)) continue;
            const u32 word = video_memory(left + x / in_word, top + y);
            different += ours.dots[y * ours.width + x] != (word >> x % in_word * bits & ((1u << bits) - 1));
        }
    return different;
}

u32 different_colours(const Picture& ours, u32 record) {
    const u32 table = PALETTES + (u32)named_picture::palette(record) * palette::SIZE;
    u32 different = 0;
    for (u32 i = 0; i < ours.colours.size(); i++)
        different += ours.colours[i] != video_memory((u32)palette::x(table) + i % ours.colours_in_row, (u32)palette::y(table) + i / ours.colours_in_row);
    return different;
}

// The squares of 64 x 64 dots that a picture lies in have others beside it, or nothing: a picture in textures/ is found by all of it
u32 different_dots_around(Number number, u32 record) {
    constexpr s32 SQUARE = 64;
    const Picture& its = thing_pictures::picture(number);
    const s32 from_left = (s32)its.left % SQUARE, from_top = (s32)its.top % SQUARE;
    u32 different = 0;
    for (s32 y = -from_top; y < SQUARE - from_top; y++)
        for (s32 x = -from_left; x < SQUARE - from_left; x++) {
            const u32 word = video_memory((its.left + (u32)x) / dots_in_word(record), its.top + (u32)y);
            different += thing_pictures::dot(number, x, y) != (word >> (its.left + (u32)x) % 4 * 4 & 15);
        }
    return different;
}

// Every part of every model has the number of the picture that its place in the video memory is of
void compare_parts(u32 step) {
    const u32 MODELS = ra(0x800BE0E4u), MODEL_COUNT = ra(0x800C05D4u);
    for (u32 i = 0; i < mem_read16(MODEL_COUNT); i++) {
        const u32 its_model = mem_read32(MODELS + i * 4);
        for (u32 which = 0; its_model && which < model::mesh_count(its_model); which++) {
            const u32 its_mesh = model::mesh_at(its_model, which);
            for (u32 number = 0; its_mesh && number < (u32)mesh::part_count(its_mesh); number++) {
                const u32 part = mesh::parts(its_mesh) + number * mesh_part::SIZE;
                const Picture& its = thing_pictures::picture(mesh_part::picture(part));
                const u32 begins = (its.left & 0xFF) | (its.top & 0xFF) << 8;
                if (its.page != mesh_part::picture_page(part) || begins != mesh_part::picture_begins(part))
                    fatal("pictures test: part %u of model %u has the number of %s at step %u", number, i, its.name.c_str(), step);
            }
        }
    }
}

// What the HD ground takes each square for (hd_tiles.h) beside the 64 x 64 dots that its record points at
u32 different_dots_of(u32 square, const HdTile& tile) {
    const terrain::SquarePicture place = terrain::picture_in(square);
    const u32 left = *std::min_element(place.across.begin(), place.across.end()) / HD_TILE * HD_TILE;
    const u32 top = *std::min_element(place.down.begin(), place.down.end()) / HD_TILE * HD_TILE;
    u32 different = 0;
    for (u32 y = 0; y < HD_TILE; y++)
        for (u32 x = 0; x < HD_TILE; x++) {
            constexpr u32 IN_WORD = 4;
            different += tile.dots[y][x] != (video_memory(place.page_x + (left + x) / IN_WORD, place.page_y + top + y) >> x % IN_WORD * 4 & 15);
        }
    return different;
}

// And its row of colours, one of those that the port made for its teams' pads too
void compare_ground(u32 step) {
    const u32 squares = mem_read32(terrain::SQUARES);
    for (u32 i = 0; i < MAP_W * MAP_H; i++) {
        const u32 number = ground_square::palette(squares + i * ground_square::SIZE);
        if (!number) continue;                         // a square that shows nothing
        const HdTile tile = hd_tile(hd_tile_shown(squares, i).number);
        if (const u32 dots = different_dots_of(squares + i * ground_square::SIZE, tile)) fatal("pictures test: square %u has %u other dots at step %u", i, dots, step);
        const auto& ours = tile.colours;
        for (u32 colour = 0; colour < thing_pictures::IN_ROW; colour++)
            if (ours[colour] != video_memory(number % thing_pictures::NEXT_ROW * thing_pictures::IN_ROW + colour, number / thing_pictures::NEXT_ROW))
                fatal("pictures test: row %u of square %u has another colour %u at step %u", number, i, colour, step);
    }
}

} // namespace

// bench.cpp, before every step: looked at again now and then, for neither copy is to change once the battle is loaded. The
// battle is loaded in the first of the steps
void thing_pictures_test(u32 step) {
    constexpr u32 STEPS_BETWEEN = 100;
    const u32 count = mem_read16(PICTURE_COUNT);
    if (step % STEPS_BETWEEN != 1) return;
    Owners owners;
    std::vector<const Picture*> ours;
    for (u32 i = 0; i < count; i++) {
        const u32 record = PICTURES + i * named_picture::SIZE;
        const std::string name = name_in_memory(record);
        ours.push_back(&thing_pictures::picture(thing_pictures::find(name)));
        if (ours[i]->name != name) fatal("pictures test: %s is only in the video memory", name.c_str());
        if (thing_pictures::record_of(name) != record) fatal("pictures test: %s is not at its number in the console's list", name.c_str());
        const u32 words = named_picture::wide(record);
        if (ours[i]->width != words * dots_in_word(record) || (u8)ours[i]->height != named_picture::high(record))
            fatal("pictures test: %s has another size, %u x %u", name.c_str(), ours[i]->width, ours[i]->height);
        owners.take(record, words, ours[i]->height);
    }
    for (u32 i = 0; i < count; i++) {
        const u32 record = PICTURES + i * named_picture::SIZE;
        // the colours of one with 256 are never in the video memory
        const u32 dots = different_dots(*ours[i], record, owners), colours = dots_in_word(record) == 4 ? different_colours(*ours[i], record) : 0;
        if (dots || colours) fatal("pictures test: %s has %u other dots and %u other colours at step %u", ours[i]->name.c_str(), dots, colours, step);
    }
    for (u32 i = 0; i < count; i++) {
        const u32 record = PICTURES + i * named_picture::SIZE;
        const bool is_small = ours[i]->width <= HD_TILE && ours[i]->height <= HD_TILE && dots_in_word(record) == 4;
        if (const u32 dots = is_small ? different_dots_around(thing_pictures::number_of(record), record) : 0)
            fatal("pictures test: %s has %u other dots around it at step %u", ours[i]->name.c_str(), dots, step);
    }
    compare_parts(step);
    compare_ground(step);
    plog("pictures test: step %u, all %u of the video memory are as ours, which are %u\n", step, count, thing_pictures::count());
}
