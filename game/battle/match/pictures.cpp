// pictures.cpp - the rhythm of a battle. A picture is finished, waits until the one before it was on the screen for its two
// frames, and changes places with it.
#include "battle_routines.h"
#include "pictures.h"
#include "next_frame.h"
#include "game/battle/buddies/units.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include <iterator>

namespace {

// ---------------------------------------------------------------- the two pictures (game_records.h, namespace picture)
const u32 PICTURES = ra(0x80049088u);
const u32 PICTURE_MADE = ra(0x80043CFCu);            // -> the one whose commands are being put together
const u32 NUMBER_MADE = ra(0x80049070u);             // u8: and which it is, 0 or 1
const u32 COMMANDS = ra(0x80043D00u);                // -> the room for the commands of both, one after the other,
const u32 COMMAND_BYTES = ra(0x80049084u);           // and how much of it is for one
const u32 LISTS = ra(0x80049180u);                   // where the list of each begins
constexpr u32 LIST_ENTRIES = 2, LIST_BYTES = LIST_ENTRIES * 4;
const u32 SCREEN = ra(0x8004905Cu);                  // namespace screen_box
constexpr u32 PICTURE_COUNT = 2;
constexpr s32 WIDE = 640, HIGH = 256;                // of a picture in the picture memory, where one lies below the other

// ---------------------------------------------------------------- lists of commands
// An entry says where the next one is, and how many words of commands come with it
constexpr u32 NEXT = 0x00FFFFFF, WORDS_AT = 24, NO_NEXT = NEXT;

// The picture's own command, which says where in the picture memory it is drawn, comes before all others
void begin_list_with(u32 a_command, u32 words, u32 a_first) {
    const u32 first = mem_read32(a_first);
    mem_write32(a_command, (first & NEXT) | words << WORDS_AT);
    mem_write32(a_first, (first & ~NEXT) | (a_command & NEXT));
}

void take_the_other() {
    const u32 other = mem_read32(PICTURE_MADE) == PICTURES ? PICTURES + picture::SIZE : PICTURES;
    mem_write8(NUMBER_MADE, mem_read8(NUMBER_MADE) ^ 1);
    mem_write32(PICTURE_MADE, other);
}

}  // namespace

// ---------------------------------------------------------------- the screen of a battle

void pictures::make_room_for_commands(u32 bytes_of_one) {
    const u32 room = battle_storage::take(bytes_of_one * PICTURE_COUNT);
    mem_write32(COMMAND_BYTES, bytes_of_one);
    mem_write32(COMMANDS, room);
    for (u32 i = 0; i < PICTURE_COUNT; i++) picture::next_command.set(PICTURES + i * picture::SIZE, room + i * bytes_of_one);
}

namespace {

// One of the chip's commands that name a place of the picture memory
u32 place_word(u32 command, s32 x, s32 y) {
    constexpr u32 COMMAND_AT = 24, Y_AT = 10;
    return command << COMMAND_AT | (u32)y << Y_AT | (u32)x;
}

// What a picture's own command tells the chip: to draw in this part of the picture memory only, from its corner on, and,
// where all of its words are sent, to wipe it
void write_own_words(u32 a_picture, s32 x, s32 y) {
    enum Command : u32 { DRAW_FROM = 0xE3, DRAW_UP_TO = 0xE4, CORNER = 0xE5 };
    constexpr u32 PAGE_WITH_DITHER = 0xE100020A, WHOLE_PAGE = 0xE2000000, MIND_NO_MASK = 0xE6000000, BLACK_BOX = 0x60000000;
    constexpr u32 CORNER_Y_AT = 11, HIGH_AT = 16;
    const u32 words[] = {place_word(DRAW_FROM, x, y), place_word(DRAW_UP_TO, x + WIDE - 1, y + HIGH - 1),
                         (u32)CORNER << 24 | (u32)y << CORNER_Y_AT | (u32)x, PAGE_WITH_DITHER, WHOLE_PAGE, MIND_NO_MASK,
                         BLACK_BOX, 0, (u32)HIGH << HIGH_AT | (u32)WIDE};
    static_assert(std::size(words) == picture::own_words.count);
    for (u32 i = 0; i < std::size(words); i++) picture::own_words.set(a_picture, i, words[i]);
}

void lay_picture_out(u32 a_picture, s32 drawn_y, s32 shown_y) {
    picture::shown_x.set(a_picture, 0);
    picture::shown_y.set(a_picture, (s16)shown_y);
    picture::shown_wide.set(a_picture, WIDE);
    picture::shown_high.set(a_picture, HIGH);
    picture::drawn_x.set(a_picture, 0);
    picture::drawn_y.set(a_picture, (s16)drawn_y);
    picture::drawn_wide.set(a_picture, WIDE);
    picture::drawn_high.set(a_picture, HIGH);
    write_own_words(a_picture, 0, drawn_y);
}

}  // namespace

// While one picture is drawn the other is shown. The screen is dark until the first of them is ready
void pictures::set_screen() {
    screen_box::wide.set(SCREEN, WIDE);
    screen_box::high.set(SCREEN, HIGH);
    lay_picture_out(PICTURES, HIGH, 0);
    lay_picture_out(PICTURES + picture::SIZE, 0, HIGH);
    mem_write8(NUMBER_MADE, 0);
    mem_write32(PICTURE_MADE, PICTURES);
    gpu_screen_on(false);
    gpu_set_screen(SCREEN_640, HIGH);
    gpu_show(picture::shown_x(PICTURES), picture::shown_y(PICTURES));
    for (u32 i = 0; i < PICTURE_COUNT; i++) gpu_wipe(0, (s32)i * HIGH, WIDE, HIGH);
    begin_commands();
    begin_list();
}

// ---------------------------------------------------------------- a picture is finished

// The part of the picture memory that this picture's record names comes on the screen: what was drawn there, a turn ago.
// Then its own commands are drawn, in the other part, which its first command wipes if asked to
void pictures::show_and_draw(u32 what) {
    constexpr u32 WORDS = 6, WORDS_THAT_WIPE = 9;
    const u32 made = mem_read32(PICTURE_MADE);
    gpu_show(picture::shown_x(made), picture::shown_y(made));
    gpu_screen_on(what & SCREEN_ON);
    if (!(what & DRAW)) return;
    const u32 first = picture::list(made) + (LIST_ENTRIES - 1) * 4;     // the last entry is the first to be drawn
    begin_list_with(picture::own_command.at(made), what & WIPE ? WORDS_THAT_WIPE : WORDS, first);
    gpu_draw_list(picture::own_command.at(made));
}

void pictures::begin_commands() {
    const u32 made = mem_read32(PICTURE_MADE);
    picture::next_command.set(made, mem_read32(COMMANDS) + mem_read8(NUMBER_MADE) * mem_read32(COMMAND_BYTES));
    picture::commands_used.set(made, 0);
}

void pictures::begin_list() {
    const u32 list = LISTS + mem_read8(NUMBER_MADE) * LIST_BYTES;
    picture::list.set(mem_read32(PICTURE_MADE), list & NEXT);
    mem_write32(list, NO_NEXT);
    for (u32 entry = 1; entry < LIST_ENTRIES; entry++) mem_write32(list + entry * 4, (list + (entry - 1) * 4) & NEXT);
}

// Each view has the commands and the list of its own, by turns the one and the other
void pictures::go_to_next_view(u32 what) {
    show_and_draw(what);
    mem_write8(NUMBER_MADE, mem_read8(NUMBER_MADE) ^ 1);
    begin_list();
    begin_commands();
}

void pictures::go_to_next(u32 what) {
    constexpr u32 FRAMES_OF_ONE = 2;                 // how long each picture is on the screen
    for (u32 frame = 0; frame < FRAMES_OF_ONE; frame++) next_frame();
    show_and_draw(what);
    take_the_other();
    begin_list();
    begin_commands();
}
