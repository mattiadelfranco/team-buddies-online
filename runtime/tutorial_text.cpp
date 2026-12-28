// tutorial_text.cpp - the rewrite's tutorial family: the text of a lesson, in a dark box with a bright rim. While the battle
// stands still the box is in the middle of the screen, with the button that goes on; otherwise it is at the foot, and the
// panels of the player's Buddy stand above it.
#include "tutorial.h"

namespace tutorial {
namespace {

const u32 FONT = ra(0x800C0450u);                    // -> the letters
const u32 TEXTS = ra(0x800C0488u);                   // -> where each text of the lessons begins
const u32 GAME_TEXTS = ra(0x80046B14u);              // -> the game's own texts; the first says which button goes on
const u32 PICTURE = ra(0x80042F50u);                 // -> the picture that is being put together (picture)
const u32 PAD_1 = ra(0x8004CE38u);                   // its buttons that are down, and in the upper half those just pressed
const u32 SCREEN_HEIGHT = 0x1F8003F6u;
const u32 ROUTINE_COUNT_LINES = ra(0x800423ACu);     // (font, -> a text, how wide) -> how many ends of lines are in it
const u32 ROUTINE_PRINT = ra(0x80042490u);           // (font, x, y, -> a text, seen from which line to which, a shine, colour)
const u32 ROUTINE_MOVE_PANEL = ra(0x80093D14u);      // (a panel, how far along x and y, which of its parts)

constexpr s32 LINE_HEIGHT = 12;
constexpr s32 LEFT = 40, WIDTH = 560, BORDER = 16, BORDER_ABOVE = 8;
constexpr s32 OUTER_LEFT = LEFT - BORDER, OUTER_WIDTH = WIDTH + 2 * BORDER;
constexpr s32 FOOT = 256;
constexpr u32 PLAIN = 0x808080;

struct Box { s32 top, height; };                     // of the text in it

bool is_text_shown() { return lesson::text(LESSON) > 0; }
u32 shown_text() { return mem_read32(mem_read32(TEXTS) + (u32)lesson::text(LESSON) * 4); }

s32 count_lines(CPU* c) {
    return is_text_shown() ? (s32)call_with(c, ROUTINE_COUNT_LINES, {mem_read32(FONT), shown_text(), (u32)WIDTH}) + 1 : 1;
}

void print(CPU* c, s32 x, s32 y, u32 text) {
    constexpr u32 SEEN_FROM = 0, SEEN_TO = 256, WITH_SHINE = 1;
    call_with(c, ROUTINE_PRINT, {mem_read32(FONT), (u32)x, (u32)(s16)y, text, SEEN_FROM, SEEN_TO, WITH_SHINE, PLAIN});
}

// ---------------------------------------------------------------- where it stands

void put_panels_at(CPU* c, s32 foot) {
    constexpr u32 PANELS_OF_BUDDY = 2, FRAME_AND_INSIDE = 3;
    for (u32 i = 0; i < PANELS_OF_BUDDY; i++) {
        const u32 panel = view_at(0) + view::PANELS + i * view::PANEL_BYTES;
        call_with(c, ROUTINE_MOVE_PANEL, {panel, 0, (u32)(s16)(foot - view::panel_y(panel)), FRAME_AND_INSIDE});
    }
}

s32 find_top(CPU* c, s32 lines, bool stands_still) {
    constexpr s32 UNDER_PANELS = 8;
    if (is_text_shown() && !stands_still) {
        const s32 top = FOOT - (lines + 1) * LINE_HEIGHT;
        put_panels_at(c, top - LINE_HEIGHT);
        return top;
    }
    const s32 screen_height = (s16)mem_read16(SCREEN_HEIGHT);
    put_panels_at(c, screen_height - UNDER_PANELS);
    return (screen_height >> 1) - lines * (LINE_HEIGHT / 2);
}

// ---------------------------------------------------------------- the button that goes on

// It is shown and hidden in turns, and does nothing before 1024 steps have gone by or it has been pressed. It counts when
// it is let go. -> it has been
bool wait_for_button(CPU* c, s32 y) {
    constexpr s32 PROMPT_X = 420;
    constexpr u32 SHOWN = 8;                         // a bit of the steps
    constexpr u32 LONG_ENOUGH = 1025, AFTERWARDS = 500;
    constexpr u32 CROSS_DOWN = 0x4000, CROSS_PRESSED = CROSS_DOWN << 16;
    const u32 steps = mem_read32(STEPS_IN_STATE), pad = mem_read32(PAD_1);
    if (steps & SHOWN) print(c, PROMPT_X, y, mem_read32(mem_read32(GAME_TEXTS)));
    if (steps < LONG_ENOUGH) {
        if (pad & CROSS_PRESSED) mem_write32(STEPS_IN_STATE, LONG_ENOUGH);
        return false;
    }
    if (pad & CROSS_DOWN) return false;
    mem_write32(STEPS_IN_STATE, AFTERWARDS);
    return true;
}

// ---------------------------------------------------------------- the box: packets for the console's graphics chip

// A packet of so many words after its first, which links it before the others of the front
u32 begin_packet(u32 words) {
    const u32 the_picture = mem_read32(PICTURE), packet = picture::next_packet(the_picture);
    picture::packets.set(the_picture, picture::packets(the_picture) + 1);
    picture::next_packet.set(the_picture, packet + (words + 1) * 4);
    return packet;
}

void link_packet(u32 packet, u32 words) {
    constexpr u32 ADDRESS = 0xFFFFFF;
    const u32 front = picture::front(mem_read32(PICTURE)), first = mem_read32(front);
    mem_write32(packet, (first & ADDRESS) | words << 24);
    mem_write32(front, (first & ~ADDRESS) | packet);
}

struct Corner { s32 x, y; };
u32 packed(Corner corner) { return (u32)corner.y << 16 | (u32)corner.x; }

// One side of the rim, white outside and fading to black inside
void draw_side(Corner outer_from, Corner outer_to, Corner inner_from, Corner inner_to) {
    constexpr u32 WORDS = 8, SHADED_SEE_THROUGH = 0x3AFFFFFF, WHITE = 0xFFFFFF, BLACK = 0;
    const u32 packet = begin_packet(WORDS);
    const u32 content[WORDS] = {SHADED_SEE_THROUGH, packed(outer_from), WHITE, packed(outer_to), BLACK, packed(inner_from), BLACK, packed(inner_to)};
    for (u32 i = 0; i < WORDS; i++) mem_write32(packet + 4 + i * 4, content[i]);
    link_packet(packet, WORDS);
}

void darken(Corner corner, s32 width, s32 height) {
    constexpr u32 WORDS = 4, HALF_SEEN_THROUGH = 0xE1000200, BLACK_SEE_THROUGH = 0x62000000;
    const u32 packet = begin_packet(WORDS);
    const u32 content[WORDS] = {HALF_SEEN_THROUGH, BLACK_SEE_THROUGH, packed(corner), packed({width, height})};
    for (u32 i = 0; i < WORDS; i++) mem_write32(packet + 4 + i * 4, content[i]);
    link_packet(packet, WORDS);
}

void draw_box(Box box) {
    const s32 outer_top = box.top - BORDER_ABOVE, outer_height = box.height + 2 * BORDER_ABOVE;
    const s32 right = LEFT + WIDTH, outer_right = OUTER_LEFT + OUTER_WIDTH;
    const s32 bottom = box.top + box.height, outer_bottom = outer_top + outer_height;
    const Corner outer_top_left{OUTER_LEFT, outer_top}, outer_top_right{outer_right, outer_top};
    const Corner outer_bottom_left{OUTER_LEFT, outer_bottom}, outer_bottom_right{outer_right, outer_bottom};
    const Corner top_left{LEFT, box.top}, top_right{right, box.top}, bottom_left{LEFT, bottom}, bottom_right{right, bottom};
    draw_side(outer_top_left, outer_bottom_left, top_left, bottom_left);
    draw_side(outer_top_left, outer_top_right, top_left, top_right);
    draw_side(outer_bottom_right, outer_bottom_left, bottom_right, bottom_left);
    draw_side(outer_bottom_right, outer_top_right, bottom_right, top_right);
    darken(top_left, WIDTH, box.height);
    darken(outer_top_left, OUTER_WIDTH, outer_height);
}

// The port draws the box and its words again in high resolution (hd_words.cpp): it is told where they are
void tell_hd_words(Box box, bool stands_still) {
    constexpr int NAMED_WIDTH = 616;                 // by this it knows the tutorial's box
    const s32 room_for_button = stands_still ? 2 * BORDER_ABOVE : 0;
    hd_word_box(OUTER_LEFT, (s16)box.top - BORDER_ABOVE, NAMED_WIDTH, box.height + 2 * BORDER_ABOVE + room_for_button);
}

}  // namespace

bool show_text(CPU* c, bool stands_still) {
    const s32 lines = count_lines(c);
    Box box{find_top(c, lines, stands_still), lines};   // with no text it is as high as the number of lines, 1
    if (is_text_shown()) {
        box.height = lines * LINE_HEIGHT;
        print(c, LEFT, box.top, shown_text());
    }
    const bool goes_on = stands_still && wait_for_button(c, box.top + box.height + LINE_HEIGHT);
    if (is_text_shown()) {
        tell_hd_words(box, stands_still);
        draw_box(box);
        hd_word_box_end(c);
    }
    return goes_on;
}

}  // namespace tutorial
