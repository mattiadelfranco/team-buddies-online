// words.cpp - the words of a battle, in the player's language: what a level says, the pause menu, the names of things.
//
// The disc has a file of them for each language, a text on each line, known by how many come before it. A line that begins with
// # says something to who wrote the file and is not counted, and \n in a text begins a new line on the screen. The game finds a
// text by a row of addresses, one for each, so the file stays in its memory with every text ended by a 0.
#include "battle.h"
#include "game/battle/memory/battle_storage.h"
#include "game/battle/memory/game_records.h"
#include "game/data/disc_files.h"
#include "game/recompiled/region.h"
#include <algorithm>
#include <string>
#include <vector>

namespace {

const u32 OPTIONS = ra(0x8004A9C4u);                 // namespace options
const u32 WORDS = ra(0x80046B14u);                   // -> the row of addresses
const u32 PAUSE_PAGE = ra(0x800BC2A4u), PAUSE_ROW = ra(0x800BC2A0u);   // where the pause menu is: u32, and u16
constexpr u32 FIRST_FILE_OF_WORDS = 13;
constexpr char REMARK = '#', ESCAPE = '\\', NEW_LINE = '\n', END = '\0';

// In the line up to `end` each \n becomes one character. What follows moves up, and the room left at the end is empty
void put_new_lines(std::string& words, size_t from, size_t end) {
    for (size_t at = words.find(ESCAPE, from); at < end; at = words.find(ESCAPE, at + 1)) {
        words.erase(at, 1);
        words.insert(end - 1, 1, END);
        if (words[at] == 'n') words[at] = NEW_LINE;
    }
}

// Every text gets its end. One empty line may follow it. -> how many lines are no remark
u32 end_each_text(std::string& words) {
    u32 count = 0;
    for (size_t at = 0;;) {
        if (words[at] != REMARK) count++;
        const size_t end = std::min(words.find(NEW_LINE, at), words.size());
        put_new_lines(words, at, end);
        if (end + 2 >= words.size()) return count;
        words[end] = END;
        at = end + 1;
        if (words[at] == NEW_LINE) words[at++] = END;
    }
}

void write_row(const std::string& words, u32 place, u32 row, u32 count) {
    u32 number = 0;
    for (size_t at = 0; at < words.size(); at = words.find_first_not_of(END, words.find(END, at))) {
        if (words[at] == REMARK) continue;
        if (number == count) return;
        mem_write32(row + 4 * number++, place + (u32)at);
    }
}

}  // namespace

void battle::read_words() {
    mem_write32(PAUSE_PAGE, 0);
    mem_write16(PAUSE_ROW, 0);
    const u32 file = FIRST_FILE_OF_WORDS + options::language(OPTIONS);
    const u32 place = load_disc_file(file, battle_storage::BELOW);
    const std::vector<u8> bytes = game_file(file);
    std::string words(bytes.begin(), bytes.end());
    const u32 count = end_each_text(words);
    for (size_t at = 0; at < words.size(); at++) mem_write8(place + (u32)at, (u8)words[at]);
    const u32 row = battle_storage::take(4 * count);
    mem_write32(WORDS, row);
    write_row(words, place, row, count);
}
