// hud_views.cpp - the battle HUD: the radar, the buddies' pods, health, ammo and the
// scores, read from the game's memory by its own routines' hooks (recomp/region_pal.inc) while they draw them.
//
// The routines run once a view (split screen: up to 4), and which of a frame's views reach the screen is known only
// when its list goes out (online the other players' are left out), so what a view shows is kept as a record until then.
// Everything here only reads the emulated memory: the simulation is the same with or without it.
// The routines (USA addresses; docs of the unit's and the team's fields at their uses):
//   800A3480  a view's HUD: a0 the view (+0 its s16 x, y, w, h on the screen)
//   80089240  the round radar, around the unit the player steers; 80088A28 a mark on it
//   80089C50  the map all players share with 3 or 4 views, in the middle; 80088F78 a mark on it
//   80079510  the pods; 80079A14 a pod, 8007A044 the badge on it
//   ENG 800A6CB4 (Europe)  Domination's markers, one for each zone (800A6E60 in split screen)
//   80091B3C  a counter, 8009200C its icon; 8009268C the teams' scores
// Eight missions have a third counter, what is done of what they ask for, with a picture of it: it goes above the two.
// The base's health, below them, is the port's own: the game shows none (base_left).
#include "hud_views.h"
#include "region.h"
#include "rec.h"
#include "hud_hd.h"
#include "platform_common.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace {

const u32 CFG = ra(0x8004B394u);        // u16 +0 views, +2 players, +18 battle type, u32 +8 split layout (0: one view)
const u32 CLOCK = ra(0x800BDF9Cu);      // ticks of the battle
const u32 SCREEN_W = ra(0x80046B2Cu), SCREEN_H = ra(0x80046B2Eu);
const u32 TEAMS = ra(0x800BAC58u), TEAM_SIZE = 228;
const u32 PLAYING_TEAMS = ra(0x800BE814u); // how many teams the game's own scores (80094C28) go through; 800C04B0 can be more: teams that are not in the battle
const u32 UNIT_MARK = ra(0x8008960Cu), UNIT_MARK_MAP = ra(0x80089D0Cu); // where the unit loops' marks return to
const int BOMB_BALL = 4;

struct Pod { HdPod p; int toy = -1, place = -1; }; // place: in its team's list (team +56)
struct Bar { int x, h; float full; };
struct Counter { bool on = false; std::string text; int icon = 0; float pulse = 1; };
struct View {
    bool map = false;                       // the shared map: only blips and alarm
    float x = 0, y = 0, w = 1, h = 1;       // its part of the picture
    int layout = 0;                         // 0 one view, 1 two, 2 three, 3 four
    u32 sent = 0;                           // bits of HUD_SRC_*
    std::vector<HdBlip> blips;
    bool alarm = false;
    std::vector<Pod> pods;                  // from the left
    int building = 0;                       // the item the team builds, 0 none
    bool free_build = false;
    std::vector<Bar> bars;                  // four missions' health bars, where the pods would be
    Counter count[2], goal;                 // health, ammo; what a mission counts
    int base = -1, base_team = 0;           // what is left of the player's base, -1 none; its colour
    float base_pulse = 1;
    std::vector<HdScore> scores;
    HdIcon zone_icon = HD_KEY;
    std::vector<int> zones;                 // Domination's, from the top: their owner's colour
};
// lists wait for the one before: some frames' views, and the one being built
const int KEPT = 32;
View s_view[KEPT];
int s_now = -1;
std::vector<View> s_next, s_shown;
std::vector<int> s_sent; // views of the list going out

View* open() { return s_now >= 0 ? &s_view[s_now % KEPT] : nullptr; }

View& begin() {
    s_now++;
    return s_view[s_now % KEPT] = View{};
}

s16 rs16(u32 a) { return (s16)mem_read16(a); }

Counter* counter_of(View& v, u32 kind) { return kind < 2 ? &v.count[kind] : kind == 3 ? &v.goal : nullptr; }
int rows_of(const View& v) { return 2 + v.goal.on + (v.base >= 0); } // the counters', one above the other

// the pictures of the missions' counters, by their number in the game's sheet (0 the heart, 1 the shell)
HdIcon goal_icon(int icon) {
    static const HdIcon k[] = {HD_RUBBISH, HD_MEDAL, HD_SHIRT, HD_PIG, HD_ALIEN, HD_PENGUIN, HD_ORANGE_FACE, HD_WHITE_FACE};
    return icon >= 2 && icon < 10 ? k[icon - 2] : HD_NONE;
}

bool base_hit(u32 unit) { // the player's own base was hit less than 200 ticks ago (+320); never in the missions
    if (!unit || mem_read32(CFG + 20)) return false;
    const u32 team = mem_read32(unit + 792), base = team ? mem_read32(team + 216) : 0;
    return base && mem_read32(CLOCK) - mem_read32(base + 320) < 200;
}

// what is left of a team's base, as the game counts it (GAME 800E5564 finds the building of each pad, ENG 80091130 hits it):
// the pad (team +216) has the building at +312 and at +308 whether it is lost; the building's health is +176 less +178, as
// a unit's. -1: no base (the missions), or one nothing can hurt (+184: the bits that ENG 80091174 leaves alone)
int base_left(u32 team) {
    const u32 pad = team ? mem_read32(team + 216) : 0, b = pad ? mem_read32(pad + 312) : 0;
    if (!b) return -1;
    if (mem_read32(pad + 308)) return 0;
    if (mem_read32(b + 184) & 0x100B0) return -1;
    return std::max(0, rs16(b + 176) - rs16(b + 178));
}

// a mark: shape 0 dot, 1 base, 2 base destroyed, 3 small square; colour: a team's, 3 also nobody's, 9 white
HdBlip mark(int shape, int colour, bool unit) {
    HdBlip b{HdBlip::BUDDY, 0, 0, colour};
    if (shape == 1) b.kind = HdBlip::BASE;
    else if (shape == 2) b.kind = HdBlip::BASE_LOST;
    else if (shape == 3) { b.kind = HdBlip::SQUARE; if (colour == 3 || colour > 8) b.team = HD_GREY; }
    else if (unit) b.kind = HdBlip::BUDDY;
    else if (colour == 9 && mem_read16(CFG + 18) == BOMB_BALL) b.kind = HdBlip::BALL;
    else if (colour == 9 || colour == 7) { b.kind = HdBlip::TARGET; b.team = colour == 9 ? HD_WHITE : HD_RED; }
    else { b.kind = HdBlip::NEUTRAL; b.team = HD_GREY; }
    return b;
}

int s_badge = -1;
u32 s_widget; // the pods' (+8 the unit steered)

// 80079510 draws the team's units from the right: the first of the list (team +88, places at +56, each one's next at
// *(team +92), the last FFFF and then the first again). Its own routines tell the badges: here the ones that went up in
// a puff, which it draws itself, are put in their places
void puffs(View& v) {
    const u32 unit = mem_read32(s_widget + 8);
    if (!unit) return;
    const u32 team = mem_read32(unit + 792), next = mem_read32(team + 92);
    std::vector<Pod> all;
    size_t drawn = v.pods.size(); // the last of them is the first of the list
    u32 at = mem_read32(team + 88);
    for (int i = 0; i < 32 && at != 0xFFFF; i++) {
        const u32 u = mem_read32(team + 56 + 4 * at);
        if (!u) break;
        const int dead = mem_read32(u + 264) & 0x100 ? mem_read16(u + 654) : 0; // ticks since it died
        if (dead < 5) {
            if (drawn) all.insert(all.begin(), v.pods[--drawn]);
        } else {
            Pod p;
            p.p.team = (int)mem_read32(team);
            p.p.puff = std::min(1.f, (float)(dead - 5) / 4); // 5 to 8 a puff; then nothing, its place kept
            if (dead < 9 || !all.empty()) all.insert(all.begin(), p);
        }
        at = mem_read16(next + 2 * at);
    }
    if (!drawn) v.pods = all; // else not as expected: what was drawn
}

} // namespace

int hud_view_now() { return s_now; }

void hud_src_view(u32 view) {
    View& v = begin();
    v.layout = (int)mem_read32(CFG + 8);
    const float w = (float)std::max<int>(1, mem_read16(SCREEN_W)), h = (float)std::max<int>(1, mem_read16(SCREEN_H));
    if (v.layout) v.x = rs16(view) / w, v.y = rs16(view + 2) / h, v.w = rs16(view + 4) / w, v.h = rs16(view + 6) / h;
}

void hud_view_enter(int src, u32 a0) {
    View* v = open();
    if (!v) return;
    if (src == HUD_SRC_RADAR) v->alarm = base_hit(mem_read32(a0));
    if (src == HUD_SRC_STATS) { // a0: the counter; its unit's team
        const u32 unit = mem_read32(a0), team = unit ? mem_read32(unit + 792) : 0;
        v->base = base_left(team);
        if (team) v->base_team = (int)mem_read32(team);
        // hit just now: as an icon of the game's that warns
        if (v->base > 0 && base_hit(unit)) v->base_pulse = 0.82f + 0.18f * std::fabs(std::sin((float)(mem_read32(CLOCK) % 1000) * 0.0628318f));
    }
    if (src == HUD_SRC_ICON) {
        s_widget = a0;
        s_badge = -1;
        const u32 unit = mem_read32(a0 + 8), team = unit ? mem_read32(unit + 792) : 0;
        if (team) v->building = (int)mem_read32(team + 4), v->free_build = mem_read32(team + 220) != 0;
    }
    if (src == HUD_SRC_SCORES) { // a0: the player's team; the others below it, unless 4 play here
        auto row = [&](u32 t, bool mine) { v->scores.push_back({(int)mem_read32(t), (int)mem_read32(t + 36), mine}); };
        row(a0, true);
        for (u32 i = 0; mem_read16(CFG + 2) != 4 && i < mem_read32(PLAYING_TEAMS) && i < 8; i++)
            if (TEAMS + i * TEAM_SIZE != a0) row(TEAMS + i * TEAM_SIZE, false);
    }
}

void hud_view_leave(int src, u32 a0) {
    View* v = open();
    if (!v) return;
    if (src == HUD_SRC_ICON) puffs(*v);
    if (src == HUD_SRC_STATS_ICON) { // a0: the counter (+0 the unit, +32 its kind; +50 the icon, +58 +60 its pulse)
        const u32 unit = mem_read32(a0), kind = mem_read32(a0 + 32);
        Counter* const to = unit ? counter_of(*v, kind) : nullptr;
        if (!to) return;
        Counter& c = *to;
        c.on = true;
        c.icon = mem_read16(a0 + 50);
        if (kind > 1) return;
        // little health or ammo: the game's icon grows and shrinks (the ammo's goes round) by its table of sines
        const int left = kind ? mem_read16(unit + 184) : (u16)(mem_read16(unit + 176) - mem_read16(unit + 178));
        if (left <= (kind ? 10 : 20)) {
            const float a = (float)((mem_read16(a0 + 58) * mem_read16(a0 + 60)) & 0xFFF) * 6.2831853f / 4096;
            c.pulse = 0.82f + 0.18f * std::fabs(std::sin(a));
        }
    }
}

void hud_view_text(int counter, const char* text) {
    View* v = open();
    if (Counter* c = v && counter >= 0 ? counter_of(*v, (u32)counter) : nullptr) c->text = text;
}

void hud_view_bar(int x, int h, float full) {
    if (View* v = open(); v && v->bars.size() < 16) v->bars.push_back({x, h, full});
}

// 8007A044: what goes over the next pod: -1 nothing, 0 in a vehicle, 1 little health, 2 a crate carried (+572), 3 an order
// carried out, 4 at work, 5 little ammo, 6 in a turret
void hud_src_badge(int badge) { s_badge = badge; }

void hud_src_pod(u32 widget, u32 unit) {
    const int badge = s_badge;
    s_badge = -1;
    View* v = open();
    if (!v || v->pods.size() >= 32) return;
    static const HdIcon SIGNS[] = {HD_CAR, HD_CROSS, HD_CARRY, HD_ORDER, HD_HAMMER, HD_LOW_AMMO, HD_TURRET};
    Pod q;
    const u32 team = mem_read32(unit + 792);
    q.p.team = (int)mem_read32(team);
    for (int i = 0; i < 8; i++) if (mem_read32(team + 56 + 4 * i) == unit) q.place = i;
    const int full = mem_read16(unit + 176), hurt = mem_read16(unit + 178);
    q.p.full = full > 0 ? std::clamp((float)(full - hurt) / (float)full, 0.f, 1.f) : 0;
    q.p.steered = mem_read32(widget + 8) == unit;
    q.p.hit = mem_read8(unit + 77) == 1;
    q.p.badge = badge >= 0 && badge < 7 ? SIGNS[badge] : HD_NONE;
    // the toy it holds in store: the surprises (76 to 81) all show the question mark, toy 83
    if (rs16(unit + 820) >= 0 && (mem_read16(unit + 822) & 0xFFE1)) q.toy = rs16(unit + 820);
    if (q.toy >= 76 && q.toy <= 81) q.toy = 83;
    v->pods.insert(v->pods.begin(), q);
}

// a0 minus the camera's heading, a1 the middle, a3 the place (s16 x, +4 z), a2 the shape; on the stack the colour and
// whether an arrow on the rim stands for it when it is outside
void hud_src_radar_mark(CPU* c) {
    View* v = open();
    if (!v || online_radar_mark_hidden() || v->blips.size() >= 256) return;
    const float dx = (s16)(rs16(c->r[7]) - rs16(c->r[5])), dz = (s16)(rs16(c->r[7] + 4) - rs16(c->r[5] + 4));
    const float a = (float)(c->r[4] & 0xFFF) * 6.2831853f / 4096, sn = std::sin(a), cs = std::cos(a);
    HdBlip b = mark((int)c->r[6], (int)mem_read32(c->r[29] + 16), c->r[31] == UNIT_MARK);
    b.x = (dx * cs + dz * sn) / 8192;
    b.y = (dx * sn - dz * cs) / 8192;
    if (b.x * b.x + b.y * b.y >= 1) {
        if (!mem_read32(c->r[29] + 20)) return;
        b.kind = HdBlip::ARROW;
    }
    v->blips.push_back(b);
}

// a zone's marker: 0 to 8 a team's colour, 3 also nobody's; the map's sprite for them, its name first
void hud_src_zone(u32 colour, u32 sprite) {
    View* v = open();
    if (!v || v->zones.size() >= 16) return;
    char name[9] = {};
    for (int i = 0; i < 8 && (sprite & 0x7FE00000) == 0; i++) name[i] = (char)mem_read8(sprite + i);
    const std::string n = name;
    v->zone_icon = n == "ANKH" ? HD_ANKH : n == "RUBBISH" ? HD_BIN : n == "LANT_ICO" ? HD_LANTERN : HD_KEY;
    v->zones.push_back(colour == 3 || colour > 8 ? HD_GREY : (int)colour);
}

void hud_src_map() {
    begin().map = true;
}

// a0 the shape, a1 the place, a2 the colour
void hud_src_map_mark(CPU* c) {
    View* v = open();
    if (!v || !v->map || online_radar_mark_hidden() || v->blips.size() >= 256) return;
    HdBlip b = mark((int)c->r[4], (int)c->r[6], c->r[31] == UNIT_MARK_MAP);
    b.x = std::clamp(rs16(c->r[5]) / 16384.f, -1.f, 1.f);
    b.y = std::clamp(-rs16(c->r[5] + 4) / 16384.f, -1.f, 1.f);
    v->blips.push_back(b);
}

void hud_view_sent(int view, int src) {
    if (view < 0 || view <= s_now - KEPT) return;
    if (std::find(s_sent.begin(), s_sent.end(), view) == s_sent.end()) s_sent.push_back(view);
    s_view[view % KEPT].sent |= 1u << src;
}

void hud_view_list_end() {
    // split screen: a list for each view, and all of them are the same frame's
    for (int i : s_sent) if (s_next.size() < 8) s_next.push_back(s_view[i % KEPT]);
    s_sent.clear();
}

void hud_view_frame() {
    s_shown.swap(s_next);
    s_next.clear();
}

int hud_views_count() {
    int n = 0;
    for (const View& v : s_shown) n += !v.map;
    return n;
}
bool hud_views_shown() { return !s_shown.empty(); }

// ---------------------------------------------------------------- over the picture
namespace {

struct Slot { // an overlay, drawn again only when what it shows changed
    FpsOverlay o;
    VecPic p;
    std::string key;
};
const int VIEW_SLOTS = 6; // radar, pods, what is built, counters, scores, zones; after the 4 views' the map and the timer
Slot s_slot[HUD_VIEW_OVERLAYS];
int s_rows = 2;
int s_layout; // of the frame shown, as View::layout
float unit_of(float u0, int layout, float view_h) { // split screen: smaller, but not as small as the view
    return layout ? std::max(0.5f * u0, u0 * view_h * (layout == 1 ? 1.7f : 1.25f)) : u0;
}
struct Key {
    std::string k;
    template <class T> Key& operator<<(const T& v) { k.append((const char*)&v, sizeof v); return *this; }
    Key& text(const std::string& s) { k += s; k += '\0'; return *this; }
};
bool changed(Slot& s, const Key& k) {
    if (s.key == k.k && s.p.w > 0) return false;
    s.key = k.k;
    return true;
}

std::map<int, BuildIcon> s_toys; // the pods' pictures, read when a pod is drawn

} // namespace

int hud_view_rows() { return s_rows; }
float hud_view_boxes_unit(double vh) { return unit_of(hud_hd_unit(vh), s_shown.empty() ? 0 : s_layout, 0.5f); }

void hud_view_overlays(int px0, int py0, double vw, double vh, const char* timer, const FpsOverlay** out) {
    const float u0 = hud_hd_unit(vh);
    int slot = 0, layout = 0;
    auto put = [&](int i, float x, float y) {
        Slot& s = s_slot[i];
        if (s.p.w <= 0 || s.p.h <= 0) return;
        s.o.rgba = s.p.px.data();
        s.o.w = s.p.w;
        s.o.h = s.p.h;
        s.o.x = (int)std::lround(x);
        s.o.y = (int)std::lround(y);
        out[i] = &s.o;
    };
    auto unit = [&](float view_h) { return unit_of(u0, layout, view_h); };
    const View* map = nullptr;
    int views = 0;
    for (const View& v : s_shown) {
        if (v.map) { map = &v; continue; }
        if (views++ == 4) break;
        slot = (views - 1) * VIEW_SLOTS;
        layout = s_layout = v.layout;
        const bool boxes = views == 1 && build_hud_boxes_shown(); // the first player's (build_hud.cpp)
        const float u = unit(v.h);
        const float X0 = px0 + v.x * (float)vw, Y0 = py0 + v.y * (float)vh, X1 = X0 + v.w * (float)vw, Y1 = Y0 + v.h * (float)vh;
        const bool left = v.w < 0.9f && v.x < 0.25f; // of 3 or 4: the pods at the outer edge, clear of the map
        const bool right = v.w < 0.9f && !left;      // and the counters too
        if (v.sent >> HUD_SRC_RADAR & 1) {
            Slot& s = s_slot[slot];
            hd_radar(s.p, u, 122, v.blips, v.alarm);
            s.o.version++;
            put(slot, X0 + (28 - 12) * u, Y0 + (28 - 12) * u); // the ring's edge is 12 units inside its picture
        }
        float edge = left ? X0 + 34 * u : X1 - 34 * u; // where the next piece beside the pods goes
        if (v.sent >> HUD_SRC_PODS & 1 && !v.pods.empty()) {
            Slot& s = s_slot[slot + 1];
            const int hot = boxes ? buddy_pick_hot() : -1;
            Key k;
            k << u << hot;
            for (const Pod& q : v.pods) k << q.place << q.p.team << q.p.full << q.p.steered << q.p.hit << q.p.puff << q.p.badge << q.toy;
            if (changed(s, k)) {
                std::vector<HdPod> pods;
                for (const Pod& q : v.pods) {
                    pods.push_back(q.p);
                    pods.back().hot = q.place >= 0 && q.place == hot && !q.p.steered && q.p.puff < 0;
                    if (q.toy < 0) continue;
                    BuildIcon& pic = s_toys[q.toy];
                    if (!build_hud_toy_picture(q.toy, pic)) continue;
                    pods.back().item_px = pic.px.data();
                    pods.back().item_w = pic.w;
                    pods.back().item_h = pic.h;
                    pods.back().toy = q.toy;
                    pods.back().sprite = pic.name;
                    pods.back().crc = pic.crc;
                }
                hd_pods(s.p, u, pods);
                s.o.version++;
            }
            // a capsule's edge at the margin: 3 units inside the picture at the left, 9 at the right
            const float x = left ? X0 + (34 - 3) * u : X1 - (34 - 9) * u - s.p.w;
            put(slot + 1, x, Y0 + 34 * u);
            edge = left ? x + s.p.w - 9 * u : x + 3 * u;
            if (boxes) { // below zero: at the pods' right
                BuddyPods here;
                for (const Pod& q : v.pods) {
                    const float px = std::round(x) + (float)here.n * HD_POD_STEP * u;
                    here.x[here.n] = (int)std::lround(px), here.w[here.n] = (int)std::lround(px + HD_POD_STEP * u) - here.x[here.n];
                    here.y[here.n] = (int)std::lround(Y0 + 34 * u), here.h[here.n] = s.p.h;
                    here.place[here.n] = q.p.puff < 0 ? q.place : -1;
                    if (++here.n == BuddyPods::MOST) break;
                }
                buddy_pick_pods(here);
                const float top = (float)((Y0 + 34 * u - py0) / vh), at = (float)((edge - px0) / vw);
                build_hud_anchor(left ? -at : at, top, top);
            }
        }
        if (v.sent >> HUD_SRC_BARS & 1 && !v.bars.empty()) { // these missions have no pods
            Slot& s = s_slot[slot + 1];
            int x0 = v.bars[0].x, x1 = x0, tall = 0;
            Key k;
            k << u;
            for (const Bar& b : v.bars) {
                x0 = std::min(x0, b.x), x1 = std::max(x1, b.x), tall = std::max(tall, b.h);
                k << b.x << b.h << b.full;
            }
            if (changed(s, k)) {
                const float sx = 1440 / 640.f, sy = 1080 / 256.f, w = 36; // the game's pixels in units; as far apart as there
                s.p.size((int)std::ceil(((x1 - x0) * sx + w) * u) + 1, (int)std::ceil((tall + 2) * sy * u) + 1);
                VecPic one;
                for (const Bar& b : v.bars) {
                    hd_level(one, u, w, (b.h + 2) * sy, b.full);
                    const int at = (int)std::lround((b.x - x0) * sx * u), top = (int)std::lround((tall - b.h) * sy * u); // all on one foot
                    for (int y = 0; y < one.h && top + y < s.p.h; y++)
                        for (int x = 0; x < one.w && at + x < s.p.w; x++)
                            if (const u32 c = one.px[(size_t)y * one.w + x]) s.p.px[(size_t)(top + y) * s.p.w + at + x] = c;
                }
                s.o.version++;
            }
            edge = X1 - 34 * u - s.p.w;
            put(slot + 1, edge, Y0 + 34 * u);
            if (boxes) build_hud_anchor((float)((edge - px0) / vw), (float)((Y0 + 34 * u - py0) / vh), (float)((Y0 + 34 * u - py0) / vh));
        }
        // what the team builds, unless the build boxes show it
        if (v.sent >> HUD_SRC_ICON & 1 && !boxes && (v.building > 0 || v.free_build)) {
            Slot& s = s_slot[slot + 2];
            Key k;
            k << u << v.building << v.free_build << (v.pods.empty() ? 0 : v.pods[0].p.team);
            const int n = (v.building > 0) + v.free_build;
            if (changed(s, k)) {
                s.p.size((int)std::ceil((n * 108 - 16) * u), (int)std::ceil(92 * u));
                float x = 0;
                auto box = [&] { hd_plate(s.p, x * u, 0, 92 * u, 92 * u, 18 * u, u, PLATE_NIGHT, 0.86f); };
                if (v.free_build) { box(); hd_icon(s.p, HD_GLOBE, (x + 12) * u, 12 * u, 68 * u); x += 108; }
                BuildIcon pic;
                if (v.building > 0) {
                    box();
                    const int team = v.pods.empty() ? 0 : v.pods[0].p.team;
                    if (build_hud_item_picture(v.building, pic) && !hd_item(s.p, pic.toy, pic.name, pic.crc, (x + 12) * u, 12 * u, 68 * u, team)) {
                        const float z = 68.f / std::max(pic.w, pic.h), w = pic.w * z, h = pic.h * z;
                        vec_image(s.p, pic.px.data(), pic.w, pic.h, (x + 46 - w / 2) * u, (46 - h / 2) * u, w * u, h * u);
                    }
                }
                s.o.version++;
            }
            put(slot + 2, left ? edge + 16 * u : edge - 16 * u - s.p.w, Y0 + 34 * u);
        }
        if ((v.sent >> HUD_SRC_STATS | v.sent >> HUD_SRC_STATS_ICON) & 1) {
            Slot& s = s_slot[slot + 3];
            Key k;
            k << u;
            HdCounter c[4]; // from the top
            for (int i = 0; i < 3; i++) {
                const Counter& q = i ? v.count[i - 1] : v.goal;
                c[i].on = q.on;
                c[i].text = q.text;
                c[i].icon = !i ? goal_icon(q.icon) : q.icon ? HD_SHELL : HD_HEART;
                c[i].pulse = q.pulse;
                k << c[i].on << c[i].icon << c[i].pulse;
                k.text(c[i].text);
            }
            c[3].on = v.base >= 0;
            c[3].text = std::to_string(v.base);
            c[3].icon = HD_BASE;
            c[3].pulse = v.base_pulse;
            c[3].team = v.base_team;
            k << v.base << c[3].pulse << c[3].team;
            if (views == 1) s_rows = rows_of(v);
            if (changed(s, k)) { hd_counters(s.p, u, c, 4); s.o.version++; }
            put(slot + 3, right ? X1 - 34 * u - s.p.w : X0 + 34 * u, Y1 - 34 * u - s.p.h);
        }
        if (v.sent >> HUD_SRC_SCORES & 1) {
            Slot& s = s_slot[slot + 4];
            Key k;
            k << u;
            for (const HdScore& r : v.scores) k << r.team << r.score << r.mine;
            if (changed(s, k)) { hd_scores(s.p, u, v.scores); s.o.version++; }
            put(slot + 4, left ? X0 + 34 * u : X1 - 34 * u - s.p.w, Y0 + (34 + 168 + 14) * u);
        }
        if (v.sent >> HUD_SRC_ZONES & 1 && !v.zones.empty()) { // below the radar; in two views, too low for that, beside it; without one, below the scores
            Slot& s = s_slot[slot + 5];
            const int rows = rows_of(v);
            const bool below = left || right, beside = layout == 1;
            const float top = beside ? 34 * u : below ? (34 + 168 + 14 + 14) * u + (out[slot + 4] ? out[slot + 4]->h : 0) : (28 + 2 * 122 + 26) * u;
            const float side = layout ? 64 : 60; // as long as they stay above the counters, and at the left above the MENU button, in the picture's units
            const float room = Y1 - Y0 - top - (beside ? 34 * u : right ? (34 + rows * 88 + 24) * u : (34 + rows * 88 + 24 + 60) * u0);
            const float step = std::min((side + 8) * u, room / v.zones.size());
            Key k;
            k << u << step << v.zone_icon;
            for (int t : v.zones) k << t;
            if (changed(s, k)) {
                s.p.size((int)std::ceil((side + 4) * u), (int)std::ceil(step * v.zones.size() + 4 * u));
                for (size_t i = 0; i < v.zones.size(); i++) hd_icon(s.p, v.zone_icon, 2 * u, 2 * u + step * i, step * side / (side + 8), v.zones[i]);
                s.o.version++;
            }
            put(slot + 5, right ? X1 - 34 * u - s.p.w : X0 + (beside ? 28 + 2 * 122 + 16 : 34) * u, Y0 + top);
        }
    }
    float timer_y = (float)py0 + 30 * u0;
    float ut = u0;
    if (map && map->sent >> HUD_SRC_MAP & 1) {
        ut = unit(0.5f);
        Slot& s = s_slot[24];
        hd_radar(s.p, ut, 122, map->blips, map->alarm, true);
        s.o.version++;
        if (layout) put(24, px0 + ((float)vw - s.p.w) / 2, py0 + ((float)vh - s.p.h) / 2);
        else put(24, px0 + 16 * ut, py0 + 16 * ut); // online: one view, the map where the radar is
        timer_y = py0 + ((float)vh - s.p.h) / 2 - 72 * ut;
    } else if (layout) {
        ut = unit(0.5f);
        timer_y = py0 + (float)vh / 2 - 40 * ut;
    }
    if (!layout) timer_y = (float)py0 + 30 * u0;
    if (timer && *timer) {
        Slot& s = s_slot[25];
        Key k;
        k << ut;
        k.text(timer);
        if (changed(s, k)) { hd_timer(s.p, ut, timer); s.o.version++; }
        put(25, px0 + ((float)vw - s.p.w) / 2, timer_y);
    }
}
