// hd_over.cpp - the marks the game puts over things, drawn by the port: what a talking buddy says, the button and the arrow over
// a vehicle, the order just given, the item or the globe that goes up from a pad, the binoculars' corners, the health of the
// one a medic or a mechanic aims at.
//
// The game's routines that draw them are hooked (recomp/region_pal.inc): what they draw and the span of RAM its packets went
// to are kept, nothing is written into the game's memory. When the list goes out (sched.cpp) the packets of a span are left
// out and the port's drawing (hd_say.cpp, hd_mark.cpp) is drawn at the first of them, so what is nearer covers it as it
// covered the game's. A drawing is laid down as strips of plain colour, a row of its points at a time: triangles, so it
// needs no texture. The software renderer has none of this: there the game's own marks stay.
#include "scene_check.h"
#include "hud_hd.h"
#include "keys.h"
#include "platform_common.h"
#include "psx.h"
#include "rec.h"
#include "region.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>

namespace {

const u32 DRAW_BUF = ra(0x80042F50u); // hud_source.cpp's
u32 prim_pos() { return mem_read32(mem_read32(DRAW_BUF)) & RAM_MASK; }

struct Camera { // the view's, as the game has set the GTE
    double m[3][3], t[3];
    float ox, oy, h, wide;
};
Camera camera_now() {
    Camera v;
    for (int k = 0; k < 9; k++) v.m[k / 3][k % 3] = (double)(s16)mem_read16(0x1F800384u + (u32)k * 2) / 4096;
    for (int k = 0; k < 3; k++) v.t[k] = pgxp_word(0x1F800398u + (u32)k * 4);
    v.ox = (float)((s32)gte_read_ctrl(24) / 65536.0);
    v.oy = (float)((s32)gte_read_ctrl(25) / 65536.0);
    v.h = (float)(gte_read_ctrl(26) & 0xFFFF);
    v.wide = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
    return v;
}

// a drawing as strips: 1 is n of its points; across from its middle, down from its fifth row
struct Strip { float x0, x1, y0, y1; u8 r, g, b; };
typedef std::vector<Strip> Strips;
const int SAY_N = 128, MARK_N = 256; // points in the bubble's width, and in a mark's height
Strips strips(const VecPic& p, int n) {
    Strips out;
    const float k = 1.f / (float)n, half = (float)p.w / 2;
    for (int y = 0; y < p.h; y++)
        for (int x = 0; x < p.w;) {
            const u32* row = &p.px[(size_t)y * p.w];
            auto part = [&](int i, int shift) { return (int)std::min(255u, (row[i] >> shift & 255) * 255 / std::max(1u, row[i] >> 24)); };
            if (!(row[x] >> 31)) { x++; continue; }
            const int r = part(x, 0), g = part(x, 8), b = part(x, 16);
            int e = x + 1;
            while (e < p.w && row[e] >> 31 && std::abs(part(e, 0) - r) + std::abs(part(e, 8) - g) + std::abs(part(e, 16) - b) <= 24) e++;
            // half a row over the next one: no seams
            out.push_back({((float)x - half) * k, ((float)e - half) * k, (float)(y - 4) * k, ((float)y - 2.5f) * k, (u8)r, (u8)g, (u8)b});
            x = e;
        }
    return out;
}

// the drawing of that name, made once; draw: round (x, y), MARK_N high
const Strips* mark_of(const std::string& name, float wide, const std::function<void(VecPic&, float, float)>& draw) {
    static std::map<std::string, Strips> made; // its nodes stay where they are
    const auto [at, fresh] = made.try_emplace(name);
    if (fresh) {
        VecPic p;
        p.size((int)wide + 8, MARK_N + 8);
        draw(p, (float)p.w / 2, 4 + MARK_N / 2.f);
        at->second = strips(p, MARK_N);
    }
    return &at->second;
}
const Strips* say_mark(int cell) { // nullptr: no icon of ours
    static std::map<int, Strips> made;
    const auto [at, fresh] = made.try_emplace(cell);
    if (fresh) {
        VecPic p;
        p.size(SAY_N + 8, SAY_N * 5 / 4 + 8);
        if (hd_say(p, cell, (float)p.w / 2, 4 + SAY_N / 2.f, (float)SAY_N)) at->second = strips(p, SAY_N);
    }
    return at->second.empty() ? nullptr : &at->second;
}
const Strips* prompt_mark(const HdButton* b) { // nullptr: the player has it on no button, the arrow alone
    const float n = MARK_N;
    if (!b) return mark_of("arrow", n, [&](VecPic& p, float x, float y) { hd_arrow_down(p, x, y + n * .29f, n * .42f); });
    const std::string name = "button " + std::to_string(b->kind) + " " + std::to_string(b->id) + " " + std::to_string(b->mouse) + " " + b->cap;
    return mark_of(name, std::max(n, hd_button_width(*b, n * .56f)), [&](VecPic& p, float x, float y) { hd_prompt(p, *b, x, y, n); });
}
const Strips* rising_mark(int sprite, int x, int z) { // what the pad there makes now; nullptr: an item the port has no drawing of
    const float n = MARK_N;
    if (sprite == 41) return mark_of("globe", n, [&](VecPic& p, float px, float py) { hd_icon(p, HD_GLOBE, px - n / 2, py - n / 2, n); });
    BuildIcon pic;
    int team = 0;
    if (!build_hud_rising(sprite, x, z, pic, team)) return nullptr;
    VecPic probe;
    probe.size(8, 8);
    if (!hd_item(probe, pic.toy, pic.name, pic.crc, 0, 0, 8, team)) return nullptr;
    return mark_of("item " + std::to_string(pic.toy) + " " + pic.name + " " + std::to_string(pic.crc) + " " + std::to_string(team), n,
                   [&](VecPic& p, float px, float py) { hd_item(p, pic.toy, pic.name, pic.crc, px - n / 2, py - n / 2, n, team); });
}
const Strips* order_mark(int sprite) {
    const HdOrder o = sprite == 7 ? HD_ATTACK : sprite == 22 ? HD_BUILD : HD_DEFEND;
    return mark_of("order " + std::to_string(sprite), MARK_N, [&](VecPic& p, float x, float y) { hd_order(p, o, x, y, MARK_N); });
}
const Strips* bar_mark(int full, int team) { // full: of 32
    return mark_of("bar " + std::to_string(full) + " " + std::to_string(team), MARK_N / 2.f,
                   [&](VecPic& p, float x, float y) { hd_unit_bar(p, x, y, MARK_N, (float)full / 32, team); });
}
const Strips* corners_mark(u32 tint) { // the game's brackets: 64 x 32 of its pixels; tint: the game's, blue its high byte
    const bool r = tint & 0x80, g = tint & 0x8000, b = tint & 0x800000;
    // a vehicle nobody is in, another side's, one's own (oneself, with no other in sight), none
    const u32 colour = r && g ? 0xF6C81C : r ? 0xDC2A20 : b ? 0x8CD4F6 : 0xE6ECEE;
    return mark_of("corners " + std::to_string(colour), MARK_N * 1.2f,
                   [&](VecPic& p, float x, float y) { hd_corners(p, x, y, MARK_N * .85f, MARK_N * .8f, MARK_N / 32.f * .35f, colour); });
}

// the button of the pad (PAD_CROSS..) as that player has it: a key or the mouse, or the pad's; false: on none
bool button_for(int player, u16 pad, HdButton& b) {
    int a = BA_CROSS;
    while (a <= BA_TRIANGLE && bind_bit(a) != pad) a++;
    if (a > BA_TRIANGLE) return false;
    int device = g_input_device; // the last one used, or the player's choice
    if (g_settings.button_icons == 0 && g_quick.players > 1 && !netplay_active()) { // each player one of their own
        const int own = gamepad_family_of(player, g_pad_first);
        if (player > 0 || g_pad_first > 0) device = own >= 0 ? own : player == 0 ? (int)DEV_KEYBOARD : device;
    }
    if (device == DEV_KEYBOARD) {
        const int* k = g_settings.bind.key[a];
        const int key = k[0] >= 0 ? k[0] : k[1];
        if (key < 0) return false;
        b.mouse = key_mouse(key);
        b.kind = b.mouse ? HdButton::MOUSE : HdButton::KEY;
        if (!b.mouse) b.cap = key_info(key).cap;
        return true;
    }
    b.kind = device == DEV_XBOX ? HdButton::XBOX : HdButton::PLAYSTATION;
    b.id = g_settings.bind.pad[a]; // south, east, west, north: as HdButton has them
    return b.id >= 0 && b.id <= 3;
}

struct Over {
    const Strips* strips = nullptr;
    float x = 0, top = 0, wide = 0, w = 0; // where its middle and its first row are, 1 of its strips in pixels of 640 across; w: depth (PGXP)
    float narrow = 1;                      // a wide picture's
    u32 lo = 0, hi = 0;
    int age = 0;
    bool drawn = false;
};
enum Who { NOBODY, SAY, PUFF, SIGHT, BAR };
Who s_who;                         // whose mark is being written
Over s_now;
std::vector<Over> s_built, s_sent; // their list not sent yet; in the list going out, by their span

bool begin(Who who, const Strips* s) {
    if (!s) return false;
    s_who = who;
    s_now = Over{};
    s_now.strips = s;
    s_now.lo = prim_pos();
    return true;
}
void end(Who who) {
    if (s_who != who) return;
    s_who = NOBODY;
    s_now.hi = prim_pos();
    if (s_now.strips && s_now.wide > 0 && s_now.hi > s_now.lo && s_built.size() < 1024) s_built.push_back(s_now);
}
bool idle() { return s_who == NOBODY && g_renderer && g_renderer->hd(); }

// at a place of the world (three s16, the height running down), as large as the game's sprite, size across; aside: its offset.
// mark: 1.2 for a mark, whose picture fills the sprite; 1 for the bubble, which leaves a border
void place(u32 at, float size, float aside_x, float aside_y, bool mark) {
    const Camera v = camera_now();
    double c[3];
    for (int r = 0; r < 3; r++) c[r] = v.m[r][0] * (s16)mem_read16(at) + v.m[r][1] * (s16)mem_read16(at + 2) + v.m[r][2] * (s16)mem_read16(at + 4) + v.t[r];
    if (c[2] < 16) return; // behind the eye: not drawn, wide stays 0
    const float z = (float)c[2], k = v.h / z;
    s_now.wide = size * k * (mark ? 1.2f : 1.f);
    s_now.x = v.ox + (float)c[0] * k * v.wide + aside_x * k;
    s_now.top = v.oy + (float)c[1] * k + aside_y * k / 2 - s_now.wide * (mark ? .2665f : .35f); // our middle where the game's is
    s_now.w = z / 4096;
    s_now.narrow = v.wide;
}
void place_flat(float x, float y, float high) { // on the picture itself: its middle, lines high
    s_now.wide = high / .533f;
    s_now.x = x;
    s_now.top = y - high / 2;
    s_now.w = .05f;
    s_now.narrow = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
}

} // namespace

// the bubble over a talking buddy: +8 its size, +20 +22 an offset, +46 the icon's cell (FFFF: another mark)
void hd_over_say(CPU* c) {
    const u32 r = c->r[4], cell = mem_read16(r + 46);
    scene_check_effect(r);
    if (!idle() || cell > 15 || !begin(SAY, say_mark((int)cell))) return;
    place(r, (float)(s16)mem_read16(r + 8), (float)(s16)mem_read16(r + 20), (float)(s16)mem_read16(r + 22), false);
}
void hd_over_say_end(CPU*) { scene_check_effect_ends(); end(SAY); }

// Whether one of the game's effects is such a mark: over a vehicle, over a pad, what a buddy says or was told
bool hd_over_has(u32 effect) {
    const u32 kind = mem_read32(effect + 28);
    return kind == ra(0x80053D14u) || (kind == ra(0x80053B34u) && mem_read32(effect + 52) == 11) || kind == ra(0x80053C74u);
}

// a sprite of the game's list: +0 its place, +8 its size, +26 the picture, +28 its class
void hd_over_puff(CPU* c) {
    if (!idle()) return;
    const u32 r = c->r[4], kind = mem_read32(r + 28), pic = mem_read8(r + 26);
    const float size = (float)(s16)mem_read16(r + 8);
    if (kind == ra(0x80053D14u)) { // over a vehicle: +36 the buddy who can get in
        const u32 who = mem_read32(r + 36), pad = who ? mem_read32(who + 612) : 0, table = pad ? mem_read32(pad + 24) : 0;
        int player = 0;
        while (player < 4 && unit_of_player(player) != who) player++;
        HdButton b;
        const bool has = button_for(player < 4 ? player : 0, table ? mem_read16(table + 20) : (u16)PAD_CIRCLE, b);
        if (begin(PUFF, prompt_mark(has ? &b : nullptr))) place(r, size, 0, 0, true);
    } else if (kind == ra(0x80053B34u) && mem_read32(r + 52) == 11) { // over a pad: the item just chosen, or the globe
        // as high as the game's: its pictures leave a border, more or less of it
        if (begin(PUFF, rising_mark((int)pic, (s16)mem_read16(r), (s16)mem_read16(r + 4)))) place(r, size * (pic == 41 ? 1.14f : .74f), 0, 0, true);
    } else if (kind == ra(0x80053C74u) && (pic == 7 || pic == 22 || pic == 23)) { // the order just given, over a buddy
        if (begin(PUFF, order_mark((int)pic))) place(r, size, (float)(s16)mem_read16(r + 20), (float)(s16)mem_read16(r + 22), true);
    }
}
void hd_over_puff_end(CPU*) { end(PUFF); }

// a2 = 2: the binoculars'; their place and colour are the packet's
void hd_over_sight(CPU* c) {
    if (idle() && (c->r[6] & 0xFFFF) == 2) begin(SIGHT, corners_mark(0));
}
void hd_over_sight_end(CPU*) {
    if (s_who == SIGHT && prim_pos() > s_now.lo) {
        const u32 q = 0x80000000u | s_now.lo;
        auto mid = [&](u32 o) { return (float)((s16)mem_read16(q + 8 + o) + (s16)mem_read16(q + 32 + o)) / 2; };
        s_now.strips = corners_mark(mem_read32(q + 4));
        place_flat(mid(0), mid(2), 36); // the drawing's lines are a little inside
    }
    end(SIGHT);
}

// beside the unit a medic or a mechanic aims at: a0 its place, a2 how full (of 4096); its team by the colour
void hd_over_bar(CPU* c, u32 colours) {
    if (!idle()) return;
    const u32 at = c->r[4], colour = mem_read32(c->r[29] + 16);
    int team = 0;
    while (team < 9 && mem_read32(colours + 4 * (u32)team) != colour) team++;
    begin(BAR, bar_mark(std::clamp((int)(c->r[6] * 32 / 4096), 0, 32), team));
    place_flat((float)(s16)mem_read16(at), (float)(s16)mem_read16(at + 2) - 16, 36);
    s_now.x += 4 * s_now.narrow;
}
void hd_over_bar_end(CPU*) { end(BAR); }

// ---------------------------------------------------------------- the list goes out (sched.cpp)
void hd_over_list_begin() {
    s_sent.clear();
    s_sent.swap(s_built);
    std::sort(s_sent.begin(), s_sent.end(), [](const Over& a, const Over& b) { return a.lo < b.lo; });
}

bool hd_over_packet(u32 addr, std::vector<HdVertex>& out) {
    out.clear();
    auto f = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Over& b) { return a < b.lo; });
    if (f == s_sent.begin() || addr >= (--f)->hi) return false;
    if (f->drawn) return true;
    f->drawn = true;
    out.reserve(f->strips->size() * 6);
    for (const Strip& s : *f->strips) {
        auto put = [&](float x, float y) { out.push_back({f->x + x * f->wide * f->narrow, f->top + y * f->wide * .533f, f->w, s.r, s.g, s.b}); };
        put(s.x0, s.y0); put(s.x1, s.y0); put(s.x0, s.y1);
        put(s.x1, s.y0); put(s.x1, s.y1); put(s.x0, s.y1);
    }
    return true;
}

void hd_over_list_end() { // those of the next list, built meanwhile, or never sent
    for (Over& f : s_sent) if (!f.drawn && ++f.age <= 2) s_built.push_back(f);
}
