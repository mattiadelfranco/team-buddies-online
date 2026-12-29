// battle_pictures.cpp - the rewrite's battle family: the file of what every battle has on its screen, one for each language:
// pictures (.TIM), the letters texts are written with (.FNT) and models (.LOD).
#include "game/recompiled/game_call.h"
#include "battle_parts.h"
#include <iterator>

namespace battle_files {
namespace {

// The fonts, in the order the file has them. The digits are there twice: larger where the screen is shared by two at most
const u32 LETTERS = ra(0x800C0450u);                 // -> a font, 0 none yet
const u32 LARGE_DIGITS = ra(0x800BCADCu), SMALL_DIGITS = ra(0x800BCAE0u);
const u32 DIGITS = ra(0x800BCAD8u);                  // -> those of the two that this battle uses
constexpr u32 VIEWS_WITH_LARGE_DIGITS = 2;           // at most
const u32 FONTS[] = {LETTERS, LARGE_DIGITS, SMALL_DIGITS};

const u32 FONT_RECORDS = ra(0x8004CED8u);
namespace font {
constexpr u32 SIZE = 8;
constexpr Field<u32> letters{0};                     // -> which letter each code is, and how wide and high each letter is
}

void add_font(const FilePart& letters) {
    for (u32 number = 0; number < std::size(FONTS); number++) {
        if (mem_read32(FONTS[number])) continue;
        const u32 a_font = FONT_RECORDS + number * font::SIZE;
        mem_write32(FONTS[number], a_font);
        font::letters.set(a_font, battle_storage::take(letters.bytes));
        models::copy_words(font::letters(a_font), letters.at, letters.bytes);
        return;
    }
}

std::string in_capitals(std::string letters) {
    for (char& letter : letters)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return letters;
}

} // namespace

void read_pictures(u32 file) {
    for (const u32 a_font : FONTS) mem_write32(a_font, 0);
    mem_write32(DIGITS, 0);
    each_part_on_disc(file, [](const FilePart& part) {
        const std::string sort = in_capitals(part.sort());
        if (sort == "TIM") add_picture(part);
        else if (sort == "LOD") add_model(part);
        else if (sort == "FNT") add_font(part);
    });
    mem_write32(DIGITS, mem_read32(setup::views(MATCH_SETUP) <= VIEWS_WITH_LARGE_DIGITS ? LARGE_DIGITS : SMALL_DIGITS));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_steps.inc)
void read_pictures(CPU* c) { read_pictures((u32)(s16)c->r[4]); }     // ENG 800A35EC

} // namespace battle_files
