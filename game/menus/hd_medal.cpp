// hd_medal.cpp - the story's medals as the port's own drawings, in a square of 100: a coin with a
// raised rim and a thread of light at the top left, and on it what the game's medal shows.
#include "game/hud/hud_hd.h"

bool hd_medal(VecPic& p, int n, float x, float y, float size) {
    if (n < 0 || n > 7) return false;
    const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF;
    static const u32 metal[3][4] = {{0x6C727C, 0xB9BFC7, 0xD6DAE0, 0xFFFFFF}, {0xA87408, 0xF2B90F, 0xFFD23C, 0xFFF3B0}, {0x6E3A14, 0xB56A2E, 0xCE8444, 0xF4C294}};
    const u32* m = metal[n == 0 ? 0 : n == 7 ? 2 : 1]; // silver, gold, bronze
    const VecAt at{x, y, size / 100};
    const float k = size / 100, cx = x + 50 * k, cy = y + 50 * k;
    auto ink = [&](const char* d, u32 fill, float w = 3.5f) { vec_path(p, d, at, fill, INK, w); };
    auto fill = [&](const char* d, u32 c) { vec_path(p, d, at, c); };
    vec_circle(p, cx, cy, 46 * k, m[1], INK, 5 * k);
    vec_path(p, "M12 50A38 38 0 0 1 50 12", at, VEC_NONE, m[3], 4);
    vec_path(p, "M88 50A38 38 0 0 1 50 88", at, VEC_NONE, m[0], 4);
    vec_circle(p, cx, cy, 34 * k, m[2], m[0], 3 * k);
    switch (n) {
    case 0: // a buddy's face
        ink("M19 48H81A31 31 0 0 1 19 48Z", WHITE);
        fill("M34 58A6 9 0 1 1 46 58A6 9 0 1 1 34 58Z M54 58A6 9 0 1 1 66 58A6 9 0 1 1 54 58Z", INK);
        fill("M40 58L32 50V61Z M60 58L52 50V61Z", WHITE);
        break;
    case 1: // the same, a spade on the forehead
        ink("M19 48H81A31 31 0 0 1 19 48Z", WHITE);
        fill("M34 60A6 8.5 0 1 1 46 60A6 8.5 0 1 1 34 60Z M54 60A6 8.5 0 1 1 66 60A6 8.5 0 1 1 54 60Z", INK);
        fill("M40 60L32 52V63Z M60 60L52 52V63Z", WHITE);
        fill("M50 18C54 25 62 28 62 35C62 41 55 42 52 38L55 45H45L48 38C45 42 38 41 38 35C38 28 46 25 50 18Z", INK);
        break;
    case 2: // a propeller from the front, its pilot and an arrow from below
        fill("M50 52L20 42V62Z M50 52L80 42V62Z", INK);
        vec_circle(p, cx, y + 52 * k, 14 * k, m[2], INK, 3 * k);
        ink("M50 56L64 74H57V95H43V74H36Z", WHITE);
        vec_circle(p, cx, y + 52 * k, 6 * k, INK);
        fill("M38 36V30A12 12 0 0 1 62 30V36Z", INK);
        fill("M41 28H48V34H41Z M52 28H59V34H52Z", WHITE);
        break;
    case 3: // a monster
        fill("M22 32L50 44L78 32L76 44C74 56 58 58 50 48C42 58 26 56 24 44Z", INK);
        fill("M30 42L44 48L32 49Z M70 42L56 48L68 49Z", WHITE);
        fill("M28 62H72C70 78 58 82 50 82C42 82 30 78 28 62Z", INK);
        fill("M34 62H45L39.5 74Z M55 62H66L60.5 74Z", WHITE);
        break;
    case 4: // an arrow down onto a helmet
        fill("M22 60A28 26 0 0 1 78 60Z", INK);
        fill("M24 64H76A27 20 0 0 1 24 64Z", INK);
        fill("M30 66L46 71V76C38 77 32 73 30 66Z M70 66L54 71V76C62 77 68 73 70 66Z", WHITE);
        ink("M38 5H62V28H74L50 52L26 28H38Z", WHITE);
        break;
    case 5: // a bolt between two blocks
        fill("M58 18L70 23L80 36L82 48H64L58 38Z M42 82L30 77L20 64L18 52H36L42 62Z", INK);
        ink("M62 6L30 54H47L38 94L70 44H53Z", WHITE);
        break;
    case 6: // a star over the moon
        vec_circle(p, x + 56 * k, y + 38 * k, 15 * k, INK);
        vec_circle(p, x + 68 * k, y + 56 * k, 14 * k, INK);
        vec_circle(p, x + 52 * k, y + 64 * k, 15 * k, INK);
        for (const auto& c : {std::pair<float, float>{26, 42}, {34, 32}, {24, 54}, {32, 48}, {30, 64}, {37, 74}}) vec_circle(p, x + c.first * k, y + c.second * k, 3 * k, INK);
        ink("M58 30L64 46H81L67 56L72 73L58 63L44 73L49 56L35 46H52Z", WHITE);
        break;
    default: // a hole
        ink("M34 34H66V66H34Z", INK);
        fill("M45 45H55V55H45Z", WHITE);
    }
    return true;
}
