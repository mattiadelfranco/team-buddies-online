// battle_program.cpp - the program of the battles, from the console switched on: the machine is made ready once, then one
// battle follows the other. The game's own start (EXE 8001AB6C) went through its logos, films, menus and the story's park.
#include "battle_program.h"
#include "battle.h"
#include "game/battle/memory/battle_storage.h"
#include "game/console/psx.h"
#include "game/data/disc_image.h"
#include "game/recompiled/game_call.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- the game's programs
// A battle's routines and tables are in three of them, which the disc has in files of their own; a list on the disc says
// where in the memory each goes. They come with their variables as they are at the start.
struct Program {
    u32 address = 0;
    std::vector<u8> bytes;
    u32 openers = 0, openers_end = 0;                // the routines to call once it is in the memory, by their addresses
};

Program read_program(const std::string& name) {
    constexpr u32 NAME_BYTES = 32, ENTRY_BYTES = 48;  // an entry of the list: the file's name, then five numbers
    struct Numbers { u32 address, bytes, openers, openers_end; } numbers;
    const std::vector<u8> list = disc_image::read_file("OVERLAY.DAT");
    for (size_t at = 0; at + ENTRY_BYTES <= list.size(); at += ENTRY_BYTES) {
        const char* const entry = (const char*)&list[at];
        const std::string file(entry, strnlen(entry, NAME_BYTES));     // "\SYS.BIN;1"
        if (file.find("\\" + name + ".") == std::string::npos) continue;
        memcpy(&numbers, entry + NAME_BYTES, sizeof numbers);
        Program program{numbers.address, disc_image::read_file(name + ".BIN"), numbers.openers, numbers.openers_end};
        if (program.bytes.empty()) break;
        program.bytes.resize(numbers.bytes);
        return program;
    }
    fatal("Cannot read %s.BIN from the disc", name.c_str());
}

u8* place_of(const Program& program) { return g_ram + (program.address & RAM_MASK); }

void open_program(CPU* c, const Program& program) {
    std::copy(program.bytes.begin(), program.bytes.end(), place_of(program));
    for (u32 opener = program.openers; opener < program.openers_end; opener += 4)
        if (const u32 routine = mem_read32(opener)) call_game(c, routine);
}

void close_program(const Program& program) { std::fill_n(place_of(program), program.bytes.size(), (u8)0); }

// ---------------------------------------------------------------- the memory
// From below: the console's own part, the executable, the programs one after the other, the battle's storage, the stack
constexpr u32 MEMORY_ENDS = PORT_RAM & RAM_MASK, STACK_BEGINS = MEMORY_ENDS - 64, STORAGE_ENDS = MEMORY_ENDS - 0x1008;
const u32 BATTLES_PROGRAM = ra(0x800C4240u);         // where the last of the programs is, while a battle is

void begin_stack(CPU* c) {
    constexpr u32 STACK_REGISTER = 29;
    c->r[STACK_REGISTER] = STACK_BEGINS;
}

// ---------------------------------------------------------------- the machine
const u32 INTERRUPTS_READY = ra(0x80023558u);        // (): the console's library answers them
const u32 PICTURES_READY = ra(0x8003C608u);          // (): the graphics chip, the two pictures, what is done at every vblank
const u32 GEOMETRY_READY = ra(0x80023C20u);          // (): the chip that turns and projects points
const u32 PADS_READY = ra(0x80041528u);              // ()
const u32 USUAL_OPTIONS = ra(0x80043238u);           // (): the options and the next battle, as a new game has them
const u32 SAVED_OPTIONS = ra(0x8003BF4Cu);           // (a slot): and as they are on the memory card in it, if there is one
const u32 LANGUAGE = ra(0x8004CEF8u);                // of the texts and the pictures with words

// From here on the console's events, a vblank or another, call what the game has for them. call_game puts the processor
// back as it was, so what a routine called from here says of it does not last
void answer_interrupts(CPU* c) {
    constexpr u32 STATUS = 12, INTERRUPTS_ON = 0x401;
    c->cop0[STATUS] |= INTERRUPTS_ON;
}

void make_machine_ready(CPU* c) {
    constexpr u32 FIRST_SLOT = 0;
    call_game(c, INTERRUPTS_READY);
    answer_interrupts(c);
    for (const u32 routine : {PICTURES_READY, GEOMETRY_READY, PADS_READY, USUAL_OPTIONS})
        call_game(c, routine);
    call_game(c, SAVED_OPTIONS, FIRST_SLOT);
    mem_write32(LANGUAGE, (u32)rt_language());
}

}  // namespace

bool battle_is_loaded() { return mem_read32(BATTLES_PROGRAM) != 0; }

void battle_program(CPU* c) {
    const Program system = read_program("SYS"), engine = read_program("ENG"), battles = read_program("GAME");
    begin_stack(c);
    open_program(c, system);
    battle_storage::lay_out(battles.address + (u32)battles.bytes.size(), STORAGE_ENDS);
    battle_storage::begin();
    make_machine_ready(c);
    open_program(c, engine);
    for (;;) {
        battle::wait_for_next(c);
        battle_storage::begin();
        open_program(c, battles);                    // anew each time: its variables are as at the start
        battle::play(c);
        close_program(battles);
    }
}
