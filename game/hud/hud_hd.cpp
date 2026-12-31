// hud_hd.cpp - the battle HUD drawn in the language of the painted ground and of the HD
// models: plates with a deep line and a thread of light, icons in plain colours inside black ink, a radar in a yellow
// ring as in the 1999 pictures of the PC version, one font (Lilita One) for every number and word. All of it is drawn
// here, nothing comes from the disc; an icon the port has no drawing of is the game's own, scaled smoothly.
// Lengths are in units: 1080 are the picture's height with hud_scale = 100. Drawing only: nothing emulated is written.
#include "hud_hd.h"
#include "game/platform/platform_common.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

float hud_hd_unit(double picture_h) { return (float)(picture_h / 1080 * std::clamp(g_settings.hud_scale, 50, 100) / 100.0); }

namespace {

const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF;

struct Shades { u32 deep, base, light; };
// a team's colour, else nobody's
Shades team_of(int t) {
    if (t == HD_WHITE) return {0x9AA0A8, 0xFFFFFF, 0xFFFFFF};
    if (t == HD_RED) return {0x8A100C, 0xFF2A1E, 0xFFB0A0};
    const team_colours::TeamColour& its = team_colours::of(t);
    return {its.deep, its.base, its.light};
}

struct Pen { // drawings in a square of 100
    VecPic& p;
    VecAt at;
    void ink(const char* d, u32 fill, float w = 5) { vec_path(p, d, at, fill, INK, w); }
    void fill(const char* d, u32 c) { vec_path(p, d, at, c); }
    void line(const char* d, u32 c, float w) { vec_path(p, d, at, VEC_NONE, c, w); }
};

void eyes(VecPic& p, VecAt at, bool dead = false) {
    Pen q{p, at};
    q.ink("M-30 -14L30 -14L30 14L-30 14Z", WHITE, 4);
    if (dead) { q.line("M-18 -7L-5 7M-5 -7L-18 7M5 -7L18 7M18 -7L5 7", INK, 4.5f); return; }
    q.fill("M-17 0A6 11 0 1 1 -5 0A6 11 0 1 1 -17 0Z M5 0A6 11 0 1 1 17 0A6 11 0 1 1 5 0Z", INK);
    q.fill("M-12 0L-20 -8V3Z M10 0L2 -8V3Z", WHITE);
}

// a buddy as a capsule 74 x 128, his team's colour up to `full` of its height, the emptied part dark
void capsule(VecPic& p, float x, float y, float k, const Shades& t, float full, u32 edge = INK) {
    static const char* const BODY = "M0 37A37 37 0 0 1 74 37V91A37 37 0 0 1 0 91Z";
    full = std::clamp(full, 0.f, 1.f);
    const VecAt at{x, y, k};
    const VecClip below{y + 128 * k * (1 - full), 1e9f};
    vec_path(p, BODY, at, 0x1A1D20, VEC_NONE, 0, 0.72f);
    if (full > 0) {
        vec_path(p, BODY, at, t.base, VEC_NONE, 0, 1, below);
        vec_path(p, "M12 92V37A25 25 0 0 1 30 12", at, VEC_NONE, t.light, 6, 1, below);
        vec_path(p, "M62 37V92A25 25 0 0 1 40 117", at, VEC_NONE, t.deep, 6, 1, below);
        // the level, as wide as the capsule is there
        const float v = 128 * (1 - full), end = std::max({0.f, 37 - v, v - 91}), half = std::sqrt(std::max(0.f, 37 * 37 - end * end));
        if (full < 0.99f) vec_rect(p, x + (37 - half) * k, below.y0 - 2 * k, 2 * half * k, 4 * k, 0, INK);
    }
    vec_path(p, BODY, at, VEC_NONE, edge, 5);
    eyes(p, {x + 37 * k, y + 56 * k, 0.92f * k}, full <= 0);
}

Shades greyed(Shades s) {
    auto g = [](u32 c) { const u32 l = ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 15; return l << 16 | l << 8 | l; };
    return {g(s.deep), g(s.base), g(s.light)};
}

void text(VecPic& p, const std::string& s, float x, float y, float size, float u, u32 c = WHITE, float rim = 0.095f) {
    vec_text(p, s, x * u, y * u, size * u, size * u * rim * 2, c, INK);
}

} // namespace

void hd_icon(VecPic& p, HdIcon i, float x, float y, float size, int team) {
    Pen q{p, {x, y, size / 100}};
    switch (i) {
    case HD_HEART:
        q.ink("M50 92L12 52A23 23 0 0 1 50 24A23 23 0 0 1 88 52Z", 0xE23A22);
        q.line("M20 46A16 16 0 0 1 42 27", 0xFF9C7C, 7);
        q.line("M50 82L80 51A14 14 0 0 0 80 38", 0xA31F16, 7);
        break;
    case HD_SHELL:
        q.ink("M28 44A22 34 0 0 1 72 44Z", 0xC9CED6);
        q.ink("M28 42H72V82H28Z", 0xEE7A1C);
        q.ink("M20 80H80V94H20Z", 0xC9CED6);
        q.line("M36 48V76", 0xFFC27A, 7);
        q.line("M65 48V76", 0xB04C0C, 7);
        q.line("M37 38A15 22 0 0 1 46 20", WHITE, 5);
        break;
    case HD_GUN:
        q.ink("M4 34H22V50H4Z", 0xB9BFC7);
        q.ink("M42 58H58V88H42Z", 0xB9BFC7);
        q.ink("M20 24H82V60H20Z", 0x2B34A8);
        q.ink("M82 20H94V64H82Z", 0xB9BFC7);
        q.fill("M32 42L48 29V37H68V47H48V55Z", WHITE);
        break;
    case HD_BAZOOKA:
        q.ink("M6 30H78V66H6Z", 0xDC2A20);
        q.ink("M76 28L94 18V78L76 68Z", 0xF6C81C);
        q.fill("M16 48L34 34V43H58V53H34V62Z", WHITE);
        break;
    case HD_GRENADE:
        q.ink("M38 6H62V24H38Z", 0xE8EAD8);
        q.ink("M34 22H66L88 52L70 90H30L12 52Z", 0xEE8A1C);
        q.fill("M13 53H87L70 88H30Z", 0x3AA82C);
        q.line("M12 53H88", INK, 5);
        q.line("M34 22H66L88 52L70 90H30L12 52Z", INK, 5);
        q.line("M36 30L24 46", 0xFFD08A, 7);
        break;
    case HD_TANK:
        q.ink("M2 26H46V38H2Z", 0xA9B0A0);
        q.ink("M34 46V24L46 14H70L80 26V46Z", 0x7FA03A);
        q.ink("M10 48H92L98 58H4Z", 0x6B8A2E);
        q.ink("M4 58H98L84 86H20Z", 0x33363A);
        q.fill("M23 71A7 7 0 1 1 37 71A7 7 0 1 1 23 71Z M44 71A7 7 0 1 1 58 71A7 7 0 1 1 44 71Z M65 71A7 7 0 1 1 79 71A7 7 0 1 1 65 71Z", 0xB9BFC7);
        break;
    case HD_BUDDY:
    case HD_SUPER_BUDDY: {
        const Shades t = team_of(team);
        q.ink("M10 92V52A40 42 0 0 1 90 52V92Z", t.base);
        q.line("M20 50A30 32 0 0 1 40 22", t.light, 7);
        q.fill("M12.5 82H87.5V89.5H12.5Z", t.deep);
        eyes(p, {x + 0.5f * size, y + 0.62f * size, 0.0112f * size});
        if (i == HD_SUPER_BUDDY) q.ink("M50 14L55 25H66L57 32L61 44L50 36L39 44L43 32L34 25H45Z", 0xF7DC00, 4);
        break;
    }
    case HD_CRATE: // the 1999 crate, a corner towards us
        q.ink("M8 26L46 40V94L12 76Z", 0xCE2C22);
        q.ink("M92 26L46 40V94L88 76Z", 0xA8221C);
        q.ink("M8 26L52 12L92 26L46 40Z", 0xDC3A2C);
        q.ink("M17 42L37 50V78L19 69Z", 0xEEBA1E, 4);
        q.ink("M82 42L56 50V78L80 69Z", 0xC29414, 4);
        q.ink("M28 26L52 18L73 26L47 34Z", 0xFFD03A, 4);
        break;
    case HD_GLOBE:
        q.ink("M8 50A42 42 0 1 1 92 50A42 42 0 1 1 8 50Z", 0x2F86D0);
        vec_path(p, "M18 34L38 14H56L62 28L48 42L52 56L38 68L22 56Z M66 52L84 46L88 58L74 80L62 72Z", q.at, 0x4DB03A, 0x1D5C22, 4);
        break;
    case HD_NO:
        q.ink("M27 34L66 73L73 66L34 27Z", 0xE0281E, 4);
        q.ink("M6 50A44 44 0 1 1 94 50A44 44 0 1 1 6 50Z M20 50A30 30 0 1 1 80 50A30 30 0 1 1 20 50Z", 0xE0281E);
        q.fill("M29 34L66 71L71 66L34 29Z", 0xE0281E);
        break;
    case HD_CAR:
        q.ink("M24 44L34 22H68L80 44Z", 0xBFE4F6);
        q.ink("M6 44H94V70H6Z", 0x5CAE48);
        q.line("M14 51H86", 0xA5E67E, 5);
        q.ink("M16 72A12 12 0 1 1 40 72A12 12 0 1 1 16 72Z M60 72A12 12 0 1 1 84 72A12 12 0 1 1 60 72Z", 0x3A3D42);
        q.fill("M24 72A4 4 0 1 1 32 72A4 4 0 1 1 24 72Z M68 72A4 4 0 1 1 76 72A4 4 0 1 1 68 72Z", 0xC9CED6);
        break;
    case HD_HAMMER:
        q.ink("M43 38H57V94H43Z", 0xB0702A);
        q.ink("M16 12H72L88 26V32H74V42H16Z", 0xC9CED6);
        q.line("M23 20H68", WHITE, 5);
        break;
    case HD_ORDER:
        q.ink("M22 12H78A14 14 0 0 1 92 26V52A14 14 0 0 1 78 66H50L30 88V66H22A14 14 0 0 1 8 52V26A14 14 0 0 1 22 12Z", WHITE);
        q.fill("M44 20H56L54 46H46Z M45 51H55V60H45Z", INK);
        break;
    case HD_CARRY: // a crate's face
        q.ink("M12 12H88V88H12Z", 0xCE2C22);
        q.ink("M31 31H69V69H31Z", 0xEEBA1E);
        break;
    case HD_BASE: {
        const Shades t = team_of(team);
        q.ink("M16 44H84V93H16Z", 0xF0E6CC);
        q.fill("M72 47H81.5V90.5H72Z", 0xC9B88E);
        q.ink("M39 93V68A11 11 0 0 1 61 68V93Z", 0x5E3410, 4);
        q.ink("M50 8L96 50H4Z", t.base);
        q.line("M50 17L23 42", t.light, 6);
        q.line("M22 44.5H79", t.deep, 5);
        break;
    }
    case HD_CROSS:
        q.ink("M36 10H64V36H90V64H64V90H36V64H10V36H36Z", 0xE0281E);
        q.line("M43 18H50M18 43V50", 0xFF9C7C, 5);
        break;
    case HD_LOW_AMMO:
        q.ink("M28 44A22 34 0 0 1 72 44Z", 0xFF8A7A);
        q.ink("M28 42H72V82H28Z", 0xE0281E);
        q.ink("M20 80H80V94H20Z", 0xFF8A7A);
        q.line("M36 48V76", 0xFFB0A0, 7);
        break;
    case HD_TURRET: hd_picture(p, "turret", x, y, size); break;
    case HD_KEY: // the zones: bold, in a white rim, to be read small and on any ground
    case HD_ANKH:
    case HD_BIN:
    case HD_LANTERN: {
        static const char* const ZONE[4] = {
            "M50 8A25 25 0 0 1 64 54V58H84V72H64V78H84V92H38V54A25 25 0 0 1 50 8Z M50 24A9 9 0 1 0 50 42A9 9 0 1 0 50 24Z",
            "M50 8C74 8 78 32 62 46H88V62H59V92H41V62H12V46H38C22 32 26 8 50 8Z M50 22C42 22 44 34 50 41C56 34 58 22 50 22Z",
            "M40 8H60V16H86V30H80L74 92H26L20 30H14V16H40Z",
            "M36 8H64V16H60V24H76V34H72V78H80V92H20V78H28V34H24V24H40V16H36Z"};
        const Shades t = team_of(team);
        const char* d = ZONE[i - HD_KEY];
        q.line(d, INK, 20);
        q.line(d, WHITE, 11);
        q.ink(d, t.base);
        if (i == HD_BIN) { q.line("M20 30H80", INK, 5); q.line("M37 42L40 80M50 42V80M63 42L60 80", INK, 5); }
        if (i == HD_LANTERN) { q.ink("M38 38H62V74H38Z", 0xFFF3B0, 4); q.fill("M50 44C54 52 58 56 58 62A8 8 0 0 1 42 62C42 56 46 52 50 44Z", 0xF08018); }
        break;
    }
    case HD_RUBBISH: // a full bin
        q.ink("M18 42L24 10L36 14L44 42Z", 0xF6D21C, 4);
        q.ink("M34 42L30 22L46 24L54 42Z", 0x2F86D0, 4);
        q.ink("M50 42L44 12L60 8L70 42Z", 0xD8481C, 4);
        q.ink("M58 42L64 20L78 26L82 42Z", 0x3AA82C, 4);
        q.ink("M70 42L78 18L90 22L92 42Z", 0xE8EAEE, 4);
        q.ink("M10 56H90L84 96H16Z", 0x84868E);
        q.line("M28 62L31 90", 0xD6D8E0, 8);
        q.line("M79 62L75 90", 0x5C5E68, 7);
        q.ink("M4 38H96V58H4Z", 0x84868E);
        q.line("M12 46H60", 0xD6D8E0, 6);
        q.ink("M36 67H70V80H36Z", WHITE, 4);
        break;
    case HD_MEDAL:
        q.ink("M20 5H80V34H20Z", 0x1A78D0);
        q.fill("M38 7.5H62V31.5H38Z", WHITE);
        q.ink("M20 38H80V48H20Z", 0xC9CED6);
        q.ink("M4 73A46 22 0 1 1 96 73A46 22 0 1 1 4 73Z", 0xF6D21C);
        q.line("M16 70A36 14 0 0 1 48 58", 0xFFF3A0, 5);
        q.line("M38 88A40 15 0 0 0 84 78", 0xC98A08, 5);
        break;
    case HD_SHIRT:
        q.ink("M36 6L64 6L80 12L97 34L82 48L78 44V94H22V44L18 48L3 34L20 12Z", 0x1A78D0);
        q.ink("M36 6H64L50 26Z", 0xC9CED6, 4);
        for (const VecAt a : {VecAt{31, 34}, VecAt{69, 34}, VecAt{50, 48}, VecAt{33, 64}, VecAt{67, 64}, VecAt{50, 80}})
            vec_path(p, "M0 -10L10 1H4V10H-4V1H-10Z", {x + a.x * size / 100, y + a.y * size / 100, size / 100}, WHITE);
        break;
    case HD_PIG:
    case HD_ORANGE_FACE:
    case HD_WHITE_FACE: {
        const bool pig = i == HD_PIG, orange = i == HD_ORANGE_FACE;
        q.ink("M5 50A45 45 0 1 1 95 50A45 45 0 1 1 5 50Z", pig ? 0xF7A8AC : WHITE);
        if (orange) q.fill("M7.5 50A42.5 42.5 0 0 1 92.5 50C90 68 74 80 50 80C26 80 10 68 7.5 50Z", 0xE8930C);
        q.line("M15 44A36 36 0 0 1 38 16", pig ? 0xFFD8DA : orange ? 0xFFC868 : WHITE, 6);
        q.line("M62 88A40 40 0 0 0 88 62", pig ? 0xD97C86 : 0xC9CED6, 5);
        q.fill("M22 44A10 17 0 1 1 42 44A10 17 0 1 1 22 44Z M58 44A10 17 0 1 1 78 44A10 17 0 1 1 58 44Z", INK);
        q.fill("M32 44L22 33V46Z M68 44L58 33V46Z", WHITE);
        q.fill(pig ? "M32 71A6.5 7 0 1 1 45 71A6.5 7 0 1 1 32 71Z M55 71A6.5 7 0 1 1 68 71A6.5 7 0 1 1 55 71Z"
                   : "M30 69A6.5 4 0 1 1 43 69A6.5 4 0 1 1 30 69Z M57 69A6.5 4 0 1 1 70 69A6.5 4 0 1 1 57 69Z", INK);
        break;
    }
    case HD_ALIEN:
        q.ink("M50 6C78 6 96 20 96 40C96 62 70 94 50 94C30 94 4 62 4 40C4 20 22 6 50 6Z", 0x22C41C);
        q.line("M14 36A34 26 0 0 1 40 15", 0xA8F58C, 6);
        q.fill("M10 30C26 26 40 38 45 52C28 56 12 48 10 30Z M90 30C74 26 60 38 55 52C72 56 88 48 90 30Z", INK);
        q.fill("M17 34C22 33 27 35 30 39L22 42Z M83 34C78 33 73 35 70 39L78 42Z", WHITE);
        q.line("M50 56V80", WHITE, 6);
        break;
    case HD_PENGUIN:
        q.ink("M5 50A45 45 0 1 1 95 50A45 45 0 1 1 5 50Z", 0x3A3D42);
        q.line("M15 44A36 36 0 0 1 38 16", 0x7C808C, 6);
        q.fill("M11 40A19 20 0 1 1 49 40A19 20 0 1 1 11 40Z M51 40A19 20 0 1 1 89 40A19 20 0 1 1 51 40Z", WHITE);
        q.fill("M19 41A12 14 0 1 1 43 41A12 14 0 1 1 19 41Z M57 41A12 14 0 1 1 81 41A12 14 0 1 1 57 41Z", INK);
        q.fill("M31 41L20 31V43Z M69 41L58 31V43Z", WHITE);
        q.ink("M33 56C42 51 58 51 67 56L50 92Z", 0xF6D21C, 4);
        break;
    case HD_SKULL:
        q.ink("M50 5C78 5 95 23 95 46C95 60 88 68 77 73V93H23V73C12 68 5 60 5 46C5 23 22 5 50 5Z", WHITE);
        q.line("M16 42A34 30 0 0 1 40 15", 0xFFFFFF, 6);
        q.line("M88 52A34 30 0 0 1 72 68", 0xC9CED6, 5);
        q.fill("M17 48A14 15 0 1 1 45 48A14 15 0 1 1 17 48Z M55 48A14 15 0 1 1 83 48A14 15 0 1 1 55 48Z M50 58L57 71H43Z", INK);
        q.fill("M27 49A5 5 0 1 1 37 49A5 5 0 1 1 27 49Z M63 49A5 5 0 1 1 73 49A5 5 0 1 1 63 49Z", 0xDE3E20);
        q.line("M37 80V93M50 80V93M63 80V93", INK, 5);
        break;
    case HD_CHECK: q.ink("M16 54L30 40L44 54L74 20L88 34L44 82Z", 0x7CF06A); break;
    default: break;
    }
}

void hd_plate(VecPic& p, float x, float y, float w, float h, float r, float u, HdPlate kind, float alpha) {
    static const Shades k[] = {{0x06140B, 0x143A22, 0x2F7A45}, {0x7A5200, 0xF2B90F, 0xFFEC8A}, {0x1D5C22, 0x3D8F2C, 0x8FD45C}, {0x5C1210, 0xC9302A, 0xF58A6A}};
    const Shades& c = k[kind];
    // painted whole on a sheet of its own, then laid down: one see-through sheet, not three
    static thread_local VecPic s; // hd_words.cpp paints on a thread of its own
    const int X = (int)std::floor(x), Y = (int)std::floor(y);
    s.size((int)std::ceil(x + w) - X, (int)std::ceil(y + h) - Y);
    const float ox = x - X, oy = y - Y;
    vec_rect(s, ox, oy, w, h, r, c.deep);
    vec_rect(s, ox + 4 * u, oy + 4 * u, w - 8 * u, h - 8 * u, r - 4 * u, c.light);
    vec_rect(s, ox + 7 * u, oy + 7 * u, w - 11 * u, h - 11 * u, r - 6 * u, c.base);
    if (alpha < 1)
        for (u32& q : s.px) {
            u32 o = 0;
            for (int b = 0; b < 32; b += 8) o |= (u32)std::lround((q >> b & 255) * alpha) << b;
            q = o;
        }
    vec_paste(p, s, X, Y);
}

void hd_counters(VecPic& p, float u, const HdCounter* c, int n) {
    int rows = 0;
    float tw = 0;
    for (int i = 0; i < n; i++) if (c[i].on) { rows++; tw = std::max(tw, vec_text_width(c[i].text, 74)); }
    p.size(rows ? (int)std::ceil((102 + tw + 10) * u) : 0, (int)std::ceil(rows * 88 * u));
    float y = 0;
    for (int i = 0; i < n; i++) {
        if (!c[i].on) continue;
        if (c[i].icon != HD_NONE) {
            static VecPic pic[HD_ICONS]; // kept: only the number changes
            static int team[HD_ICONS];
            VecPic& q = pic[c[i].icon];
            const int side = (int)std::ceil(84 * u);
            const float z = c[i].pulse;
            if (z != 1) { hd_icon(p, c[i].icon, 42 * (1 - z) * u, (y + 1 + 42 * (1 - z)) * u, 84 * z * u, c[i].team); }
            else {
            if (q.w != side || team[c[i].icon] != c[i].team) { team[c[i].icon] = c[i].team; q.size(side, side); hd_icon(q, c[i].icon, 0, 0, 84 * u, c[i].team); }
            vec_paste(p, q, 0, (int)std::lround((y + 1) * u));
            }
        }
        else if (c[i].game) vec_image(p, c[i].game, 32, 32, 0, y * u, 86 * u, 86 * u);
        text(p, c[i].text, 102, y + 68, 74, u);
        y += 88;
    }
}

void hd_timer(VecPic& p, float u, const std::string& t) {
    p.size((int)std::ceil((vec_text_width(t, 84) + 20) * u), (int)std::ceil(80 * u));
    text(p, t, 10, 69, 84, u);
}

void hd_menu_button(VecPic& p, float u, bool hot) {
    p.size((int)std::ceil(128 * u), (int)std::ceil(54 * u));
    hd_plate(p, 0, 0, 128 * u, 54 * u, 16 * u, u, hot ? PLATE_GOLD : PLATE_NIGHT, hot ? 1 : 0.86f);
    text(p, "MENU", 64 - vec_text_width("MENU", 30) / 2, 38, 30, u);
}

void hd_name(VecPic& p, float u, const std::string& name, u32 colour) {
    p.size((int)std::ceil((vec_text_width(name, 32) + 10) * u), (int)std::ceil(44 * u));
    text(p, name, 5, 32, 32, u, colour);
}

const float LIST_ROW = 51; // the rows of the lists: who plays, the scores

float hd_players_high(int rows) { return 14 + LIST_ROW * (float)rows + 12; }

void hd_players(VecPic& p, float u, const std::vector<HdRow>& rows, bool points) {
    const float SIZE = 30, EDGE = 20, CAPSULE = 42, HEART = 44, SMALL_CAPSULE = 36, MEDAL = 34, BETWEEN = 24;
    // a column is as wide as its widest text, and is not there when no row has one
    struct Column { float at = 0, wide = 0; bool on = false; };
    Column name, health, buddies, score, ping;
    auto fits = [&](Column& c, const std::string& s) { c.on = true, c.wide = std::max(c.wide, vec_text_width(s, SIZE)); };
    for (const HdRow& r : rows) {
        fits(name, r.name);
        if (r.health >= 0) fits(health, std::to_string(r.health));
        if (r.buddies >= 0) fits(buddies, std::to_string(r.buddies));
        if (points) fits(score, std::to_string(r.points));
        if (!r.ping.empty()) fits(ping, r.ping);
    }
    float x = EDGE;
    auto place = [&](Column& c, float picture) { // the picture before a column's text
        if (!c.on) return;
        c.at = x + picture;
        x = c.at + c.wide + BETWEEN;
    };
    place(name, CAPSULE);
    place(health, HEART);
    place(buddies, SMALL_CAPSULE);
    place(score, MEDAL);
    place(ping, 0);
    const float W = x - BETWEEN + EDGE, H = hd_players_high((int)rows.size());
    p.size((int)std::ceil(W * u), (int)std::ceil(H * u));
    hd_plate(p, 0, 0, W * u, H * u, 22 * u, u, PLATE_NIGHT, 0.86f);
    float y = 15;
    for (const HdRow& r : rows) {
        const Shades its = r.out ? greyed(team_of(r.team)) : team_of(r.team);
        const u32 colour = r.out || r.beaten ? 0x9A9AA6 : WHITE;
        auto at_right = [&](const Column& c, const std::string& s, u32 rgb) { text(p, s, c.at + c.wide - vec_text_width(s, SIZE), y + 34, SIZE, u, rgb); };
        if (r.mine) vec_rect(p, 9 * u, (y - 2) * u, (W - 18) * u, (LIST_ROW - 1) * u, 13 * u, WHITE, 0.16f);
        capsule(p, EDGE * u, y * u, 0.36f * u, its, r.beaten ? 0 : 1); // empty, its eyes crossed
        text(p, r.name, name.at, y + 34, SIZE, u, r.name_rgb);
        if (r.health >= 0) {
            hd_icon(p, HD_HEART, (health.at - HEART) * u, (y + 4) * u, 38 * u);
            text(p, std::to_string(r.health), health.at, y + 34, SIZE, u, colour);
        }
        if (r.buddies >= 0) {
            capsule(p, (buddies.at - SMALL_CAPSULE) * u, y * u, 0.36f * u, its, r.beaten ? 0 : 1);
            text(p, std::to_string(r.buddies), buddies.at, y + 34, SIZE, u, colour);
        }
        if (points) hd_icon(p, HD_MEDAL, (score.at - MEDAL - 4) * u, (y + 5) * u, 36 * u);
        if (points) at_right(score, std::to_string(r.points), r.mine ? 0xFFD84A : colour);
        if (!r.ping.empty()) at_right(ping, r.ping, r.ping_rgb);
        y += LIST_ROW;
    }
}

HdPodPlace hd_pod_place(int pod, int pods) {
    const int longest = std::min(pods, HD_PODS_IN_ROW), from_right = pods - 1 - pod;
    return {(float)(longest - 1 - from_right % HD_PODS_IN_ROW) * HD_POD_STEP, (float)(from_right / HD_PODS_IN_ROW) * HD_POD_ROW};
}

float hd_pods_unit(float u, int pods) {
    const float OF_TWO_ROWS = 0.72f;
    return pods > HD_PODS_IN_ROW ? u * OF_TWO_ROWS : u;
}

float hd_pods_high(float u, int pods) {
    const int rows = std::max(1, (pods + HD_PODS_IN_ROW - 1) / HD_PODS_IN_ROW);
    return (float)rows * HD_POD_ROW * hd_pods_unit(u, pods);
}

namespace {

// three rings of smoke going apart, thinner as they go
void pod_puff(VecPic& p, float u, float x, float y, float over) {
    const float t = std::min(over, 1.f), a = 1 - t * 0.8f;
    for (const auto& o : {std::pair<float, float>{-16, -20}, {17, -6}, {-8, 18}})
        vec_circle(p, (x + 37 + o.first * (1 + t * 0.4f)) * u, (y + 67 + o.second * (1 + t * 0.6f)) * u, (20 + 4 * t) * u, 0xF4F4EE, INK, 5 * u, a);
}

void pod(VecPic& p, float u, float x, float y, const HdPod& q) {
    static const Shades FLASH = {0xD8DCE0, 0xFFFFFF, 0xFFFFFF};
    capsule(p, x * u, (y + 3) * u, u, q.hit ? FLASH : team_of(q.team), q.hit ? 1 : q.full, q.hot ? 0xFFD84A : INK);
    if (q.toy.toy >= 0 && hd_item(p, q.toy, (x + 15) * u, (y + 75) * u, 44 * u, q.team)) {}
    else if (q.item != HD_NONE) hd_icon(p, q.item, (x + 15) * u, (y + 75) * u, 44 * u, q.team);
    if (q.badge != HD_NONE) hd_icon(p, q.badge, (x + 33) * u, y * u, 50 * u); // on its shoulder
    if (q.number > 0) hd_number(p, q.number, (x + 16) * u, (y + 22) * u, 15 * u, u, q.chosen); // on the other one
    if (q.steered || q.hot) { // white: who the click would steer
        Pen m{p, {x * u, (y + 3) * u, u}};
        m.ink("M37 136L58 160H16Z", q.steered ? 0xF6C81C : WHITE);
        if (q.steered) m.fill("M37 146L46 156H28Z", 0xE0281E);
    }
}

}  // namespace

void hd_number(VecPic& p, int number, float x, float y, float r, float u, bool chosen) {
    const std::string digits = std::to_string(number);
    const float size = r * (digits.size() > 1 ? 1.25f : 1.5f);
    vec_circle(p, x, y, r, chosen ? 0xF6C81C : INK, chosen ? INK : WHITE, 2.5f * u, chosen ? 1 : 0.9f);
    vec_text(p, digits, x - vec_text_width(digits, size) / 2, y + size * 0.36f, size, 0, chosen ? INK : WHITE);
}

void hd_pods(VecPic& p, float u, const std::vector<HdPod>& pods) {
    const int count = (int)pods.size(), rows = (count + HD_PODS_IN_ROW - 1) / HD_PODS_IN_ROW;
    p.size(count ? (int)std::ceil((HD_POD_STEP * (float)std::min(count, HD_PODS_IN_ROW) + 2) * u) : 0, (int)std::ceil(HD_POD_ROW * (float)std::max(rows, 1) * u));
    for (int i = 0; i < count; i++) {
        const HdPodPlace at = hd_pod_place(i, count);
        if (pods[i].puff >= 0) pod_puff(p, u, at.x + 3, at.y, pods[i].puff);
        else pod(p, u, at.x + 3, at.y, pods[i]);
    }
}

float hd_scores_high(int rows) { return LIST_ROW * (float)rows + 22; }

void hd_scores(VecPic& p, float u, const std::vector<HdScore>& rows) {
    float w = 0;
    for (const HdScore& r : rows) w = std::max(w, vec_text_width(std::to_string(r.score), 40));
    const float W = 66 + w + 20, H = hd_scores_high((int)rows.size());
    p.size(rows.empty() ? 0 : (int)std::ceil(W * u), (int)std::ceil(H * u));
    if (rows.empty()) return;
    hd_plate(p, 0, 0, W * u, H * u, 22 * u, u, PLATE_NIGHT, 0.86f);
    float y = 13;
    for (const HdScore& r : rows) {
        capsule(p, 20 * u, y * u, 0.36f * u, team_of(r.team), 1);
        const std::string t = std::to_string(r.score);
        text(p, t, 66 + w - vec_text_width(t, 40), y + 37, 40, u, r.mine ? 0xFFD84A : WHITE);
        y += LIST_ROW;
    }
}

void hd_radar(VecPic& p, float u, float R, const std::vector<HdBlip>& blips, bool alarm, bool square) {
    const float side = 2 * R + 44, m = side / 2 * u, r = R * u, corner = square ? 26 * u : r;
    // the disc and its ring stay as they are: only what is on them moves
    struct Made { VecPic disc[2], ring; float r = -1, u = -1; };
    static Made kept[2];
    Made& k = kept[square];
    if (r != k.r || u != k.u) {
        k.r = r;
        k.u = u;
        const int n = (int)std::ceil(side * u);
        for (int a = 0; a < 2; a++) {
            VecPic& d = k.disc[a];
            d.size(n, n);
            const u32 grid = a ? 0xFF9A8A : 0x9BE08A;
            vec_rect(d, m - r, m - r, 2 * r, 2 * r, corner, a ? 0xA3120C : 0x071A0E, a ? 0.8f : 0.62f);
            if (!square) vec_circle(d, m, m, r * 0.52f, VEC_NONE, grid, 2.5f * u, 0.28f);
            vec_rect(d, m - r, m - 1.25f * u, 2 * r, 2.5f * u, 0, grid, 0.28f);
            vec_rect(d, m - 1.25f * u, m - r, 2.5f * u, 2 * r, 0, grid, 0.28f);
        }
        k.ring.size(n, n);
        auto band = [&](float off, u32 c, float w) { // a line `off` units outside the rim
            const float q = r + off * u, c0 = square ? corner + off * u : q;
            const std::string rr = std::to_string(c0), len = std::to_string(2 * (q - c0));
            const std::string arc = "a" + rr + " " + rr + " 0 0 1 ";
            const std::string d = "M" + std::to_string(m - q + c0) + " " + std::to_string(m - q) + "h" + len + arc + rr + " " + rr + "v" + len +
                                  arc + "-" + rr + " " + rr + "h-" + len + arc + "-" + rr + " -" + rr + "v-" + len + arc + rr + " -" + rr + "z";
            vec_path(k.ring, d.c_str(), {}, VEC_NONE, c, w * u);
        };
        band(0, INK, 20);
        band(0, 0xF2B90F, 12);
        band(3, 0xFFEC8A, 3.5f);
        band(-4.5f, 0xA87400, 3);
    }
    p = k.disc[alarm];
    auto put = [&](const HdBlip& b) {
        const float x = m + b.x * r, y = m + b.y * r;
        const Shades t = team_of(b.team);
        auto box = [&](float half, u32 c) {
            vec_rect(p, x - (half + 3) * u, y - (half + 3) * u, 2 * (half + 3) * u, 2 * (half + 3) * u, 2 * u, INK);
            vec_rect(p, x - half * u, y - half * u, 2 * half * u, 2 * half * u, 0, c);
        };
        switch (b.kind) {
        case HdBlip::BUDDY:
            vec_circle(p, x, y, 8 * u, t.base, INK, 3.5f * u);
            vec_circle(p, x - 2.5f * u, y - 2.5f * u, 2 * u, t.light);
            break;
        case HdBlip::NEUTRAL: vec_circle(p, x, y, 6 * u, 0xB4B8C0, INK, 3 * u); break;
        case HdBlip::BASE:
        case HdBlip::BASE_LOST: {
            const bool lost = b.kind == HdBlip::BASE_LOST;
            auto dark = [](u32 c) { return (c >> 2) & 0x3F3F3F; };
            vec_rect(p, x - 15 * u, y - 15 * u, 30 * u, 30 * u, 3 * u, INK);
            for (int i = 0; i < 4; i++) vec_rect(p, x + (i & 1 ? 1 : -12) * u, y + (i & 2 ? 1 : -12) * u, 11 * u, 11 * u, 0, lost ? dark(t.base) : t.base);
            if (lost) vec_path(p, "M-9 -9L9 9M9 -9L-9 9", {x, y, u}, VEC_NONE, t.base, 4);
            break;
        }
        case HdBlip::SQUARE: box(6, t.base); break;
        case HdBlip::BALL:
            vec_circle(p, x, y, 9 * u, WHITE, INK, 3.5f * u);
            vec_circle(p, x, y, 3 * u, INK);
            break;
        case HdBlip::TARGET: // a ring with its middle
            vec_circle(p, x, y, 11 * u, VEC_NONE, INK, 9 * u);
            vec_circle(p, x, y, 11 * u, VEC_NONE, t.base, 4 * u);
            vec_circle(p, x, y, 4 * u, t.base, INK, 2.5f * u);
            break;
        default: break;
        }
    };
    // places under animals under buddies under what the battle is about
    for (HdBlip::Kind o : {HdBlip::BASE_LOST, HdBlip::BASE, HdBlip::SQUARE, HdBlip::NEUTRAL, HdBlip::BUDDY, HdBlip::BALL, HdBlip::TARGET})
        for (const HdBlip& b : blips) if (b.kind == o) put(b);
    vec_paste(p, k.ring, 0, 0);
    for (const HdBlip& b : blips)
        if (b.kind == HdBlip::ARROW) {
            const float len = std::max(1e-3f, square ? std::max(std::fabs(b.x), std::fabs(b.y)) : std::hypot(b.x, b.y)), x = b.x / len, y = b.y / len;
            vec_path(p, "M0 -17L15 8H-15Z", {m + x * r, m + y * r, u, std::atan2(x, -y) * 57.29578f}, team_of(b.team).base, INK, 4);
        }
}

void hd_buddy(VecPic& p, float x, float y, float k, int team, bool dim) {
    const Shades t = dim ? greyed(team_of(team)) : team_of(team);
    Pen q{p, {x, y, k}};
    q.ink("M30 142H64V186H12V172C12 156 20 146 30 142Z M110 142H76V186H128V172C128 156 120 146 110 142Z", 0x2A2C32);
    capsule(p, x + 33 * k, y + 4 * k, k, t, 1);
    q.fill("M35.5 92H104.5V103H35.5Z", INK);
    q.ink("M59 89H81V106H59Z", dim ? 0x9A9A9A : 0xF7DC00, 4);
    q.ink("M4 92A17 17 0 1 1 38 92A17 17 0 1 1 4 92Z M102 92A17 17 0 1 1 136 92A17 17 0 1 1 102 92Z", dim ? 0xB4B6BA : WHITE);
}

void hd_boss(VecPic& p, float u, const std::string& word, const std::vector<float>& bosses, const std::vector<float>& others) {
    const float X = 92, W = 292, TALL = 38, SMALL = 22, GAP = 8; // the bars: beside the skull, under the word
    const int across = 4;
    const float small = (W - GAP * (across - 1)) / across, below = 42 + (float)bosses.size() * (TALL + GAP);
    const int rows = ((int)others.size() + across - 1) / across;
    p.size((int)std::ceil((X + W) * u) + 1, (int)std::ceil(std::max(84.f, below + (float)rows * (SMALL + GAP)) * u) + 1);
    hd_icon(p, HD_SKULL, 0, 0, 82 * u);
    text(p, word, X + 4, 31, 36, u, WHITE);
    auto bar = [&](float x, float y, float w, float h, float full) {
        full = std::clamp(full, 0.f, 1.f);
        vec_rect(p, x * u, y * u, w * u, h * u, h * u / 2, INK);
        vec_rect(p, (x + 5) * u, (y + 5) * u, (w - 10) * u, (h - 10) * u, (h - 10) * u / 2, 0x3A1412);
        const float fw = (w - 10) * full;
        if (fw < 1) return;
        vec_rect(p, (x + 5) * u, (y + 5) * u, fw * u, (h - 10) * u, std::min(h - 10, fw) * u / 2, 0xDE3E20);
        if (fw > 24) vec_rect(p, (x + 15) * u, (y + 5 + (h - 10) * .18f) * u, (fw - 20) * u, (h - 10) * .22f * u, (h - 10) * .11f * u, 0xFF9A76);
    };
    for (size_t i = 0; i < bosses.size(); i++) bar(X, 42 + (float)i * (TALL + GAP), W, TALL, bosses[i]);
    for (size_t i = 0; i < others.size(); i++) bar(X + (float)(i % across) * (small + GAP), below + (float)(i / across) * (SMALL + GAP), small, SMALL, others[i]);
}

u32 hd_team_colour(int team) { return team_of(team).base; }
