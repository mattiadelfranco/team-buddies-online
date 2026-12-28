// buddy_pose.cpp - a pack's animations on the Buddies drawn (buddy_pose.h).
//
// The game works out where each part of a unit is from its own poses (ENG 800ADD90), a matrix for each bone, and draws the
// part through it. Its rules read those poses too (where the palms are says where a carried crate is), so they are left
// alone: what the part is drawn through is taken apart into the camera's half and the pose's, and put together again with
// the pack's pose. What the unit is doing is read from its record; what needs a memory is kept here.
//
// A unit's own axes: x to its right, y down, z where it looks.
#include "buddy_pose.h"
#include "buddy_pack.h"
#include "region.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <unordered_map>

extern u64 g_dbg_frames; // sched.cpp: vblanks

namespace {

struct Place { double m[3][3], at[3]; };
const u64 CHANGE = 8;        // vblanks from one pose to the next
const float VBLANKS = 2;     // a tick of the game's

// Standing: where each part is, in the unit's axes. A foot is its toes; its heel, which the port draws whole from afar, is behind.
const Place REST[BUDDY_PARTS] = {
    {{{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, {0, -85, 0}},
    {{{.707, .707, 0}, {.707, -.707, 0}, {0, 0, -1}}, {190, -300, 35}},
    {{{-.707, -.707, 0}, {.707, -.707, 0}, {0, 0, 1}}, {-190, -300, 35}},
    {{{.2, 0, -.98}, {0, 1, 0}, {.98, 0, .2}}, {88, -27, 29}},
    {{{-.17, 0, -.985}, {0, 1, 0}, {.985, 0, -.17}}, {-88, -27, 29}},
};
const double HEEL[2][3][3] = {{{.18, -.05, -.98}, {.26, .97, 0}, {.95, -.25, .19}}, {{-.17, .02, -.98}, {.23, .97, -.02}, {.96, -.23, -.17}}}; // right, left
const double TOES_FROM_HEEL[2][3] = {{11, 15, 62}, {-11, 15, 62}};

void times(const double (&a)[3][3], const double (&b)[3][3], double (&o)[3][3]) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[r][c] = a[r][0] * b[0][c] + a[r][1] * b[1][c] + a[r][2] * b[2][c]; }
void on_its_side(const double (&a)[3][3], double (&o)[3][3]) { for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) o[r][c] = a[c][r]; }
Place after(const Place& a, const Place& b) { // b, then a
    Place o;
    times(a.m, b.m, o.m);
    for (int r = 0; r < 3; r++) o.at[r] = a.m[r][0] * b.at[0] + a.m[r][1] * b.at[1] + a.m[r][2] * b.at[2] + a.at[r];
    return o;
}
Place turn_back(const Place& a) { // of a place that only turns and moves
    Place o;
    on_its_side(a.m, o.m);
    for (int r = 0; r < 3; r++) o.at[r] = -(o.m[r][0] * a.at[0] + o.m[r][1] * a.at[1] + o.m[r][2] * a.at[2]);
    return o;
}
// between two places, square again
Place between(const Place& a, const Place& b, double t) {
    Place o;
    for (int r = 0; r < 3; r++) { o.at[r] = a.at[r] + (b.at[r] - a.at[r]) * t; for (int c = 0; c < 3; c++) o.m[r][c] = a.m[r][c] + (b.m[r][c] - a.m[r][c]) * t; }
    auto column = [&](int c) { return std::sqrt(o.m[0][c] * o.m[0][c] + o.m[1][c] * o.m[1][c] + o.m[2][c] * o.m[2][c]); };
    const double x = column(0);
    if (x < .05) return b; // half a turn apart
    for (int r = 0; r < 3; r++) o.m[r][0] /= x;
    const double along = o.m[0][0] * o.m[0][1] + o.m[1][0] * o.m[1][1] + o.m[2][0] * o.m[2][1];
    for (int r = 0; r < 3; r++) o.m[r][1] -= along * o.m[r][0];
    const double y = column(1);
    if (y < .05) return b;
    for (int r = 0; r < 3; r++) o.m[r][1] /= y;
    for (int r = 0; r < 3; r++) { const int p = (r + 1) % 3, q = (r + 2) % 3; o.m[r][2] = o.m[p][0] * o.m[q][1] - o.m[q][0] * o.m[p][1]; }
    return o;
}

// a part's place at a tick of an animation
Place place_of(const BuddyAnimation& a, int part, float tick) {
    const std::vector<BuddyKey>& keys = a.parts[part];
    size_t next = 0;
    while (next < keys.size() && keys[next].at <= tick) next++;
    BuddyKey from = keys[next ? next - 1 : a.loop ? keys.size() - 1 : 0], to = keys[next < keys.size() ? next : a.loop ? 0 : keys.size() - 1];
    if (a.loop && !next) from.at -= a.length;
    if (a.loop && next == keys.size()) to.at += a.length;
    float t = to.at > from.at ? std::clamp((tick - from.at) / (to.at - from.at), 0.f, 1.f) : 1;
    t = t * t * (3 - 2 * t); // slow at each key
    auto mid = [t](float x, float y) { return (double)(x + (y - x) * t); };
    const double degree = 3.14159265358979 / 180;
    const double f = mid(from.turn[0], to.turn[0]) * degree, r = mid(from.turn[1], to.turn[1]) * degree, o = mid(from.turn[2], to.turn[2]) * degree;
    const double pitch[3][3] = {{1, 0, 0}, {0, std::cos(f), std::sin(f)}, {0, -std::sin(f), std::cos(f)}};
    const double yaw[3][3] = {{std::cos(r), 0, std::sin(r)}, {0, 1, 0}, {-std::sin(r), 0, std::cos(r)}};
    const double roll[3][3] = {{std::cos(o), -std::sin(o), 0}, {std::sin(o), std::cos(o), 0}, {0, 0, 1}};
    double leaning[3][3], turned[3][3];
    times(pitch, roll, leaning);
    times(yaw, leaning, turned);
    Place p;
    times(turned, REST[part].m, p.m);
    p.at[0] = REST[part].at[0] + mid(from.move[0], to.move[0]);
    p.at[1] = REST[part].at[1] - mid(from.move[1], to.move[1]);
    p.at[2] = REST[part].at[2] + mid(from.move[2], to.move[2]);
    return p;
}

struct Doing { int move = -1; u32 clip = 0; float along = -1; }; // along: how far through it the game is, 0 to 1; -1: it has no say
struct Dancer {
    u64 seen = 0, since = 0, moved = 0;
    Doing doing;
    const BuddyAnimation* now = nullptr;
    u32 where[2] = {};
    Place shown[HdBuddy::HIDDEN] = {}, left[HdBuddy::HIDDEN] = {}; // the pose drawn last, and the one a change began with
    u64 shown_at[HdBuddy::HIDDEN] = {}, left_at[HdBuddy::HIDDEN] = {};
    Place camera = {};
    u64 camera_at = 0;
    int camera_group = 0;
};
std::unordered_map<u32, Dancer> s_dancers;

bool in_ram(u32 a) { return (a & 0x1FFFFFFF) < 0x1000000 && (a & 0x1FFFFFFF) > 0xFFFF && !(a & 3); }

Doing doing_of(u32 u, bool moved) {
    Doing d;
    if (hd_buddy_ridden() || mem_read32(u + 264) & 0x100 || mem_read32(u + 80) & 0x400) return d; // in a vehicle, dying, in the ice
    const float frame = (float)(s16)mem_read16(u + 708);
    if (const u32 clip = mem_read32(u + 752); in_ram(clip)) { // ENG 80095D64 made it: its first and last frame, whose, what it is
        const float first = (float)(s16)mem_read16(clip + 2), last = (float)(s16)mem_read16(clip + 4);
        const float along = last > first ? std::clamp((frame - first) / (last - first), 0.f, 1.f) : 0;
        d.clip = clip;
        switch (mem_read16(clip + 8) & 0x75FE) {
        case 4: d.move = BUDDY_JUMP; d.along = along; break;
        case 8: d.move = BUDDY_KICK; d.along = along; break;
        case 0x80: d.move = BUDDY_ORDER; d.along = along; break;
        case 0x400: d.move = BUDDY_BRAKE; d.along = along; break;
        case 0x10: d.move = BUDDY_IDLE; break;
        case 0x20: d.move = BUDDY_LOOKOUT; break;
        case 0x40: d.move = BUDDY_VICTORY; break;
        case 0x100: d.move = BUDDY_CELEBRATE; break;
        case 0x4000: d.move = BUDDY_DEFEAT; break;
        }
        return d;
    }
    if (const u32 walk = mem_read32(u + 760); in_ram(walk)) { // ENG 80095C74: from where to where its steps come round
        const float first = (float)(s16)mem_read16(walk + 4), n = (float)(s16)mem_read16(walk + 6) - first + 1;
        d.move = BUDDY_WALK;
        d.along = n > 1 ? (frame - first) / n - std::floor((frame - first) / n) : 0;
        return d;
    }
    if (!moved && !((mem_read32(u + 736) | mem_read32(u + 740)) & ~0x10u)) d.move = BUDDY_STILL;
    return d;
}

// once a vblank: what the unit is doing now, and which animation that is
void look_at(Dancer& d, const HdBuddy& b) {
    const u64 now = g_dbg_frames;
    if (d.seen == now) return;
    const bool fresh = !d.seen || now < d.seen || now - d.seen > 60;
    if (fresh) d = Dancer();
    d.seen = now;
    const u32 where[2] = {mem_read32(b.unit + 8), mem_read32(b.unit + 12)};
    if (where[0] != d.where[0] || where[1] != d.where[1]) d.moved = now;
    d.where[0] = where[0]; d.where[1] = where[1];
    const Doing doing = doing_of(b.unit, !fresh && now - d.moved < CHANGE);
    const bool same = !fresh && doing.move == d.doing.move && doing.clip == d.doing.clip;
    d.doing = doing;
    if (same) return;
    std::vector<const BuddyAnimation*> can;
    for (const BuddyAnimation& a : buddy_pack(b.pack).animations) if (a.move == doing.move && a.looks >> b.look & 1) can.push_back(&a);
    const BuddyAnimation* was = d.now;
    d.now = can.empty() ? nullptr : can[(size_t)((now * 2654435761u + b.unit) >> 9) % can.size()]; // not from the game's random numbers
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (tell) plog("pose: %08X move %d animation %d at %llu\n", b.unit, doing.move, d.now ? (int)(d.now - buddy_pack(b.pack).animations.data()) + 1 : 0, (unsigned long long)now);
    if (!was && !d.now) return;
    d.since = now;
    for (int i = 0; i < HdBuddy::HIDDEN; i++) { d.left[i] = d.shown[i]; d.left_at[i] = !fresh && d.shown_at[i] && now - d.shown_at[i] < CHANGE ? now : 0; }
}

} // namespace

void buddy_pose(const HdBuddy& b, double (&m)[3][3], double (&at)[3]) {
    if (buddy_pack(b.pack).animations.empty() || !b.unit || b.part == HdBuddy::NONE || b.part >= HdBuddy::HIDDEN || !hd_buddy_in_battle(b.unit)) return;
    static const int PART[] = {-1, BUDDY_BODY, BUDDY_RIGHT_HAND, BUDDY_LEFT_HAND, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT, BUDDY_RIGHT_FOOT, BUDDY_LEFT_FOOT};
    static const int BONE[] = {-1, 0, 5, 7, 4, 2, 3, 1}; // of the game's skeleton
    const int part = PART[b.part];
    Dancer& d = s_dancers[b.unit];
    look_at(d, b);
    const u64 now = g_dbg_frames;
    // the camera's half: what the game draws the part through, without its pose
    const u32 poses = mem_read32(b.unit + 100), bones = in_ram(poses) ? mem_read32(poses + 4) : 0;
    if (!in_ram(bones)) return;
    const Place drawn = [&] { Place p; for (int r = 0; r < 3; r++) { p.at[r] = at[r]; for (int c = 0; c < 3; c++) p.m[r][c] = m[r][c]; } return p; }();
    Place game;
    const u32 bone = bones + (u32)BONE[b.part] * 32;
    for (int k = 0; k < 9; k++) game.m[k / 3][k % 3] = (s16)mem_read16(bone + (u32)k * 2) / 4096.0;
    for (int k = 0; k < 3; k++) game.at[k] = (s32)mem_read32(bone + 20 + (u32)k * 4);
    if (part == BUDDY_BODY && game.at[0] == 0 && game.at[1] == 0 && game.at[2] == 0) return; // a unit whose first pose is still to come
    Place camera = after(drawn, turn_back(game));
    if (part >= BUDDY_RIGHT_FOOT) { // the game turns the feet of who stands on the way: the body's camera, drawn just before
        if (d.camera_at != now || d.camera_group != b.group) return;
        camera = d.camera;
        // a row of the camera is as long as the picture is squeezed that way: its inverse is its side view over the lengths squared
        Place back;
        double n[3];
        for (int r = 0; r < 3; r++) n[r] = camera.m[r][0] * camera.m[r][0] + camera.m[r][1] * camera.m[r][1] + camera.m[r][2] * camera.m[r][2];
        if (n[0] < 1e-9 || n[1] < 1e-9 || n[2] < 1e-9) return;
        for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) back.m[r][c] = camera.m[c][r] / n[c];
        for (int r = 0; r < 3; r++) back.at[r] = -(back.m[r][0] * camera.at[0] + back.m[r][1] * camera.at[1] + back.m[r][2] * camera.at[2]);
        game = after(back, drawn);
    } else if (part == BUDDY_BODY) { d.camera = camera; d.camera_at = now; d.camera_group = b.group; }

    Place to = game;
    const bool hand = part == BUDDY_RIGHT_HAND || part == BUDDY_LEFT_HAND;
    const bool ours = d.now && !d.now->parts[part].empty() && !(hand && b.holds); // what it holds is where the game's hands are
    if (ours) {
        const BuddyAnimation& a = *d.now;
        float tick = d.doing.along >= 0 ? d.doing.along * a.length : (float)(now - d.since) / VBLANKS;
        if (a.loop) tick = std::fmod(tick, a.length);
        to = place_of(a, part, tick);
        if (b.part == HdBuddy::BOOT_FAR || b.part == HdBuddy::BOOT_FAR_LEFT) { // drawn from the heel
            const int left = b.part == HdBuddy::BOOT_FAR_LEFT;
            double rest[3][3], turned[3][3];
            on_its_side(REST[part].m, rest);
            times(to.m, rest, turned);
            times(turned, HEEL[left], to.m);
            for (int r = 0; r < 3; r++) to.at[r] -= turned[r][0] * TOES_FROM_HEEL[left][0] + turned[r][1] * TOES_FROM_HEEL[left][1] + turned[r][2] * TOES_FROM_HEEL[left][2];
        }
    }
    const bool changing = now - d.since < CHANGE && d.left_at[b.part] == d.since && d.since;
    if (changing) to = between(d.left[b.part], to, (double)(now - d.since + 1) / (double)(CHANGE + 1));
    d.shown[b.part] = to; d.shown_at[b.part] = now;
    if (!ours && !changing) return;
    const Place o = after(camera, to);
    for (int r = 0; r < 3; r++) { at[r] = o.at[r]; for (int c = 0; c < 3; c++) m[r][c] = o.m[r][c]; }
}
