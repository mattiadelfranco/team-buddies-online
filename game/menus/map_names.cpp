// map_names.cpp - what the maps of the battles are called, in capitals and in the player's language (game/hud/notice_words.inc), Latin-1.
#include "map_names.h"
#include "game/platform/platform_common.h"
#include <algorithm>

namespace {

// Some have their two lines already, since they split better there
struct MapName { int map; const char* english; };
constexpr MapName NAMES[] = {
    {0, "BATTLE HILL"},
    {6, "QUARRELSOME QUARRY"},
    {8, "SPHINX JINX"},
    {11, "FLOCK ROCKING BLEATS"},
    {17, "ICE SCREAM"},
    {21, "CHOCKS WA-HEY!"},
    {25, "TEMPLE TANTRUM"},
    {31, "SPACE CITY"},
    {34, "FOOTIE\nLOOSE"},
    {35, "VIRTUAL\nBRUTALITY"},
    {36, "A-NILE-ATION"},
    {37, "CHINESE BURN"},
    {38, "THE RUNNING\nLAMB"},
    {39, "RADJY GOO\nGOO CHOPPA"},
    {40, "HOT\nDOGGIE"},
    {41, "PORK\nSCRATCHIN'"},
    {42, "FLOG\nRAW"},
    {43, "SLIPPERY\nPOP SHOT"},
    {44, "MOON GOES\nBOOM"},
    {45, "THAT'S RUBBISH"},
};

} // namespace

std::string name_of_disc_map(int map) {
    for (const MapName& one : NAMES) {
        if (one.map != map) continue;
        const std::string name = in_players_language(one.english);
        return name.find('\n') == std::string::npos ? in_two_lines(name) : name;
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
