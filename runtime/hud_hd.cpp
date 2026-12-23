// hud_hd.cpp - trial of the HD look (TB_HD): the battle HUD drawn in the language of the painted ground and of the HD
// models: plates with a deep line and a thread of light, icons in plain colours inside black ink, a radar in a yellow
// ring as in the 1999 pictures of the PC version, one font (Lilita One) for every number and word. All of it is drawn
// here, nothing comes from the disc; an icon the port has no drawing of is the game's own, scaled smoothly.
// Lengths are in units: 1080 are the picture's height with hud_scale = 100. Drawing only: nothing emulated is written.
#include "hud_hd.h"
#include "platform_common.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

bool hud_hd_on() {
    static const char *dir = getenv("TB_HD"), *hud = getenv("TB_HD_HUD");
    static const bool on = dir && *dir && !(hud && !strcmp(hud, "0"));
    return on && hud_modern_on();
}

float hud_hd_unit(double picture_h) { return (float)(picture_h / 1080 * std::clamp(g_settings.hud_scale, 50, 100) / 100.0); }

namespace {

const u32 INK = 0x0D0D0E, WHITE = 0xFFFFFF;

struct Shades { u32 deep, base, light; };
// a team's colour (team +0: 0 blue, 1 brown, 2 green, 3 grey, 4 orange, 5 pink, 6 purple, 7 red, 8 yellow; else none)
Shades team_of(int t) {
    static const Shades k[9] = {{0x1F55A8, 0x3A78CF, 0x8DBCF2}, {0x5E3410, 0xB0702A, 0xE8AB62}, {0x3E6A22, 0x78B03C, 0xC0E688},
                                {0x43464E, 0x7C808C, 0xBCC0CA}, {0xA04A08, 0xF08018, 0xFFBE78}, {0xA03860, 0xF07AA0, 0xFFC0D4},
                                {0x581A80, 0x963CC8, 0xD49AF0}, {0x96201C, 0xDE3E20, 0xFF9A76}, {0xA07810, 0xEECE1E, 0xFFF09A}};
    return t >= 0 && t < 9 ? k[t] : Shades{0x4A4C52, 0x8A8C94, 0xC4C6CC};
}

struct Pen { // drawings in a square of 100
    VecPic& p;
    VecAt at;
    void ink(const char* d, u32 fill, float w = 5) { vec_path(p, d, at, fill, INK, w); }
    void fill(const char* d, u32 c) { vec_path(p, d, at, c); }
    void line(const char* d, u32 c, float w) { vec_path(p, d, at, VEC_NONE, c, w); }
};

void eyes(VecPic& p, VecAt at) {
    Pen q{p, at};
    q.ink("M-30 -14L30 -14L30 14L-30 14Z", WHITE, 4);
    q.fill("M-17 0A6 11 0 1 1 -5 0A6 11 0 1 1 -17 0Z M5 0A6 11 0 1 1 17 0A6 11 0 1 1 5 0Z", INK);
    q.fill("M-12 0L-20 -8V3Z M10 0L2 -8V3Z", WHITE);
}

// a buddy as a capsule 74 x 128, his team's colour up to `full` of its height, the emptied part dark
void capsule(VecPic& p, float x, float y, float k, const Shades& t, float full) {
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
    vec_path(p, BODY, at, VEC_NONE, INK, 5);
    eyes(p, {x + 37 * k, y + 56 * k, 0.92f * k});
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
    case HD_CHECK: q.ink("M16 54L30 40L44 54L74 20L88 34L44 82Z", 0x7CF06A); break;
    default: break;
    }
}

void hd_plate(VecPic& p, float x, float y, float w, float h, float r, float u, HdPlate kind, float alpha) {
    static const Shades k[] = {{0x06140B, 0x143A22, 0x2F7A45}, {0x7A5200, 0xF2B90F, 0xFFEC8A}, {0x1D5C22, 0x3D8F2C, 0x8FD45C}, {0x5C1210, 0xC9302A, 0xF58A6A}};
    const Shades& c = k[kind];
    // painted whole on a sheet of its own, then laid down: one see-through sheet, not three
    static VecPic s;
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
            static VecPic pic[HD_CHECK + 1]; // kept: only the number changes
            VecPic& q = pic[c[i].icon];
            const int side = (int)std::ceil(84 * u);
            if (q.w != side) { q.size(side, side); hd_icon(q, c[i].icon, 0, 0, 84 * u); }
            vec_paste(p, q, 0, (int)std::lround((y + 1) * u));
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

void hd_players(VecPic& p, float u, const std::vector<HdRow>& rows) {
    float nw = 0, hw = 0, bw = 0, pw = 0;
    for (const HdRow& r : rows) {
        nw = std::max(nw, vec_text_width(r.name, 30));
        if (r.health >= 0) { hw = std::max(hw, vec_text_width(std::to_string(r.health), 30)); bw = std::max(bw, vec_text_width(std::to_string(r.buddies), 30)); }
        pw = std::max(pw, vec_text_width(r.ping, 30));
    }
    // columns: pod, name | heart, health | pod, buddies | ping
    const float xn = 62, xh = xn + nw + 26, xb = xh + 44 + hw + 22, xp = hw > 0 ? xb + 36 + bw + 26 : xh, W = xp + pw + 20, H = 14 + 51 * (float)rows.size() + 12;
    p.size((int)std::ceil(W * u), (int)std::ceil(H * u));
    hd_plate(p, 0, 0, W * u, H * u, 22 * u, u, PLATE_NIGHT, 0.86f);
    float y = 15;
    for (const HdRow& r : rows) {
        const Shades t = r.out ? greyed(team_of(r.team)) : team_of(r.team);
        const u32 c = r.out ? 0x9A9AA6 : WHITE;
        capsule(p, 20 * u, y * u, 0.36f * u, t, 1);
        text(p, r.name, xn, y + 34, 30, u, r.out ? c : r.name_rgb);
        if (r.health >= 0) {
            hd_icon(p, HD_HEART, xh * u, (y + 4) * u, 38 * u);
            text(p, std::to_string(r.health), xh + 44, y + 34, 30, u, c);
            capsule(p, xb * u, y * u, 0.36f * u, t, 1);
            text(p, std::to_string(r.buddies), xb + 36, y + 34, 30, u, c);
        }
        text(p, r.ping, xp + pw - vec_text_width(r.ping, 30), y + 34, 30, u, r.ping_rgb);
        y += 51;
    }
}

void hd_pods(VecPic& p, float u, const std::vector<HdPod>& pods) {
    p.size(pods.empty() ? 0 : (int)std::ceil((92 * (float)pods.size() - 12) * u), (int)std::ceil(168 * u));
    float x = 3;
    for (const HdPod& q : pods) {
        capsule(p, x * u, 3 * u, u, team_of(q.team), q.full);
        if (q.steered) {
            Pen m{p, {x * u, 3 * u, u}};
            m.ink("M37 136L58 160H16Z", 0xF6C81C);
            m.fill("M37 146L46 156H28Z", 0xE0281E);
        }
        x += 92;
    }
}

void hd_radar(VecPic& p, float u, float R, const std::vector<HdBlip>& blips) {
    const float side = 2 * R + 44, c = side / 2;
    const float m = c * u, r = R * u;
    // the disc and its ring stay as they are: only what is on them moves
    static VecPic disc, ring;
    static float made_r = -1, made_u = -1;
    if (r != made_r || u != made_u) {
        made_r = r;
        made_u = u;
        disc.size((int)std::ceil(side * u), (int)std::ceil(side * u));
        ring.size(disc.w, disc.h);
        vec_circle(disc, m, m, r, 0x071A0E, VEC_NONE, 0, 0.62f);
        vec_circle(disc, m, m, r * 0.52f, VEC_NONE, 0x9BE08A, 2.5f * u, 0.28f);
        vec_rect(disc, m - r, m - 1.25f * u, 2 * r, 2.5f * u, 0, 0x9BE08A, 0.28f);
        vec_rect(disc, m - 1.25f * u, m - r, 2.5f * u, 2 * r, 0, 0x9BE08A, 0.28f);
        vec_circle(ring, m, m, r, VEC_NONE, INK, 20 * u);
        vec_circle(ring, m, m, r, VEC_NONE, 0xF2B90F, 12 * u);
        vec_circle(ring, m, m, r + 3 * u, VEC_NONE, 0xFFEC8A, 3.5f * u);
        vec_circle(ring, m, m, r - 4.5f * u, VEC_NONE, 0xA87400, 3 * u);
    }
    p = disc;
    auto dot = [&](const HdBlip& b) {
        const float x = m + b.x * r, y = m + b.y * r;
        const Shades t = team_of(b.team);
        if (b.kind == HdBlip::BUDDY) {
            vec_circle(p, x, y, 8 * u, t.base, INK, 3.5f * u);
            vec_circle(p, x - 2.5f * u, y - 2.5f * u, 2 * u, t.light);
        } else if (b.kind == HdBlip::BASE) {
            vec_rect(p, x - 15 * u, y - 15 * u, 30 * u, 30 * u, 3 * u, INK);
            for (int i = 0; i < 4; i++) vec_rect(p, x + (i & 1 ? 1 : -12) * u, y + (i & 2 ? 1 : -12) * u, 11 * u, 11 * u, 0, t.base);
        } else if (b.kind == HdBlip::CRATE) {
            vec_rect(p, x - 7.5f * u, y - 7.5f * u, 15 * u, 15 * u, 1.5f * u, INK);
            vec_rect(p, x - 4.5f * u, y - 4.5f * u, 9 * u, 9 * u, 0, 0xCE2C22);
            vec_rect(p, x - 2.5f * u, y - 2.5f * u, 5 * u, 5 * u, 0, 0xEEBA1E);
        }
    };
    // bases under crates under buddies
    for (HdBlip::Kind k : {HdBlip::BASE, HdBlip::CRATE, HdBlip::BUDDY})
        for (const HdBlip& b : blips) if (b.kind == k) dot(b);
    vec_paste(p, ring, 0, 0);
    for (const HdBlip& b : blips)
        if (b.kind == HdBlip::ARROW) {
            const float len = std::max(1e-3f, std::hypot(b.x, b.y)), x = b.x / len, y = b.y / len;
            vec_path(p, "M0 -17L15 8H-15Z", {m + x * r, m + y * r, u, std::atan2(x, -y) * 57.29578f}, team_of(b.team).base, INK, 4);
        }
}
