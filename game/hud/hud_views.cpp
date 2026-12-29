// hud_views.cpp - the battle HUD: the radar, the buddies' pods, what is counted (health, ammunition, a mission's goal, the base) and the
// scores, read from the battle's records as each view begins or as the game comes to where it would draw its own.
//
// The game draws a view at a time (split screen: up to 4), and which of a frame's views reach the screen is known only
// when its list goes out (online the other players' are left out), so what a view shows is kept as a record until then.
// Everything here only reads the emulated memory: the simulation is the same with or without it.
// As the view begins (ENG 800A59B8: the view, +0 its s16 x, y, w, h on the screen): the buddies' pods and what they build
// (hud_team.cpp), the counters and the big enemies of four missions (hud_counters.cpp). In the places of the game's own (ENG 8008B7E0,
// 8008C1F0, 80094C28, 800A6CB4 and 800A6E60): the radar, the map that 3 or 4 views share, the scores and the signs of
// Domination's zones (hud_radar.cpp); and at ENG 800944F4 the match timer.
#include "hud_routines.h"
#include "hud_views.h"
#include "hud_counters.h"
#include "game/recompiled/region.h"
#include "game/recompiled/rec.h"
#include "game/battle/map/map_size_routines.h"
#include "game/battle/memory/game_records.h"
#include "hud_hd.h"
#include "hud_radar.h"
#include "hud_team.h"
#include "game/battle/teams/teams.h"
#include "hd_words.h"
#include "game_text.h"
#include "game/platform/platform_common.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace {

const u32 CFG = ra(0x8004B394u);        // u16 +0 views, +2 players, +18 battle type, u32 +8 split layout (0: one view)
const u32 CLOCK = ra(0x800BDF9Cu);      // ticks of the battle
const u32 SCREEN_W = ra(0x80046B2Cu), SCREEN_H = ra(0x80046B2Eu);
const u32 COUNTED_PICTURE = ra(0x800C04A4u); // -> the game's picture of what the map is about, its name first

struct View {
    bool map = false;                       // the shared map: only blips and alarm
    float x = 0, y = 0, w = 1, h = 1;       // its part of the picture
    int layout = 0;                         // 0 one view, 1 two, 2 three, 3 four
    bool radar = false;                     // its radar or, of the shared map, its picture
    std::vector<HdBlip> blips;
    bool alarm = false;
    TeamBox team;                           // the buddies' pods and what their team builds
    BigEnemies enemies;                     // of four missions, where the pods would be
    ViewCounters counters;
    std::vector<HdScore> scores;
    HdIcon zone_icon = HD_KEY;
    std::vector<int> zones;                 // Domination's, from the top: their owner's colour
    bool shows_something() const { return radar || !team.empty() || !enemies.empty() || counters.any() || !scores.empty() || !zones.empty(); }
};
// lists wait for the one before: some frames' views, and the one being built
const int KEPT = 32;
View s_view[KEPT];
int s_now = -1;
std::vector<View> s_next, s_shown;
std::vector<int> s_sent; // views of the list going out
int s_newest_sent = -1;  // the last view that any list held

View* open() { return s_now >= 0 ? &s_view[s_now % KEPT] : nullptr; }

View& begin() {
    s_now++;
    return s_view[s_now % KEPT] = View{};
}

s16 rs16(u32 a) { return (s16)mem_read16(a); }

// the sign of the map's zones, by the picture the game would take
HdIcon icon_of_zones() {
    constexpr u32 LONGEST_NAME = 8;
    const u32 picture = mem_read32(COUNTED_PICTURE);
    std::string name;
    for (u32 i = 0; picture && i < LONGEST_NAME && mem_read8(picture + i); i++) name += (char)mem_read8(picture + i);
    return name == "ANKH" ? HD_ANKH : name == "RUBBISH" ? HD_BIN : name == "LANT_ICO" ? HD_LANTERN : HD_KEY;
}

} // namespace

int hud_view_now() { return s_now; }

void hud_src_view(u32 view, u32 its_camera, u32 player) {
    View& v = begin();
    v.team = team_box_of(player, its_camera);
    v.enemies = big_enemies_of(player, its_camera);
    v.counters = counters_of(player, its_camera);
    if (v.counters.any()) hud_modern_counters();
    if (player) hd_words_view_begins(s_now, player, view);
    hud_src_view_opens();
    v.layout = (int)mem_read32(CFG + 8);
    const float w = (float)std::max<int>(1, mem_read16(SCREEN_W)), h = (float)std::max<int>(1, mem_read16(SCREEN_H));
    if (v.layout) v.x = rs16(view) / w, v.y = rs16(view + 2) / h, v.w = rs16(view + 4) / w, v.h = rs16(view + 6) / h;
}

// ---------------------------------------------------------------- read from the records as the game comes to these pieces
namespace {

// The radar is a disc around `viewer` with the camera's way ahead at the top; what lies beyond its rim has an arrow there or nothing
void read_radar(u32 a_view, s32 heading) {
    constexpr float RADIUS = 8192, ANGLES = 4096, WHOLE_TURN = 6.2831853f;
    View* v = open();
    const u32 viewer = view::unit(a_view);
    if (!v || !viewer || !online_shows_radar()) return;
    v->radar = true;
    v->alarm = is_base_alarmed(viewer);
    const float turn = (float)(-heading & ((s32)ANGLES - 1)) * WHOLE_TURN / ANGLES, sine = std::sin(turn), cosine = std::cos(turn);
    for (const RadarMark& mark : marks_of_radar(viewer)) {
        const float right = (s16)map_sub16((u16)mark.x, (u16)thing::x(viewer)), ahead = (s16)map_sub16((u16)mark.z, (u16)thing::z(viewer));
        HdBlip blip{mark.kind, (right * cosine + ahead * sine) / RADIUS, (right * sine - ahead * cosine) / RADIUS, mark.team};
        if (blip.x * blip.x + blip.y * blip.y >= 1) {
            if (!mark.shown_outside) continue;
            blip.kind = HdBlip::ARROW;
        }
        v->blips.push_back(blip);
    }
}

// One map for three or four views
void read_map() {
    constexpr u32 VIEWS_WITHOUT_MAP = 2;
    constexpr float HALF_A_MAP = 16384;
    if (setup::views(MATCH_SETUP) <= VIEWS_WITHOUT_MAP || !online_shows_radar()) return;
    View& v = begin();
    v.map = v.radar = true;
    for (const RadarMark& mark : marks_of_map())
        v.blips.push_back({mark.kind, std::clamp(mark.x / HALF_A_MAP, -1.f, 1.f), std::clamp(-mark.z / HALF_A_MAP, -1.f, 1.f), mark.team});
}

// The player's team first; the others below it, unless four play here
void read_scores(u32 own_team) {
    constexpr u32 NO_ROOM_FOR_OTHERS = 4;
    View* v = open();
    if (!v) return;
    const auto add = [&](u32 a_team) { v->scores.push_back({(int)team::colour(a_team), (int)team::points(a_team), a_team == own_team}); };
    add(own_team);
    if (setup::players(MATCH_SETUP) == NO_ROOM_FOR_OTHERS) return;
    for (u32 i = 0; i < mem_read32(PLAYING_TEAMS); i++)
        if (team_at(i) != own_team) add(team_at(i));
}

void read_zones() {
    View* v = open();
    if (!v) return;
    v->zone_icon = icon_of_zones();
    v->zones = colours_of_zones();
}

}  // namespace

// ENG 8008B7E0 (a view, the angle its camera looks at)
void hud_radar(u32 a_view, s32 heading) {
    read_radar(a_view, heading);
}
// ENG 8008C1F0 ()
void hud_map(CPU*) {
    read_map();
}
// ENG 80094C28 (the team of the view's player)
void hud_scores(u32 own_team) {
    read_scores(own_team);
}
// ENG 800A6CB4 (), with one view on the screen
void hud_zones() {
    read_zones();
}
// ENG 800A6E60 (a part of the screen, its view), with more
void hud_zones_of_view(u32 a_view) {
    if (view::unit(a_view)) read_zones();
}
// ENG 800944F4 (minutes, seconds, where): the match timer
void hud_timer(CPU* c) {
    const int minutes = (s32)c->r[4], seconds = (s32)c->r[5];
    hud_modern_timer(std::to_string(minutes) + (seconds < 10 ? ":0" : ":") + std::to_string(seconds));
}

// the list going out has something of that view: what was read of it from the records goes with it
static void show(int view) {
    if (s_view[view % KEPT].shows_something() && std::find(s_sent.begin(), s_sent.end(), view) == s_sent.end()) s_sent.push_back(view);
}
void hud_view_reaches_screen(int view) {
    if (view <= s_now - KEPT) return;
    show(view);
    hd_words_view_reaches_screen(view);
    s_newest_sent = std::max(s_newest_sent, view);
}

void hud_view_list_end() {
    // split screen: a list for each view, and all of them are the same frame's
    for (int i : s_sent) if (s_next.size() < 8) s_next.push_back(s_view[i % KEPT]);
    s_sent.clear();
}

// The map of three or four views is read before the first of them, and goes to the screen with them
static void add_shared_map() {
    if (s_next.empty()) return;
    const int first = std::max({s_newest_sent - (int)setup::views(MATCH_SETUP), s_now - KEPT + 1, 0});
    for (int view = first; view < s_newest_sent; view++)
        if (s_view[view % KEPT].map) { show(view); hud_view_list_end(); return; }
}

void hud_view_frame() {
    add_shared_map();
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
        if (v.radar) {
            Slot& s = s_slot[slot];
            hd_radar(s.p, u, 122, v.blips, v.alarm);
            s.o.version++;
            put(slot, X0 + (28 - 12) * u, Y0 + (28 - 12) * u); // the ring's edge is 12 units inside its picture
        }
        float edge = left ? X0 + 34 * u : X1 - 34 * u; // where the next piece beside the pods goes
        if (!v.team.pods.empty()) {
            Slot& s = s_slot[slot + 1];
            const int hot = boxes ? buddy_pick_hot() : -1, count = (int)v.team.pods.size();
            const float pod_unit = hd_pods_unit(u, count);
            Key k;
            k << u << hot;
            for (const TeamPod& q : v.team.pods) {
                const HdPod& p = q.picture;
                k << q.place << p.team << p.full << p.steered << p.hit << p.puff << p.badge << q.toy;
            }
            if (changed(s, k)) {
                std::vector<HdPod> pods;
                for (const TeamPod& q : v.team.pods) {
                    pods.push_back(q.picture);
                    pods.back().hot = q.place >= 0 && q.place == hot && !q.picture.steered;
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
                hd_pods(s.p, pod_unit, pods);
                s.o.version++;
            }
            // a capsule's edge at the margin: 3 units inside the picture at the left, 9 at the right
            const float x = left ? X0 + 34 * u - 3 * pod_unit : X1 - 34 * u + 9 * pod_unit - s.p.w;
            put(slot + 1, x, Y0 + 34 * u);
            edge = left ? x + s.p.w - 9 * pod_unit : x + 3 * pod_unit;
            if (boxes) { // below zero: at the pods' right
                BuddyPods here;
                for (const TeamPod& q : v.team.pods) {
                    const HdPodPlace at = hd_pod_place(here.n, count);
                    const float px = std::round(x) + at.x * pod_unit, py = Y0 + 34 * u + at.y * pod_unit;
                    here.x[here.n] = (int)std::lround(px), here.w[here.n] = (int)std::lround(px + HD_POD_STEP * pod_unit) - here.x[here.n];
                    here.y[here.n] = (int)std::lround(py), here.h[here.n] = (int)std::lround(py + HD_POD_ROW * pod_unit) - here.y[here.n];
                    here.place[here.n] = q.place;
                    if (++here.n == BuddyPods::MOST) break;
                }
                buddy_pick_pods(here);
                const float top = (float)((Y0 + 34 * u - py0) / vh), at = (float)((edge - px0) / vw);
                build_hud_anchor(left ? -at : at, top, top);
            }
        }
        if (!v.enemies.empty()) { // these missions have no pods
            Slot& s = s_slot[slot + 1];
            Key k;
            k << u << hd_language() << v.enemies.bosses.size();
            for (float full : v.enemies.bosses) k << full;
            for (float full : v.enemies.others) k << full;
            if (changed(s, k)) {
                static const char* const BOSS[3] = {"BOSS", "BOSS", "JEFE"};
                hd_boss(s.p, u, BOSS[hd_language()], v.enemies.bosses, v.enemies.others);
                s.o.version++;
            }
            edge = X1 - 34 * u - s.p.w;
            put(slot + 1, edge, Y0 + 34 * u);
            if (boxes) build_hud_anchor((float)((edge - px0) / vw), (float)((Y0 + 34 * u - py0) / vh), (float)((Y0 + 34 * u - py0) / vh));
        }
        // what the team builds, unless the build boxes show it
        const int building = v.team.building, its_team = v.team.pods.empty() ? 0 : v.team.pods[0].picture.team;
        if (!boxes && (building > 0 || v.team.free_build)) {
            Slot& s = s_slot[slot + 2];
            Key k;
            k << u << building << v.team.free_build << its_team;
            const int n = (building > 0) + v.team.free_build;
            if (changed(s, k)) {
                s.p.size((int)std::ceil((n * 108 - 16) * u), (int)std::ceil(92 * u));
                float x = 0;
                auto box = [&] { hd_plate(s.p, x * u, 0, 92 * u, 92 * u, 18 * u, u, PLATE_NIGHT, 0.86f); };
                if (v.team.free_build) { box(); hd_icon(s.p, HD_GLOBE, (x + 12) * u, 12 * u, 68 * u); x += 108; }
                BuildIcon pic;
                if (building > 0) {
                    box();
                    if (build_hud_item_picture(building, pic) && !hd_item(s.p, pic.toy, pic.name, pic.crc, (x + 12) * u, 12 * u, 68 * u, its_team)) {
                        const float z = 68.f / std::max(pic.w, pic.h), w = pic.w * z, h = pic.h * z;
                        vec_image(s.p, pic.px.data(), pic.w, pic.h, (x + 46 - w / 2) * u, (46 - h / 2) * u, w * u, h * u);
                    }
                }
                s.o.version++;
            }
            put(slot + 2, left ? edge + 16 * u : edge - 16 * u - s.p.w, Y0 + 34 * u);
        }
        if (v.counters.any()) {
            Slot& s = s_slot[slot + 3];
            Key k;
            k << u;
            for (const HdCounter& c : v.counters.counters) {
                k << c.on << c.icon << c.pulse << c.team;
                k.text(c.text);
            }
            if (views == 1) s_rows = v.counters.rows();
            if (changed(s, k)) { hd_counters(s.p, u, v.counters.counters, ViewCounters::COUNT); s.o.version++; }
            put(slot + 3, right ? X1 - 34 * u - s.p.w : X0 + 34 * u, Y1 - 34 * u - s.p.h);
        }
        if (!v.scores.empty()) {
            Slot& s = s_slot[slot + 4];
            Key k;
            k << u;
            for (const HdScore& r : v.scores) k << r.team << r.score << r.mine;
            if (changed(s, k)) { hd_scores(s.p, u, v.scores); s.o.version++; }
            put(slot + 4, left ? X0 + 34 * u : X1 - 34 * u - s.p.w, Y0 + (34 + 168 + 14) * u);
        }
        if (!v.zones.empty()) { // below the radar; in two views, too low for that, beside it; without one, below the scores
            Slot& s = s_slot[slot + 5];
            const int rows = v.counters.rows();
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
    if (map) {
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
