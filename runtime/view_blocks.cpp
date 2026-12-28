// view_blocks.cpp - which blocks of the map a view sees, found without drawing them. The rules ask for it (ENG 8008E7E8:
// is this place in view): an effect nobody could see is not made, and one that is made takes random numbers. A picture
// that is not the game's own still owes the battle this answer, the same on every machine.
#include "psx.h"
#include "region.h"
#include "teams.h"
#include "units.h"

namespace {

// (0: each block is as high as its ground, else as high as what may stand or fly over it): the bits of the blocks inside
// the view. It takes the camera and the sides of the picture from the scratchpad, where ENG 800A5898 puts them for each
// view just before its scene.
const u32 ROUTINE_FIND_BLOCKS = ra(0x800A75ECu);
constexpr u32 GROUND = 0;

const u32 VIEW_BEING_BUILT = ra(0x800C04B4u);   // the rules read it too: a unit near a vehicle asks whose view it is (ENG 80057690)
const u32 SEEN_BY_ANY_VIEW = ra(0x800C0444u);   // ENG 800A2EF0 empties it before the first view, and gives it to the rules after the last
constexpr u32 SEEN_BY_THIS_VIEW = 0x1F8003F8u;
constexpr u32 WORDS_OF_BLOCKS = 2;              // 64 blocks, a bit each; a map of another size has its own places (map_size.cpp)
constexpr u32 WORD_BYTES = 4;

constexpr u32 SKY_PARTS = 0x1F800380u;          // u16, a bit for each part of the sky that shows
constexpr u16 NO_PART = 0;
constexpr u16 EVERY_PART = 0xFFFF;

u32 word_of(u32 blocks, u32 number) { return blocks + number * WORD_BYTES; }

bool sees_any_block() {
    if (MAP_BIG) return map_vis_any() != 0;
    for (u32 i = 0; i < WORDS_OF_BLOCKS; i++)
        if (mem_read32(word_of(SEEN_BY_THIS_VIEW, i))) return true;
    return false;
}

void add_to_every_view() {
    // The game's own two words are kept up on a map of another size too: its routine does the same
    for (u32 i = 0; i < WORDS_OF_BLOCKS; i++) {
        const u32 all = word_of(SEEN_BY_ANY_VIEW, i);
        mem_write32(all, mem_read32(all) | mem_read32(word_of(SEEN_BY_THIS_VIEW, i)));
    }
    if (MAP_BIG) map_vis_union();
}

void forget_seen_blocks() {
    for (u32 i = 0; i < WORDS_OF_BLOCKS; i++) mem_write32(word_of(SEEN_BY_ANY_VIEW, i), 0);
    if (MAP_BIG) map_vis_clear();
}

// The rules ask for what any view sees where the last view left what it alone saw
void give_seen_blocks_to_rules() {
    for (u32 i = 0; i < WORDS_OF_BLOCKS; i++) mem_write32(word_of(SEEN_BY_THIS_VIEW, i), mem_read32(word_of(SEEN_BY_ANY_VIEW, i)));
    if (MAP_BIG) map_vis_restore();
}

}  // namespace

// In place of ENG 800A59B8 (where the view lies on the screen, its camera, the view), which draws a view's scene: only
// what it finds out before the first thing it draws
void view_blocks_only(CPU* c) {
    mem_write32(VIEW_BEING_BUILT, c->r[6]);
    mem_write16(SKY_PARTS, NO_PART);
    call_game(c, ROUTINE_FIND_BLOCKS, GROUND);
    // a camera that looks past the whole map sees nothing but sky
    if (!sees_any_block()) mem_write16(SKY_PARTS, EVERY_PART);
    add_to_every_view();
}

// In place of ENG 800A2EF0, which draws a step of the battle and waits for the screen: every view's camera moves as it does
// there, for the player's stick means what the camera makes of it, and it is found out which blocks are seen
void picture_for_rules(CPU* c) {
    const u32 ROUTINE_MOVE_CAMERA = ra(0x800A3360u); // (the part of the screen, its camera, the view)
    forget_seen_blocks();
    for (u32 i = 0; i < setup::views(MATCH_SETUP); i++) {
        const u32 link = view_link_at(i);
        c->r[6] = view_link::view(link);
        call_game(c, ROUTINE_MOVE_CAMERA, view_link::picture(link), view_link::camera(link));
        c->r[6] = view_link::view(link);
        view_blocks_only(c);
    }
    give_seen_blocks_to_rules();
}
