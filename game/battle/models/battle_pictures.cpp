// battle_pictures.cpp - the file of what every battle has on its screen, one for each language:
// pictures (.TIM) and models (.LOD).
#include "game/recompiled/game_call.h"
#include "battle_parts.h"

namespace battle_files {
namespace {

std::string in_capitals(std::string letters) {
    for (char& letter : letters)
        if (letter >= 'a' && letter <= 'z') letter = (char)(letter - 'a' + 'A');
    return letters;
}

} // namespace

void read_pictures(u32 file) {
    each_part_on_disc(file, [](const FilePart& part) {
        const std::string sort = in_capitals(part.sort());
        if (sort == "TIM") add_picture(part);
        else if (sort == "LOD") add_model(part);
    });
}

// ---------------------------------------------------------------- as the game called them, with their arguments in the registers (game/tests)
void read_pictures(CPU* c) { read_pictures((u32)(s16)c->r[4]); }     // ENG 800A35EC

} // namespace battle_files
