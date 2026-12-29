// pictures.cpp - the rewrite's turn family: the rhythm of a battle. A picture is finished, waits until the one before it was
// on the screen for its two vblanks, and changes places with it.
// The console's clock still runs below: a vblank is one of its events (sched.cpp), and at each the game's own code counts
// one more in VBLANKS_OF_PICTURE (SYS 8003CA8C).
#include "battle_routines.h"
#include "pictures.h"
#include "game/battle/buddies/units.h"
#include "game/battle/memory/game_records.h"
#include "game/console/psx.h"
#include "game/recompiled/region.h"

extern u64 g_dbg_frames;                             // sched.cpp: vblanks

namespace {

// ---------------------------------------------------------------- the two pictures (game_records.h, namespace picture)
const u32 PICTURES = ra(0x80049088u);
const u32 PICTURE_MADE = ra(0x80043CFCu);            // -> the one whose commands are being put together
const u32 NUMBER_MADE = ra(0x80049070u);             // u8: and which it is, 0 or 1
const u32 COMMANDS = ra(0x80043D00u);                // -> the room for the commands of both, one after the other,
const u32 COMMAND_BYTES = ra(0x80049084u);           // and how much of it is for one
const u32 LISTS = ra(0x80049180u);                   // where the list of each begins
constexpr u32 LIST_ENTRIES = 2, LIST_BYTES = LIST_ENTRIES * 4;
const u32 SCREEN = ra(0x8004905Cu);                  // namespace screen_box: where the picture is on the television
const u32 IS_BEING_DRAWN = ra(0x80049068u);          // u8: until the console says that it has finished (SYS 8003CB00)

const u32 VBLANKS_OF_PICTURE = ra(0x8004906Cu);      // u8: how many there have been since the last picture,
const u32 VBLANKS_WANTED = ra(0x80049074u);          // u8: how many there are to be, at least,
const u32 VBLANKS_BEFORE = ra(0x80049190u);          // u8: and how many had been when the last one was ready

// ---------------------------------------------------------------- the console's library that draws
const u32 ROUTINE_SHOW = ra(0x8001C438u);            // (-> which part of the picture memory is on the screen, and where)
const u32 ROUTINE_SCREEN_ON = ra(0x8001BB70u);       // (whether)
const u32 ROUTINE_CLEAR_LIST = ra(0x8001C0F4u);      // (-> a list, its entries)
const u32 ROUTINE_DRAW_LIST = ra(0x8001C1FCu);       // (-> its first entry): the console draws it, and this goes on
const u32 ROUTINE_NEXT_WAITING = ra(0x8001DC34u);    // (): begins what waits its turn, if the last is drawn
const u32 NEXT_IN = ra(0x80032128u), NEXT_OUT = ra(0x8003212Cu);   // the row of what waits: its two ends

bool all_is_drawn() { return mem_read32(NEXT_IN) == mem_read32(NEXT_OUT) && !dma_draws(); }

// ---------------------------------------------------------------- lists of commands
// An entry says where the next one is, and how many words of commands come with it
constexpr u32 NEXT = 0x00FFFFFF, WORDS_AT = 24;

// The picture's own command, which says where in the picture memory it is drawn, comes before all others
void begin_list_with(u32 a_command, u32 words, u32 a_first) {
    const u32 first = mem_read32(a_first);
    mem_write32(a_command, (first & NEXT) | words << WORDS_AT);
    mem_write32(a_first, (first & ~NEXT) | (a_command & NEXT));
}

void begin_commands() {
    const u32 made = mem_read32(PICTURE_MADE);
    picture::next_command.set(made, mem_read32(COMMANDS) + mem_read8(NUMBER_MADE) * mem_read32(COMMAND_BYTES));
    picture::commands_used.set(made, 0);
}

void begin_list(CPU* c) {
    const u32 list = LISTS + mem_read8(NUMBER_MADE) * LIST_BYTES;
    picture::list.set(mem_read32(PICTURE_MADE), list & NEXT);
    call_game(c, ROUTINE_CLEAR_LIST, list & NEXT, LIST_ENTRIES);
}

void take_the_other() {
    const u32 other = mem_read32(PICTURE_MADE) == PICTURES ? PICTURES + picture::SIZE : PICTURES;
    mem_write8(NUMBER_MADE, mem_read8(NUMBER_MADE) ^ 1);
    mem_write32(PICTURE_MADE, other);
    picture::screen_x.set(other, mem_read16(SCREEN));
    picture::screen_y.set(other, mem_read16(SCREEN + 2));
}

// ---------------------------------------------------------------- a picture is finished
enum : u32 { SCREEN_ON = 1, DRAW = 2, WIPE = 4 };    // what is done with it

// The part of the picture memory that this picture's record names comes on the screen: what was drawn there, a turn ago.
// Then its own commands are drawn, in the other part, which its first command wipes if asked to
void show_and_draw(CPU* c, u32 what) {
    constexpr u32 WORDS = 6, WORDS_THAT_WIPE = 9;
    const u32 made = mem_read32(PICTURE_MADE);
    call_game(c, ROUTINE_SHOW, picture::shown.at(made));
    call_game(c, ROUTINE_SCREEN_ON, what & SCREEN_ON);
    if (!(what & DRAW)) return;
    mem_write8(IS_BEING_DRAWN, 1);
    const u32 first = picture::list(made) + (LIST_ENTRIES - 1) * 4;     // the last entry is the first to be drawn
    begin_list_with(picture::own_command.at(made), what & WIPE ? WORDS_THAT_WIPE : WORDS, first);
    call_game(c, ROUTINE_DRAW_LIST, picture::own_command.at(made));
}

void wait_for_vblanks(CPU* c) {
    const u8 wanted = mem_read8(VBLANKS_WANTED);
    mem_write8(VBLANKS_BEFORE, mem_read8(VBLANKS_OF_PICTURE));
    while (mem_read8(VBLANKS_OF_PICTURE) < wanted) wait_for_event(c);
    pictures::count_from_here();
}

}  // namespace

// ---------------------------------------------------------------- waiting

void pictures::wait_for_vblank(CPU* c) {
    const u64 now = g_dbg_frames;
    while (g_dbg_frames == now) wait_for_event(c);
}

void pictures::wait_until_drawn(CPU* c) {
    while (!all_is_drawn()) {
        call_game(c, ROUTINE_NEXT_WAITING);
        if (!all_is_drawn()) wait_for_event(c);
    }
}

void pictures::count_from_here() { mem_write8(VBLANKS_OF_PICTURE, 0); }

void pictures::begin_rhythm() {
    mem_write8(VBLANKS_WANTED, VBLANKS_OF_ONE);
    count_from_here();
    mem_write8(VBLANKS_BEFORE, 0);
}

// ---------------------------------------------------------------- the game's routines (rec.h)

// SYS 8003CC50 (what is done with the picture made): it is finished and shown when its time has come, and the next begins
void picture_next(CPU* c) {
    const u32 what = c->r[4];
    pictures::wait_until_drawn(c);
    wait_for_vblanks(c);
    show_and_draw(c, what);
    take_the_other();
    begin_list(c);
    begin_commands();
}

// SYS 8003CB10 (what is done with it)
void picture_show(CPU* c) { show_and_draw(c, c->r[4]); }

// SYS 8003CC00 (): the list of the picture being made is empty
void picture_begin_list(CPU* c) { begin_list(c); }

// SYS 8003CBC8 (): and so is the room for its commands
void picture_begin_commands(CPU*) { begin_commands(); }
