// battle_pictures.cpp - the rewrite's battle family: the file of what every battle has on its screen, one for each language:
// pictures (.TIM), the letters texts are written with (.FNT) and models (.LOD).
#include "game/recompiled/game_call.h"
#include "battle_parts.h"

namespace battle_files {
namespace {

// The fonts, in the order the file has them. The digits are there twice: larger where the screen is shared by two at most
const u32 LETTERS = ra(0x800C0450u);                 // -> a font, 0 none yet
const u32 LARGE_DIGITS = ra(0x800BCADCu), SMALL_DIGITS = ra(0x800BCAE0u);
const u32 DIGITS = ra(0x800BCAD8u);                  // -> those of the two that this battle uses
constexpr u32 VIEWS_WITH_LARGE_DIGITS = 2;           // at most
const struct { u32 font; const char* picture; } FONTS[] = {{LETTERS, "FONT2"}, {LARGE_DIGITS, "NUMBERS"}, {SMALL_DIGITS, "NUMBERS"}};

const u32 ROUTINE_NEW_FONT = ra(0x80041FDCu);        // (8, which nothing reads) -> a font that was free
const u32 ROUTINE_COLOURS = ra(0x800413A4u);         // (a named_picture) -> its colour_table
const u32 ROUTINE_MOVE_LETTERS = ra(0x8004219Cu);    // (a font, a picture): the letters' places, said from the picture's corner, are the page's

const u32 SPEECH_BUBBLE = ra(0x800BFF1Cu);           // -> a picture (named_picture)

namespace font {
constexpr Field<u32> letters{0};                     // -> which letter each code is, and where each letter is in the page
constexpr Field<u16> page{4}, colours{6};            // as the drawing commands say them
}

void fill_font(CPU* c, u32 a_font, const FilePart& letters, u32 picture) {
    font::letters.set(a_font, battle_storage::take(letters.bytes));
    models::copy_words(font::letters(a_font), letters.at, letters.bytes);
    font::page.set(a_font, named_picture::page(picture));
    font::colours.set(a_font, colour_table::code(call_game(c, ROUTINE_COLOURS, picture)));
    call_game(c, ROUTINE_MOVE_LETTERS, a_font, picture);
}

void add_font(CPU* c, const FilePart& part) {
    for (const auto& one : FONTS) {
        if (mem_read32(one.font)) continue;
        const u32 a_font = call_game(c, ROUTINE_NEW_FONT, 8);
        mem_write32(one.font, a_font);
        fill_font(c, a_font, part, thing_pictures::record_of(one.picture));
        return;
    }
}

std::string in_capitals(std::string letters) {
    for (char& letter : letters)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return letters;
}

} // namespace

void read_pictures(CPU* c, u32 file) {
    for (const auto& one : FONTS) mem_write32(one.font, 0);
    mem_write32(DIGITS, 0);
    each_part_on_disc(file, [c](const FilePart& part) {
        const std::string sort = in_capitals(part.sort());
        if (sort == "TIM") add_picture(c, part);
        else if (sort == "LOD") add_model(c, part);
        else if (sort == "FNT") add_font(c, part);
    });
    mem_write32(DIGITS, mem_read32(setup::views(MATCH_SETUP) <= VIEWS_WITH_LARGE_DIGITS ? LARGE_DIGITS : SMALL_DIGITS));
    mem_write32(SPEECH_BUBBLE, thing_pictures::record_of("SPEECH"));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_steps.inc)
void read_pictures(CPU* c) { read_pictures(c, (u32)(s16)c->r[4]); }     // ENG 800A35EC

} // namespace battle_files
