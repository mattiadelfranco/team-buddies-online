// hd_buddy.cpp - trial of the HD look (TB_HD_BUDDIES=0 leaves the game's own): the buddies of battles drawn by the port, with a face and a
// posture for what happens to them.
//
// Who is drawn and what happens to them is read from the unit's record when the game starts drawing it (hd_source.cpp);
// what needs a memory (a face stays a moment, eyes shut, half a second of pain) is kept here and nowhere in the game's.
// Pictures, faces and things worn come from the drawings (tools/hd_buddies.mjs): a picture is a list of areas painted
// one over the other on the body unrolled. An area is cut once along a grid of flat cells around the body and kept; all
// kinds, faces and teams that have it share it.
#include "buddy_pack.h"
#include "game/battle/memory/game_records.h"
#include "hd_buddy.h"
#include "game/hd/models/hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/team_table.h"
#include "game/battle/memory/unit_places.h"
#include "shared/team_colours.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <future>
#include <map>
#include <unordered_map>

extern u64 g_dbg_frames; // sched.cpp: vblanks

namespace {
#include "hd_buddy_shapes.inc"

// A team's cloth and the darker one, by the number of its colour
struct Clothes { u8 rgb[2][3]; };
constexpr Clothes clothes_of(const team_colours::TeamColour& team) {
    using namespace team_colours;
    return {{{red(team.cloth), green(team.cloth), blue(team.cloth)}, {red(team.band), green(team.band), blue(team.band)}}};
}
const std::array<Clothes, team_colours::COLOURS> CLOTHES = [] {
    std::array<Clothes, team_colours::COLOURS> all;
    std::transform(std::begin(team_colours::ALL), std::end(team_colours::ALL), all.begin(), clothes_of);
    return all;
}();

struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) { const float l = std::sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : V3{0, 0, 1}; }
Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
Rgb rgb(u32 c) { return {(float)(c >> 16 & 255), (float)(c >> 8 & 255), (float)(c & 255)}; }

// ---------------------------------------------------------------- the unit
const UnitPlaces UNITS = buddy_places();
} // namespace
// The number of the weapon a unit holds: what is in its hands, the weapon that thing is, its number (game_records.h)
int hd_buddy_weapon(u32 object) {
    if (!UNITS.begins_at(object)) return -1;
    auto place = [](u32 a) { return hd_in_ram(a) ? 0x80000000u | a : 0u; };
    const u32 thing = place(unit::in_hand(object));
    const u32 its_weapon = thing ? place(held_thing::weapon(thing)) : 0;
    if (!its_weapon) return -1;
    const u16 id = weapon::number(its_weapon);
    return id < 89 ? (int)id : -1;
}
namespace {
const int HELD = 12, PAIN = 30, RELIEF = 60, FIERCE = 40, SHUT = 8, LONG_IDLE = 720; // vblanks: a face at least, hit, healed, after a shot, eyes shut, nothing done

struct Mind { // what is remembered of a unit
    u32 kind = ~0u;
    u64 seen = 0, since = 0, hit = 0, healed = 0, busy = 0, shot = 0;
    int health = 0;
    u8 mood = F_CALM;
    float lean[3] = {0, 0, 1};
    float x = 0, z = 0, speed = 0;
};
std::unordered_map<u32, Mind> s_minds;
HdBuddy s_unit; // the one being drawn, without its part
u32 s_ridden;   // hd_buddy_ridden()
int s_groups;

int look_of(u32 kind) {
    switch (kind) {
    case 1: case 42: return K_TROOPER;
    case 0: case 36: return K_COMMANDO;
    case 3: case 41: return K_MEDIC;
    case 4: case 40: return K_STEALTH;
    case 5: case 39: return K_SUPERB;
    case 31: case 38: return K_CYBORG;
    case 33: case 37: return K_NINJA;
    case 6: return K_ESKIMO;
    case 7: return K_LEGION;
    case 8: return K_FARMER;
    case 9: return K_SHEPHERD;
    case 10: return K_YETI;
    case 11: case 30: return K_BAYWATCH;
    case 12: return K_TARZAN;
    case 16: return K_HIKER;
    case 35: return K_HOSTAGE;
    case 44: case 51: case 56: return K_SCIENTIST; // 44: in the ice
    case 53: return K_ALIEN;
    }
    return -1;
}
u8 rest_of(int look) {
    switch (look) {
    case K_COMMANDO: case K_SUPERB: case K_MEDIC: return F_SMIRK;
    case K_NINJA: return F_FOCUS;
    }
    return F_CALM;
}
u8 shut(u8 mood) { return mood == F_CALM ? F_CALM_BLINK : mood == F_SMIRK ? F_SMIRK_BLINK : mood == F_HAPPY ? F_HAPPY_BLINK : mood == F_FOCUS ? F_FOCUS_BLINK : mood; }
bool blinks(u32 who, u64 now) { // every two to five seconds, each at its own times
    const u64 slot = 180, n = now / slot, at = ((n * 2654435761u + who * 40503u) >> 7) % (slot - SHUT) ;
    return ((n + who) % 3 != 0) && now % slot >= at && now % slot < at + SHUT;
}

struct Pose { float forwards, right, stretch; };
Pose pose_of(u8 mood, int look, bool running) { // the drawings'
    switch (mood) {
    case F_KO: return {0, -.12f, 1};
    case F_SCREAM: return {.08f, 0, 1.05f};
    case F_PAIN: return {-.14f, .10f, 1};
    case F_SAD: return look == K_HURT ? Pose{.06f, .12f, .95f} : Pose{.06f, 0, .95f};
    case F_LAUGH: return {-.14f, 0, 1.04f};
    case F_ANGRY: return {.08f, 0, .96f};
    case F_EFFORT: return {-.05f, 0, .94f};
    case F_SLEEP: return {.08f, .08f, .96f};
    case F_WORRY: return {0, .05f, 1};
    case F_COLD: return {0, 0, 1};
    }
    return {running ? .10f : mood == F_FOCUS ? .06f : 0, 0, 1};
}

u32 clip_flags(u32 at) { const u32 p = mem_read32(at); return p ? mem_read16(p + 8) : 0; }

} // namespace

bool hd_buddies() {
    static const bool off = getenv("TB_HD_BUDDIES") && !atoi(getenv("TB_HD_BUDDIES")); // 0: the game's own, for comparing
    const bool on = !off && hd_on();
    return on;
}

// the online session's player whose team this is (the address of its record), -1: the computer's, or there is no session
static int player_of(u32 team) {
    const int players = buddy_pack_session_players();
    if (!players) return -1;
    return online_team_player((int)place_of_team(team | 0x80000000u), players);
}

HdBuddy hd_buddy_of(u32 u) {
    HdBuddy b;
    // the maps' and missions' characters are in tables of their own, whose records begin as these do; other objects have no such pointers, or none of the parts
    const bool ours = UNITS.holds(u);
    if (ours && !UNITS.begins_at(u)) return b;
    auto known = [ours](u32 a) { return ours ? a != 0 : hd_in_ram(a); };
    const u32 kind_at = mem_read32(u + 284), its_team = unit::team(u);
    if (!known(kind_at) || !known(its_team)) return b;
    const u32 kind = mem_read32(kind_at), team = team::colour(its_team), marks = mem_read32(u + 200), state = mem_read32(u + 264);
    int look = look_of(kind);
    if (look < 0 || team >= team_colours::COLOURS) return b;
    const u64 now = g_dbg_frames;
    const int full = (s16)mem_read16(u + 176), health = full - (s16)mem_read16(u + 178);
    Mind& m = s_minds[u];
    const bool fresh = m.kind != kind || now < m.seen || now - m.seen > 60;
    if (fresh) { m = Mind(); m.kind = kind; m.health = health; m.mood = rest_of(look); }
    const float x = (s16)mem_read16(u + 8), z = (s16)mem_read16(u + 12);
    const u64 passed = now - m.seen;
    if (passed || fresh) {
        if (fresh) m.speed = 0; else m.speed += (std::hypot(x - m.x, z - m.z) / (float)passed - m.speed) * .3f;
        m.x = x; m.z = z;
    }
    const bool dying = state & 0x100, frozen = kind == 44 || mem_read32(u + 80) & 0x400, burning = (marks & 0x30000) == 0x10000, killed_cold = dying && (marks & 0x30000) == 0x20000;
    if (mem_read8(u + 77) == 1 && mem_read8(u + 76)) m.hit = now + PAIN;
    if (health > m.health && !dying) m.healed = now + RELIEF;
    m.health = health;
    const u32 clips = clip_flags(u + 752) | clip_flags(u + 756), busy = mem_read32(u + 736) | mem_read32(u + 740);
    if (busy & 0x4000) m.shot = now + FIERCE;
    const bool carries = mem_read32(u + 572) || mem_read32(u + 776), low = health * 4 < full;
    const bool running = m.speed > 1.5f;
    if (fresh || running || (busy & ~0x10u) || carries) m.busy = now; // the game's own idle moves (0x10) are none
    static const int force = getenv("TB_HD_MOOD") ? atoi(getenv("TB_HD_MOOD")) : -1; // for pictures of every face
    u8 mood = rest_of(look);
    bool hurry = false; // now, however short the last one was
    if (force >= 0 && force < MOODS) mood = (u8)force, hurry = true;
    else if (dying) mood = F_KO, hurry = true;
    else if (frozen) mood = F_COLD, hurry = true;
    else if (burning) mood = F_SCREAM;
    else if (m.hit > now) mood = F_PAIN, hurry = true;
    else if (clips & 0x4000) mood = F_SAD;
    else if (clips & 0x40) mood = F_LAUGH;
    else if (m.shot > now) mood = F_ANGRY;
    else if (mem_read32(u + 616)) mood = F_FOCUS;
    else if (m.healed > now) mood = F_HAPPY;
    else if (low) mood = look == K_TROOPER ? F_SAD : F_WORRY;
    else if (carries) mood = F_EFFORT;
    else if (now - m.busy > (u64)LONG_IDLE) mood = F_SLEEP;
    if (mood != m.mood && (hurry || now >= m.since + HELD)) { m.mood = mood; m.since = now; }
    if (low && look == K_TROOPER) look = K_HURT;
    if (mood != rest_of(look) && mood != F_SLEEP) m.busy = now;
    const Pose p = pose_of(m.mood, look, running);
    const float to[3] = {p.forwards, p.right, p.stretch}, k = fresh || passed > 60 ? 1 : 1 - std::exp(-(float)passed / 5);
    for (int i = 0; i < 3; i++) m.lean[i] += (to[i] - m.lean[i]) * k;
    m.seen = now;

    b.unit = u; b.group = ++s_groups;
    b.look = (u8)look; b.team = (u8)team;
    b.pack = (u8)buddy_pack_of(ours ? player_of(its_team) : -1);
    b.mood = m.mood == rest_of(look) && blinks(UNITS.place_of(u), now) ? shut(m.mood) : m.mood;
    b.frozen = frozen || killed_cold;
    b.holds = mem_read32(u + 188) || carries;
    b.asleep = m.mood == F_SLEEP;
    b.clock = (float)(now % 36000) / 60;
    b.heal = m.healed > now && !dying ? 1 - (float)(m.healed - now) / RELIEF : 0;
    for (int i = 0; i < 3; i++) b.lean[i] = m.lean[i];
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (tell && (fresh || m.since == now)) plog("buddy %d kind %u team %u mood %d at %llu health %d/%d idle %d speed %.1f\n", (int)UNITS.place_of(u), kind, team, m.mood, (unsigned long long)now, health, full, (int)(now - m.busy), m.speed);
    return b;
}

void hd_buddy_unit(u32 u) {
    s_unit = HdBuddy();
    s_ridden = 0;
    if (!hd_buddies() || !u) return;
    // who is in a vehicle has its address, and it has theirs: at the wheel, at the gun and on its other seats
    auto a_unit = [](u32 a) { return UNITS.begins_at(a); };
    auto seated = [](u32 vehicle, u32 unit) { for (u32 k = 436; k <= 452; k += 4) if (((mem_read32(vehicle + k) ^ unit) & 0x1FFFFFFF) == 0) return true; return false; };
    if (a_unit(u)) {
        if (const u32 in = unit::vehicle(u) | 0x80000000u; hd_in_ram(in) && seated(in, u)) s_ridden = in;
    } else for (u32 k = 436; k <= 452; k += 4) if (const u32 rider = mem_read32(u + k) | 0x80000000u; a_unit(rider) && ((unit::vehicle(rider) ^ u) & 0x1FFFFFFF) == 0) { s_ridden = u | 0x80000000u; u = rider; break; } // a robot draws them as a part of it
    s_unit = hd_buddy_of(u);
}

u32 hd_buddy_ridden() { return s_ridden; }

bool hd_buddy_in_battle(u32 u) { return UNITS.holds(u); }

u32 hd_buddy_look(const std::string& name) {
    static const char* const NAMES[KIND_PICS] = {"trooper", "", "commando", "ninja", "medic", "stealth", "super", "cyborg", "eskimo", "legionnaire", "farmer", "shepherd", "yeti", "lifeguard", "tarzan", "hiker", "hostage", "scientist", "alien"};
    for (int i = 0; i < KIND_PICS; i++) if (*NAMES[i] && name == NAMES[i]) return i == K_TROOPER ? 1u << K_TROOPER | 1u << K_HURT : 1u << i;
    return 0;
}

int hd_buddy_look_of(u32 kind) { return look_of(kind); }

int hd_buddy_mood(const std::string& name) {
    static const char* const NAMES[MOODS] = {"calm", "smirk", "happy", "focus", "angry", "scream", "pain", "sad", "worry", "laugh", "cold", "effort", "sleep", "ko", "calm_blink", "smirk_blink", "happy_blink", "focus_blink"};
    for (int i = 0; i < MOODS; i++) if (name == NAMES[i]) return i;
    return -1;
}

const u8 (&hd_buddy_team(int colour))[2][3] { return CLOTHES[colour].rgb; }

int hd_buddy_group() {
    const u32 u = s_unit.unit;
    if (UNITS.holds(u)) // in a vehicle or at a turret, which has its address on one of its seats
        if (const u32 in = unit::vehicle(u); hd_in_ram(in)) for (u32 k = 436; k <= 452; k += 4) if (((mem_read32((in | 0x80000000u) + k) ^ u) & 0x1FFFFFFF) == 0) return 0;
    return u ? s_unit.group : 0;
}

HdBuddy::Part hd_buddy_part_of(u32 hash) {
    static const std::unordered_map<u32, HdBuddy::Part> K = {
        {0x58A7154Fu, HdBuddy::BODY}, {0x2126A4A5u, HdBuddy::BODY},                   // near and far
        {0x069D5D9Au, HdBuddy::BODY}, {0x0C26CA43u, HdBuddy::BODY},                   // the legionnaire's, the hiker's
        {0x3341D8B1u, HdBuddy::HAND}, {0xE0AFB759u, HdBuddy::HAND_LEFT}, {0xA682F90Eu, HdBuddy::HAND}, {0x8DFFB259u, HdBuddy::HAND_LEFT},
        {0xC5B1B13Fu, HdBuddy::HIDDEN}, {0x6A7A588Cu, HdBuddy::HIDDEN},               // the fingers
        {0xC9389BBEu, HdBuddy::HIDDEN}, {0x796131BAu, HdBuddy::HIDDEN},               // the heels
        {0x0D49FFEEu, HdBuddy::HIDDEN},
        {0xE2C37105u, HdBuddy::BOOT}, {0x0F655184u, HdBuddy::BOOT_LEFT},
        {0xAEA6E7EBu, HdBuddy::BOOT_FAR}, {0xB6AF6DF9u, HdBuddy::BOOT_FAR_LEFT},      // whole, where the heel is
        {0xB41B5740u, HdBuddy::HAND}, {0x28413590u, HdBuddy::HAND_LEFT}, {0xCBCDE85Cu, HdBuddy::BOOT}, {0x945AF377u, HdBuddy::BOOT_LEFT}, // the hiker's own
        {0x836956C5u, HdBuddy::HIDDEN}, {0x18E15095u, HdBuddy::HIDDEN}, {0x189C3C8Eu, HdBuddy::HIDDEN}, {0xEEDE5566u, HdBuddy::HIDDEN},
    };
    const auto part = K.find(hash);
    return part == K.end() ? HdBuddy::NONE : part->second;
}

HdBuddy hd_buddy_part(u32 hash) {
    const HdBuddy::Part part = s_unit.unit ? hd_buddy_part_of(hash) : HdBuddy::NONE;
    if (part == HdBuddy::NONE) return HdBuddy();
    s_unit.part = part;
    return s_unit;
}

void hd_buddy_lit(HdBuddy& b, u32 light, bool all_white) {
    const u32 PALE = 0xB2B2B2, DARK = 0x191919;  // of hands and feet; the port has them whiter, and warmer
    b.colour = light == PALE ? 0xFFFFFF : light == DARK ? 0x2A2626 : light;
    b.white = b.part == HdBuddy::BODY && all_white;
    // the light says which: white for a hit, red to attack, green to defend, yellow to build (800BCB74)
    if (b.white) for (int i = 0; i < 3; i++) b.flash[i] = (u8)std::min((light >> 8 * i & 255) * 255 / 128, 255u);
}

HdBuddy hd_buddy_between(const HdBuddy& a, const HdBuddy& b, float t) {
    HdBuddy o = b;
    auto to = [t](auto& v, auto p) { v = p + (v - p) * t; };
    for (int r = 0; r < 3; r++) {
        to(o.at[r], a.at[r]); to(o.bat[r], a.bat[r]); to(o.lean[r], a.lean[r]); to(o.light[r], a.light[r]);
        for (int c = 0; c < 3; c++) { to(o.m[r][c], a.m[r][c]); to(o.bm[r][c], a.bm[r][c]); }
    }
    if (b.clock > a.clock) to(o.clock, a.clock);
    if (b.heal > a.heal && a.heal > 0) to(o.heal, a.heal);
    return o;
}

// ---------------------------------------------------------------- the body
// The part's axes: x up from the feet (2) to the top of the hat (419), y where the face looks, z to the right of who
// looks at it. The drawings': y up from the middle, z to the front, x to the right, 2.56 high.
namespace {
const float FOOT = 2, TALL = 417, UNIT = TALL / 2.56f, R = .72f * UNIT, LOW = FOOT + .72f * R, HIGH = FOOT + TALL - R;
const int AROUND = 64, BELOW = 6, ABOVE = 14, ROWS = BELOW + 1 + ABOVE, LINE = AROUND + 1;
V3 from_drawing(const float* p) { return {FOOT + (p[1] + 1.28f) * UNIT, p[2] * UNIT, p[0] * UNIT}; }
V3 side_of(V3 p) { // which way the body's side looks at the point of it nearest to p
    const float mid = p.x > HIGH ? p.x - HIGH : p.x < LOW ? (p.x - LOW) / (.72f * .72f) : 0;
    return unit({mid, p.y, p.z});
}
struct Grid { V3 p[LINE * (ROWS + 1)], n[LINE * (ROWS + 1)], face[AROUND * ROWS]; float y[ROWS + 1]; }; // y: on the picture, down
const Grid& grid() {
    static const Grid grid_ = [] { // once, whichever thread is first (buddy_share.cpp)
    Grid g;
    for (int j = 0; j <= ROWS; j++) {
        const float a = j <= BELOW ? 1.5707963f * (1 - (float)j / BELOW) : 1.5707963f * (float)(j - BELOW - 1) / ABOVE;
        const float x = j <= BELOW ? LOW - (LOW - FOOT) * std::sin(a) : HIGH + R * std::sin(a), r = R * std::cos(a);
        g.y[j] = 1024 * (1 - (x - FOOT) / TALL);
        for (int i = 0; i < LINE; i++) {
            const float th = ((float)i - AROUND / 2) * 6.2831853f / AROUND;
            g.p[j * LINE + i] = {x, r * std::cos(th), r * std::sin(th)};
            const float up = j <= BELOW ? -std::sin(a) / .72f : std::sin(a);
            g.n[j * LINE + i] = unit({up, std::cos(a) * std::cos(th), std::cos(a) * std::sin(th)});
        }
    }
    for (int j = 0; j < ROWS; j++) for (int i = 0; i < AROUND; i++) {
        const V3 a = g.p[j * LINE + i], b = g.p[j * LINE + i + 1], c = g.p[(j + 1) * LINE + i], d = g.p[(j + 1) * LINE + i + 1];
        V3 n = unit(cross(d - a, c - b));
        if (dot(n, g.n[j * LINE + i] + g.n[(j + 1) * LINE + i + 1]) < 0) n = n * -1;
        g.face[j * AROUND + i] = n;
    }
    return g;
    }();
    return grid_;
}

struct Bit { u16 cell, n; u32 first; };   // a convex piece of an area within one cell
struct Area { bool made = false, whole = false; std::vector<Bit> bits; std::vector<std::array<float, 2>> at; }; // at: within the cell, 0..1
std::future<void> s_ahead; // hd_buddy_ahead()'s thread: until it is done area() is its alone
void ahead_done() { if (s_ahead.valid()) s_ahead.get(); }
const Area& area(int op) {
    static std::vector<Area>& all = *new std::vector<Area>(std::size(OPS)); // never freed, as s_shapes
    Area& a = all[(size_t)op];
    if (a.made) return a;
    a.made = true;
    const Grid& g = grid();
    const PaintOp& o = OPS[op];
    using P = std::array<float, 2>;
    static std::vector<P>& p = *new std::vector<P>, & q = *new std::vector<P>;
    auto half = [](int k, float at, float keep) { // the part of p where keep * (p[k] - at) >= 0
        q.clear();
        for (size_t i = 0; i < p.size(); i++) {
            const P s = p[i], e = p[(i + 1) % p.size()];
            const float ds = keep * (s[(size_t)k] - at), de = keep * (e[(size_t)k] - at);
            if (ds >= 0) q.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float t = ds / (ds - de); P m = {s[0] + (e[0] - s[0]) * t, s[1] + (e[1] - s[1]) * t}; m[(size_t)k] = at; q.push_back(m); }
        }
        p.swap(q);
    };
    for (u32 t = 0; t < o.ni; t += 3) {
        P c[3];
        for (u32 k = 0; k < 3; k++) { const u32 i = o.p + OP_I[o.i + t + k]; c[k] = {OP_P[i * 2] / 8.f, OP_P[i * 2 + 1] / 8.f}; }
        const float x0 = std::min({c[0][0], c[1][0], c[2][0]}), x1 = std::max({c[0][0], c[1][0], c[2][0]}), y0 = std::min({c[0][1], c[1][1], c[2][1]}), y1 = std::max({c[0][1], c[1][1], c[2][1]});
        const float w = 2048.f / AROUND;
        for (int j = 0; j < ROWS; j++) {
            if (g.y[j + 1] >= y1 || g.y[j] <= y0) continue;
            for (int i = std::max(0, (int)(x0 / w)); i < AROUND && (float)i * w < x1; i++) {
                p.assign(c, c + 3);
                half(0, (float)i * w, 1); half(0, (float)(i + 1) * w, -1); half(1, g.y[j + 1], 1); half(1, g.y[j], -1);
                if (p.size() < 3) continue;
                float size = 0;
                for (size_t k = 0; k < p.size(); k++) { const P& s = p[k]; const P& e = p[(k + 1) % p.size()]; size += s[0] * e[1] - e[0] * s[1]; }
                if (std::fabs(size) < .02f) continue;
                a.bits.push_back({(u16)(j * AROUND + i), (u16)p.size(), (u32)a.at.size()});
                for (const P& s : p) a.at.push_back({s[0] / w - (float)i, (s[1] - g.y[j]) / (g.y[j + 1] - g.y[j])});
            }
        }
    }
    a.whole = op == PIC_OPS[PICS[0][0]] && o.np == 4;
    return a;
}

struct Paint { u32 colour; const Area* area; };
bool in_every_face(int look, int op) { // the look's clothes and skin, not eyes and mouth
    if (OPS[op].colour >= 0x4000000) return true;
    for (int m = 0; m < MOODS; m++) { const u16 (&p)[2] = PICS[look * MOODS + m]; if (std::find(PIC_OPS + p[0], PIC_OPS + p[0] + p[1], op) == PIC_OPS + p[0] + p[1]) return false; }
    return true;
}
const int PICTURES = 256;                  // of a pack at most: a picture's number here is its pack's times this, and its own
const int PACK_BODIES = KIND_PICS * MOODS; // a body for every look and face: a body's number is its pack's times this, and its own
// a Buddy pack's picture (buddy_skin.h), each of its colours an area
const std::vector<Paint>& pack_paints(int picture) {
    static std::map<int, std::vector<Paint>>& all = *new std::map<int, std::vector<Paint>>; // never freed, as s_shapes
    const auto [it, made] = all.try_emplace(picture);
    if (!made) return it->second;
    const Grid& g = grid();
    const float w = 2048.f / AROUND;
    std::map<u32, Area*> colours;
    for (const BuddyTile& t : buddy_pack(picture / PICTURES).skins.pictures[(size_t)(picture % PICTURES)].tiles) {
        Area*& a = colours[t.colour];
        if (!a) { a = new Area; it->second.push_back({t.colour, a}); }
        for (int j = 0; j < ROWS; j++) {
            const float from = std::max((float)t.y0, g.y[j + 1]), to = std::min((float)t.y1, g.y[j]), high = g.y[j + 1] - g.y[j];
            if (to - from < .01f) continue;
            const float y0 = (from - g.y[j]) / high, y1 = (to - g.y[j]) / high;
            for (int i = t.x0 / (int)w; i < AROUND && (float)i * w < t.x1; i++) {
                const float x0 = std::max(t.x0 / w - (float)i, 0.f), x1 = std::min(t.x1 / w - (float)i, 1.f);
                a->bits.push_back({(u16)(j * AROUND + i), 4, (u32)a->at.size()});
                a->at.insert(a->at.end(), {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}});
            }
        }
    }
    return it->second;
}
// the port's area without what is wholly under that picture: both together may be more than a body has room for
const Area& shown(int op, int picture) {
    static std::map<std::pair<int, int>, Area>& all = *new std::map<std::pair<int, int>, Area>;
    static std::map<int, std::vector<float>>& covers = *new std::map<int, std::vector<float>>; // how much of each cell it has
    const Area& a = area(op);
    if (a.whole || picture < 0) return a;
    const auto [it, made] = all.try_emplace({op, picture});
    if (!made) return it->second;
    std::vector<float>& cover = covers[picture];
    if (cover.empty()) {
        cover.assign(AROUND * ROWS, 0);
        for (const Paint& p : pack_paints(picture)) for (const Bit& b : p.area->bits) { const std::array<float, 2> *q = &p.area->at[b.first]; cover[b.cell] += std::fabs((q[2][0] - q[0][0]) * (q[2][1] - q[0][1])); }
    }
    Area& o = it->second;
    o.made = true;
    for (const Bit& b : a.bits) if (cover[b.cell] < .999f) {
        o.bits.push_back({b.cell, b.n, (u32)o.at.size()});
        o.at.insert(o.at.end(), a.at.begin() + b.first, a.at.begin() + b.first + b.n);
    }
    return o;
}
// a body by its number: those of a pack's looks have the pack's, all others share the port's own (BUDDY_PACK_NONE)
int pic_of(int pack, int look, int mood) {
    const bool has_look = buddy_pack(pack).skins.looks[look].on;
    return (has_look ? pack : (int)BUDDY_PACK_NONE) * PACK_BODIES + look * MOODS + mood;
}
// the picture for that face, by its number in the pack; -1: the port's own drawing. One with shut eyes shows as the same with
// open eyes, and any as the calm one
int face_picture(const BuddySkin& skin, int mood) {
    if (!skin.on) return -1;
    const int open_eyes = mood >= F_CALM_BLINK ? mood - F_CALM_BLINK : mood;
    for (int m : {mood, open_eyes, (int)F_CALM}) if (skin.moods[m] >= 0) return skin.moods[m];
    return -1;
}
// all that a body is painted with, in order. The first covers it all
const std::vector<Paint>& paints(int number) {
    static std::map<int, std::vector<Paint>>& all = *new std::map<int, std::vector<Paint>>;
    const auto [it, made] = all.try_emplace(number);
    std::vector<Paint>& o = it->second;
    if (!made) return o;
    static_assert(MOODS == BUDDY_MOODS && KIND_PICS <= BUDDY_LOOKS && F_CALM_BLINK + 4 == MOODS, "buddy_skin.h, and the faces with shut eyes last");
    const int pack = number / PACK_BODIES, pic = number % PACK_BODIES;
    const BuddySkin& skin = buddy_pack(pack).skins.looks[pic / MOODS];
    auto picture = [pack](int k) { return k < 0 ? -1 : pack * PICTURES + k; };
    const int face = face_picture(skin, pic % MOODS);
    const bool flat = !g_renderer->hd_painted(); // else the pictures are laid on it (hd_buddy_draw)
    for (int k = 0; k < PICS[pic][1]; k++) {
        const int op = PIC_OPS[PICS[pic][0] + k];
        if (face < 0 || in_every_face(pic / MOODS, op)) o.push_back({OPS[op].colour, &shown(op, skin.on && flat ? picture(skin.picture) : -1)});
    }
    if (skin.on && flat) for (int p : {picture(skin.picture), picture(face)}) if (p >= 0) o.insert(o.end(), pack_paints(p).begin(), pack_paints(p).end());
    return o;
}
// ---------------------------------------------------------------- a pack's pictures laid on the body by the graphics card
// The body's surface with a picture of a pack on it, from the rim up. Each cell is cut finer than for flat areas: within a
// triangle the card lays a picture evenly, while a cell is narrower at its top on the round parts
const int FINER = 2;
HdSolid paint_solid(const BuddyPicture& picture, int team, float rim) {
    const float LEAST_LIGHT = .84f; // as for the flat areas
    const Grid& g = grid();
    HdSolid solid;
    solid.picture = buddy_skin_painted(*picture.image, picture.in_team, CLOTHES[team].rgb);
    solid.painted = true;
    const auto add_point = [&](int row, int column, float right, float up) {
        const int corner = row * LINE + column;
        const float shares[4] = {(1 - right) * (1 - up), right * (1 - up), (1 - right) * up, right * up};
        const int corners[4] = {corner, corner + 1, corner + LINE, corner + LINE + 1};
        V3 at{0, 0, 0}, out{0, 0, 0};
        for (int k = 0; k < 4; k++) {
            at = at + g.p[corners[k]] * shares[k];
            out = out + g.n[corners[k]] * shares[k];
        }
        out = unit(out);
        const float across = ((float)column + right) / AROUND, down = (g.y[row] + (g.y[row + 1] - g.y[row]) * up) / BUDDY_PIC_H;
        const s16 texture[2] = {(s16)std::lround(across * 32767), (s16)std::lround(down * 32767)};
        solid.points.push_back(solid_textured_point({std::max(at.x, rim), at.y, at.z}, {out.x, out.y, out.z}, texture, (u8)std::lround(LEAST_LIGHT * 255), 1));
    };
    for (int cell = 0; cell < AROUND * ROWS; cell++) {
        const u32 first = (u32)solid.points.size();
        for (int up = 0; up <= FINER; up++)
            for (int right = 0; right <= FINER; right++) add_point(cell / AROUND, cell % AROUND, (float)right / FINER, (float)up / FINER);
        for (int up = 0; up < FINER; up++) {
            for (int right = 0; right < FINER; right++) { // two triangles, which go around as their front side says
                const u32 corner = first + (u32)(up * (FINER + 1) + right), above = corner + FINER + 1;
                for (u32 k : {corner, corner + 1, above, corner + 1, above + 1, above}) solid.order.push_back(k);
            }
        }
    }
    solid.done();
    return solid;
}
// ... made when it is first seen. A picture without the team's colours is one for all teams
const HdSolid& painted(int pack, int picture, int team, float rim) {
    static std::map<std::array<int, 4>, HdSolid>& all = *new std::map<std::array<int, 4>, HdSolid>; // never freed, as s_shapes
    const BuddyPicture& of = buddy_pack(pack).skins.pictures[(size_t)picture];
    const int in_team = of.in_team ? team : 0;
    const auto [it, made] = all.try_emplace({pack, picture, in_team, (int)rim});
    if (made) it->second = paint_solid(of, in_team, rim);
    return it->second;
}
// What comes on a body that was just drawn: its skin's picture, then the face's. All white, nothing of them is seen
void put_paint(const HdBuddy& b, HdShown& out) {
    const BuddySkin& skin = buddy_pack(b.pack).skins.looks[b.look];
    if (!skin.on || b.white || !g_renderer->hd_painted()) return;
    for (int picture : {skin.picture, face_picture(skin, b.mood)}) {
        if (picture < 0) continue;
        const HdSolid& solid = painted(b.pack, picture, b.team, b.rim);
        out.runs.push_back({&solid, 0, 0, (u32)solid.order.size(), true});
    }
}

// the look whose hat and things it wears: its skin may ask for another kind's
int worn_look(const HdBuddy& b) {
    const BuddySkin& skin = buddy_pack(b.pack).skins.looks[b.look];
    return skin.on && skin.worn != BuddySkin::OWN ? skin.worn : b.look;
}

// ---------------------------------------------------------------- things worn, hands, feet: flat faces
struct Thing { u32 colour; float low; std::vector<V3> v, out; std::vector<std::array<int, 3>> t; std::vector<V3> n; u16 ink, seen, back; bool on = false; }; // on: it lies on the one before it. ink: where its corners begin among its Things'; seen, back: its triangles', three each
struct Things { std::vector<Thing> all; HdSolid solid; };
template <class F> Thing thing(const Solid& s, float low, F place) {
    Thing o{s.colour, low, {}, {}, {}, {}, 0, 0, 0};
    for (u32 i = 0; i < s.nv; i++) o.v.push_back(place(&SOLID_V[(s.v + i) * 3]));
    o.out.assign(o.v.size(), {0, 0, 0});
    V3 mid{0, 0, 0};
    for (V3 p : o.v) mid = mid + p * (1.f / (float)s.nv);
    float volume = 0; // which way round its faces go
    for (u32 i = 0; i < s.ni; i += 3) volume += dot(o.v[SOLID_I[s.i + i]] - mid, cross(o.v[SOLID_I[s.i + i + 1]] - mid, o.v[SOLID_I[s.i + i + 2]] - mid));
    for (u32 i = 0; i < s.ni; i += 3) {
        std::array<int, 3> t = {SOLID_I[s.i + i], SOLID_I[s.i + i + 1], SOLID_I[s.i + i + 2]};
        if (volume < 0) std::swap(t[1], t[2]);
        const V3 n = cross(o.v[(size_t)t[1]] - o.v[(size_t)t[0]], o.v[(size_t)t[2]] - o.v[(size_t)t[0]]);
        if (dot(n, n) < 1e-3f) continue;
        o.t.push_back(t); o.n.push_back(unit(n));
        for (int k : t) o.out[(size_t)k] = o.out[(size_t)k] + unit(n);
    }
    for (V3& n : o.out) n = unit(n);
    return o;
}
void finish(Things& o, bool worn) { // its corners for the graphics card: colour 1 is what the game gives hands and feet, 2 the team's
    auto s = [](V3 a) { return std::array<float, 3>{a.x, a.y, a.z}; };
    auto put = [&](V3 at, V3 n, V3 out, Rgb c, float low, int kind) {
        const auto p = s(at), q = s(n), r = s(out);
        o.solid.points.push_back(solid_point({p[0], p[1], p[2]}, {q[0], q[1], q[2]}, {r[0], r[1], r[2]}, {(u8)c.r, (u8)c.g, (u8)c.b}, low, kind));
    };
    for (Thing& t : o.all) {
        const int kind = !worn && !t.on ? SOLID_CLOTH : t.colour == 0x1000000 ? SOLID_CLOTH + 1 : SOLID_OWN;
        const Rgb c = kind == SOLID_OWN ? rgb(t.colour) : Rgb{255, 255, 255};
        t.ink = (u16)o.solid.points.size();
        for (size_t i = 0; i < t.v.size(); i++) put(t.v[i], {0, 0, 0}, t.out[i], {13, 13, 14}, 0, SOLID_INK);
        t.seen = (u16)o.solid.points.size();
        for (size_t i = 0; i < t.t.size(); i++) for (int k : t.t[i]) put(t.v[(size_t)k], t.n[i], {0, 0, 0}, c, t.low, kind);
        t.back = (u16)o.solid.points.size();
        if (worn) for (size_t i = 0; i < t.t.size(); i++) for (int k : t.t[i]) put(t.v[(size_t)k], t.n[i], {0, 0, 0}, c, t.low, kind | SOLID_DARK);
    }
    o.solid.done();
}
const Things& worn(int look, float rim = 0) { // from the rim up
    static std::map<std::pair<int, int>, Things>& all = *new std::map<std::pair<int, int>, Things>; // never freed, as s_shapes
    Things& a = all[{look, (int)rim}];
    if (a.solid.made) return a;
    for (int i = 0; look >= 0 && i < WORN_OF[look][1]; i++) { const Solid& s = WORN[WORN_OF[look][0] + i]; bool some = rim <= 0; for (u32 k = 0; k < s.nv; k++) some |= from_drawing(&SOLID_V[(s.v + k) * 3]).x > rim; if (some) a.all.push_back(thing(s, s.low, [rim](const float* p) { V3 q = from_drawing(p); q.x = std::max(q.x, rim); return q; })); }
    finish(a, true);
    return a;
}
// A place in the drawing of a part, or in a pack's model of it, in the part's own axes. A drawing has x to the right of who looks
// at the Buddy, y up and z towards them; 0, 0, 0 is on the ground between the feet for a body, on the ground under
// the ankle for a foot, in the middle of the palm for a hand
V3 laid(HdBuddy::Part part, V3 p) {
    if (part == HdBuddy::BODY) return {FOOT + p.y, p.z, p.x};
    if (part == HdBuddy::HAND || part == HdBuddy::HAND_LEFT) return {42 + p.y, -4 - p.x, (part == HdBuddy::HAND ? 16.f : -16.f) + p.z}; // its fingers towards x, its thumb towards -y
    const bool left = part == HdBuddy::BOOT_LEFT || part == HdBuddy::BOOT_FAR_LEFT, far_ = part == HdBuddy::BOOT_FAR || part == HdBuddy::BOOT_FAR_LEFT;
    const V3 q = {42 + p.z, 30 - p.y, (left ? -2.f : 2.f) + p.x};
    if (!far_) return q;
    // from where the toes are to where the heel is, standing
    static const float TOES[2][3][3] = {{{-.17f, 0, -.985f}, {0, 1, 0}, {.985f, 0, -.17f}}, {{.2f, 0, -.98f}, {0, 1, 0}, {.98f, 0, .2f}}};
    static const float HEEL[2][3][3] = {{{-.17f, .02f, -.98f}, {.23f, .97f, -.02f}, {.96f, -.23f, -.17f}}, {{.18f, -.05f, -.98f}, {.26f, .97f, 0}, {.95f, -.25f, .19f}}};
    static const float OFF[2][3] = {{-11, 15, 62}, {11, 15, 62}};
    const float v[3] = {q.x, q.y, q.z};
    float w[3], o[3];
    for (int r = 0; r < 3; r++) w[r] = TOES[left][r][0] * v[0] + TOES[left][r][1] * v[1] + TOES[left][r][2] * v[2] + OFF[left][r];
    for (int c = 0; c < 3; c++) o[c] = HEEL[left][0][c] * w[0] + HEEL[left][1][c] * w[1] + HEEL[left][2][c] * w[2];
    return {o[0], o[1], o[2]};
}
const Things& limb(HdBuddy::Part part) {
    static Things all[HdBuddy::HIDDEN];
    Things& o = all[part];
    std::vector<Thing>& a = o.all;
    if (o.solid.made) return o;
    if (part == HdBuddy::HAND || part == HdBuddy::HAND_LEFT) {
        a.push_back(thing(PALM, .80f, [part](const float* p) { return laid(part, {p[0] * UNIT, p[1] * UNIT, p[2] * UNIT}); }));
        a.push_back(thing(THUMB, .80f, [part](const float* p) {
            const float c = std::cos(-.62f), s = std::sin(-.62f), x = p[0] * c - p[1] * s + .31f, y = p[0] * s + p[1] * c + .06f, z = p[2] + .08f;
            return laid(part, {x * UNIT, y * UNIT, z * UNIT}); }));
        finish(o, false);
        return o;
    }
    const auto place = [part](const float* p) { return laid(part, {p[0] * UNIT, p[1] * UNIT, p[2] * UNIT}); };
    a.push_back(thing(SOLE, .45f, place));
    a.push_back(thing(BOOT, .45f, place));
    a.push_back(thing(GLINT, GLINT.low, place));
    a.back().on = true;
    finish(o, false);
    return o;
}

// ---------------------------------------------------------------- a pack's models in place of the drawings
BuddyPartName name_of(HdBuddy::Part part) {
    switch (part) {
    case HdBuddy::HAND: return BUDDY_RIGHT_HAND;
    case HdBuddy::HAND_LEFT: return BUDDY_LEFT_HAND;
    case HdBuddy::BOOT: case HdBuddy::BOOT_FAR: return BUDDY_RIGHT_FOOT;
    case HdBuddy::BOOT_LEFT: case HdBuddy::BOOT_FAR_LEFT: return BUDDY_LEFT_FOOT;
    default: return BUDDY_BODY;
    }
}
// The model as that part has it: in the part's axes, in the team's colours, from the rim up
HdSolid model_solid(const BuddyModel& model, HdBuddy::Part part, int team, float rim) {
    HdSolid solid = model.solid;
    solid.id = 0; // another one for the card
    solid.picture = buddy_skin_painted(*model.solid.picture, model.in_team, CLOTHES[team].rgb);
    const V3 middle = laid(part, {0, 0, 0});
    const auto turn = [&](s16 (&way)[4]) { // a direction; its fourth number is something else
        const V3 turned = laid(part, {(float)way[0], (float)way[1], (float)way[2]}) - middle;
        const float axes[3] = {turned.x, turned.y, turned.z};
        for (int i = 0; i < 3; i++) way[i] = (s16)std::lround(std::clamp(axes[i], -32767.f, 32767.f));
    };
    for (HdBodyPoint& point : solid.points) {
        const V3 at = laid(part, {point.at[0], point.at[1], point.at[2]});
        point.at[0] = rim > 0 ? std::max(at.x, rim) : at.x;
        point.at[1] = at.y;
        point.at[2] = at.z;
        turn(point.out);
        turn(point.face);
    }
    solid.done();
    return solid;
}
// The model its pack has for that part, made when it is first seen; null: none, or one this renderer cannot draw
const HdSolid* own_model(const HdBuddy& b) {
    static std::map<std::array<int, 5>, HdSolid>& all = *new std::map<std::array<int, 5>, HdSolid>; // never freed, as s_shapes
    const BuddySkins& skins = buddy_pack(b.pack).skins;
    const BuddySkin& skin = skins.looks[b.look];
    const int number = skin.on ? skin.models[name_of(b.part)] : -1;
    if (number < 0 || !g_renderer->hd_textured()) return nullptr;
    const BuddyModel& model = skins.models[(size_t)number];
    const int team = model.in_team ? b.team : 0;
    const float rim = b.part == HdBuddy::BODY ? b.rim : 0;
    const auto [it, made] = all.try_emplace({b.pack, number, b.part, team, (int)rim});
    if (made) it->second = model_solid(model, b.part, team, rim);
    return &it->second;
}

// ---------------------------------------------------------------- drawing
using M3 = double[3][3];
bool turned_back(const M3& m, double (&o)[3][3]) {
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
        const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
        o[r][c] = (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det;
    }
    return true;
}
void times(const M3& a, const M3& b, double (&o)[3][3]) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c]; }

struct View { // from a part to the screen
    double m[3][3], at[3];
    float ox, oy, h, wide, row[3], k; // row: 1 / the rows' lengths: the game squeezes the picture through the matrix
    V3 eye, light;
    struct Seen { float x, y, w; };
    Seen lift(V3 p) const { // not divided yet
        return {(float)(m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + at[0]), (float)(m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + at[1]), (float)(m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + at[2])};
    }
    HdVertex place(const Seen& c) const { const float d = h / c.w; return {ox + c.x * d * wide, oy + c.y * d, c.w / 4096, 0, 0, 0}; }
    float lit(V3 n, float low) const { // the mock-up's
        const V3 v = unit({(float)(m[0][0] * n.x + m[0][1] * n.y + m[0][2] * n.z) * row[0], (float)(m[1][0] * n.x + m[1][1] * n.y + m[1][2] * n.z) * row[1], (float)(m[2][0] * n.x + m[2][1] * n.y + m[2][2] * n.z) * row[2]});
        const float t = std::clamp((dot(v, light) + .35f) / 1.2f, 0.f, 1.f);
        return low + (1.03f - low) * t * t * (3 - 2 * t);
    }
};
void paint(HdVertex& v, Rgb c, float l) { auto u = [l](float k) { return (u8)std::clamp(k * l + .5f, 0.f, 255.f); }; v.r = u(c.r); v.g = u(c.g); v.b = u(c.b); }
void ink(HdVertex& v) { v.r = 13; v.g = 13; v.b = 14; }

// the lean: about a point low in the body, so that the feet stay under it
void lean(const HdBuddy& b, double (&e)[3][3], double (&off)[3]) {
    const double cp = std::cos(b.lean[0]), sp = std::sin(b.lean[0]), cr = std::cos(b.lean[1]), sr = std::sin(b.lean[1]), up = b.lean[2], thin = 1 / std::sqrt(up);
    const double pitch[3][3] = {{cp, -sp, 0}, {sp, cp, 0}, {0, 0, 1}}, roll[3][3] = {{cr, 0, sr}, {0, 1, 0}, {-sr, 0, cr}}; // to y, to -z
    times(pitch, roll, e);
    for (auto& r : e) { r[0] *= up; r[1] *= thin; r[2] *= thin; }
    const double p[3] = {FOOT + .3 * UNIT, 0, 0};
    for (int r = 0; r < 3; r++) off[r] = p[r] - (e[r][0] * p[0] + e[r][1] * p[1] + e[r][2] * p[2]);
}

bool view_of(const HdBuddy& b, View& v) {
    double e[3][3], off[3];
    for (int r = 0; r < 3; r++) { v.at[r] = b.at[r]; for (int c = 0; c < 3; c++) v.m[r][c] = b.m[r][c]; }
    if (b.part == HdBuddy::BODY) {
        lean(b, e, off);
        times(b.m, e, v.m);
        for (int r = 0; r < 3; r++) v.at[r] += b.m[r][0] * off[0] + b.m[r][1] * off[1] + b.m[r][2] * off[2];
    } else if ((b.part == HdBuddy::HAND || b.part == HdBuddy::HAND_LEFT) && !b.holds && b.bat[2] > 0) { // with the body, unless something is in it
        double back[3][3], t[3][3], w[3][3];
        if (turned_back(b.bm, back)) {
            lean(b, e, off);
            times(b.bm, e, t); times(t, back, w); // in the view
            times(w, b.m, v.m);
            const double d[3] = {b.at[0] - b.bat[0], b.at[1] - b.bat[1], b.at[2] - b.bat[2]};
            for (int r = 0; r < 3; r++) v.at[r] = b.bat[r] + w[r][0] * d[0] + w[r][1] * d[1] + w[r][2] * d[2] + b.bm[r][0] * off[0] + b.bm[r][1] * off[1] + b.bm[r][2] * off[2];
        }
    }
    double back[3][3];
    if (!turned_back(v.m, back)) return false;
    float eye[3];
    for (int r = 0; r < 3; r++) eye[r] = (float)-(back[r][0] * v.at[0] + back[r][1] * v.at[1] + back[r][2] * v.at[2]);
    v.eye = {eye[0], eye[1], eye[2]};
    for (int r = 0; r < 3; r++) v.row[r] = (float)(1 / std::sqrt(b.m[r][0] * b.m[r][0] + b.m[r][1] * b.m[r][1] + b.m[r][2] * b.m[r][2] + 1e-12));
    v.ox = b.ox; v.oy = b.oy; v.h = b.h; v.wide = b.wide;
    v.light = {b.light[0], b.light[1], b.light[2]};
    v.k = 1.5f * b.line / b.h * (float)v.at[2]; // the line: thicker than on the ground, as in the mock-up
    return v.at[2] > 16;
}

// how its things are seen
HdBodySeen things_seen(const View& v, const HdBuddy& b) {
    HdBodySeen s = {};
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) s.m[r][c] = (float)v.m[r][c]; s.m[r][3] = (float)v.at[r]; s.row[r] = v.row[r]; }
    s.screen[0] = v.ox; s.screen[1] = v.oy; s.screen[2] = v.h; s.screen[3] = v.wide;
    s.row[3] = std::max(v.k, 0.f);
    s.eye[3] = b.frozen && !b.white ? .46f : 0;
    s.light[0] = v.light.x; s.light[1] = v.light.y; s.light[2] = v.light.z; s.light[3] = b.white;
    for (int i = 0; i < 3; i++) { s.cloth[0][i] = (float)(b.colour >> 8 * i & 255); s.cloth[1][i] = CLOTHES[b.team].rgb[0][i]; }
    return s;
}

// things, the farthest first, each with the line around it. body: only what is before the body's side (1) or behind it (-1)
void put_things(const View& v, const std::vector<const Things*>& sets, int body, HdShown& out) {
    struct Far_ { float d; const Thing* t; const HdSolid* s; };
    struct Near_ { float d; int i; };
    static std::vector<Far_> order;
    static std::vector<float> deep;
    static std::vector<Near_> faces;
    static std::vector<int> back; // painted first: folds of a thin thing leave no gaps
    order.clear();
    for (const Things* a : sets) for (const Thing& t : a->all) { float d = 0; for (V3 p : t.v) d += v.lift(p).w; order.push_back({t.on ? order.back().d : d / (float)t.v.size(), &t, &a->solid}); }
    std::stable_sort(order.begin(), order.end(), [](const Far_& x, const Far_& y) { return x.d > y.d; });
    const HdSolid* was = nullptr;
    for (const Far_& f : order) {
        const Thing& t = *f.t;
        if (f.s != was) out.begin(was = f.s, 0);
        deep.clear();
        for (V3 p : t.v) deep.push_back(v.lift(p).w);
        auto here = [&](const std::array<int, 3>& c) {
            if (!body) return true;
            const V3 mid = (t.v[(size_t)c[0]] + t.v[(size_t)c[1]] + t.v[(size_t)c[2]]) * (1 / 3.f);
            return (dot(side_of(mid), v.eye - mid) > 0 ? 1 : -1) == body;
        };
        faces.clear(); back.clear();
        for (size_t i = 0; i < t.t.size(); i++) {
            const auto& c = t.t[i];
            if (!here(c)) continue;
            if (dot(t.n[i], v.eye - t.v[(size_t)c[0]]) > 0) faces.push_back({deep[(size_t)c[0]] + deep[(size_t)c[1]] + deep[(size_t)c[2]], (int)i});
            else {
                if (v.k > 0 && !t.on) for (int k : c) out.order.push_back((u16)(t.ink + k));
                if (body) back.push_back((int)i);
            }
        }
        std::stable_sort(faces.begin(), faces.end(), [](const Near_& x, const Near_& y) { return x.d > y.d; });
        for (int i : back) for (int k = 0; k < 3; k++) out.order.push_back((u16)(t.back + i * 3 + k));
        for (const Near_& q : faces) for (int k = 0; k < 3; k++) out.order.push_back((u16)(t.seen + q.i * 3 + k));
    }
    out.end();
}

Rgb face_colour(float y, bool cold) { // the helmet's shade on the top of the face
    const float t = std::clamp((y / 1024 - .30f) / .28f, 0.f, 1.f);
    if (cold) return mix({143, 180, 200}, {207, 233, 247}, std::min(1.f, t / .3f));
    return t < .16f ? mix({141, 146, 150}, {226, 229, 230}, t / .16f) : mix({226, 229, 230}, {255, 255, 255}, std::min(1.f, (t - .16f) / .14f));
}

bool put_body(const View& v, const HdBuddy& b, std::vector<HdVertex>& out) {
    ahead_done();
    const Grid& g = grid();
    const int N = LINE * (ROWS + 1);
    static View::Seen c[LINE * (ROWS + 1)];
    static float l[LINE * (ROWS + 1)];
    static bool seen[AROUND * ROWS];
    for (int i = 0; i < N; i++) { V3 p = g.p[i]; p.x = std::max(p.x, b.rim); c[i] = v.lift(p); if (c[i].w < 16) return false; l[i] = v.lit(g.n[i], .84f); }
    for (int i = 0; i < AROUND * ROWS; i++) seen[i] = dot(g.face[i], v.eye - g.p[i / AROUND * LINE + i % AROUND]) > 0;
    auto quad = [&](const HdVertex (&q)[4]) { for (int k : {0, 1, 2, 1, 3, 2}) out.push_back(q[k]); };
    if (v.k > 0) for (int j = 0; j < ROWS; j++) for (int i = 0; i < AROUND; i++) { // its far side, grown
        if (seen[j * AROUND + i]) continue;
        HdVertex q[4];
        for (int k = 0; k < 4; k++) { const int n = (j + (k >> 1)) * LINE + i + (k & 1); V3 p = g.p[n] + g.n[n] * v.k; if (b.rim > 0) p.x = std::max(p.x, b.rim - v.k); q[k] = v.place(v.lift(p)); ink(q[k]); }
        quad(q);
    }
    const std::vector<Paint>& painted = paints(pic_of(b.pack, b.look, b.mood));
    for (size_t k = 0; k < (b.white ? 1 : painted.size()); k++) {
        const u32 colour = painted[k].colour;
        const u8 (&team)[2][3] = CLOTHES[b.team].rgb;
        Rgb plain = colour < 0x1000000 ? rgb(colour) : colour < 0x3000000 ? Rgb{(float)team[(colour >> 24) - 1][0], (float)team[(colour >> 24) - 1][1], (float)team[(colour >> 24) - 1][2]} : colour == 0x3000000 ? rgb(b.team == team_colours::YELLOW ? 0xF4F4F0 : 0xF7DC00) : Rgb{255, 255, 255};
        if (b.white) plain = {255, 255, 255};
        const bool shaded = colour >= 0x4000000, cold = colour == 0x5000000;
        auto tint = [&](Rgb q) { return b.frozen && !b.white ? mix(q, {191, 230, 250}, .46f) : q; };
        plain = tint(plain);
        const Area& a = *painted[k].area;
        if (a.whole) {
            for (int j = 0; j < ROWS; j++) for (int i = 0; i < AROUND; i++) {
                if (!seen[j * AROUND + i]) continue;
                HdVertex q[4];
                for (int m = 0; m < 4; m++) { const int n = (j + (m >> 1)) * LINE + i + (m & 1); q[m] = v.place(c[n]); paint(q[m], plain, l[n]); }
                quad(q);
            }
            continue;
        }
        for (const Bit& s : a.bits) {
            if (!seen[s.cell]) continue;
            const int j = s.cell / AROUND, i = s.cell % AROUND, n = j * LINE + i;
            HdVertex q[8];
            for (int m = 0; m < s.n && m < 8; m++) {
                const float x = a.at[s.first + (u32)m][0], y = a.at[s.first + (u32)m][1], w0 = (1 - x) * (1 - y), w1 = x * (1 - y), w2 = (1 - x) * y, w3 = x * y;
                const View::Seen &c0 = c[n], &c1 = c[n + 1], &c2 = c[n + LINE], &c3 = c[n + LINE + 1];
                q[m] = v.place({c0.x * w0 + c1.x * w1 + c2.x * w2 + c3.x * w3, c0.y * w0 + c1.y * w1 + c2.y * w2 + c3.y * w3, c0.w * w0 + c1.w * w1 + c2.w * w2 + c3.w * w3});
                paint(q[m], shaded ? tint(face_colour(g.y[j] + (g.y[j + 1] - g.y[j]) * y, cold)) : plain, l[n] * w0 + l[n + 1] * w1 + l[n + LINE] * w2 + l[n + LINE + 1] * w3);
            }
            for (int m = 2; m < s.n && m < 8; m++) { out.push_back(q[0]); out.push_back(q[m - 1]); out.push_back(q[m]); }
        }
    }
    return true;
}

// put_body() for the card. false: too near for it, or so large that hd_model() may leave the buddy out
bool body_seen(const View& v, const HdBuddy& b, HdBody& o) {
    HdBodySeen& s = o.seen;
    s = {};
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) s.m[r][c] = (float)v.m[r][c]; s.m[r][3] = (float)v.at[r]; s.row[r] = v.row[r]; }
    s.screen[0] = v.ox; s.screen[1] = v.oy; s.screen[2] = v.h; s.screen[3] = v.wide;
    s.row[3] = v.k;
    s.eye[0] = v.eye.x; s.eye[1] = v.eye.y; s.eye[2] = v.eye.z; s.eye[3] = b.frozen && !b.white ? .46f : 0;
    s.light[0] = v.light.x; s.light[1] = v.light.y; s.light[2] = v.light.z; s.light[3] = b.white;
    const Rgb trim = rgb(b.team == team_colours::YELLOW ? 0xF4F4F0 : 0xF7DC00);
    for (int i = 0; i < 3; i++) for (int k = 0; k < 2; k++) s.cloth[k][i] = CLOTHES[b.team].rgb[k][i];
    s.cloth[2][0] = trim.r; s.cloth[2][1] = trim.g; s.cloth[2][2] = trim.b;
    o.x0 = o.y0 = 1e9f; o.x1 = o.y1 = -1e9f;
    const float grown = std::max(v.k, 0.f), r = (R + grown) * 1.09f; // eight corners outside the circle
    for (int e = 0; e < 2; e++) for (int i = 0; i < 8; i++) {
        const float th = (float)i * .7853982f;
        const View::Seen c = v.lift({e ? FOOT + TALL + grown : FOOT - grown, r * std::cos(th), r * std::sin(th)});
        if (c.w < 16) return false;
        const HdVertex q = v.place(c);
        o.x0 = std::min(o.x0, q.x); o.x1 = std::max(o.x1, q.x); o.y0 = std::min(o.y0, q.y); o.y1 = std::max(o.y1, q.y);
    }
    return o.x1 - o.x0 < 1024 && o.y1 - o.y0 < 1024;
}

// a flat sign facing the screen, by its place from the top of the hat: to the right, up, and its side, in the drawings' measure
void put_sign(const View& v, int pic, float right, float up, float side, std::vector<HdVertex>& out) {
    const View::Seen top = v.lift({FOOT + TALL, 0, 0});
    if (top.w < 16 || side <= 0) return;
    const float kx = UNIT * v.h / top.w * v.wide / v.row[0] * v.row[2], ky = UNIT * v.h / top.w / v.row[1] * v.row[2];
    const HdVertex mid = v.place(top);
    for (int k = 0; k < PICS[pic][1]; k++) {
        const PaintOp& o = OPS[PIC_OPS[PICS[pic][0] + k]];
        for (u32 i = 0; i < o.ni; i++) {
            const u32 p = o.p + OP_I[o.i + i];
            HdVertex q = mid;
            q.x += (right + (OP_P[p * 2] / 2048.f - .5f) * side) * kx;
            q.y -= (up - (OP_P[p * 2 + 1] / 2048.f - .5f) * side) * ky;
            paint(q, rgb(o.colour), 1);
            out.push_back(q);
        }
    }
}
} // namespace

bool hd_buddy_round(const HdBuddy& b, HdRound& o) {
    View v;
    double back[3][3];
    if (b.part == HdBuddy::NONE || b.part == HdBuddy::HIDDEN || b.at[2] < 16 || !view_of(b, v) || !turned_back(v.m, back)) return false;
    o.body = b.part == HdBuddy::BODY;
    o.n = 0;
    if (!o.body) for (const Thing& t : limb(b.part).all) {
        if (t.on || o.n == 2) continue;
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (V3 p : t.v) { const float q[3] = {p.x, p.y, p.z}; for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], q[k]); hi[k] = std::max(hi[k], q[k]); } }
        for (int k = 0; k < 3; k++) { o.mid[o.n][k] = (lo[k] + hi[k]) / 2; o.half[o.n][k] = (hi[k] - lo[k]) / 2; }
        o.n++;
    }
    o.eye[0] = v.eye.x; o.eye[1] = v.eye.y; o.eye[2] = v.eye.z;
    for (int r = 0; r < 3; r++) { o.at[r] = (float)v.at[r]; for (int c = 0; c < 3; c++) { o.back[r][c] = (float)back[r][c]; o.m[r][c] = (float)v.m[r][c]; } }
    return true;
}

bool HdRound::before(const float (&at)[3], float& by) const {
    float d[3], from = 1e9f, to = -1e9f; // of the way from the camera to that place: where it goes into the thing and out
    for (int r = 0; r < 3; r++) d[r] = back[r][0] * at[0] + back[r][1] * at[1] + back[r][2] * at[2];
    auto egg = [&](const float (&mid)[3], const float (&half)[3]) {
        float a = 0, h = 0, q = -1;
        for (int k = 0; k < 3; k++) { const float e = (eye[k] - mid[k]) / half[k], w = d[k] / half[k]; a += w * w; h += e * w; q += e * e; }
        q = h * h - a * q;
        if (q <= 0 || a <= 0) return;
        from = std::min(from, (-h - std::sqrt(q)) / a); to = std::max(to, (-h + std::sqrt(q)) / a);
    };
    if (body) {
        egg({HIGH, 0, 0}, {R, R, R}); egg({LOW, 0, 0}, {.72f * R, R, R});
        const float a = d[1] * d[1] + d[2] * d[2], h = eye[1] * d[1] + eye[2] * d[2], q = h * h - a * (eye[1] * eye[1] + eye[2] * eye[2] - R * R);
        if (q > 0 && a > 0) for (float t : {(-h - std::sqrt(q)) / a, (-h + std::sqrt(q)) / a})
            if (const float x = eye[0] + t * d[0]; x >= LOW && x <= HIGH) { from = std::min(from, t); to = std::max(to, t); }
    }
    for (int i = 0; i < n; i++) egg(mid[i], half[i]);
    if (from > to) return false;
    by = (from - 1) * at[2];
    return true;
}

int hd_buddy_pieces(const BuddyTile& t) {
    const Grid& g = grid();
    const int w = 2048 / AROUND;
    int rows = 0;
    for (int j = 0; j < ROWS; j++) rows += std::min((float)t.y1, g.y[j]) - std::max((float)t.y0, g.y[j + 1]) >= .01f;
    return rows * ((t.x1 - 1) / w - t.x0 / w + 1);
}

int hd_buddy_pic(const HdBuddy& b) { return b.part == HdBuddy::BODY ? pic_of(b.pack, b.look, b.mood) : -1; }

static HdBodyShape make_shape(int pic) { // what put_body() reads, in its order
    HdBodyShape o;
    const Grid& g = grid();
    auto whole = [](float k) { return (s16)std::lround(std::clamp(k, -1.f, 1.f) * 32767); };
    auto point = [&](int cell, float x, float y, Rgb c, int slot) {
        const int n = cell / AROUND * LINE + cell % AROUND;
        const float w[4] = {(1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y};
        const V3 p = g.p[n] * w[0] + g.p[n + 1] * w[1] + g.p[n + LINE] * w[2] + g.p[n + LINE + 1] * w[3];
        const V3 out = g.n[n] * w[0] + g.n[n + 1] * w[1] + g.n[n + LINE] * w[2] + g.n[n + LINE + 1] * w[3], f = g.face[cell];
        o.points.push_back({{p.x, p.y, p.z}, {whole(out.x), whole(out.y), whole(out.z), 0}, {whole(f.x), whole(f.y), whole(f.z), whole(dot(f, g.p[n]) / 512)},
                            {(u8)(c.r + .5f), (u8)(c.g + .5f), (u8)(c.b + .5f)}, (u8)slot});
    };
    auto cells = [&](Rgb c, int slot) {
        for (int i = 0; i < AROUND * ROWS; i++) {
            const size_t from = o.points.size();
            for (int m = 0; m < 4; m++) point(i, (float)(m & 1), (float)(m >> 1), c, slot);
            for (int k : {0, 1, 2, 1, 3, 2}) o.corners.push_back((u16)(from + (size_t)k));
        }
    };
    cells({13, 13, 14}, 4);
    o.line = (u32)o.corners.size();
    for (const Paint& one : paints(pic)) {
        const u32 colour = one.colour;
        const Rgb plain = colour < 0x1000000 ? rgb(colour) : Rgb{255, 255, 255};
        const int slot = colour >= 0x1000000 && colour <= 0x3000000 ? (int)(colour >> 24) : 0;
        const Area& a = *one.area;
        if (a.whole) cells(plain, slot);
        else for (const Bit& s : a.bits) {
            const size_t from = o.points.size();
            const int j = s.cell / AROUND, n = std::min<int>(s.n, 8);
            for (int m = 0; m < n; m++) {
                const float x = a.at[s.first + (u32)m][0], y = a.at[s.first + (u32)m][1];
                point(s.cell, x, y, colour >= 0x4000000 ? face_colour(g.y[j] + (g.y[j + 1] - g.y[j]) * y, colour == 0x5000000) : plain, slot);
            }
            for (int m = 2; m < n; m++) for (int c : {0, m - 1, m}) o.corners.push_back((u16)(from + (size_t)c));
        }
        if (!o.first) o.first = (u32)o.corners.size() - o.line;
    }
    if (o.points.size() > 65536) o = HdBodyShape();
    return o;
}

static HdBodyShape* s_shapes[BUDDY_PACKS]; // PACK_BODIES of them for each pack that is seen; never freed: the thread may still be at it when the program ends
const HdBodyShape& hd_buddy_shape(int pic) {
    ahead_done();
    HdBodyShape*& pack_shapes = s_shapes[pic / PACK_BODIES];
    if (!pack_shapes) pack_shapes = new HdBodyShape[PACK_BODIES];
    HdBodyShape& s = pack_shapes[pic % PACK_BODIES];
    if (s.points.empty()) s = make_shape(pic);
    return s;
}
void hd_buddy_ahead() {
    static bool begun;
    if (begun) return;
    begun = true;
    // only this machine's own: the others' packs come later, and their bodies are made when they are first seen
    for (int pack : {BUDDY_PACK_OWN, BUDDY_PACK_NONE}) if (!s_shapes[pack]) s_shapes[pack] = new HdBodyShape[PACK_BODIES];
    s_ahead = std::async(std::launch::async, [] {
        for (int body = 0; body < PACK_BODIES; body++) {
            const int pic = pic_of(BUDDY_PACK_OWN, body / MOODS, body % MOODS);
            s_shapes[pic / PACK_BODIES][body] = make_shape(pic);
        }
    });
}

bool hd_buddy_draw(const HdBuddy& b, HdShown& out, HdBody* body) {
    out.clear();
    View v;
    if (b.part == HdBuddy::NONE || b.part == HdBuddy::HIDDEN || !view_of(b, v)) return false;
    out.seen.push_back(things_seen(v, b));
    const HdSolid* const model = own_model(b);
    if (model && b.part != HdBuddy::BODY) { hd_textured_show(*model, HdBodySeen(out.seen[0]), out); return false; }
    std::vector<const Things*> things = {b.part == HdBuddy::BODY ? &worn(worn_look(b), b.rim) : &limb(b.part)};
    if (b.part == HdBuddy::BODY && b.frozen) things.push_back(&worn(ICE, b.rim));
    for (const Things* t : things) if (!t->all.empty() && !hd_solid_ahead(t->solid, out.seen[0])) return false;
    if (b.part != HdBuddy::BODY) { put_things(v, things, 0, out); return false; }
    const bool lit = !model && b.white && std::min({b.flash[0], b.flash[1], b.flash[2]}) < 255; // in a colour: on the processor, the card has only white
    const bool card = body && !model && !lit && b.rim <= 0 && body_seen(v, b, *body);
    put_things(v, things, -1, out);
    if (model) hd_textured_show(*model, HdBodySeen(out.seen[0]), out);
    else if (card) body->at = out.runs.size();
    else {
        out.begin(nullptr, 0);
        if (!put_body(v, b, out.v)) { out.clear(); return false; }
        out.end();
    }
    if (!model) put_paint(b, out);
    put_things(v, things, 1, out);
    if (lit) {
        std::vector<HdVertex> all;
        hd_solid_all(out, all);
        for (HdVertex& q : all) { q.r = (u8)(q.r * b.flash[0] / 255); q.g = (u8)(q.g * b.flash[1] / 255); q.b = (u8)(q.b * b.flash[2] / 255); }
        out.clear();
        out.begin(nullptr, 0);
        out.v = std::move(all);
        out.end();
    }
    out.begin(nullptr, 0);
    if (b.asleep) for (int i = 0; i < 2; i++) { // one after the other, up and away
        const float t = std::fmod(b.clock / 2.4f + (float)i * .5f, 1.f), size = std::min(1.f, std::min(t, 1 - t) * 6);
        put_sign(v, ASLEEP, .50f + .62f * t, .05f + .70f * t, (.34f + .26f * t) * size, out.v);
    }
    if (b.heal > 0) {
        static const float AT[3][3] = {{-1.15f, .10f, .38f}, {1.12f, .22f, .46f}, {.10f, .36f, .36f}};
        const float size = std::min(1.f, std::min(b.heal, 1 - b.heal) * 8);
        for (const float (&p)[3] : AT) put_sign(v, HEALED, p[0], p[1] + .35f * b.heal, p[2] * size, out.v);
    }
    out.end();
    return card;
}
