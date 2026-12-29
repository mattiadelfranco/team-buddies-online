// team_colours.h - the colours of the teams: the one table of them, for all that shows whose a thing is, in the game, on its
// radar and in the launcher. A team has the number of its colour in its record (team::colour).
#pragma once
#include <cstddef>
#include <cstdint>

namespace team_colours {

struct TeamColour {
    const char* names[3];              // in English, Italian and Spanish
    uint32_t plain;                    // 0xRRGGBB, as all below: sparks, flags, numbers, and the pictures of the disc
    uint32_t cloth, band;              // what its Buddies wear, and the darker band round it
    uint32_t deep, base, light;        // on the screen in a battle: its shade, itself, where light falls on it
    uint32_t ink;                      // to write with on a pale board
    int alike;                         // which of the disc's colours stands for it where there are only those: a people's voice
};

// The disc has pictures and voices for the first nine. The tenth is nobody's; those after it are the port's, for the teams from the
// ninth on
inline constexpr int GREY = 3, YELLOW = 8, DISC_COLOURS = 9, NOBODY = 9, FIRST_OF_PORT = 10;
inline constexpr TeamColour ALL[] = {
    {{"blue", "blu", "azul"},                       0x0080FF, 0x386EB6, 0x224282, 0x1F55A8, 0x3A78CF, 0x8DBCF2, 0x2460BE, 0},
    {{"brown", "marrone", "marrón"},                0xBF6F43, 0xA8623C, 0x6E3A24, 0x5E3410, 0xB0702A, 0xE8AB62, 0x6E3A24, 1},
    {{"green", "verde", "verde"},                   0x9FC757, 0x7FAE3E, 0x4C6E26, 0x3E6A22, 0x78B03C, 0xC0E688, 0x3F7414, 2},
    {{"grey", "grigio", "gris"},                    0x808080, 0x7C7C8C, 0x50505F, 0x43464E, 0x7C808C, 0xBCC0CA, 0x50505F, GREY},   // a team that is off
    {{"orange", "arancione", "naranja"},            0xFB8313, 0xEE7F1C, 0xA84C10, 0xA04A08, 0xF08018, 0xFFBE78, 0xB04F00, 4},
    {{"pink", "rosa", "rosa"},                      0xFB5757, 0xF4707A, 0xAE3A44, 0xA03860, 0xF07AA0, 0xFFC0D4, 0xAE3A44, 5},
    {{"purple", "viola", "morado"},                 0xB300E3, 0x9238C0, 0x581E7E, 0x581A80, 0x963CC8, 0xD49AF0, 0x7E2BA8, 6},
    {{"red", "rosso", "rojo"},                      0xBB1700, 0xDE3E20, 0x961C22, 0x96201C, 0xDE3E20, 0xFF9A76, 0xB82A12, 7},
    {{"yellow", "giallo", "amarillo"},              0xEFFB00, 0xE2E62A, 0x94960E, 0xA07810, 0xEECE1E, 0xFFF09A, 0x8A5F00, YELLOW},
    {{"white", "bianco", "blanco"},                 0xFFFFFF, 0xE9ECEE, 0x9AA2A8, 0x4A4C52, 0x8A8C94, 0xC4C6CC, 0x50505F, GREY},   // nobody's
    {{"turquoise", "turchese", "turquesa"},         0x2FE3E3, 0x3CC8D8, 0x1C7C8E, 0x147080, 0x36CADC, 0xB0F4FA, 0x0E6C7C, 0},
    {{"magenta", "magenta", "magenta"},             0xF7179F, 0xE62FA8, 0x8E1668, 0x8A1060, 0xF03CB4, 0xFFB0E4, 0xA8147A, 5},
    {{"burgundy", "bordeaux", "granate"},           0x7B1037, 0x7A1C3C, 0x4A0E24, 0x4A0A20, 0x8E2248, 0xD87A9A, 0x6E1630, 7},
    {{"dark green", "verde scuro", "verde oscuro"}, 0x0F6B47, 0x1C6B48, 0x0E4430, 0x0C4830, 0x1F8058, 0x86D4AC, 0x145A3A, 2},
};
inline constexpr int COLOURS = (int)(sizeof ALL / sizeof *ALL);

// In the order that teams get them: the disc's come first, so a battle of up to eight teams has no other. None is grey
inline constexpr int OF_TEAMS[] = {0, 1, 2, 4, 5, 6, 7, YELLOW, 10, 11, 12, 13};

inline constexpr bool is_of_port(int colour) { return colour >= FIRST_OF_PORT && colour < COLOURS; }
inline constexpr bool is_a_teams(int colour) { return colour >= 0 && colour < COLOURS && colour != NOBODY; }
// The table's row; a number that is no colour's gives nobody's
inline constexpr const TeamColour& of(int colour) { return ALL[is_a_teams(colour) ? colour : NOBODY]; }

inline constexpr uint8_t red(uint32_t colour) { return (uint8_t)(colour >> 16); }
inline constexpr uint8_t green(uint32_t colour) { return (uint8_t)(colour >> 8); }
inline constexpr uint8_t blue(uint32_t colour) { return (uint8_t)colour; }
// The same with red lowest, as the game writes its colours
inline constexpr uint32_t as_in_game(uint32_t colour) { return (uint32_t)red(colour) | (uint32_t)green(colour) << 8 | (uint32_t)blue(colour) << 16; }

} // namespace team_colours
