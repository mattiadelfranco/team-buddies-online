// map_names.cpp - what the maps of the battles are called, in capitals and in the player's language, Latin-1. Most have the name
// that a level of the disc has in its lists of names; the maps made for battles have none there, and theirs are here.
#include "map_names.h"
#include "game/data/disc_texts.h"
#include <algorithm>
#include <vector>

namespace {

struct LevelsName { int map, level; }; // level: its place in the disc's lists
constexpr LevelsName AS_A_LEVEL[] = {{0, 0}, {6, 6}, {8, 8}, {11, 11}, {17, 17}, {21, 21}, {25, 25}, {31, 31}, {36, 7}, {37, 19}, {45, 1}};

struct OwnName { int map; const char* in[3]; }; // English, Italian, Spanish
constexpr OwnName OF_BATTLE_MAPS[] = {
    {34, {"FOOTIE\nLOOSE", "COPPA DEL\nMONDO", "F\332TBOL"}},
    {35, {"VIRTUAL\nBRUTALITY", "REALT\300\nBRUTALE", "BRUTALIDAD\nVIRTUAL"}},
    {38, {"THE RUNNING\nLAMB", "L'AGNELLO\nFUGGENTE", "CAPTURA DE\nOVEJAS"}},
    {39, {"RADJY GOO\nGOO CHOPPA", "RADJY GOO\nGOO CHOPPA", "RADJY GOO\nGOO CHOPPA"}},
    {40, {"HOT\nDOGGIE", "SULLE ALI\nDEL LEVRIERO", "CAPTURA DE\nPERROS"}},
    {41, {"PORK\nSCRATCHIN'", "CACCIA\nAL LARDO", "CAPTURA DE\nCERDOS"}},
    {42, {"FLOG\nRAW", "POLO\nA SUD", "POLO EN LA\nPIR\301MIDE"}},
    {43, {"SLIPPERY\nPOP SHOT", "GHIACCIO\nBOLLENTE", "HOCKEY\nHIELO"}},
    {44, {"MOON GOES\nBOOM", "DEEP SPACE\nBUDDIES", "ESPACIAL"}},
};

} // namespace

std::string name_of_disc_map(int map, int language) {
    for (const OwnName& own : OF_BATTLE_MAPS)
        if (own.map == map) return own.in[language];
    for (const LevelsName& one : AS_A_LEVEL) {
        if (one.map != map) continue;
        const std::vector<std::string> names = disc_texts::level_names(language);
        if ((size_t)one.level < names.size()) return in_two_lines(names[(size_t)one.level]);
    }
    return {};
}

std::string in_two_lines(std::string name) {
    constexpr size_t FITS_ONE = 9;
    size_t cut = std::string::npos;
    const auto longer_half = [&](size_t at) { return std::max(at, name.size() - at); };
    for (size_t i = 0; i < name.size(); i++)
        if (name[i] == ' ' && (cut == std::string::npos || longer_half(i) < longer_half(cut))) cut = i;
    if (cut != std::string::npos && name.size() > FITS_ONE) name[cut] = '\n';
    return name;
}
