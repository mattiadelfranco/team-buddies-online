// hd_items.cpp - trial of the HD look (TB_HD): the port's own pictures of the toys (what the crates make: weapons,
// buddies, vehicles, power-ups), in the build boxes and in the pods. A toy is known by the game's toy id, and by its
// sprite where one id has another picture on some maps. Drawn in a square of 100 as SVG paths, in plain
// colours inside black ink like the other icons (hud_hd.cpp); a mega version has the same picture in a white rim.
#include "hud_hd.h"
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
    {"rocket", {{INK, GOLD, "M66 34L92 14V34H84V66H92V86L66 66Z"}, {INK, PURPLE, "M30 30H78V70H30Z"}, {INK, WHITE, "M30 30C14 34 6 44 2 50C6 56 14 66 30 70Z"}, {LINE, 0xD49AF0, "M36 39H70"}}},
    {"redrocket", {{INK, GOLD, "M66 34L92 14V34H84V66H92V86L66 66Z"}, {INK, RED, "M30 30H78V70H30Z"}, {INK, WHITE, "M30 30C14 34 6 44 2 50C6 56 14 66 30 70Z"}, {LINE, 0xFF9A76, "M36 39H70"}}},
    {"firering", {{INK, ORANGE, "M50 0L60 16L74 6L74 24H26L26 6L40 16Z"}, {INK, GREEN, "M8 58A42 40 0 0 1 92 58H70A20 18 0 0 0 30 58Z"}, {INK, GOLD, "M8 58A42 40 0 0 0 92 58H70A20 18 0 0 1 30 58Z"}, {LINE, 0xA5E67E, "M18 50A32 30 0 0 1 40 28"}}},
    {"icegun", {{INK, WHITE, "M2 42L14 34V26L24 32L32 26V68L24 62L14 68V60Z"}, {INK, SKY, "M30 28H86V62H30Z"}, {INK, BLUE, "M86 34H97V56H86Z"}, {INK, BLUE, "M58 62H74V90H58Z"}, {LINE, WHITE, "M38 37H76"}}},
    {"fourpack", {{INK, WHITE, "M22 14L4 30L22 46Z M22 54L4 70L22 86Z"}, {INK, PURPLE, "M20 10H92V48H20Z"}, {INK, PURPLE, "M20 52H92V90H20Z"}, {FILL, BLACK, "M30 29A9 9 0 1 1 48 29A9 9 0 1 1 30 29Z M64 29A9 9 0 1 1 82 29A9 9 0 1 1 64 29Z M30 71A9 9 0 1 1 48 71A9 9 0 1 1 30 71Z M64 71A9 9 0 1 1 82 71A9 9 0 1 1 64 71Z"}}},
    {"redfourpack", {{INK, STEEL, "M54 76H72V96H54Z"}, {INK, RED, "M6 14H94V78H6Z"}, {FILL, GOLD, "M74 16.5H84V75.5H74Z"}, {FILL, WHITE, "M14 32L30 20V28H64V36H30V44Z M14 60L30 48V56H64V64H30V72Z"}}},
    {"lightning", {{INK, BLUE, "M58 20H94V80H58Z"}, {INK, STEEL, "M46 28H62V72H46Z"}, {INK, YELLOW, "M48 34L22 28L28 44L4 46L36 68L30 54L48 58Z"}, {LINE, 0x8DBCF2, "M68 30V70"}}},
    {"orbgun", {{INK, ORANGE, "M4 46A18 18 0 1 1 40 46A18 18 0 1 1 4 46Z"}, {INK, BLUE, "M34 28H88V62H34Z"}, {INK, STEEL, "M88 34H97V56H88Z"}, {INK, DARK, "M58 62H74V90H58Z"}, {FILL, YELLOW, "M14 42A6 6 0 1 1 26 42A6 6 0 1 1 14 42Z"}, {LINE, 0x8DBCF2, "M44 37H78"}}},
    {"laser", {{INK, 0xF07AA0, "M2 38H36V50H2Z"}, {INK, GOLD, "M32 26H84L96 44V66L78 58H32Z"}, {INK, 0xF07AA0, "M44 14H70V26H44Z"}, {INK, DARK, "M48 58H62V82H48Z"}, {LINE, 0xFFF09A, "M40 35H78"}}},
    {"pulse", {{INK, RED, "M2 36H14V54H2Z"}, {INK, STEEL, "M12 38H36V52H12Z"}, {INK, BLUE, "M32 26H84L96 44V66L78 58H32Z"}, {INK, RED, "M44 14H70V26H44Z"}, {INK, DARK, "M48 58H62V82H48Z"}, {LINE, 0x8DBCF2, "M40 35H78"}}},
    {"battery", {{INK, STEEL, "M40 6H60V20H40Z"}, {INK, ORANGE, "M26 18H74V94H26Z"}, {INK, DARK, "M26 74H74V94H26Z"}, {INK, YELLOW, "M56 24L36 50H48L42 70L64 44H52Z"}, {LINE, YELLOW, "M14 34L4 42L14 50L4 58M86 34L96 42L86 50L96 58"}}},
    {"bigbarrel", {{INK, DARK, "M34 18H92V80H34Z"}, {INK, BLACK, "M8 50A26 34 0 1 1 60 50A26 34 0 1 1 8 50Z"}, {INK, WHITE, "M20 42H32V58H20Z M38 42H50V58H38Z"}, {FILL, BLACK, "M24 47H30V57H24Z M42 47H48V57H42Z"}, {LINE, 0x7C808C, "M66 26H86"}}},
    {"blunderbuss", {{INK, STEEL, "M2 18L38 34V52L2 68Z"}, {INK, PURPLE, "M36 32H70L98 56L86 74L64 56H36Z"}, {INK, GOLD, "M50 22H62V34H50Z"}, {LINE, 0xD49AF0, "M42 40H66"}}},
    {"ankh", {{INK, BLUE, "M50 4C70 4 74 24 58 42H88V58H58V96H42V58H12V42H42C26 24 30 4 50 4Z M50 17C42 17 44 28 50 36C56 28 58 17 50 17Z"}}},
    // thrown
    {"mine", {{INK, GREEN, "M50 4L62 26L86 14L78 38L98 50L78 62L86 86L62 74L50 96L38 74L14 86L22 62L2 50L22 38L14 14L38 26Z"}, {INK, GOLD, "M32 50A18 18 0 1 1 68 50A18 18 0 1 1 32 50Z"}}},
    {"grenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, ORANGE, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, GREEN, "M12 54H88L70 90H30Z"}, {LINE, 0xFFD08A, "M36 31L25 46"}}},
    {"clockbomb", {{INK, DARK, "M44 2H56V16H44Z"}, {INK, PURPLE, "M10 54A40 40 0 1 1 90 54A40 40 0 1 1 10 54Z"}, {INK, ORANGE, "M26 54A24 24 0 1 1 74 54A24 24 0 1 1 26 54Z"}, {LINE, BLACK, "M50 38V54L62 62"}}},
    {"icestar", {{INK, SKY, "M50 2L60 32L88 16L72 44L98 54L68 62L78 92L50 72L22 92L32 62L2 54L28 44L12 16L40 32Z"}, {FILL, WHITE, "M50 32L58 46L72 50L58 57L50 70L42 57L28 50L42 46Z"}}},
    {"scatter", {{INK, STEEL, "M38 4H62V18H38Z"}, {INK, RED, "M10 54A40 38 0 1 1 90 54A40 38 0 1 1 10 54Z"}, {INK, WHITE, "M50 26L72 50H59V76H41V50H28Z"}}},
    {"barrel", {{INK, WOOD, "M20 10H80C92 34 92 66 80 90H20C8 66 8 34 20 10Z"}, {LINE, 0x5E3410, "M38 14C32 40 32 62 38 86M62 14C68 40 68 62 62 86"}, {INK, STEEL, "M14 24H86V34H14Z M14 66H86V76H14Z"}}},
    {"diamond", {{INK, GOLD, "M50 4L96 50L50 96L4 50Z"}, {INK, BLACK, "M50 28L72 50L50 72L28 50Z"}, {LINE, 0xFFF09A, "M20 48L48 20"}}},
    // buddies' helmets (the plain, black-white and gold ones: hd_icon's, below)
    {"robot", {{INK, STEEL, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {FILL, BLACK, "M50 12.5A38 40 0 0 1 87.5 52V89.5H50Z"}, {INK, WHITE, "M20 48H46V72H20Z"}, {FILL, BLACK, "M28 52H37V69H28Z"}, {INK, RED, "M56 48H80V72H56Z"}, {FILL, YELLOW, "M63 55H73V65H63Z"}, {LINE, STEEL, "M50 10V0"}}},
    {"ninja", {{INK, 0x6A6E78, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, RED, "M9 30L91 30L93 42H7Z"}, {INK, WHITE, "M22 50L46 58V68H26Z M78 50L54 58V68H74Z"}, {FILL, BLACK, "M34 57H43V67H34Z M57 57H66V67H57Z"}}},
    {"medic", {{INK, 0xF4F4F4, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, RED, "M44 13H56V22H65V33H56V42H44V33H35V22H44Z"}, {INK, WHITE, "M16 50H84V76H16Z"}, {FILL, BLACK, "M33 63A6 11 0 1 1 45 63A6 11 0 1 1 33 63Z M55 63A6 11 0 1 1 67 63A6 11 0 1 1 55 63Z"}}},
    // vehicles, their front to the left
    {"tank", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"heavytank", {{INK, DARK, "M2 24H46V38H2Z"}, {INK, ORANGE, "M34 46V22L46 10H74L84 22V46Z"}, {INK, BLACK, "M8 46H94L100 58H2Z"}, TRACK}},
    {"dishtank", {{INK, STEEL, "M12 6C6 26 22 44 44 40Z"}, {LINE, DARK, "M30 26L50 44"}, {INK, 0x7FA03A, "M40 46V32H80V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"twintank", {{INK, STEEL, "M2 16H50V26H2Z M2 32H50V42H2Z"}, {INK, 0x7FA03A, "M42 46V12H82V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"boxtank", {{INK, PURPLE, "M26 6H84V40H26Z"}, {FILL, BLACK, "M33 23A7 7 0 1 1 47 23A7 7 0 1 1 33 23Z M55 23A7 7 0 1 1 69 23A7 7 0 1 1 55 23Z"}, {INK, OLIVE, "M10 42H92L98 58H4Z"}, TRACK}},
    {"skirttank", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M10 46H92L96 60H4Z"}, {INK, GOLD, "M4 60H96C100 74 94 86 84 88H16C6 86 0 74 4 60Z"}, {LINE, 0xFFF09A, "M12 69H86"}}},
    {"walker", {{INK, STEEL, "M2 32H26V44H2Z"}, {INK, DARK, "M30 50L14 72V92H34V80H26L42 58Z M70 50L86 72V92H66V80H74L58 58Z"}, {INK, GOLD, "M18 54A32 40 0 0 1 82 54Z"}, {INK, SKY, "M28 42A22 24 0 0 1 48 22V42Z"}}},
    {"yellowhover", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, GOLD, "M34 46V24L46 14H70L80 26V46Z"}, {INK, 0xD8A810, "M8 46H94L98 62H2Z"}, {INK, DARK, "M6 62H94L82 82H18Z"}, {LINE, SKY, "M22 92H40M60 92H78"}}},
    {"greenhover", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M8 46H94L98 62H2Z"}, {INK, DARK, "M6 62H94L82 82H18Z"}, {LINE, SKY, "M22 92H40M60 92H78"}}},
    {"motorbike", {{INK, DARK, "M2 70A19 19 0 1 1 40 70A19 19 0 1 1 2 70Z M60 70A19 19 0 1 1 98 70A19 19 0 1 1 60 70Z"}, {FILL, STEEL, "M14 70A7 7 0 1 1 28 70A7 7 0 1 1 14 70Z M72 70A7 7 0 1 1 86 70A7 7 0 1 1 72 70Z"}, {LINE, STEEL, "M21 70L32 26H20"}, {INK, OLIVE, "M28 36H56L64 46H90V56L70 66H38Z"}, {INK, DARK, "M58 36H90V46H64Z"}}},
    {"bicycle", {{LINE, STEEL, "M4 68A18 18 0 1 1 40 68A18 18 0 1 1 4 68Z M60 68A18 18 0 1 1 96 68A18 18 0 1 1 60 68Z"}, {LINE, GREEN, "M22 68L36 34H66L50 68H78L64 28M36 34L50 68"}, {LINE, STEEL, "M56 26H74M36 34L32 22H22"}}},
    {"jeep", {{INK, SKY, "M26 42L36 18H46V42Z"}, {INK, DARK, "M60 22H74V42H60Z"}, {INK, OLIVE, "M4 42H96V70H4Z"}, {INK, YELLOW, "M8 48H18V58H8Z"}, {INK, DARK, "M12 74A13 13 0 1 1 38 74A13 13 0 1 1 12 74Z M62 74A13 13 0 1 1 88 74A13 13 0 1 1 62 74Z"}, {FILL, STEEL, "M20 74A5 5 0 1 1 30 74A5 5 0 1 1 20 74Z M70 74A5 5 0 1 1 80 74A5 5 0 1 1 70 74Z"}}},
    {"delta", {{INK, OLIVE, "M50 4L96 84L62 76L50 92L38 76L4 84Z"}, {INK, SKY, "M50 26L58 52H42Z"}, {LINE, 0xC0E688, "M42 34L20 72"}}},
    {"darkdelta", {{INK, DARK, "M50 4L96 84L62 76L50 92L38 76L4 84Z"}, {INK, GOLD, "M50 4L62 26H38Z"}, {INK, SKY, "M50 36L58 58H42Z"}}},
    {"saucer", {{INK, SKY, "M28 44A22 26 0 0 1 72 44Z"}, {INK, OLIVE, "M2 56C10 38 90 38 98 56C90 78 10 78 2 56Z"}, {FILL, YELLOW, "M18 57A5 5 0 1 1 28 57A5 5 0 1 1 18 57Z M45 62A5 5 0 1 1 55 62A5 5 0 1 1 45 62Z M72 57A5 5 0 1 1 82 57A5 5 0 1 1 72 57Z"}}},
    {"plane", {{INK, OLIVE, "M44 14C46 4 54 4 56 14V34L98 48V62L56 58V78L70 88V96H30V88L44 78V58L2 62V48L44 34Z"}, {INK, SKY, "M45 24H55V38H45Z"}, {LINE, STEEL, "M34 6H66"}}},
    {"helicopter", {{LINE, STEEL, "M4 14H82M42 14V30"}, {INK, OLIVE, "M62 42L94 36V24H100V54H94L70 58Z"}, {INK, OLIVE, "M8 58C8 38 24 28 44 28C62 28 74 40 74 58C74 74 56 78 40 78C22 78 8 74 8 58Z"}, {INK, SKY, "M12 54C14 40 26 34 36 34V54Z"}, {LINE, STEEL, "M18 90H68M30 80V88M54 80V88"}}},
    {"jet", {{INK, OLIVE, "M50 2L60 34L96 66V76L60 68L64 88L50 96L36 88L40 68L4 76V66L40 34Z"}, {INK, SKY, "M50 20L55 40H45Z"}, {INK, ORANGE, "M42 88H58L50 100Z"}}},
    {"darkjet", {{INK, DARK, "M50 2L60 34L96 66V76L60 68L64 88L50 96L36 88L40 68L4 76V66L40 34Z"}, {INK, ORANGE, "M50 20L55 40H45Z"}, {INK, ORANGE, "M4 66L22 50V72L4 76Z M96 66L78 50V72L96 76Z"}}},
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
    {122, "flamegun", true, 0xDA67E665}, {122, "flamegun", false, 0}, {123, "firering", true, 0x854E4EFC}, {123, "firering", false, 0},
    {127, "redfourpack", true, 0x4CB56C2B}, {127, "redfourpack", false, 0}, {153, "tank", false, 0x1410EAB6}, {153, "heavytank", false, 0},
    {28, "@buddy", false, 0}, {100, "@buddy", false, 0}, {104, "@buddy", false, 0}, {29, "@buddy", false, 0}, {98, "@buddy", false, 0},
    {110, "@buddy", false, 0}, {30, "@super", false, 0}, {94, "@super", false, 0}, {106, "@super", false, 0},
    {35, "@gold", false, 0}, {97, "@gold", false, 0}, {109, "@gold", false, 0},
    {33, "robot", false, 0}, {44, "robot", false, 0}, {96, "robot", false, 0}, {108, "robot", false, 0},
    {32, "ninja", false, 0}, {82, "ninja", false, 0}, {95, "ninja", false, 0}, {107, "ninja", false, 0},
    {34, "medic", false, 0}, {99, "medic", false, 0}, {105, "medic", false, 0},
    {43, "gatling", false, 0}, {117, "gatling", true, 0}, {37, "shotgun", false, 0}, {47, "flamegun", false, 0}, {38, "uzi", false, 0},
    {40, "bazooka", false, 0}, {42, "rocket", false, 0}, {136, "rocket", true, 0}, {46, "firering", false, 0}, {56, "icegun", false, 0},
    {57, "fourpack", false, 0}, {135, "fourpack", true, 0}, {58, "lightning", false, 0}, {132, "lightning", true, 0}, {60, "orbgun", false, 0},
    {52, "laser", false, 0}, {142, "laser", true, 0}, {53, "pulse", false, 0}, {140, "pulse", true, 0}, {59, "battery", false, 0},
    {139, "battery", true, 0}, {61, "bigbarrel", false, 0}, {41, "blunderbuss", false, 0}, {118, "redrocket", false, 0}, {126, "redfourpack", false, 0},
    {120, "mine", false, 0}, {121, "mine", false, 0}, {137, "mine", false, 0}, {138, "mine", false, 0}, {39, "grenade", false, 0},
    {113, "grenade", true, 0}, {48, "clockbomb", false, 0}, {116, "clockbomb", true, 0}, {129, "icestar", false, 0}, {130, "icestar", false, 0},
    {133, "scatter", false, 0}, {134, "scatter", false, 0}, {54, "barrel", false, 0}, {124, "diamond", false, 0},
    {2, "tank", false, 0}, {3, "tank", false, 0}, {4, "tank", false, 0}, {5, "tank", false, 0}, {86, "tank", false, 0}, {144, "tank", false, 0},
    {171, "tank", false, 0}, {172, "tank", false, 0}, {159, "tank", false, 0}, {166, "tank", false, 0}, {14, "dishtank", false, 0},
    {18, "skirttank", false, 0}, {26, "walker", false, 0}, {179, "walker", false, 0}, {162, "yellowhover", false, 0}, {165, "greenhover", false, 0},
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
    if (toy == 91) { // two pictures, two names
        if (sprite && !strncmp(sprite, "ANKH", 4)) return hd_picture(p, "ankh", x, y, size);
        hd_icon(p, HD_BUDDY, x, y, size, team);
        return true;
    }
    for (const Toy& t : k_toys) {
        if (t.id != toy || (t.crc && t.crc != crc)) continue;
        if (t.pic[0] != '@') return hd_picture(p, t.pic, x, y, size, t.mega);
        hd_icon(p, t.pic[1] == 'b' ? HD_BUDDY : HD_SUPER_BUDDY, x, y, size, t.pic[1] == 'g' ? 7 : team);
        return true;
    }
    return false;
}
