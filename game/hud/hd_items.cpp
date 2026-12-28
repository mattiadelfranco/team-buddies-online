// hd_items.cpp - the port's own pictures of the toys (what the crates make: weapons,
// buddies, vehicles, power-ups), in the build boxes and in the pods. A toy is known by the game's toy id, and by its
// sprite where one id has another picture on some maps. Drawn in a square of 100 as SVG paths, in plain
// colours inside black ink like the other icons (hud_hd.cpp); a mega version has the same picture in a white rim.
#include "hud_hd.h"
#include "game/battle/items/powerup_set.h"
#include "game/battle/weapons/weapon_set.h"
#include <cstring>
#include <utility>

namespace {

enum Way : u8 { INK, FILL, LINE }; // a shape in ink, one without, a line of 6 units
struct Layer { Way way; u32 colour; const char* d; };
const int LAYERS = 9;
struct Picture { const char* name; Layer l[LAYERS]; };

const u32 BLACK = 0x26282C, STEEL = 0xB9BFC7, WHITE = 0xFFFFFF, GOLD = 0xF6C81C, RED = 0xDC2A20, BLUE = 0x2F6CC4, NAVY = 0x2B34A8, GREEN = 0x3AA82C,
          ORANGE = 0xEE8A1C, PURPLE = 0x8A3CC0, WOOD = 0xB0702A, OLIVE = 0x6B9A2E, DARK = 0x3A3D42, SKY = 0x8CD4F6, YELLOW = 0xFFE24A;

#define TRACK {INK, DARK, "M10 58H92A13 13 0 0 1 92 84H10A13 13 0 0 1 10 58Z"}, {FILL, STEEL, "M12 71A6 6 0 1 1 24 71A6 6 0 1 1 12 71Z M34 71A6 6 0 1 1 46 71A6 6 0 1 1 34 71Z M56 71A6 6 0 1 1 68 71A6 6 0 1 1 56 71Z M78 71A6 6 0 1 1 90 71A6 6 0 1 1 78 71Z"}

const Picture k_pics[] = {
    // power-ups
    {"heart", {{INK, 0xE23A22, "M50 92L12 52A23 23 0 0 1 50 24A23 23 0 0 1 88 52Z"}, {LINE, 0xFF9C7C, "M20 46A16 16 0 0 1 42 27"}}},
    {"shell", {{INK, 0x3A78CF, "M28 44A22 34 0 0 1 72 44Z"}, {INK, RED, "M28 42H72V82H28Z"}, {INK, STEEL, "M20 80H80V94H20Z"}, {LINE, 0xFF9A76, "M36 48V76"}}},
    {"starball", {{INK, BLACK, "M50 4L58 20L74 12L76 30L94 32L84 48L96 62L78 66L78 86L60 80L50 96L40 80L22 86L22 66L4 62L16 48L6 32L24 30L26 12L42 20Z"}, {INK, GOLD, "M50 26L56 42H73L59 52L65 69L50 58L35 69L41 52L27 42H44Z"}}},
    {"arrows", {{INK, GOLD, "M50 6L78 32H62V44H38V32H22Z"}, {INK, GOLD, "M24 46L46 68H34V92H14V68H2Z"}, {INK, GOLD, "M76 46L98 68H86V92H66V68H54Z"}}},
    {"balloon", {{INK, 0xE040B0, "M50 6A32 34 0 0 1 82 40C82 58 64 74 56 78H44C36 74 18 58 18 40A32 34 0 0 1 50 6Z"}, {INK, 0xE040B0, "M50 74L60 88H40Z"}, {LINE, 0xFFB0E4, "M29 40A20 22 0 0 1 44 18"}, {LINE, DARK, "M50 90V98"}}},
    {"shells", {{INK, GOLD, "M12 44A12 26 0 0 1 36 44Z M38 34A12 26 0 0 1 62 34Z M64 44A12 26 0 0 1 88 44Z"}, {INK, RED, "M12 44H36V90H12Z"}, {INK, RED, "M64 44H88V90H64Z"}, {INK, RED, "M38 34H62V90H38Z"}, {LINE, 0xFF9A76, "M20 50V82M46 42V82M72 50V82"}}},
    {"shield", {{INK, STEEL, "M50 6L88 18V48C88 72 68 88 50 96C32 88 12 72 12 48V18Z"}, {INK, BLUE, "M42 24H58V40H74V56H58V76H42V56H26V40H42Z"}}},
    {"jetpack", {{INK, DARK, "M44 26H56V70H44Z"}, {INK, GOLD, "M12 74V26A16 18 0 0 1 44 26V74Z"}, {INK, GOLD, "M56 74V26A16 18 0 0 1 88 26V74Z"}, {INK, ORANGE, "M18 76H38L28 98Z M62 76H82L72 98Z"}, {LINE, 0xFFF09A, "M21 66V28M65 66V28"}}},
    {"springs", {{INK, BLUE, "M22 8H54V34L86 42V58H22Z"}, {LINE, STEEL, "M30 64H78L30 74H78L30 84H78"}, {INK, STEEL, "M22 86H86V96H22Z"}, {LINE, 0x8DBCF2, "M30 16V48"}}},
    {"eye", {{INK, BLACK, "M8 50A42 42 0 1 1 92 50A42 42 0 1 1 8 50Z"}, {INK, GOLD, "M32 50A18 18 0 1 1 68 50A18 18 0 1 1 32 50Z"}, {LINE, 0x8A8C94, "M20 44A32 32 0 0 1 42 20"}}},
    {"spanner", {{INK, RED, "M40 48L54 62L24 94L8 78Z"}, {INK, BLUE, "M40 48L52 36C46 18 60 4 78 8L66 22L78 36L92 22C98 42 82 56 66 50L54 62Z"}}},
    {"spool", {{INK, PURPLE, "M14 8H86V26H72V74H86V92H14V74H28V26H14Z"}, {INK, GREEN, "M28 30H72V70H28Z"}, {LINE, 0xA5E67E, "M34 40H66M34 52H66M34 63H66"}}},
    {"question", {{INK, GREEN, "M22 34C22 -6 82 -4 80 34C79 52 60 50 60 68H40C40 44 58 46 58 34C58 20 44 22 44 34Z M39 76H61V96H39Z"}}},
    {"bell", {{INK, 0xB07A08, "M40 80A10 11 0 0 0 60 80Z"}, {INK, GOLD, "M50 6C74 10 76 34 78 56L92 80H8L22 56C24 34 26 10 50 6Z"}, {LINE, 0xFFF09A, "M33 60C33 40 36 26 44 20"}}},
    // guns, their muzzle to the left
    {"gun", {{INK, STEEL, "M4 34H22V50H4Z"}, {INK, STEEL, "M42 58H58V88H42Z"}, {INK, NAVY, "M20 24H82V60H20Z"}, {INK, STEEL, "M82 20H94V64H82Z"}, {FILL, WHITE, "M32 42L48 29V37H68V47H48V55Z"}}},
    {"gatling", {{INK, STEEL, "M4 26H50V38H4Z M4 42H50V54H4Z M4 58H50V70H4Z"}, {INK, BLUE, "M46 18H84V76H46Z"}, {INK, DARK, "M84 34H96V60H84Z"}, {INK, DARK, "M56 76H72V94H56Z"}, {INK, STEEL, "M20 22H30V74H20Z"}, {LINE, 0x8DBCF2, "M54 26H76"}}},
    {"shotgun", {{INK, STEEL, "M2 30H60V40H2Z M2 42H60V52H2Z"}, {INK, BLUE, "M52 26H76L98 44V68L80 58H52Z"}, {INK, DARK, "M56 58H70L74 78H60Z"}, {INK, BLUE, "M20 50H40V60H20Z"}}},
    {"uzi", {{INK, STEEL, "M4 32H24V44H4Z"}, {INK, DARK, "M34 52H48V94H34Z"}, {INK, BLUE, "M22 22H78V54H22Z"}, {INK, DARK, "M64 54H78V80H64Z"}, {INK, STEEL, "M78 30H96V40H78Z"}, {LINE, 0x8DBCF2, "M30 30H70"}}},
    {"flamegun", {{INK, ORANGE, "M34 44C22 30 14 42 2 30C6 46 -2 52 4 64C16 58 22 68 34 58Z"}, {FILL, YELLOW, "M32 46C24 42 18 48 12 44C14 50 12 54 12 56C20 54 26 60 32 56Z"}, {INK, STEEL, "M32 42H50V60H32Z"}, {INK, GREEN, "M48 32H94V66H48Z"}, {INK, RED, "M56 8H84V32H56Z"}, {INK, DARK, "M70 66H84V90H70Z"}}},
    {"bazooka", {{INK, RED, "M6 30H78V66H6Z"}, {INK, GOLD, "M76 28L94 18V78L76 68Z"}, {FILL, WHITE, "M16 48L34 34V43H58V53H34V62Z"}}},
    {"rocket", {{INK, STEEL, "M50 62H68V88H50Z"}, {INK, PURPLE, "M4 26H96V64H4Z"}, {FILL, GOLD, "M14 28.5H26V61.5H14Z"}, {LINE, 0xD49AF0, "M36 36H86"}}},
    {"redrocket", {{INK, STEEL, "M50 62H68V88H50Z"}, {INK, RED, "M4 26H96V64H4Z"}, {FILL, GOLD, "M14 28.5H26V61.5H14Z"}, {LINE, 0xFF9A76, "M36 36H86"}}},
    {"firering", {{INK, GREEN, "M8 70A42 26 0 0 1 92 70H76A26 12 0 0 0 24 70Z"}, {INK, GOLD, "M8 70A42 26 0 0 0 92 70H76A26 12 0 0 1 24 70Z"}, {INK, ORANGE, "M50 0C58 16 76 26 76 46C76 68 24 68 24 46C24 26 42 16 50 0Z"}, {FILL, YELLOW, "M50 22C55 32 63 38 63 47C63 58 37 58 37 47C37 38 45 32 50 22Z"}}},
    {"icegun", {{INK, WHITE, "M2 42L14 34V26L24 32L32 26V68L24 62L14 68V60Z"}, {INK, SKY, "M30 28H86V62H30Z"}, {INK, BLUE, "M86 34H97V56H86Z"}, {INK, BLUE, "M58 62H74V90H58Z"}, {LINE, WHITE, "M38 37H76"}}},
    {"fourpack", {{INK, STEEL, "M44 76H62V96H44Z"}, {INK, PURPLE, "M6 14H94V78H6Z"}, {FILL, GOLD, "M16 16.5H26V75.5H16Z"}, {FILL, WHITE, "M34 32L50 20V28H84V36H50V44Z M34 60L50 48V56H84V64H50V72Z"}}},
    {"redfourpack", {{INK, STEEL, "M44 76H62V96H44Z"}, {INK, RED, "M6 14H94V78H6Z"}, {FILL, GOLD, "M16 16.5H26V75.5H16Z"}, {FILL, WHITE, "M34 32L50 20V28H84V36H50V44Z M34 60L50 48V56H84V64H50V72Z"}}},
    {"lightning", {{INK, BLUE, "M58 20H94V80H58Z"}, {INK, STEEL, "M46 28H62V72H46Z"}, {INK, YELLOW, "M48 34L22 28L28 44L4 46L36 68L30 54L48 58Z"}, {LINE, 0x8DBCF2, "M68 30V70"}}},
    {"orbgun", {{INK, STEEL, "M48 60H66V92H48Z"}, {INK, BLUE, "M74 22L96 8V76L74 62Z"}, {INK, ORANGE, "M4 34L28 20H78V64H28L4 50Z"}, {FILL, WHITE, "M16 42L36 28V37H66V47H36V56Z"}}},
    {"laser", {{INK, 0xF07AA0, "M2 38H36V50H2Z"}, {INK, GOLD, "M32 26H84L96 44V66L78 58H32Z"}, {INK, 0xF07AA0, "M44 14H70V26H44Z"}, {INK, DARK, "M48 58H62V82H48Z"}, {LINE, 0xFFF09A, "M40 35H78"}}},
    {"pulse", {{INK, RED, "M2 36H14V54H2Z"}, {INK, STEEL, "M12 38H36V52H12Z"}, {INK, BLUE, "M32 26H84L96 44V66L78 58H32Z"}, {INK, RED, "M44 14H70V26H44Z"}, {INK, DARK, "M48 58H62V82H48Z"}, {LINE, 0x8DBCF2, "M40 35H78"}}},
    {"battery", {{INK, STEEL, "M40 6H60V20H40Z"}, {INK, ORANGE, "M26 18H74V94H26Z"}, {INK, DARK, "M26 74H74V94H26Z"}, {INK, YELLOW, "M56 24L36 50H48L42 70L64 44H52Z"}, {LINE, YELLOW, "M14 34L4 42L14 50L4 58M86 34L96 42L86 50L96 58"}}},
    {"bigbarrel", {{INK, 0x8A4E1C, "M20 6H80C92 32 92 68 80 94H20C8 68 8 32 20 6Z"}, {LINE, 0x5E3410, "M38 10C33 38 33 62 38 90M62 10C67 38 67 62 62 90"}, {INK, GOLD, "M14 16H86V26H14Z M14 74H86V84H14Z"}, {FILL, BLACK, "M22 50A11 13 0 1 1 44 50A11 13 0 1 1 22 50Z M56 50A11 13 0 1 1 78 50A11 13 0 1 1 56 50Z"}}},
    {"blunderbuss", {{INK, STEEL, "M2 18L38 34V52L2 68Z"}, {INK, PURPLE, "M36 32H70L98 56L86 74L64 56H36Z"}, {INK, GOLD, "M50 22H62V34H50Z"}, {LINE, 0xD49AF0, "M42 40H66"}}},
    {"raygun", {{INK, 0xF07AF0, "M2 21L20 12V72L2 62Z"}, {INK, GOLD, "M20 12L40 33H52V49H40L20 72Z"}, {INK, 0xF07AF0, "M50 22L99 45V66H50Z"}, {INK, GOLD, "M65 66H99V88H65Z"}, {FILL, WHITE, "M58 50L68 41V46H81V54H68V59Z"}}},
    {"ankh", {{INK, BLUE, "M50 4C70 4 74 24 58 42H88V58H58V96H42V58H12V42H42C26 24 30 4 50 4Z M50 17C42 17 44 28 50 36C56 28 58 17 50 17Z"}}},
    // thrown
    {"mine", {{INK, GREEN, "M10 10L50 30L90 10L70 50L90 90L50 70L10 90L30 50Z"}, {FILL, YELLOW, "M14.5 14.5L36 25L25 36Z M85.5 14.5L75 36L64 25Z M85.5 85.5L64 75L75 64Z M14.5 85.5L25 64L36 75Z M41 50A9 9 0 1 1 59 50A9 9 0 1 1 41 50Z"}}},
    {"grenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, ORANGE, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, GREEN, "M12 54H88L70 90H30Z"}, {LINE, 0xFFD08A, "M36 31L25 46"}}},
    {"clockbomb", {{INK, DARK, "M44 2H56V16H44Z"}, {INK, PURPLE, "M10 54A40 40 0 1 1 90 54A40 40 0 1 1 10 54Z"}, {INK, ORANGE, "M26 54A24 24 0 1 1 74 54A24 24 0 1 1 26 54Z"}, {LINE, BLACK, "M50 38V54L62 62"}}},
    {"icestar", {{INK, SKY, "M10 10L50 30L90 10L70 50L90 90L50 70L10 90L30 50Z"}, {FILL, WHITE, "M14.5 14.5L36 25L25 36Z M85.5 14.5L75 36L64 25Z M85.5 85.5L64 75L75 64Z M14.5 85.5L25 64L36 75Z M41 50A9 9 0 1 1 59 50A9 9 0 1 1 41 50Z"}}},
    {"scatter", {{INK, GOLD, "M14 80H86V96H14Z"}, {INK, RED, "M24 14A26 9 0 0 1 76 14V82H24Z"}, {FILL, WHITE, "M50 22L70 44H58V72H42V44H30Z"}}},
    {"barrel", {{INK, GOLD, "M20 6H80C92 32 92 68 80 94H20C8 68 8 32 20 6Z"}, {FILL, ORANGE, "M36 8.5H50V91.5H36C30 66 30 34 36 8.5Z M64 8.5H79C89 34 89 66 79 91.5H64C70 66 70 34 64 8.5Z"}, {INK, YELLOW, "M14 18H86V28H14Z M14 72H86V82H14Z"}}},
    {"diamond", {{INK, BLACK, "M50 4L96 50L50 96L4 50Z"}, {INK, YELLOW, "M50 28L72 50L50 72L28 50Z"}, {LINE, 0x7C808C, "M20 48L48 20"}}},
    // buddies' helmets (the plain, black-white and gold ones: hd_icon's, below)
    {"robot", {{INK, STEEL, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {FILL, BLACK, "M50 12.5A38 40 0 0 1 87.5 52V89.5H50Z"}, {INK, WHITE, "M20 48H46V72H20Z"}, {FILL, BLACK, "M28 52H37V69H28Z"}, {INK, RED, "M56 48H80V72H56Z"}, {FILL, YELLOW, "M63 55H73V65H63Z"}, {LINE, STEEL, "M50 10V0"}}},
    {"ninja", {{INK, 0x7C808C, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, BLACK, "M16 50H84V66H16Z"}, {FILL, WHITE, "M26 54L44 58V63H28Z M74 54L56 58V63H72Z"}, {LINE, 0xC4C6CC, "M22 42A28 26 0 0 1 42 20"}}},
    {"medic", {{INK, 0xF4F4F4, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, RED, "M44 13H56V22H65V33H56V42H44V33H35V22H44Z"}, {INK, WHITE, "M16 50H84V76H16Z"}, {FILL, BLACK, "M33 63A6 11 0 1 1 45 63A6 11 0 1 1 33 63Z M55 63A6 11 0 1 1 67 63A6 11 0 1 1 55 63Z"}}},
    // vehicles, their front to the left
    {"tank", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"heavytank", {{INK, DARK, "M2 24H46V38H2Z"}, {INK, ORANGE, "M34 46V22L46 10H74L84 22V46Z"}, {INK, BLACK, "M8 46H94L100 58H2Z"}, TRACK}},
    {"dishtank", {{INK, STEEL, "M12 6C6 26 22 44 44 40Z"}, {LINE, DARK, "M30 26L50 44"}, {INK, 0x7FA03A, "M40 46V32H80V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"twintank", {{INK, STEEL, "M2 16H50V26H2Z M2 32H50V42H2Z"}, {INK, 0x7FA03A, "M42 46V12H82V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"boxtank", {{INK, PURPLE, "M26 6H84V40H26Z"}, {FILL, GOLD, "M36 8.5H46V37.5H36Z"}, {INK, OLIVE, "M10 42H92L98 58H4Z"}, TRACK}},
    {"skirttank", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M10 46H92L96 60H4Z"}, {INK, GOLD, "M4 60H96C100 74 94 86 84 88H16C6 86 0 74 4 60Z"}, {LINE, 0xFFF09A, "M12 69H86"}}},
    {"stubtank", {{INK, STEEL, "M2 16H12V42H2Z"}, {INK, 0x7FA03A, "M11 16H42V42H11Z M42 10H50V46H42Z M50 46V22H78V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"purpletank", {{INK, YELLOW, "M2 16H12V42H2Z"}, {INK, PURPLE, "M11 16H42V42H11Z"}, {INK, 0x7FA03A, "M42 10H50V46H42Z M50 46V22H78V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"balltank", {{INK, STEEL, "M26 22H54V34H26Z"}, {INK, 0x7FA03A, "M2 27A14 14 0 1 1 30 27A14 14 0 1 1 2 27Z M50 46V20H78V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"hovertank", {{INK, STEEL, "M62 20H74L72 42H60Z M82 20H94L90 42H78Z"}, {INK, 0x7FA03A, "M2 16H36V38H2Z M36 24H56V42H36Z"}, {INK, OLIVE, "M14 40H90L94 60H6Z"}, {INK, GOLD, "M4 60H96C100 74 94 86 84 88H16C6 86 0 74 4 60Z"}, {LINE, 0xFFF09A, "M12 69H86"}}},
    {"stealthtank", {{INK, STEEL, "M20 24H50V36H20Z"}, {INK, DARK, "M2 18H22V42H2Z M46 46V18H84V32Z"}, {INK, DARK, "M8 62L88 24L99 38L66 84H16Z"}, {FILL, STEEL, "M20 66L82 38L60 74H22Z"}}},
    {"walker", {{INK, STEEL, "M2 32H26V44H2Z"}, {INK, DARK, "M30 50L14 72V92H34V80H26L42 58Z M70 50L86 72V92H66V80H74L58 58Z"}, {INK, GOLD, "M18 54A32 40 0 0 1 82 54Z"}, {INK, SKY, "M28 42A22 24 0 0 1 48 22V42Z"}}},
    {"motorbike", {{INK, DARK, "M2 70A19 19 0 1 1 40 70A19 19 0 1 1 2 70Z M60 70A19 19 0 1 1 98 70A19 19 0 1 1 60 70Z"}, {FILL, STEEL, "M14 70A7 7 0 1 1 28 70A7 7 0 1 1 14 70Z M72 70A7 7 0 1 1 86 70A7 7 0 1 1 72 70Z"}, {LINE, STEEL, "M21 70L32 26H20"}, {INK, OLIVE, "M28 36H56L64 46H90V56L70 66H38Z"}, {INK, DARK, "M58 36H90V46H64Z"}}},
    {"bicycle", {{LINE, STEEL, "M4 68A18 18 0 1 1 40 68A18 18 0 1 1 4 68Z M60 68A18 18 0 1 1 96 68A18 18 0 1 1 60 68Z"}, {LINE, GREEN, "M22 68L36 34H66L50 68H78L64 28M36 34L50 68"}, {LINE, STEEL, "M56 26H74M36 34L32 22H22"}}},
    {"jeep", {{LINE, STEEL, "M34 40L28 22"}, {INK, DARK, "M52 24H66V48H52Z"}, {INK, OLIVE, "M4 40H36V48H72V36H97V70H4Z"}, {INK, YELLOW, "M8 45H17V54H8Z"}, {INK, DARK, "M10 74A14 14 0 1 1 38 74A14 14 0 1 1 10 74Z M62 74A14 14 0 1 1 90 74A14 14 0 1 1 62 74Z"}, {FILL, STEEL, "M18 74A6 6 0 1 1 30 74A6 6 0 1 1 18 74Z M70 74A6 6 0 1 1 82 74A6 6 0 1 1 70 74Z"}}},
    {"delta", {{INK, OLIVE, "M50 4L96 84L62 76L50 92L38 76L4 84Z"}, {INK, SKY, "M50 26L58 52H42Z"}, {LINE, 0xC0E688, "M42 34L20 72"}}},
    {"darkdelta", {{INK, DARK, "M50 4L96 84L62 76L50 92L38 76L4 84Z"}, {INK, GOLD, "M50 4L62 26H38Z"}, {INK, SKY, "M50 36L58 58H42Z"}}},
    {"saucer", {{LINE, STEEL, "M26 48V14"}, {INK, RED, "M26 12L48 20L26 28Z"}, {INK, 0x7FA03A, "M44 48A18 12 0 0 1 80 48Z"}, {INK, OLIVE, "M4 46H96A46 40 0 0 1 4 46Z"}, {LINE, 0xC0E688, "M18 56H74"}}},
    {"plane", {{INK, OLIVE, "M44 14C46 4 54 4 56 14V34L98 48V62L56 58V78L70 88V96H30V88L44 78V58L2 62V48L44 34Z"}, {INK, SKY, "M45 24H55V38H45Z"}, {LINE, STEEL, "M34 6H66"}}},
    {"helicopter", {{LINE, STEEL, "M4 14H82M42 14V30"}, {INK, OLIVE, "M62 42L94 36V24H100V54H94L70 58Z"}, {INK, OLIVE, "M8 58C8 38 24 28 44 28C62 28 74 40 74 58C74 74 56 78 40 78C22 78 8 74 8 58Z"}, {INK, SKY, "M12 54C14 40 26 34 36 34V54Z"}, {LINE, STEEL, "M18 90H68M30 80V88M54 80V88"}}},
    {"jet", {{INK, OLIVE, "M72 44L84 14H97V56H72Z"}, {INK, OLIVE, "M3 56L30 38H92L96 64H20Z"}, {INK, WHITE, "M22 43L34 26H50L56 40V46H22Z"}, {INK, 0x4E7420, "M46 54H82L72 66H54Z"}, {INK, DARK, "M24 78A8 8 0 1 1 40 78A8 8 0 1 1 24 78Z M68 78A8 8 0 1 1 84 78A8 8 0 1 1 68 78Z"}}},
    {"darkjet", {{INK, ORANGE, "M72 44L84 14H97V56H72Z"}, {INK, DARK, "M3 56L30 38H92L96 64H20Z"}, {INK, WHITE, "M22 43L34 26H50L56 40V46H22Z"}, {INK, ORANGE, "M46 54H82L72 66H54Z"}, {INK, DARK, "M24 78A8 8 0 1 1 40 78A8 8 0 1 1 24 78Z M68 78A8 8 0 1 1 84 78A8 8 0 1 1 68 78Z"}}},
    {"turret", {{INK, STEEL, "M2 34H34V48H2Z"}, {INK, STEEL, "M36 66H64V92H36Z"}, {INK, OLIVE, "M20 42A31 31 0 1 1 82 42A31 31 0 1 1 20 42Z"}, {FILL, BLACK, "M24 36H62V48H24Z"}, {LINE, 0xC0E688, "M44 19A25 25 0 0 1 66 23"}}},
};
#undef TRACK

// toy ids of each picture; mega: in the white rim. crc: only when the toy's sprite is this one (hd_item in hud_hd.h);
// the line without it, after those, is the one for a map of the players' own
struct Toy { s16 id; const char* pic; bool mega; u32 crc; };
const Toy k_toys[] = {
    {62, "heart", false, 0}, {63, "shell", false, 0}, {64, "starball", false, 0}, {65, "arrows", false, 0}, {74, "arrows", false, 0},
    {66, "balloon", false, 0}, {67, "shells", false, 0}, {68, "shield", false, 0}, {69, "jetpack", false, 0}, {70, "springs", false, 0},
    {71, "eye", false, 0}, {72, "spanner", false, 0}, {73, "spool", false, 0}, {83, "question", false, 0}, {76, "question", false, 0},
    {77, "question", false, 0}, {78, "question", false, 0}, {79, "question", false, 0}, {80, "question", false, 0}, {81, "question", false, 0},
    {84, "bell", false, 0},
    {112, "uzi", true, 0}, {114, "bazooka", true, 0}, {115, "shotgun", true, 0}, {119, "redrocket", true, 0}, {125, "diamond", true, 0}, {128, "icegun", true, 0},
    {131, "orbgun", true, 0}, {141, "barrel", true, 0},
    {122, "flamegun", true, 0xDA67E665}, {122, "flamegun", false, 0}, {123, "firering", true, 0x854E4EFC}, {123, "firering", false, 0},
    {127, "redfourpack", true, 0x4CB56C2B}, {127, "redfourpack", false, 0}, {153, "tank", false, 0x1410EAB6}, {153, "heavytank", false, 0},
    {28, "@buddy", false, 0}, {100, "@buddy", false, 0}, {104, "@buddy", false, 0}, {29, "@buddy", false, 0}, {98, "@buddy", false, 0},
    {110, "@buddy", false, 0}, {30, "@super", false, 0}, {94, "@super", false, 0}, {106, "@super", false, 0},
    {35, "@gold", false, 0}, {97, "@gold", false, 0}, {109, "@gold", false, 0},
    {33, "robot", false, 0}, {44, "robot", false, 0}, {96, "robot", false, 0}, {108, "robot", false, 0},
    {32, "ninja", false, 0}, {82, "ninja", false, 0}, {95, "ninja", false, 0}, {107, "ninja", false, 0},
    {34, "medic", false, 0}, {99, "medic", false, 0}, {105, "medic", false, 0},
    {43, "gatling", false, 0}, {117, "gatling", false, 0}, {37, "shotgun", false, 0}, {47, "flamegun", false, 0}, {38, "uzi", false, 0},
    {40, "bazooka", false, 0}, {42, "rocket", false, 0}, {136, "rocket", false, 0}, {46, "firering", false, 0}, {56, "icegun", false, 0},
    {57, "fourpack", false, 0}, {135, "fourpack", false, 0}, {58, "lightning", false, 0}, {132, "lightning", false, 0}, {60, "orbgun", false, 0},
    {52, "laser", false, 0}, {142, "laser", false, 0}, {53, "pulse", false, 0}, {140, "pulse", false, 0}, {59, "battery", false, 0},
    {139, "battery", false, 0}, {61, "bigbarrel", false, 0}, {41, "blunderbuss", false, 0}, {118, "redrocket", false, 0}, {126, "redfourpack", false, 0},
    {120, "mine", false, 0}, {121, "mine", false, 0}, {137, "mine", false, 0}, {138, "mine", false, 0}, {39, "grenade", false, 0},
    {113, "grenade", false, 0}, {48, "clockbomb", false, 0}, {116, "clockbomb", false, 0}, {129, "icestar", false, 0}, {130, "icestar", false, 0},
    {133, "scatter", false, 0}, {134, "scatter", false, 0}, {54, "barrel", false, 0}, {124, "diamond", false, 0},
    {2, "tank", false, 0}, {3, "tank", false, 0}, {4, "tank", false, 0}, {5, "tank", false, 0}, {86, "tank", false, 0}, {144, "tank", false, 0},
    {171, "tank", false, 0}, {172, "tank", false, 0}, {159, "tank", false, 0}, {166, "tank", false, 0}, {14, "dishtank", false, 0},
    {18, "skirttank", false, 0}, {26, "walker", false, 0}, {179, "walker", false, 0}, {162, "skirttank", false, 0}, {165, "tank", false, 0},
    {160, "stubtank", false, 0}, {164, "stubtank", false, 0}, {163, "purpletank", false, 0}, {167, "balltank", false, 0}, {161, "hovertank", false, 0},
    {151, "skirttank", false, 0}, {51, "raygun", false, 0}, {6, "stealthtank", false, 0}, {75, "eye", false, 0},
    {168, "twintank", false, 0}, {170, "boxtank", false, 0}, {1, "motorbike", false, 0}, {0, "bicycle", false, 0}, {9, "jeep", false, 0},
    {11, "delta", false, 0}, {8, "darkdelta", false, 0}, {16, "saucer", false, 0}, {15, "plane", false, 0}, {174, "helicopter", false, 0},
    {175, "jet", false, 0}, {176, "darkjet", false, 0},
};

const Picture* picture_of(const char* name) {
    for (const Picture& q : k_pics) if (!strcmp(q.name, name)) return &q;
    return nullptr;
}

} // namespace

bool hd_picture(VecPic& p, const char* name, float x, float y, float size, bool mega) {
    const Picture* q = picture_of(name);
    if (!q) return false;
    const float room = mega ? 0.07f : 0;
    const VecAt at{x + room * size, y + room * size, size * (1 - 2 * room) / 100};
    if (mega)
        for (const auto& rim : {std::pair<u32, float>{0x0D0D0E, 24}, {WHITE, 16}})
            for (const Layer& l : q->l) if (l.d && l.way != FILL) vec_path(p, l.d, at, VEC_NONE, rim.first, rim.second);
    for (const Layer& l : q->l) {
        if (!l.d) break;
        if (l.way == LINE) vec_path(p, l.d, at, VEC_NONE, l.colour, 6);
        else vec_path(p, l.d, at, l.colour, l.way == INK ? 0x0D0D0E : VEC_NONE, 5);
    }
    return true;
}

bool hd_item(VecPic& p, int toy, const char* sprite, u32 crc, float x, float y, float size, int team) {
    int side = 0;
    if (const u32* own = weapon_set_toy_picture(toy, side)) {   // the picture a weapon set gives this toy
        vec_image(p, own, side, side, x, y, size, size);
        return true;
    }
    toy = powerup_look(toy);
    if (toy == 91) { // two pictures, two names
        if (sprite && !strncmp(sprite, "ANKH", 4)) return hd_picture(p, "ankh", x, y, size);
        hd_icon(p, HD_BUDDY, x, y, size, team);
        return true;
    }
    for (const Toy& t : k_toys) {
        if (t.id != toy || (t.crc && t.crc != crc)) continue;
        if (t.pic[0] != '@') return hd_picture(p, t.pic, x, y, size, t.mega);
        hd_icon(p, HD_BUDDY, x, y, size, t.pic[1] == 'g' ? 7 : team);
        const VecAt at{x, y, size / 100}; // the emblem on the helmet: a white diamond with a black heart, or a gold ring
        if (t.pic[1] == 's') {
            vec_path(p, "M50 8L70 26L50 44L30 26Z", at, WHITE, 0x0D0D0E, 5);
            vec_path(p, "M50 19L58 26L50 33L42 26Z", at, BLACK);
        } else if (t.pic[1] == 'g')
            vec_path(p, "M50 8L70 26L50 44L30 26Z M50 19L42 26L50 33L58 26Z", at, GOLD, 0x0D0D0E, 5);
        return true;
    }
    return false;
}
