// hd_items.cpp - the port's own pictures of the toys (what the crates make: weapons,
// buddies, vehicles, power-ups), in the build boxes, in the pods and in the launcher's choice of toys. A toy is known by the
// game's toy id. Drawn in a square of 100 as SVG paths, in plain
// colours inside black ink like the other icons (hud_hd.cpp); an upgraded version has the same picture in a white rim.
#include "hud_hd.h"
#include "game/battle/items/powerup_set.h"
#include "game/battle/weapons/weapon_set.h"
#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

namespace {

enum Way : u8 { INK, FILL, LINE }; // a shape in ink, one without, a line of 6 units
struct Layer { Way way; u32 colour; const char* d; };
const int LAYERS = 9;
struct Picture { const char* name; Layer l[LAYERS]; };

const u32 BLACK = 0x26282C, STEEL = 0xB9BFC7, WHITE = 0xFFFFFF, GOLD = 0xF6C81C, RED = 0xDC2A20, BLUE = 0x2F6CC4, NAVY = 0x2B34A8, GREEN = 0x3AA82C,
          ORANGE = 0xEE8A1C, PURPLE = 0x8A3CC0, WOOD = 0xB0702A, OLIVE = 0x6B9A2E, DARK = 0x3A3D42, SKY = 0x8CD4F6, YELLOW = 0xFFE24A;

#define TRACK {INK, DARK, "M10 58H92A13 13 0 0 1 92 84H10A13 13 0 0 1 10 58Z"}, {FILL, STEEL, "M12 71A6 6 0 1 1 24 71A6 6 0 1 1 12 71Z M34 71A6 6 0 1 1 46 71A6 6 0 1 1 34 71Z M56 71A6 6 0 1 1 68 71A6 6 0 1 1 56 71Z M78 71A6 6 0 1 1 90 71A6 6 0 1 1 78 71Z"}

// What some tanks stand on: a skirt with air under it, or half a track with a ski before it. The track is lower at its front
#define SKIRT {INK, GOLD, "M4 60H96C100 74 94 86 84 88H16C6 86 0 74 4 60Z"}, {LINE, 0xFFF09A, "M12 69H86"}
#define SKI {LINE, STEEL, "M20 58V80"}, {INK, 0x7FA03A, "M0 72L10 80H38V90H8L0 82Z"}
#define DARK_SKI {LINE, STEEL, "M20 58V80"}, {INK, ORANGE, "M0 72L10 80H38V90H8L0 82Z"}
#define HALF_TRACK {INK, DARK, "M50 60H90A13 13 0 0 1 90 86H56A13 13 0 0 1 50 60Z"}, {FILL, STEEL, "M50 74A5 5 0 1 1 60 74A5 5 0 1 1 50 74Z M66 73A5 5 0 1 1 76 73A5 5 0 1 1 66 73Z M82 73A5 5 0 1 1 92 73A5 5 0 1 1 82 73Z"}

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
    {"supershotgun", {{INK, STEEL, "M2 20H60V34H2Z M2 38H60V52H2Z"}, {INK, RED, "M52 24H76L98 44V68L80 60H52Z"}, {INK, DARK, "M56 60H70L74 80H60Z"}, {INK, GOLD, "M20 17H30V55H20Z"}}},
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
    {"lasereyes", {{INK, 0xF07AA0, "M42 50H58L68 97H32Z"}, {INK, WHITE, "M4 40C24 8 76 8 96 40C76 72 24 72 4 40Z"}, {INK, RED, "M34 40A16 16 0 1 1 66 40A16 16 0 1 1 34 40Z"}, {FILL, BLACK, "M43 40A7 7 0 1 1 57 40A7 7 0 1 1 43 40Z"}}},
    // thrown
    {"landmine", {{INK, DARK, "M4 66C4 50 24 42 50 42C76 42 96 50 96 66C96 82 76 90 50 90C24 90 4 82 4 66Z"}, {FILL, BLUE, "M8 70C16 82 34 86 50 86C66 86 84 82 92 70C88 74 70 79 50 79C30 79 12 74 8 70Z"}, {INK, GOLD, "M16 56L20 38H32L34 52Z M84 56L80 38H68L66 52Z"}, {INK, STEEL, "M30 60C30 50 70 50 70 60C70 70 30 70 30 60Z"}, {INK, RED, "M38 58V38A12 14 0 0 1 62 38V58Z"}, {LINE, 0xFF9A76, "M45 50V38"}}},
    {"mine", {{INK, GREEN, "M10 10L50 30L90 10L70 50L90 90L50 70L10 90L30 50Z"}, {FILL, YELLOW, "M14.5 14.5L36 25L25 36Z M85.5 14.5L75 36L64 25Z M85.5 85.5L64 75L75 64Z M14.5 85.5L25 64L36 75Z M41 50A9 9 0 1 1 59 50A9 9 0 1 1 41 50Z"}}},
    {"grenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, ORANGE, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, GREEN, "M12 54H88L70 90H30Z"}, {LINE, 0xFFD08A, "M36 31L25 46"}}},
    {"firegrenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, RED, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, ORANGE, "M50 28C58 42 70 48 70 62C70 86 30 86 30 62C30 48 42 42 50 28Z"}, {FILL, YELLOW, "M50 48C56 57 61 61 61 67C61 78 39 78 39 67C39 61 44 57 50 48Z"}}},
    {"boltgrenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, BLUE, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, YELLOW, "M58 28L30 60H46L40 84L70 50H54Z"}}},
    {"icegrenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, SKY, "M34 22H66L88 52L70 90H30L12 52Z"}, {LINE, WHITE, "M50 34V80M30 45L70 69M70 45L30 69"}}},
    {"clustergrenade", {{INK, 0xE8EAD8, "M38 6H62V24H38Z"}, {INK, DARK, "M34 22H66L88 52L70 90H30L12 52Z"}, {INK, YELLOW, "M40 40A10 10 0 1 1 60 40A10 10 0 1 1 40 40Z M26 64A10 10 0 1 1 46 64A10 10 0 1 1 26 64Z M54 64A10 10 0 1 1 74 64A10 10 0 1 1 54 64Z"}}},
    {"clockbomb", {{INK, DARK, "M44 2H56V16H44Z"}, {INK, PURPLE, "M10 54A40 40 0 1 1 90 54A40 40 0 1 1 10 54Z"}, {INK, ORANGE, "M26 54A24 24 0 1 1 74 54A24 24 0 1 1 26 54Z"}, {LINE, BLACK, "M50 38V54L62 62"}}},
    {"scatter", {{INK, GOLD, "M14 80H86V96H14Z"}, {INK, RED, "M24 14A26 9 0 0 1 76 14V82H24Z"}, {FILL, WHITE, "M50 22L70 44H58V72H42V44H30Z"}}},
    {"barrel", {{INK, GOLD, "M20 6H80C92 32 92 68 80 94H20C8 68 8 32 20 6Z"}, {FILL, ORANGE, "M36 8.5H50V91.5H36C30 66 30 34 36 8.5Z M64 8.5H79C89 34 89 66 79 91.5H64C70 66 70 34 64 8.5Z"}, {INK, YELLOW, "M14 18H86V28H14Z M14 72H86V82H14Z"}}},
    // buddies' helmets (those in the team's colour: hd_icon's, with what draw_buddy puts on them)
    {"robot", {{INK, STEEL, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {FILL, BLACK, "M50 12.5A38 40 0 0 1 87.5 52V89.5H50Z"}, {INK, WHITE, "M20 48H46V72H20Z"}, {FILL, BLACK, "M28 52H37V69H28Z"}, {INK, RED, "M56 48H80V72H56Z"}, {FILL, YELLOW, "M63 55H73V65H63Z"}, {LINE, STEEL, "M50 10V0"}}},
    {"ninja", {{INK, 0x7C808C, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, BLACK, "M16 50H84V66H16Z"}, {FILL, WHITE, "M26 54L44 58V63H28Z M74 54L56 58V63H72Z"}, {LINE, 0xC4C6CC, "M22 42A28 26 0 0 1 42 20"}}},
    {"medic", {{INK, 0xF4F4F4, "M10 92V52A40 42 0 0 1 90 52V92Z"}, {INK, RED, "M44 13H56V22H65V33H56V42H44V33H35V22H44Z"}, {INK, WHITE, "M16 50H84V76H16Z"}, {FILL, BLACK, "M33 63A6 11 0 1 1 45 63A6 11 0 1 1 33 63Z M55 63A6 11 0 1 1 67 63A6 11 0 1 1 55 63Z"}}},
    // vehicles, their front to the left
    {"tank", {{INK, STEEL, "M2 26H46V38H2Z"}, {INK, 0x7FA03A, "M34 46V24L46 14H70L80 26V46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"heavytank", {{INK, DARK, "M2 24H46V38H2Z"}, {INK, ORANGE, "M34 46V22L46 10H74L84 22V46Z"}, {INK, BLACK, "M8 46H94L100 58H2Z"}, TRACK}},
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
    // tanks of the story and of the players' own maps. A barrel's end tells what it fires: square a shell, wide a rocket, round a flame
    {"tyranttank", {{INK, STEEL, "M12 27H50V36H12Z"}, {INK, 0x7FA03A, "M8 20H16L22 26V37L16 43H8L2 37V26Z M42 46L50 26H80L88 46Z"}, {INK, OLIVE, "M10 46H92L98 58H4Z"}, TRACK}},
    {"killertank", {{INK, STEEL, "M72 26L68 4H77L82 26Z M84 26L89 4H98L94 26Z M18 27H46V37H18Z"}, {INK, 0x7FA03A, "M4 21H20V43H4Z M38 46V26L46 18H90V46Z"}, {INK, OLIVE, "M8 46H94L100 58H2Z"}, TRACK}},
    {"killerflame", {{INK, STEEL, "M72 26L68 4H77L82 26Z M84 26L89 4H98L94 26Z M26 27H46V37H26Z"}, {INK, 0x7FA03A, "M2 32A13 13 0 1 1 28 32A13 13 0 1 1 2 32Z M38 46V26L46 18H90V46Z"}, {INK, OLIVE, "M8 46H94L100 58H2Z"}, TRACK}},
    {"killerrocket", {{INK, STEEL, "M72 26L68 4H77L82 26Z M84 26L89 4H98L94 26Z"}, {INK, 0x7FA03A, "M4 15H40V41H4Z M38 46V26L46 18H90V46Z"}, {FILL, BLACK, "M6.5 19H13V37H6.5Z"}, {INK, OLIVE, "M8 46H94L100 58H2Z"}, TRACK}},
    {"supertank", {{INK, 0x7FA03A, "M72 24V2H86V24Z"}, {INK, STEEL, "M18 25H46V37H18Z"}, {INK, 0x7FA03A, "M4 19H20V43H4Z M36 46V24L44 16H92V46Z"}, {INK, OLIVE, "M4 46H96L100 60H0Z"}, TRACK, {LINE, 0xC0E688, "M48 25H64"}}},
    {"superhover", {{INK, STEEL, "M18 27H48V37H18Z"}, {INK, 0x7FA03A, "M4 21H20V43H4Z M40 42V26L48 16H76L84 26V42Z"}, {INK, OLIVE, "M14 40H90L94 60H6Z"}, SKIRT}},
    {"hoverflame", {{INK, STEEL, "M26 25H48V35H26Z"}, {INK, 0x7FA03A, "M2 30A13 13 0 1 1 28 30A13 13 0 1 1 2 30Z M42 42V20H76V42Z"}, {INK, OLIVE, "M14 40H90L94 60H6Z"}, SKIRT}},
    {"hoverrocket", {{INK, 0x7FA03A, "M4 13H44V37H4Z M42 42V20H76V42Z"}, {FILL, BLACK, "M6.5 17H13V33H6.5Z"}, {INK, OLIVE, "M14 40H90L94 60H6Z"}, SKIRT}},
    {"tandemtank", {{INK, STEEL, "M22 32H46V41H22Z"}, {INK, 0x7FA03A, "M10 27H24V46H10Z M40 48V28L46 22H64V48Z M66 48V34H84V48Z"}, {INK, OLIVE, "M14 48H88L94 58H8Z"}, TRACK}},
    {"tandemrocket", {{INK, STEEL, "M26 29H46V41H26Z"}, {INK, 0x7FA03A, "M4 23H30V46H4Z M40 48V28L46 22H64V48Z M66 48V34H84V48Z"}, {FILL, BLACK, "M6.5 27H13V42H6.5Z"}, {INK, OLIVE, "M14 48H88L94 58H8Z"}, TRACK}},
    {"tandemgatling", {{INK, STEEL, "M2 18H42V25H2Z M2 28H42V35H2Z M2 38H42V45H2Z M12 15H20V48H12Z"}, {INK, 0x7FA03A, "M40 48V28L46 22H64V48Z M66 48V34H84V48Z"}, {INK, OLIVE, "M14 48H88L94 58H8Z"}, TRACK}},
    {"gatlingtank", {{INK, STEEL, "M2 14H42V22H2Z M2 25H42V33H2Z M2 36H42V44H2Z M14 11H22V47H14Z"}, {INK, 0x7FA03A, "M38 46V16H78V46Z"}, {INK, OLIVE, "M14 46H88L94 58H8Z"}, TRACK}},
    {"icetank", {{INK, STEEL, "M18 24H48V33H18Z"}, {INK, 0x7FA03A, "M2 18H20V39H2Z M42 46V24L48 16H76L82 46Z"}, {INK, OLIVE, "M10 44H92L98 58H4Z"}, SKI, HALF_TRACK}},
    {"icerocket", {{INK, 0x7FA03A, "M4 12H44V38H4Z M44 46V20H78V46Z"}, {FILL, BLACK, "M6.5 16H13V34H6.5Z"}, {INK, OLIVE, "M10 44H92L98 58H4Z"}, SKI, HALF_TRACK}},
    {"iceflame", {{INK, STEEL, "M26 23H48V33H26Z"}, {INK, 0x7FA03A, "M2 28A13 13 0 1 1 28 28A13 13 0 1 1 2 28Z M42 46V18H78V46Z"}, {INK, OLIVE, "M10 44H92L98 58H4Z"}, SKI, HALF_TRACK}},
    {"stealthice", {{INK, STEEL, "M14 26H50V35H14Z"}, {INK, ORANGE, "M2 21H16V40H2Z"}, {INK, DARK, "M44 46L52 18H84V46Z M6 46H88L99 34L94 60H4Z"}, {FILL, ORANGE, "M58 24H78V32H56Z"}, DARK_SKI, HALF_TRACK}},
    {"stealthiceflame", {{INK, STEEL, "M26 26H50V35H26Z"}, {INK, DARK, "M2 30A13 13 0 1 1 28 30A13 13 0 1 1 2 30Z M44 46L52 18H84V46Z M6 46H88L99 34L94 60H4Z"}, {FILL, ORANGE, "M12 19.5H18V40.5H12Z M58 24H78V32H56Z"}, DARK_SKI, HALF_TRACK}},
    {"stealthflame", {{INK, STEEL, "M26 26H50V35H26Z"}, {INK, DARK, "M2 30A13 13 0 1 1 28 30A13 13 0 1 1 2 30Z M42 48V20H82V38Z M8 62L88 26L99 38L70 84H16Z"}, {FILL, ORANGE, "M12 19.5H18V40.5H12Z M22 66L80 41L62 74H24Z"}}},
    {"stealthrocket", {{INK, DARK, "M4 14H46V40H4Z M42 48V20H82V38Z M8 62L88 26L99 38L70 84H16Z"}, {FILL, ORANGE, "M7 18H14V36H7Z M22 66L80 41L62 74H24Z"}}},
    {"stealthgatling", {{INK, STEEL, "M2 14H42V22H2Z M2 25H42V33H2Z M2 36H42V44H2Z M14 11H22V47H14Z"}, {INK, DARK, "M40 48V18H82V38Z M8 62L88 26L99 38L70 84H16Z"}, {FILL, ORANGE, "M22 66L80 41L62 74H24Z"}}},
    {"rocketlorry", {{INK, STEEL, "M30 40L38 8L98 24L92 46Z"}, {FILL, DARK, "M41 13L47 14.5L43 32L37 31Z"}, {INK, OLIVE, "M4 70V46L12 34H30V52H97V70Z"}, {INK, SKY, "M9 50L15 39H25V50Z"}, {INK, DARK, "M8 74A13 13 0 1 1 34 74A13 13 0 1 1 8 74Z M66 74A13 13 0 1 1 92 74A13 13 0 1 1 66 74Z"}, {FILL, STEEL, "M16 74A5 5 0 1 1 26 74A5 5 0 1 1 16 74Z M74 74A5 5 0 1 1 84 74A5 5 0 1 1 74 74Z"}}},
    // what goes on snow, on the moon and beyond
    {"snowmobile", {{INK, DARK, "M42 66H86A11 11 0 0 1 86 88H42A11 11 0 0 1 42 66Z"}, {INK, OLIVE, "M8 64L30 38H46L56 50H92V66H12Z"}, {INK, SKY, "M26 40L38 20H46L44 40Z"}, {INK, DARK, "M56 42H90V52H56Z"}, {LINE, STEEL, "M20 66V84M4 78L10 86H40"}, {FILL, STEEL, "M45 77A4 4 0 1 1 53 77A4 4 0 1 1 45 77Z M60 77A4 4 0 1 1 68 77A4 4 0 1 1 60 77Z M75 77A4 4 0 1 1 83 77A4 4 0 1 1 75 77Z"}}},
    {"snowbike", {{LINE, STEEL, "M60 68A18 18 0 1 1 96 68A18 18 0 1 1 60 68Z"}, {LINE, GREEN, "M20 76L36 34H66L50 68H78L64 28M36 34L50 68"}, {LINE, STEEL, "M56 26H74M36 34L32 22H22"}, {INK, SKY, "M2 72L10 78H44V88H8L0 78Z"}}},
    {"laserbike", {{INK, DARK, "M2 70A19 19 0 1 1 40 70A19 19 0 1 1 2 70Z M60 70A19 19 0 1 1 98 70A19 19 0 1 1 60 70Z"}, {FILL, SKY, "M14 70A7 7 0 1 1 28 70A7 7 0 1 1 14 70Z M72 70A7 7 0 1 1 86 70A7 7 0 1 1 72 70Z"}, {INK, PURPLE, "M14 52L36 28H60L68 40H94L88 56L70 66H38Z"}, {INK, 0xF07AF0, "M0 34H24V44H0Z"}, {INK, SKY, "M34 30L44 16H56L58 30Z"}}},
    {"spacerocket", {{INK, RED, "M32 60L12 82V94L34 84Z M68 60L88 82V94L66 84Z"}, {INK, ORANGE, "M38 82H62L50 99Z"}, {INK, 0xE8EAEE, "M50 2C70 20 72 54 66 84H34C28 54 30 20 50 2Z"}, {FILL, RED, "M50 5.5C58 13 63 22 65 31H35C37 22 42 13 50 5.5Z"}, {INK, SKY, "M40 48A10 10 0 1 1 60 48A10 10 0 1 1 40 48Z"}}},
    {"icesaucer", {{INK, SKY, "M26 48A24 26 0 0 1 74 48Z"}, {INK, 0x3A78CF, "M4 46H96A46 34 0 0 1 4 46Z"}, {LINE, WHITE, "M18 56H74M36 38A14 14 0 0 1 46 29"}, {FILL, WHITE, "M28 82L34 74L40 82L34 97Z M46 86L51 78L56 86L51 99Z M62 82L68 74L74 82L68 95Z"}}},
    {"moonbuggy", {{LINE, STEEL, "M76 40V10"}, {INK, RED, "M76 8L96 15L76 22Z"}, {INK, DARK, "M40 26H54V52H40Z"}, {INK, 0xE8EAEE, "M4 48H30L36 40H66L72 48H97V64H4Z"}, {INK, GOLD, "M10 74A14 14 0 1 1 38 74A14 14 0 1 1 10 74Z M62 74A14 14 0 1 1 90 74A14 14 0 1 1 62 74Z"}, {FILL, DARK, "M18 74A6 6 0 1 1 30 74A6 6 0 1 1 18 74Z M70 74A6 6 0 1 1 82 74A6 6 0 1 1 70 74Z"}}},
    {"golfcart", {{LINE, STEEL, "M24 22V52M80 22V52"}, {INK, WHITE, "M12 10H90V24H12Z"}, {INK, DARK, "M52 38H66V56H52Z"}, {INK, GREEN, "M4 70V54L14 46H34V56H94V70Z"}, {INK, DARK, "M10 76A12 12 0 1 1 34 76A12 12 0 1 1 10 76Z M66 76A12 12 0 1 1 90 76A12 12 0 1 1 66 76Z"}, {FILL, STEEL, "M17 76A5 5 0 1 1 27 76A5 5 0 1 1 17 76Z M73 76A5 5 0 1 1 83 76A5 5 0 1 1 73 76Z"}}},
    {"bus", {{INK, RED, "M4 18H88L98 48V74H4Z"}, {INK, SKY, "M12 28H28V46H12Z M34 28H50V46H34Z M56 28H72V46H56Z M78 28H84L90 46H78Z"}, {INK, DARK, "M14 76A12 12 0 1 1 38 76A12 12 0 1 1 14 76Z M64 76A12 12 0 1 1 88 76A12 12 0 1 1 64 76Z"}, {FILL, STEEL, "M21 76A5 5 0 1 1 31 76A5 5 0 1 1 21 76Z M71 76A5 5 0 1 1 81 76A5 5 0 1 1 71 76Z"}}},
    {"tractor", {{INK, STEEL, "M20 40V16H28V40Z"}, {INK, SKY, "M50 12H84V46H50Z"}, {INK, GREEN, "M6 38H52V44H88V66H6Z"}, {INK, DARK, "M46 68A24 24 0 1 1 94 68A24 24 0 1 1 46 68Z M6 78A14 14 0 1 1 34 78A14 14 0 1 1 6 78Z"}, {FILL, GOLD, "M60 68A10 10 0 1 1 80 68A10 10 0 1 1 60 68Z M14 78A6 6 0 1 1 26 78A6 6 0 1 1 14 78Z"}}},
    // turrets by what they fire; the plain one is that of a shell
    {"gatlingturret", {{INK, STEEL, "M2 24H40V32H2Z M2 36H40V44H2Z M2 48H40V56H2Z M12 21H20V59H12Z M40 66H68V92H40Z"}, {INK, OLIVE, "M26 42A29 29 0 1 1 84 42A29 29 0 1 1 26 42Z"}, {LINE, 0xC0E688, "M50 21A24 24 0 0 1 70 25"}}},
    {"flameturret", {{INK, ORANGE, "M26 34C18 24 12 32 2 22C6 36 -2 42 4 54C12 48 18 56 26 48Z"}, {INK, STEEL, "M22 34H42V50H22Z M40 66H68V92H40Z"}, {INK, OLIVE, "M26 42A29 29 0 1 1 84 42A29 29 0 1 1 26 42Z"}, {LINE, 0xC0E688, "M50 21A24 24 0 0 1 70 25"}}},
    {"rocketturret", {{INK, STEEL, "M40 66H68V92H40Z"}, {INK, PURPLE, "M2 26H60V56H2Z"}, {FILL, GOLD, "M10 28.5H18V53.5H10Z"}, {INK, OLIVE, "M34 42A25 27 0 1 1 84 42A25 27 0 1 1 34 42Z"}, {LINE, 0xC0E688, "M54 24A22 22 0 0 1 70 27"}}},
    {"rayturret", {{INK, 0xF07AF0, "M2 32L14 24V60L2 52Z"}, {INK, STEEL, "M14 36H42V48H14Z M40 66H68V92H40Z"}, {INK, OLIVE, "M26 42A29 29 0 1 1 84 42A29 29 0 1 1 26 42Z"}, {INK, 0xF07AF0, "M46 42A9 9 0 1 1 64 42A9 9 0 1 1 46 42Z"}}},
    {"iceturret", {{INK, WHITE, "M2 42L10 35V25L18 31L27 24V60L18 53L10 59V49Z"}, {INK, SKY, "M24 33H42V51H24Z"}, {INK, STEEL, "M40 66H68V92H40Z"}, {INK, OLIVE, "M26 42A29 29 0 1 1 84 42A29 29 0 1 1 26 42Z"}, {LINE, 0xC0E688, "M50 21A24 24 0 0 1 70 25"}}},
    {"laserturret", {{INK, 0xF07AA0, "M2 37H22V47H2Z M46 4H66V18H46Z"}, {INK, GOLD, "M18 31H42V53H18Z"}, {INK, STEEL, "M40 66H68V92H40Z"}, {INK, OLIVE, "M26 42A29 29 0 1 1 84 42A29 29 0 1 1 26 42Z"}, {LINE, 0xC0E688, "M50 21A24 24 0 0 1 70 25"}}},
    {"fourpackturret", {{INK, STEEL, "M40 66H68V92H40Z"}, {INK, PURPLE, "M2 14H60V40H2Z M2 44H60V70H2Z"}, {FILL, GOLD, "M10 16.5H18V37.5H10Z M10 46.5H18V67.5H10Z"}, {INK, OLIVE, "M34 42A25 27 0 1 1 84 42A25 27 0 1 1 34 42Z"}, {LINE, 0xC0E688, "M54 24A22 22 0 0 1 70 27"}}},
    // weapons and buddies no crate gives by itself
    {"longbow", {{LINE, STEEL, "M58 8L58 92"}, {INK, WOOD, "M58 4C20 18 20 82 58 96L62 88C34 74 34 26 62 12Z"}, {INK, STEEL, "M2 50L18 40V46H90V54H18V60Z"}, {INK, RED, "M82 40H96L90 50L96 60H82L76 50Z"}}},
    {"paintgun", {{INK, 0x3A78CF, "M44 26A15 15 0 1 1 74 26V34H44Z"}, {INK, STEEL, "M2 40H40V52H2Z"}, {INK, YELLOW, "M34 34H94V60H34Z"}, {INK, DARK, "M70 60H86V88H70Z"}, {FILL, 0xE040B0, "M6 56A5 7 0 1 1 16 56A5 7 0 1 1 6 56Z"}, {FILL, GREEN, "M20 68A6 8 0 1 1 32 68A6 8 0 1 1 20 68Z"}}},
    {"snowball", {{INK, 0xE4F2FC, "M10 52A40 40 0 1 1 90 52A40 40 0 1 1 10 52Z"}, {FILL, 0xB4D8F2, "M40 88C66 84 78 66 78 42C94 60 82 88 52 89.5C48 89.5 44 89 40 88Z"}, {LINE, WHITE, "M24 46A28 28 0 0 1 44 26"}}},
    {"icedbuddy", {{INK, SKY, "M14 14L30 4H86V80L70 96H14Z"}, {INK, 0xF4C08C, "M28 56A20 20 0 1 1 68 56A20 20 0 1 1 28 56Z"}, {INK, WHITE, "M28 54H46V66H28Z M50 54H68V66H50Z"}, {FILL, BLACK, "M35 57H40V63H35Z M57 57H62V63H57Z"}, {LINE, WHITE, "M22 30V22H36M74 84L80 78"}}},
};
#undef TRACK
#undef SKIRT
#undef SKI
#undef DARK_SKI
#undef HALF_TRACK

// The picture of each toy, by its number (toys.txt says what each is); is_upgrade: in the white rim
struct Toy { s16 id; const char* pic; bool is_upgrade; };
const Toy k_toys[] = {
    // vehicles
    {0, "bicycle", false}, {1, "motorbike", false}, {2, "tank", false}, {3, "gatlingtank", false}, {4, "tandemtank", false},
    {5, "tank", false}, {6, "stealthtank", false}, {7, "killertank", false}, {8, "darkdelta", false}, {9, "jeep", false},
    {10, "supertank", false}, {11, "delta", false}, {12, "tyranttank", false}, {13, "snowmobile", false}, {14, "icetank", false},
    {15, "plane", false}, {16, "saucer", false}, {17, "laserbike", false}, {18, "skirttank", false}, {19, "superhover", false},
    {20, "rocketlorry", false}, {21, "spacerocket", false}, {22, "tandemtank", false}, {23, "stealthtank", false},
    {24, "snowbike", false}, {25, "icesaucer", false}, {26, "walker", false}, {27, "moonbuggy", false}, {85, "golfcart", false},
    {86, "tractor", false}, {144, "stubtank", false}, {145, "tandemgatling", false}, {146, "stealthiceflame", false},
    {147, "stealthrocket", false}, {148, "stealthgatling", false}, {149, "icerocket", false}, {150, "iceflame", false},
    {151, "hoverrocket", false}, {152, "hoverflame", false}, {153, "stealthrocket", false}, {154, "stealthice", false},
    {155, "stealthflame", false}, {156, "icetank", false}, {157, "icerocket", false}, {158, "tandemrocket", false},
    {159, "balltank", false}, {160, "stubtank", false}, {161, "hovertank", false}, {162, "hoverflame", false},
    {163, "purpletank", false}, {164, "stubtank", false}, {165, "balltank", false}, {166, "stubtank", false},
    {167, "balltank", false}, {168, "killerrocket", false}, {169, "killerflame", false}, {170, "boxtank", false},
    {171, "bus", false}, {172, "plane", false}, {173, "darkdelta", true}, {174, "helicopter", false}, {175, "jet", false},
    {176, "darkjet", false}, {177, "heavytank", false}, {179, "walker", true},
    // turrets, those that aim by themselves too
    {87, "turret", false}, {88, "turret", false}, {89, "gatlingturret", false}, {90, "gatlingturret", false},
    {92, "rocketturret", false}, {93, "flameturret", false}, {94, "flameturret", false}, {95, "iceturret", false},
    {96, "iceturret", false}, {97, "laserturret", false}, {98, "laserturret", false}, {99, "fourpackturret", false},
    {100, "fourpackturret", false}, {101, "rayturret", false}, {102, "rayturret", false}, {103, "rocketturret", false},
    // weapons
    {36, "gun", false}, {37, "shotgun", false}, {38, "uzi", false}, {39, "grenade", false}, {40, "bazooka", false},
    {41, "blunderbuss", false}, {42, "rocket", false}, {43, "gatling", false}, {44, "supershotgun", false},
    {45, "longbow", false}, {46, "firering", false}, {47, "flamegun", false}, {48, "clockbomb", false}, {49, "paintgun", false},
    {50, "mine", false}, {51, "raygun", false}, {52, "laser", false}, {53, "pulse", false}, {54, "barrel", false},
    {55, "snowball", false}, {56, "icegun", false}, {57, "fourpack", false}, {58, "lightning", false}, {59, "battery", false},
    {60, "orbgun", false}, {61, "bigbarrel", false}, {82, "lasereyes", false}, {91, "ankh", false}, {112, "uzi", true},
    {113, "grenade", true}, {114, "bazooka", true}, {115, "shotgun", true}, {116, "clockbomb", true}, {117, "gatling", true},
    {118, "redrocket", false}, {119, "redrocket", true}, {120, "firegrenade", false}, {121, "firegrenade", true},
    {122, "flamegun", true}, {123, "firering", true}, {184, "landmine", false}, {124, "clustergrenade", false}, {125, "clustergrenade", true},
    {126, "redfourpack", false}, {127, "redfourpack", true}, {128, "icegun", true}, {129, "icegrenade", false},
    {130, "icegrenade", true}, {131, "orbgun", true}, {132, "lightning", true}, {133, "scatter", false}, {134, "scatter", true},
    {135, "fourpack", true}, {136, "rocket", true}, {137, "boltgrenade", false}, {138, "boltgrenade", true},
    {139, "battery", true}, {140, "pulse", true}, {141, "barrel", true}, {142, "laser", true},
    // buddies
    {28, "@infantry", false}, {29, "@stealthy", false}, {30, "@commando", false}, {31, "@kungfu", false}, {32, "ninja", false},
    {33, "robot", false}, {34, "medic", false}, {35, "@super", false}, {104, "@infantry", true}, {105, "medic", true},
    {106, "@commando", true}, {107, "ninja", true}, {108, "robot", true}, {109, "@super", true}, {110, "@stealthy", true},
    {111, "@kungfu", true}, {143, "icedbuddy", false}, {178, "@infantry", false},
    // power-ups
    {62, "heart", false}, {63, "shell", false}, {64, "starball", false}, {65, "arrows", false}, {66, "balloon", false},
    {67, "shells", false}, {68, "shield", false}, {69, "jetpack", false}, {70, "springs", false}, {71, "eye", false},
    {72, "spanner", false}, {73, "spool", false}, {74, "arrows", false}, {75, "eye", false}, {76, "question", false},
    {77, "question", false}, {78, "question", false}, {79, "question", false}, {80, "question", false}, {81, "question", false},
    {83, "question", false}, {84, "bell", false},
};

const Picture* picture_of(const char* name) {
    for (const Picture& q : k_pics) if (!strcmp(q.name, name)) return &q;
    return nullptr;
}

const std::pair<u32, float> RIM[] = {{0x0D0D0E, 24}, {WHITE, 16}};   // round an upgraded toy, black outside
constexpr float RIM_ROOM = 0.07f;                                    // of the picture's side, at each edge

// A buddy in his team's colour, and what tells his kind
void draw_buddy(VecPic& p, const char* kind, float x, float y, float size, bool is_upgrade, int team) {
    const float room = is_upgrade ? RIM_ROOM * size : 0;
    x += room, y += room, size -= 2 * room;
    const VecAt at{x, y, size / 100};
    if (is_upgrade)
        for (const auto& [colour, wide] : RIM) vec_path(p, "M10 92V52A40 42 0 0 1 90 52V92Z", at, VEC_NONE, colour, wide);
    const bool is_super = !strcmp(kind, "@super");
    hd_icon(p, HD_BUDDY, x, y, size, is_super ? 7 : team);
    if (is_super) vec_path(p, "M50 8L70 26L50 44L30 26Z M50 19L42 26L50 33L58 26Z", at, GOLD, 0x0D0D0E, 5);   // a gold ring
    else if (!strcmp(kind, "@commando")) {                                                                    // a white diamond with a black heart
        vec_path(p, "M50 8L70 26L50 44L30 26Z", at, WHITE, 0x0D0D0E, 5);
        vec_path(p, "M50 19L58 26L50 33L42 26Z", at, BLACK);
    } else if (!strcmp(kind, "@kungfu")) {                                                                    // black hair over a band with a stud
        vec_path(p, "M13.9 34A40 42 0 0 1 86.1 34Z", at, BLACK, 0x0D0D0E, 5);
        vec_path(p, "M45 41.5A5 5 0 1 1 55 41.5A5 5 0 1 1 45 41.5Z", at, GOLD);
    } else if (!strcmp(kind, "@stealthy")) {                                                                  // stripes, and a slit to look through
        vec_path(p, "M30 21L40 13L50 21L60 13L70 21M16 39L27 30L38 39L50 30L62 39L73 30L84 39", at, VEC_NONE, BLACK, 6);
        vec_path(p, "M13 46H87V56H13Z M13 71H87V81H13Z", at, BLACK);
    }
}

} // namespace

bool hd_picture(VecPic& p, const char* name, float x, float y, float size, bool is_upgrade) {
    const Picture* q = picture_of(name);
    if (!q) return false;
    const float room = is_upgrade ? RIM_ROOM : 0;
    const VecAt at{x + room * size, y + room * size, size * (1 - 2 * room) / 100};
    if (is_upgrade)
        for (const auto& [colour, wide] : RIM)
            for (const Layer& l : q->l) if (l.d && l.way != FILL) vec_path(p, l.d, at, VEC_NONE, colour, wide);
    for (const Layer& l : q->l) {
        if (!l.d) break;
        if (l.way == LINE) vec_path(p, l.d, at, VEC_NONE, l.colour, 6);
        else vec_path(p, l.d, at, l.colour, l.way == INK ? 0x0D0D0E : VEC_NONE, 5);
    }
    return true;
}

int hd_better_toy(int toy) {
    for (const Toy& better : k_toys) {
        if (!better.is_upgrade) continue;
        const auto is_its_first = [&better](const Toy& t) { return !t.is_upgrade && !strcmp(t.pic, better.pic); };
        const auto first = std::find_if(std::begin(k_toys), std::end(k_toys), is_its_first);
        if (first != std::end(k_toys) && first->id == toy) return better.id;
    }
    return -1;
}

bool hd_item(VecPic& p, int toy, float x, float y, float size, int team) {
    int side = 0;
    if (const u32* own = weapon_set_toy_picture(toy, side)) {   // the picture a weapon set gives this toy
        vec_image(p, own, side, side, x, y, size, size);
        return true;
    }
    const int its_look = powerup_look(toy);
    for (const Toy& t : k_toys) {
        if (t.id != its_look) continue;
        if (t.pic[0] != '@') return hd_picture(p, t.pic, x, y, size, t.is_upgrade);
        draw_buddy(p, t.pic, x, y, size, t.is_upgrade, team);
        return true;
    }
    return false;
}
