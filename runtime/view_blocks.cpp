// view_blocks.cpp - the rewrite, family OURS_VIEW: which blocks of the map a view sees. A block is 8 x 8 squares of
// ground. What is drawn goes by it, and so do the rules (ENG 8008E7E8: is this place in view): an effect nobody could
// see is not made, and one that is made takes random numbers. So every machine must find the same blocks.
//
// They are kept in one way for every size of map: a bit for each block, as many whole rows of blocks as fit in a word.
// The game had two words for the 64 blocks of its maps, in the scratchpad (1F8003F8) and at 800C0444; nothing looks at
// those any more, its routines that did come here (recomp/map_size.inc).
#include "big_word.h"
#include "view_camera.h"
#include "view_frame.h"
#include "psx.h"
#include "teams.h"
#include "units.h"
#include <cstdlib>

namespace {

using shots::Vector;
using view_ours::LEAST_X, view_ours::LEAST_Z, view_ours::END_X, view_ours::END_Z;

constexpr u32 WORD_BYTES = 4, BITS_OF_WORD = 32;
constexpr s32 BLOCK_WIDE = 4096;                 // along x and along z

u32 word_in(u32 blocks, u32 number) { return blocks + number * WORD_BYTES; }
u32 rows_in_word() { return BITS_OF_WORD / MAP_BW; }

// ---------------------------------------------------------------- one block
const u32 LOWEST_GROUND = ra(0x800BB3E8u), HIGHEST_GROUND = ra(0x800BB3ECu);   // -> s16 for each block, row by row; up is negative
constexpr s32 HIGHEST_THING = -4480;             // nothing stands or flies above this
constexpr s32 HALF_DIAGONAL = 2897;              // of a block, seen from above

constexpr s32 NEAREST = 16, FARTHEST = 2 * 15872;   // what is drawn is so far ahead of the camera
constexpr u32 TOO_NEAR = 16, TOO_FAR = 32;       // two more bits after those of the sides of the view
constexpr u32 EVERY_SIDE = 63;

struct Block { s32 x, z, bottom, top; };         // its corner with the least x and z, and the heights it reaches

// The camera of the view, read once for all the blocks
struct Camera {
    s32 turn[9], move[3];
    Camera() {
        for (u32 i = 0; i < matrix::turn.count; i++) turn[i] = matrix::turn(view_ours::WORLD_TO_CAMERA, i);
        for (u32 i = 0; i < matrix::move.count; i++) move[i] = matrix::move(view_ours::WORLD_TO_CAMERA, i);
    }
    Vector sees(const Vector& place) const {
        const auto along = [&](u32 axis) {
            const s32* const row = turn + axis * 3;
            const s64 turned = (s64)row[0] * place.x + (s64)row[1] * place.y + (s64)row[2] * place.z;
            return (s32)(((s64)move[axis] * view_ours::ONE + turned) >> 12);
        };
        return {along(0), along(1), along(2)};
    }
};

// The console's geometry unit keeps what it hands on within 16 bits
Vector within_16_bits(const Vector& v) {
    const auto within = [](s32 number) { return number < -32768 ? -32768 : number > 32767 ? 32767 : number; };
    return {within(v.x), within(v.y), within(v.z)};
}

bool is_too_far(s32 ahead) { return ahead >= FARTHEST; }

bool is_played_on(const Block& block) {
    const auto bound = [](u32 at) { return (s32)(s16)mem_read16(at); };
    return block.x >= bound(LEAST_X) && block.x < bound(END_X) && block.z >= bound(LEAST_Z) && block.z < bound(END_Z);
}

// Whether the ball round a block touches the view. The game's mistake, which costs only time: of the blocks behind the
// camera it leaves out here those that end just at the camera, not those farther back.
bool may_be_seen(const Camera& camera, const Block& block) {
    const Vector middle = {block.x + BLOCK_WIDE / 2, (block.bottom + block.top) / 2, block.z + BLOCK_WIDE / 2};
    const s32 radius = abs(block.bottom - block.top) / 2 + HALF_DIAGONAL;
    const Vector seen = camera.sees(middle);
    const s32 nearest_point = seen.z + radius;
    if (nearest_point >= 0 && nearest_point < NEAREST) return false;
    if (is_too_far(seen.z)) return false;
    return view_ours::sides_outside(within_16_bits(seen), radius) == 0;
}

// Whether its eight corners are not all beyond the same side
bool is_seen(const Camera& camera, const Block& block) {
    if (!is_played_on(block) || !may_be_seen(camera, block)) return false;
    const s32 POINT = 0;
    u32 beyond = EVERY_SIDE;
    for (const s32 y : {block.top, block.bottom}) {
        for (const s32 z : {block.z, block.z + BLOCK_WIDE}) {
            for (const s32 x : {block.x, block.x + BLOCK_WIDE}) {
                const Vector corner = camera.sees({x, y, z});
                const u32 depth = corner.z < NEAREST ? TOO_NEAR : is_too_far(corner.z) ? TOO_FAR : 0;
                beyond &= depth | view_ours::sides_outside(within_16_bits(corner), POINT);
                if (!beyond) return true;
            }
        }
    }
    return false;
}

// How high a block is taken to be
enum Height : u32 { AS_ITS_GROUND = 0, AS_THINGS_OVER_IT = 1 };

void find_blocks(Height height) {
    const Camera camera;
    const u32 lowest = mem_read32(LOWEST_GROUND), highest = mem_read32(HIGHEST_GROUND);
    u32 words[VIEW_BLOCK_WORDS] = {};
    for (u32 row = 0; row < MAP_BH; row++) {
        for (u32 column = 0; column < MAP_BW; column++) {
            const u32 number = row * MAP_BW + column;
            const s32 bottom = (s16)mem_read16(lowest + number * sizeof(s16));
            const s32 top = height == AS_ITS_GROUND ? (s16)mem_read16(highest + number * sizeof(s16)) : HIGHEST_THING;
            const Block block = {(s32)column * BLOCK_WIDE - (s32)MAP_HX, (s32)row * BLOCK_WIDE - (s32)MAP_HZ, bottom, top};
            if (is_seen(camera, block)) words[row / rows_in_word()] |= 1u << (row % rows_in_word() * MAP_BW + column);
        }
    }
    for (u32 i = 0; i < view_blocks::words(); i++) mem_write32(word_in(VIEW_BLOCKS, i), words[i]);
}

} // namespace

// ---------------------------------------------------------------- how they are kept
namespace view_blocks {

u32 words() { return (MAP_BH + rows_in_word() - 1) / rows_in_word(); }

u32 rows_from(u32 z) {
    const u32 before = (z + MAP_HZ) / BLOCK_WIDE;
    const u32 left = before < MAP_BH ? MAP_BH - before : 1;
    return left < rows_in_word() ? left : rows_in_word();
}

bool any() {
    for (u32 i = 0; i < VIEW_BLOCK_WORDS; i++)
        if (mem_read32(word_in(VIEW_BLOCKS, i))) return true;
    return false;
}

void add_to_all_views() {
    for (u32 i = 0; i < VIEW_BLOCK_WORDS; i++) {
        const u32 all = word_in(VIEW_BLOCKS_OF_ALL, i);
        mem_write32(all, mem_read32(all) | mem_read32(word_in(VIEW_BLOCKS, i)));
    }
}

void forget_all_views() {
    for (u32 i = 0; i < VIEW_BLOCK_WORDS; i++) mem_write32(word_in(VIEW_BLOCKS_OF_ALL, i), 0);
}

void give_all_views() {
    for (u32 i = 0; i < VIEW_BLOCK_WORDS; i++) mem_write32(word_in(VIEW_BLOCKS, i), mem_read32(word_in(VIEW_BLOCKS_OF_ALL, i)));
}

void set_each(bool seen) {
    for (u32 i = 0; i < VIEW_BLOCK_WORDS; i++) mem_write32(word_in(VIEW_BLOCKS, i), seen ? ~0u : 0u);
}

u32 count() {
    u32 seen = 0;
    for (u32 i = 0; i < words(); i++)
        for (u32 left = mem_read32(word_in(VIEW_BLOCKS, i)); left; left &= left - 1) seen++;
    return seen;
}

// The first bit of each word, then the second of each: the order in which the game looked through its two
u32 number_of(u32 which) {
    for (u32 bit = 0; bit < BITS_OF_WORD; bit++) {
        for (u32 i = 0; i < words(); i++) {
            const bool seen = mem_read32(word_in(VIEW_BLOCKS, i)) >> bit & 1;
            if (seen && which-- == 0) return i * rows_in_word() * MAP_BW + bit;
        }
    }
    return 0;
}

// For a place off the map the game looks at the bit of some other block, and which one counts in the rules
bool holds(u32 place) {
    const u32 column = (u16)((position::x(place) + (s32)MAP_HX) / BLOCK_WIDE);
    const u32 row = (u16)((position::z(place) + (s32)MAP_HZ) / BLOCK_WIDE);
    const u32 word = mem_read32(word_in(VIEW_BLOCKS, row / rows_in_word() % words()));
    const u32 bit = (row % rows_in_word() * MAP_BW + column) % BITS_OF_WORD;
    return word >> bit & 1;
}

} // namespace view_blocks

// ---------------------------------------------------------------- the game's routines
// ENG 800A75EC (0: each block is as high as its ground, else as high as what may stand or fly over it)
void view_ours::find_blocks_in_view(CPU* c) { find_blocks(c->r[4] ? AS_THINGS_OVER_IT : AS_ITS_GROUND); }

// In place of ENG 800A59B8 (where the view lies on the screen, its camera, the view), which draws a view's scene: only
// what it finds out before the first thing it draws
void view_blocks_only(CPU* c) {
    const u32 VIEW_BEING_BUILT = ra(0x800C04B4u);   // the rules read it too: a unit near a vehicle asks whose view it is (ENG 80057690)
    const u32 SKY_PARTS = 0x1F800380u;              // u16, a bit for each part of the sky that shows
    const u16 NO_PART = 0, EVERY_PART = 0xFFFF;
    mem_write32(VIEW_BEING_BUILT, c->r[6]);
    find_blocks(AS_ITS_GROUND);
    // a camera that looks past the whole map sees nothing but sky
    mem_write16(SKY_PARTS, view_blocks::any() ? NO_PART : EVERY_PART);
    view_blocks::add_to_all_views();
}

// In place of ENG 800A2EF0, which draws a step of the battle and waits for the screen: every view's camera moves as it does
// there, for the player's stick means what the camera makes of it, it is found out which blocks are seen, and a word like
// READY or YOU WIN has been there for a picture more: a turn that goes another way the second time can end with another word
void picture_for_rules(CPU* c) {
    view_blocks::forget_all_views();
    for (u32 i = 0; i < setup::views(MATCH_SETUP); i++) {
        const u32 link = view_link_at(i);
        view_ours::go_on(c, view_link::picture(link), view_link::camera(link), view_link::view(link), view_ours::NOT_DRAWN);
        c->r[6] = view_link::view(link);
        view_blocks_only(c);
        big_word::go_on(view_link::view(link));
    }
    view_blocks::give_all_views();
}
