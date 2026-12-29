// battle_pictures.cpp - the rewrite's battle family: the file of what every battle has on its screen, one for each language:
// pictures (.TIM), the letters texts are written with (.FNT) and models (.LOD).
#include "battle_parts.h"

namespace battle_files {
namespace {

// The fonts, in the order the file has them. The digits are there twice: larger where the screen is shared by two at most
const u32 LETTERS = ra(0x800C0450u);                 // -> a font, 0 none yet
const u32 LARGE_DIGITS = ra(0x800BCADCu), SMALL_DIGITS = ra(0x800BCAE0u);
const u32 DIGITS = ra(0x800BCAD8u);                  // -> those of the two that this battle uses
constexpr u32 VIEWS_WITH_LARGE_DIGITS = 2;           // at most
const u32 NAME_OF_LETTERS = ra(0x80053FB8u), NAME_OF_DIGITS = ra(0x80053FC0u);   // the pictures they are in: FONT2, NUMBERS
const struct { u32 font, picture; } FONTS[] = {{LETTERS, NAME_OF_LETTERS}, {LARGE_DIGITS, NAME_OF_DIGITS}, {SMALL_DIGITS, NAME_OF_DIGITS}};

const u32 ROUTINE_NEW_FONT = ra(0x80041FDCu);        // (8, which nothing reads) -> a font that was free
const u32 ROUTINE_FILL_FONT = ra(0x800420FCu);       // (it, how wide its letters are, the bytes of that, the name of its picture)

const u32 SPEECH_BUBBLE = ra(0x800BFF1Cu), NAME_OF_BUBBLE = ra(0x80053FC8u);     // -> a picture (named_picture); SPEECH.TIM
const u32 ROUTINE_FIND_PICTURE = ra(0x8004126Cu);    // (its name, 1: it may be lacking) -> it, 0 none

void add_font(CPU* c, const FilePart& part) {
    for (const auto& one : FONTS) {
        if (mem_read32(one.font)) continue;
        const u32 font = call_game(c, ROUTINE_NEW_FONT, 8);
        mem_write32(one.font, font);
        call_game(c, ROUTINE_FILL_FONT, {font, part.at, part.bytes, one.picture});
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
    mem_write32(SPEECH_BUBBLE, call_game(c, ROUTINE_FIND_PICTURE, NAME_OF_BUBBLE, 0));
}

// ---------------------------------------------------------------- still called by their addresses (recomp/battle_steps.inc)
void read_pictures(CPU* c) { read_pictures(c, (u32)(s16)c->r[4]); }     // ENG 800A35EC

} // namespace battle_files
