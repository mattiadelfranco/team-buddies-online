// interp.cpp - pictures between two frames of the game (frame_rate = 60 and more). In gameplay the game draws a new frame every
// second vblank and its logic takes one fixed step per frame, so running it faster would speed the game up. Instead what each
// frame draws is noted (between two turns of the pictures), what is in the newest frame is looked for in the one before, and on
// the vblank in between the newest frame is drawn again with everything halfway between its two places. Presentation only: the
// battle is never touched, so it is also safe online. Cost: the newest frame reaches the screen one vblank (16.7 ms) later.
#include "game/console/psx.h"
#include "game/hd/buddies/hd_buddy.h"
#include "game/hd/models/hd_scene.h"
#include "game/hd/models/hd_textured.h"
#include "game/hd/ground/hd_world.h"
#include <algorithm>
#include <chrono>
#include <cmath>

bool g_interp_on = false;

namespace {
// One thing that a frame draws, in the order of drawing
enum Kind : u8 {
    VIEW,      // a view begins: its camera, and what lies beyond the map's rim
    SQUARES,   // a stretch of the ground of that view
    SHAPE,     // triangles worked out for this frame, in plain colours or with a picture
    THING,     // one that keeps its shape
    BUDDY,     // a part of one
    VEIL_BEGINS, VEIL_ENDS, // Renderer::hd_veil()
    BLACK, DARK             // Renderer::make_black(), darken()
};

struct Drawn {
    Kind kind;
    float ox = 0, oy = 0;      // the view's place in what the renderer draws in
    GpuDrawState st;
    int match = -1;            // the same in the frame before, -1: none
    HdView cam = {};           // VIEW
    HdStretch squares = {};    // SQUARES
    size_t view = 0;           // ... of this one
    std::vector<HdVertex> v = {};   // SHAPE
    std::vector<HdVertex> was = {}; // ... on the ground: where it was in the frame before (its pieces are not the same in two frames)
    bool semi = false;         // ... as in Renderer::hd_model, and `over`
    float over = 0;
    HdPictured pictured = {};  // ... has this picture; none: only its colours
    HdShown shown = {};        // THING
    HdBuddy buddy = {};        // BUDDY
    int wide = 0, high = 0;    // BLACK, DARK: from ox, oy on
    u8 by = 0;                 // DARK
};

struct Frame {
    std::vector<Drawn> drawn;
    void clear() { drawn.clear(); }
    int ox = 0, oy = 0, dw = 640, dh = 240; // the part of what the renderer draws in that this frame was shown from
    long long c = 0;                        // vblank from which the original game shows it
    float matched = 0;                      // share of the squares of the ground and the parts of Buddies in it that were found in the frame before it
};

const size_t MOST_DRAWN = 8192;   // in a frame; what comes after them is not in the pictures in between
const float MAX_MOVE = 64;       // of the game's dots in a frame of it; anything faster is a cut, not motion
const float AHEAD_MOST = 4;      // frame_rate_low_latency: so many dots at most something may be drawn past its place in the game

// recording, finished at the last flip, newest shown, the one before, and the one before that (pictures
// shown a refresh late, with vsync, can still fall between the older two)
Frame s_rec, s_done, s_cur, s_prev, s_prev2;
bool s_flip_pending, s_have_cur, s_have_prev, s_have_prev2;
long long s_vcount;  // vblanks seen while recording
int s_period = 1;    // vblanks the newest frame took
float s_matched;     // as Frame::matched, of the newest one
int s_stat_presents, s_stat_shown, s_stat_frames;
double s_stat_matched, s_stat_match_ms;

void reset() {
    s_rec.clear();
    s_done.clear();
    s_cur.clear();
    s_prev.clear();
    s_prev2.clear();
    s_flip_pending = s_have_cur = s_have_prev = s_have_prev2 = false;
    s_vcount = 0;
    s_period = 1;
    s_matched = 0;
}

float median(std::vector<float>& v) {
    if (v.empty()) return 0;
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

// ---------------------------------------------------------------- views
// Where a place in the world is seen in a frame, from its display's origin
HdSeen seen_in(const Frame& frame, const Drawn& view, const HdWorldPlace& place) {
    const HdSeen seen = hd_seen_by(view.cam, place);
    return {seen.x + view.ox - frame.ox, seen.y + view.oy - frame.oy, seen.w};
}

struct Motion { float dx, dy; };   // how far something came since the frame before
bool is_cut(float dx, float dy) { return std::fabs(dx) > MAX_MOVE || std::fabs(dy) > MAX_MOVE; }

bool is_on_screen(const Frame& frame, const HdSeen& seen) { return seen.w > 0 && seen.x >= 0 && seen.y >= 0 && seen.x < frame.dw && seen.y < frame.dh; }

size_t squares_on_screen(const Frame& frame, const Drawn& view) {
    if (!view.cam.ground) return 0;
    const std::vector<HdSquare>& squares = view.cam.ground->all;
    return (size_t)std::count_if(squares.begin(), squares.end(), [&](const HdSquare& square) { return is_on_screen(frame, seen_in(frame, view, hd_middle_of(square))); });
}

// How the squares of the ground that are seen in both frames moved
std::vector<Motion> ground_motions(const Frame& A, const Frame& B, const Drawn& a, const Drawn& b) {
    std::vector<Motion> motions;
    if (!b.cam.ground) return motions;
    for (const HdSquare& square : b.cam.ground->all) {
        const HdWorldPlace middle = hd_middle_of(square);
        const HdSeen then = seen_in(A, a, middle), now = seen_in(B, b, middle);
        if (then.w > 0 && is_on_screen(B, now)) motions.push_back({(float)(now.x - then.x), (float)(now.y - then.y)});
    }
    return motions;
}

bool is_another_place(const std::vector<Motion>& motions) { // the camera did not move there, it was put there
    std::vector<float> dx, dy;
    for (const Motion& motion : motions) { dx.push_back(motion.dx); dy.push_back(motion.dy); }
    return is_cut(median(dx), median(dy));
}

// The same part of the same Buddy, in the same view, in the frame before; null: it was not there
const HdBuddy* buddy_before(const Frame& A, const Frame& B, const Drawn& now) {
    for (const Drawn& then : A.drawn) {
        if (then.kind != BUDDY || then.ox - A.ox != now.ox - B.ox || then.oy - A.oy != now.oy - B.oy) continue;
        if (then.buddy.unit == now.buddy.unit && then.buddy.part == now.buddy.part) return &then.buddy;
    }
    return nullptr;
}

// The parts of Buddies in all views, and those of them that were in the frame before
struct BuddiesFound { size_t drawn = 0, found = 0; };
BuddiesFound match_buddies(const Frame& A, const Frame& B) {
    BuddiesFound buddies;
    for (const Drawn& one : B.drawn) {
        if (one.kind != BUDDY) continue;
        buddies.drawn++;
        if (buddy_before(A, B, one)) buddies.found++;
    }
    return buddies;
}

// The ground in all views: how many squares are on the screen, and how those moved that were found in the frame before
struct GroundFound {
    size_t on_screen = 0;
    std::vector<Motion> motions;
};

// The views of the previous frame, by their place on the screen
GroundFound match_views(const Frame& A, Frame& B) {
    GroundFound ground;
    for (Drawn& b : B.drawn) {
        if (b.kind != VIEW) continue;
        if (!b.cam.strip) ground.on_screen += squares_on_screen(B, b);
        for (size_t i = 0; i < A.drawn.size(); i++) {
            const Drawn& a = A.drawn[i];
            if (a.kind != VIEW || a.cam.strip != b.cam.strip || a.ox - A.ox != b.ox - B.ox || a.oy - A.oy != b.oy - B.oy) continue;
            const std::vector<Motion> motions = ground_motions(A, B, a, b);
            if (is_another_place(motions)) break;
            b.match = (int)i;
            if (!b.cam.strip) ground.motions.insert(ground.motions.end(), motions.begin(), motions.end());
            break;
        }
    }
    return ground;
}

// What of the newest frame is in the one before: enough of it, and the frames between the two can be drawn
void match_frames(const Frame& A, Frame& B) {
    const GroundFound ground = match_views(A, B);
    const BuddiesFound buddies = match_buddies(A, B);
    const size_t squares_found = (size_t)std::count_if(ground.motions.begin(), ground.motions.end(), [](const Motion& motion) { return !is_cut(motion.dx, motion.dy); });
    const size_t looked_for = ground.on_screen + buddies.drawn;
    s_matched = looked_for ? (float)(squares_found + buddies.found) / (float)looked_for : 0;
}

// Two shapes, or two things, that may be the same in two frames
bool may_be_same(const Drawn& a, const Drawn& b) {
    if (a.kind != b.kind) return false;
    if (b.kind == SHAPE) return a.was.empty() && a.semi == b.semi && a.over == b.over && a.v.size() == b.v.size() && a.pictured.picture == b.pictured.picture;
    return a.shown.who == b.shown.who && (b.shown.who || a.shown.runs[0].solid == b.shown.runs[0].solid) && a.shown.seen.size() == b.shown.seen.size();
}

// How far they are from one another on the screen
float distance_of(const Drawn& a, const Drawn& b) {
    if (b.kind == SHAPE) {
        constexpr size_t STEP = 7;             // not every corner
        float most = 0;
        for (size_t k = 0; k < b.v.size() && most < MAX_MOVE; k += STEP) most = std::max(most, std::hypot(a.v[k].x - b.v[k].x, a.v[k].y - b.v[k].y));
        return most;
    }
    constexpr float NEAREST = 16;
    const HdBodySeen &then = a.shown.seen[0], &now = b.shown.seen[0];
    if (then.m[2][3] < NEAREST || now.m[2][3] < NEAREST) return MAX_MOVE;
    const auto middle = [](const HdBodySeen& seen, int r) { return seen.screen[r] + seen.m[r][3] * seen.screen[2] / seen.m[2][3] * (r ? 1 : seen.screen[3]); };
    return std::hypot(middle(then, 0) - middle(now, 0), middle(then, 1) - middle(now, 1));
}

// The shapes and things of the frame before: each by the nearest, the closest pairs first (else the shadow of a crate that is
// picked up takes that of the buddy beside it)
void match_things(const Frame& A, Frame& B) {
    struct Pair { float far; int a, b; };
    static std::vector<Pair> pairs;
    pairs.clear();
    for (int j = 0; j < (int)B.drawn.size(); j++) {
        const Drawn& b = B.drawn[j];
        if ((b.kind != SHAPE && b.kind != THING) || !b.was.empty()) continue;
        for (int i = 0; i < (int)A.drawn.size(); i++) {
            const Drawn& a = A.drawn[i];
            if (!may_be_same(a, b)) continue;
            const float far = distance_of(a, b);
            if (far < MAX_MOVE) pairs.push_back({far, i, j});
        }
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& p, const Pair& q) { return p.far < q.far; });
    std::vector<bool> taken(A.drawn.size());
    for (const Pair& pair : pairs) {
        Drawn& b = B.drawn[pair.b];
        if (taken[pair.a] || b.match >= 0) continue;
        b.match = pair.a;
        taken[pair.a] = !b.shown.who;          // pieces of one thing all move as it did
    }
}

HdView camera_between(const HdView& then, const HdView& now, float t) {
    HdView between = now;
    for (int row = 0; row < 3; row++)
        for (int column = 0; column < 4; column++) between.m[row][column] = then.m[row][column] + (now.m[row][column] - then.m[row][column]) * t;
    return between;
}

// How far back towards the frame before something is drawn that came (mx, my) from there, at t of the way to where it is.
// t above 1 (low latency): it moves on past there along its motion, AHEAD_MOST dots at most
struct Step { float x, y; };
Step step_back(float mx, float my, float t) {
    const float back = 1 - t;
    Step step = {mx * back, my * back};
    const float length2 = step.x * step.x + step.y * step.y;
    if (back < 0 && length2 > AHEAD_MOST * AHEAD_MOST) {
        const float k = AHEAD_MOST / std::sqrt(length2);
        step.x *= k;
        step.y *= k;
    }
    return step;
}

// A stretch of the ground: each corner moves as those of what stands on it do. One that was or is behind the camera has no
// place on the screen: there the camera itself moves
void draw_squares(const Frame& A, const Frame& B, const Drawn& stretch, const Drawn& view, const GpuDrawState& st, float t, int dx, int dy) {
    const Drawn* const before = view.match >= 0 ? &A.drawn[view.match] : nullptr;
    const HdView between = before ? camera_between(before->cam, view.cam, t) : view.cam;
    const auto seen_at = [&](const HdWorldPlace& place) {
        const HdSeen now = hd_seen_by(view.cam, place);
        if (!before) return now;
        const HdSeen then = hd_seen_by(before->cam, place);
        if (then.w <= 0 || now.w <= 0) return hd_seen_by(between, place);
        const Step step = step_back((float)(then.x - now.x), (float)(then.y - now.y), t);
        return HdSeen{now.x + step.x, now.y + step.y, now.w};
    };
    hd_squares_draw(*view.cam.ground, stretch.squares, seen_at, view.ox + dx, view.oy + dy, st);
}

// A shape between its two places. Its colours change as well
void draw_shape(const Drawn* before, const Drawn& now, const GpuDrawState& st, float t, float ox, float oy) {
    static std::vector<HdVertex> v;
    v = now.v;
    const float till_there = std::min(t, 1.f);  // colours and distances never go past the frame's
    const auto between = [&](const HdVertex& then, HdVertex& at) {
        at.x = then.x + (at.x - then.x) * t;
        at.y = then.y + (at.y - then.y) * t;
        at.w = then.w + (at.w - then.w) * till_there;
    };
    if (!now.was.empty()) for (size_t k = 0; k < v.size(); k++) between(now.was[k], v[k]);
    if (before) for (size_t k = 0; k < v.size(); k++) {
        const HdVertex& then = before->v[k];
        for (u8 HdVertex::* c : {&HdVertex::r, &HdVertex::g, &HdVertex::b}) v[k].*c = (u8)((float)(then.*c) + (float)(v[k].*c - then.*c) * till_there + .5f);
        between(then, v[k]);
    }
    if (now.pictured.picture) g_renderer->hd_pictured(v.data(), now.pictured, ox, oy, st, now.semi);
    else g_renderer->hd_model(v.data(), (int)v.size(), ox, oy, st, now.semi, now.over);
}

void draw_thing(const Drawn* before, const Drawn& now, const GpuDrawState& st, float t, float ox, float oy) {
    if (!before) { g_renderer->hd_shown(now.shown, ox, oy, st); return; }
    static HdShown between;
    between = now.shown;
    for (size_t k = 0; k < between.seen.size(); k++) between.seen[k] = hd_seen_between(before->shown.seen[k], now.shown.seen[k], t);
    if (between.rides >= 0 && !between.v.empty()) hd_seen_ride(now.shown.seen[(size_t)between.rides], between.seen[(size_t)between.rides], between.v.data(), between.v.size());
    g_renderer->hd_shown(between, ox, oy, st);
}

void draw_view(const Drawn* before, const Drawn& now, const GpuDrawState& st, float t, float ox, float oy) {
    const HdView cam = before ? camera_between(before->cam, now.cam, t) : now.cam;
    if (!cam.strip) g_renderer->hd_view();
    hd_back_draw(cam, ox, oy, st);
    hd_scene_draw(cam, ox, oy, st);
    if (cam.things && !cam.strip) cam.things->show_still(cam, ox, oy, st);
}

// Frame B with everything moved back towards where it was in A (the frame before B) by 1 - t, drawn where the newest frame is
void draw(const Frame& A, const Frame& B, float t) {
    const TimingScope timing(TIME_BETWEEN);
    const int dx = s_cur.ox - B.ox, dy = s_cur.oy - B.oy;
    for (const Drawn& now : B.drawn) {
        if (now.st.clip_x2 < B.ox || now.st.clip_x1 >= B.ox + B.dw || now.st.clip_y2 < B.oy || now.st.clip_y1 >= B.oy + B.dh) continue;
        GpuDrawState st = now.st;
        st.clip_x1 = (s16)(st.clip_x1 + dx); st.clip_x2 = (s16)(st.clip_x2 + dx);
        st.clip_y1 = (s16)(st.clip_y1 + dy); st.clip_y2 = (s16)(st.clip_y2 + dy);
        const float ox = now.ox + (float)dx, oy = now.oy + (float)dy;
        const Drawn* const before = now.match >= 0 ? &A.drawn[now.match] : nullptr;
        switch (now.kind) {
        case VIEW: draw_view(before, now, st, t, ox, oy); break;
        case SQUARES: draw_squares(A, B, now, B.drawn[now.view], st, t, dx, dy); break;
        case SHAPE: draw_shape(before, now, st, t, ox, oy); break;
        case THING: draw_thing(before, now, st, t, ox, oy); break;
        case BUDDY: {
            const HdBuddy* const then = buddy_before(A, B, now);
            g_renderer->hd_buddy(then ? hd_buddy_between(*then, now.buddy, t) : now.buddy, ox, oy, st);
            break;
        }
        case VEIL_BEGINS: case VEIL_ENDS: g_renderer->hd_veil(now.kind == VEIL_BEGINS, st); break;
        case BLACK: g_renderer->make_black((int)ox, (int)oy, now.wide, now.high); break;
        case DARK: g_renderer->darken((int)ox, (int)oy, now.wide, now.high, now.by, st); break;
        }
    }
}
} // namespace

// ---------------------------------------------------------------- noting what a frame draws (only while g_interp_on)
namespace {
Drawn* note(Kind kind, float ox, float oy, const GpuDrawState& st) {
    if (s_rec.drawn.size() >= MOST_DRAWN) return nullptr;
    Drawn& one = s_rec.drawn.emplace_back();
    one.kind = kind;
    one.ox = ox;
    one.oy = oy;
    one.st = st;
    return &one;
}
} // namespace

void interp_rec_back(const HdView& cam, float ox, float oy, const GpuDrawState& st) {
    if (Drawn* const view = note(VIEW, ox, oy, st)) view->cam = cam;
}

void interp_rec_squares(const HdStretch& stretch, float ox, float oy, const GpuDrawState& st) {
    const auto view = std::find_if(s_rec.drawn.rbegin(), s_rec.drawn.rend(), [](const Drawn& one) { return one.kind == VIEW; });
    if (view == s_rec.drawn.rend()) return;
    const size_t number = (size_t)(s_rec.drawn.rend() - view) - 1;
    Drawn* const squares = note(SQUARES, ox, oy, st);
    if (!squares) return;
    squares->squares = stretch;
    squares->view = number;
}

void interp_rec_model(const std::vector<HdVertex>& v, float ox, float oy, const GpuDrawState& st, bool semi, float over, const HdVertex* was) {
    Drawn* const shape = v.empty() ? nullptr : note(SHAPE, ox, oy, st);
    if (!shape) return;
    shape->v = v;
    shape->semi = semi;
    shape->over = over;
    if (was) shape->was.assign(was, was + v.size());
}

void interp_rec_pictured(const std::vector<HdVertex>& v, const HdPictured& shown, float ox, float oy, const GpuDrawState& st, bool semi) {
    Drawn* const shape = v.empty() ? nullptr : note(SHAPE, ox, oy, st);
    if (!shape) return;
    shape->v = v;
    shape->semi = semi;
    shape->pictured = shown;
}

void interp_rec_shown(const HdShown& s, float ox, float oy, const GpuDrawState& st) {
    if (s.empty()) return;
    if (Drawn* const thing = note(THING, ox, oy, st)) thing->shown = s;
}

void interp_rec_buddy(const HdBuddy& b, float ox, float oy, const GpuDrawState& st) {
    if (Drawn* const part = note(BUDDY, ox, oy, st)) part->buddy = b;
}

void interp_rec_veil(bool begin, const GpuDrawState& st) { note(begin ? VEIL_BEGINS : VEIL_ENDS, 0, 0, st); }

void interp_rec_black(int x, int y, int w, int h) {
    GpuDrawState only_there = {};
    only_there.clip_x1 = (s16)x; only_there.clip_x2 = (s16)(x + w - 1);
    only_there.clip_y1 = (s16)y; only_there.clip_y2 = (s16)(y + h - 1);
    if (Drawn* const part = note(BLACK, (float)x, (float)y, only_there)) { part->wide = w; part->high = h; }
}

void interp_rec_dark(int x, int y, int w, int h, u8 by, const GpuDrawState& st) {
    if (Drawn* const part = note(DARK, (float)x, (float)y, st)) { part->wide = w; part->high = h; part->by = by; }
}

void interp_flip(const DisplayInfo& d) {
    if (!g_interp_on) return;
    s_rec.ox = d.x;
    s_rec.oy = d.y;
    s_rec.dw = d.w;
    s_rec.dh = d.h;
    s_rec.c = s_vcount + 1; // the original shows it from the next vblank on
    std::swap(s_rec, s_done); // a second flip before the next vblank just replaces the finished frame
    s_rec.clear();
    s_flip_pending = true;
}

// ---------------------------------------------------------------- presenting (every vblank)
namespace {
DisplayInfo s_disp;

// frames per second to show: 0 = the game's own, else 60 at least; unlocked above the vblanks (interp_present)
int target_fps() {
    int fr = g_settings.frame_rate;
    if (fr == 0) return 0;
    int hz = platform_refresh_hz();
    int fps = fr == FRAME_RATE_MONITOR ? hz : fr;
    if (settings_vsync(g_settings)) fps = std::min(fps, hz);
    return std::max(fps, 60);
}

// One picture per vblank only fits the screen when the game follows it. When it does not (online, or a screen the
// game cannot follow), 49.75 vblanks/s against 50 refreshes shows one picture in ~200 for two refreshes: a hitch
// every ~4 s. With V-Sync at the screen's own rate each refresh then gets the
// moment it is shown instead (the unlocked path at the refresh rate). TB_DRIFT_BLEND=0: the old way (test harness).
static bool drift_blend(int fps) {
    static const bool off = getenv("TB_DRIFT_BLEND") && !atoi(getenv("TB_DRIFT_BLEND"));
    return !off && settings_vsync(g_settings) && fps == platform_refresh_hz() && platform_refresh_exact() > 0 &&
           !platform_follows_screen();
}

// The game has 49.75 vblanks a second: one picture for each is not the 60 asked for, and comes unevenly on
// any faster screen (120, 144, 165 Hz). Not where the screen itself shows fewer than that with V-Sync.
static bool above_vblanks(int fps) {
    return fps > platform_vblank_hz() * 1.05 && (!settings_vsync(g_settings) || platform_refresh_hz() >= fps);
}

// The picture for the moment `frac` of the way from the previous vblank to this one (below 0 when it is shown
// a refresh late: up to a refresh before the previous vblank). The picture runs (period - 1) vblanks behind the
// game: one vblank in gameplay, none in 60 fps menus. The game's next frame is computed before its vblank is due
// (the emulator runs ahead and then waits), so that delay is enough to always have a frame on each side.
// older = false: the newest frame blended from the one before it; true: that one from its own predecessor.
// t = 1 is the frame itself.
// frame_rate_low_latency: one vblank less behind, so each frame of the game is shown when the original shows it
// (30 fps: the frame itself, then one ahead of it). Ahead = t above 1, guessed from the move from A to B: a
// vblank's worth at most (t up to 1 + 1 / span), only from 30 fps and slower (60 fps frames have no lag to
// gain) and when 80% of B was found in A; otherwise the frame itself stays up.
struct Blend { bool older; double t; };
Blend pick(double frac) {
    const bool ahead = g_settings.frame_low_latency;
    double x = (double)(s_vcount - 1) + frac - (ahead ? std::max(s_period - 2, 0) : s_period - 1);
    auto t_of = [&](const Frame& A, const Frame& B, bool have) {
        long long span = B.c - A.c;
        if (!have || span < 1 || span > 4 || B.matched < 0.5f) return 1.0;
        const double most = ahead && span >= 2 && B.matched >= 0.8f ? 1.0 + 1.0 / (double)span : 1.0;
        return std::clamp((x - (double)A.c) / (double)span, 0.0, most);
    };
    if (!s_have_prev || x >= (double)s_prev.c) return {false, t_of(s_prev, s_cur, s_have_prev)};
    return {true, t_of(s_prev2, s_prev, s_have_prev2)};
}

// unlocked: one picture for platform_present_unlocked (the real frame when the blend reaches it)
bool draw_at(double frac) {
    Blend b = pick(frac);
    if (!g_renderer->interp_begin(s_disp)) return false;
    if (b.older) draw(s_prev2, s_prev, (float)b.t);
    else if (std::fabs(b.t - 1) >= 0.001) draw(s_prev, s_cur, (float)b.t); // t = 1: the frame itself
    g_renderer->interp_present(s_disp, false);
    s_stat_shown++;
    return true;
}
} // namespace

bool interp_present(const DisplayInfo& d) {
    const int fps = target_fps();
    const bool want = fps > 0 && g_renderer && g_renderer->interp_supported();
    const bool unlocked = fps > 60 || (fps > 0 && (above_vblanks(fps) || drift_blend(fps)));
    if (want != g_interp_on) { reset(); g_interp_on = want; }
    if (!want) return false;
    s_vcount++;
    if (s_flip_pending) {
        s_flip_pending = false;
        std::swap(s_prev2, s_prev); // prev2 <- prev <- cur <- done (keeps each frame's matches to the one before)
        std::swap(s_prev, s_cur);
        std::swap(s_cur, s_done);
        s_done.clear();
        s_have_prev2 = s_have_prev;
        s_have_prev = s_have_cur;
        s_have_cur = true;
        s_period = s_have_prev ? (int)std::clamp<long long>(s_cur.c - s_prev.c, 1, 1000) : 1;
        s_matched = 0;
        if (s_have_prev && s_period <= 4 && (s_period >= 2 || unlocked)) { // 60 fps frames need no blend at 60 (one picture per vblank)
            auto t0 = std::chrono::steady_clock::now();
            match_frames(s_prev, s_cur);
            match_things(s_prev, s_cur);
            s_stat_match_ms = std::max(s_stat_match_ms, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            s_stat_frames++;
            s_stat_matched += s_matched;
        }
        s_cur.matched = s_matched;
    }
    if (g_settings.log_level >= 2 && ++s_stat_presents >= 60) {
        if (s_stat_frames)
            plog("    interp: %d frames shown, %.0f%% of them found in the one before (looked for up to %.1f ms, %d things drawn)\n", s_stat_shown,
                 100.0 * s_stat_matched / s_stat_frames, s_stat_match_ms, (int)s_cur.drawn.size());
        s_stat_presents = s_stat_shown = s_stat_frames = 0;
        s_stat_matched = s_stat_match_ms = 0;
    }
    // a dark screen, or a picture that was not noted: the renderer shows it as usual
    if (!d.enabled || !s_have_cur || d.x != s_cur.ox || d.y != s_cur.oy || !g_renderer->interp_ready(d)) return false;
    s_disp = d;
    if (unlocked) {
        platform_present_unlocked(fps, draw_at);
        return true;
    }
    // one picture per vblank: halfway in gameplay, the real frame on the next vblank
    Blend b = pick(1.0);
    if (b.older || std::fabs(b.t - 1) < 0.001 || !g_renderer->interp_begin(d)) return false;
    draw(s_prev, s_cur, (float)b.t);
    g_renderer->interp_present(d, true);
    s_stat_shown++;
    return true;
}

// soft reset (an online session starting or ending): no frame of the old run is blended into the new one
void interp_reset() {
    s_rec = s_done = s_cur = s_prev = s_prev2 = Frame{};
    s_flip_pending = s_have_cur = s_have_prev = s_have_prev2 = false;
    s_vcount = 0;
    s_period = 1;
    s_matched = 0;
    s_disp = DisplayInfo{};
}
