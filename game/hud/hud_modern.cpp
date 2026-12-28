// hud_modern.cpp - the battle HUD's overlays over the picture, at the window's own resolution, in the look of hud_hd.h: the
// front end's screens (hd_front.cpp), what each view shows (hud_views.cpp), a battle's words (hd_words.cpp), online the
// player list and the nicknames over the buddies, the MENU button and the build boxes.
//
// The game's routines that draw its own HUD are found at their source (hud_source.cpp): their primitives never reach the
// screen. Presentation only: nothing emulated reads any of this.
#include "game/console/psx.h"
#include "game/recompiled/region.h"
#include "game/battle/memory/game_records.h"
#include "game/recompiled/rec.h"
#include "game/platform/platform_common.h"
#include "hud_hd.h"
#include "hud_views.h"
#include "game/menus/hd_front.h"
#include "game/menus/loading_screen.h"
#include "game/menus/waiting_screen.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// ---------------------------------------------------------------- what this frame's HUD says
static bool s_battle, s_battle_next; // the battle HUD (health or ammo) was seen in the last frame shown / this one
static bool s_timer, s_timer_next;   // and the match timer, its text
static std::string s_time, s_time_next;

bool hud_battle() { return s_battle; }

// a counter's text or the timer's, as the game formatted it (hud_source.cpp): with a counter the battle HUD is there
// (hud_battle: hud_scale and the margins apply)
void hud_modern_text(bool timer, const char* text) {
    if (!timer) s_battle_next = true;
    else { s_timer_next = true; s_time_next = text; }
}

void hud_modern_frame() {
    hud_view_frame();
    hd_front_frame();
    loading_screen_frame();
    hd_words_frame();
    s_battle = s_battle_next;
    s_timer = s_timer_next;
    s_time = s_time_next;
    s_battle_next = s_timer_next = false;
}

// ---------------------------------------------------------------- the overlay
struct Canvas {
    std::vector<u32> px;
    int w = 0, h = 0;
};

static FpsOverlay s_list_ov;

// the margin every HUD piece keeps from the picture's edges, in window pixels, as of the last overlay drawn
static int s_margin = 0;
static double s_vw = 0, s_vh = 0;

bool hud_modern_margin(int area_w, int area_h, float& mx, float& my) {
    if (s_margin <= 0 || s_vw <= 0 || s_vh <= 0) return false;
    mx = (float)(s_margin * area_w / s_vw); // VRAM pixels, as the picture shows the drawing area
    my = (float)(s_margin * area_h / s_vh);
    return true;
}

static void show(FpsOverlay& o, const VecPic& p) { // an overlay of hud_hd.cpp's
    o.rgba = p.px.data();
    o.w = p.w;
    o.h = p.h;
    o.version++;
}

// ---------------------------------------------------------------- online: the player list
// Bottom right, in the battle: a row a player, from the top in player order: a pod in its team's colour, its nickname (this
// machine's own in yellow), a heart with the health of the buddy it steers and a pod with how many of its team's buddies are
// in the battle (for the other players only when the host's rules say so: netplay_rules().stats), and its ping (green, yellow,
// red as it grows; orange while this machine waits for its input; "OUT" once it left). Every machine runs the whole
// match, so the teams and the units are in its own RAM: the view's player (links, +8) has the health the HUD shows as
// u16 +0x68 and steers a unit (+0) whose team is +792 (the unit's own +176 stays at its full health); a team has its colour at +0 and its buddies in the battle at +84. It takes
// the place of the ping chip (fps_counter.cpp). TB_HUD_PLAYERS (tests, offline): "Mattia*:34,Luca:118:8:60:3,
// Ada!:0:2:0:0" (name, * this machine, ! out; ping under 0 not known; team colour, health, buddies, else the match's
// player in that place) stands in.
static std::string s_panel_key;
static bool s_panel_on;

bool hud_modern_panel() { return s_panel_on; }

namespace {
struct Row {
    std::string name, ping;
    u32 ping_rgb = 0xFFFFFF;
    bool me = false, out = false, known = false;
    int colour = -1, health = -1, buddies = -1;
};

inline bool in_ram(u32 a) { return a >= 0x80000000u && a < 0x80000000u + RAM_BYTES; }
u32 links() { return g_six ? 0x8000B000u : ra(0x800BB37Cu); } // per view 12 bytes: view, camera, player (online_view.cpp)

} // namespace

// a nickname as the font's Latin-1 letters (the launcher writes UTF-8: two-byte letters up to U+00FF become one byte)
std::string latin1(const char* s) {
    std::string r;
    for (const u8* p = (const u8*)s; *p; p++) {
        if ((p[0] == 0xC2 || p[0] == 0xC3) && (p[1] & 0xC0) == 0x80) { r += (char)(((p[0] & 3) << 6) | (p[1] & 0x3F)); p++; }
        else if (*p < 0x80) r += (char)*p;
    }
    return r;
}

static void ping_text(const NetPlayer& q, std::string& t, u32& c) {
    if (q.out) { t = "OUT"; c = 0x9A9AA6; return; }
    if (q.ms < 0) { t = "--"; c = 0xB8B8C4; return; }
    t = std::to_string(std::min(q.ms, 999)) + "MS";
    c = q.stall ? 0xFF9628 : q.ms < 80 ? 0x7CF06A : q.ms < 150 ? 0xFFD84A : 0xFF5A4A;
}

// player k's team and buddy, from the match in RAM
static void read_team(int k, Row& r) {
    static u32 last_team[6];
    const u32 pl = mem_read32(links() + 12 * k + 8), u = in_ram(pl) ? mem_read32(pl) : 0;
    u32 team = in_ram(u) ? unit::team(u) : 0;
    if (in_ram(team)) last_team[k] = team;
    else team = last_team[k]; // between two buddies: the team it had
    if (!in_ram(team)) return;
    r.known = true;
    r.colour = (int)(team::colour(team) & 15);
    r.buddies = (int)team::alive(team);
    r.health = in_ram(pl) ? std::max(0, (int)(s16)mem_read16(pl + 0x68)) : 0; // the HUD's own number
}

static std::vector<Row> rows_now() {
    std::vector<Row> rows;
    NetPlayers np = netplay_players();
    const char* test = getenv("TB_HUD_PLAYERS");
    if (test) np = NetPlayers();
    for (int k = 0; k < np.count && k < 6; k++) {
        const NetPlayer& q = np.p[k];
        Row r;
        r.name = latin1(q.named ? name_shown(q.name, q.reg).c_str() : q.name);
        r.me = q.me;
        r.out = q.out;
        ping_text(q, r.ping, r.ping_rgb);
        read_team(k, r);
        rows.push_back(r);
    }
    if (test)
        for (const char* p = test; *p && rows.size() < 6;) {
            const char* end = strchr(p, ',');
            const std::string item = end ? std::string(p, end - p) : std::string(p);
            std::vector<std::string> f;
            for (size_t a = 0, b; a <= item.size(); a = b + 1) { b = item.find(':', a); if (b == std::string::npos) b = item.size(); f.push_back(item.substr(a, b - a)); }
            Row r;
            std::string name = latin1(f[0].c_str());
            if (!name.empty() && name.back() == '!') { r.out = true; name.pop_back(); }
            if (!name.empty() && name.back() == '*') { r.me = true; name.pop_back(); }
            r.name = name;
            NetPlayer q;
            q.out = r.out;
            q.ms = f.size() > 1 ? atoi(f[1].c_str()) : -1;
            ping_text(q, r.ping, r.ping_rgb);
            if (f.size() > 4) { r.known = true; r.colour = atoi(f[2].c_str()); r.health = atoi(f[3].c_str()); r.buddies = atoi(f[4].c_str()); }
            else read_team((int)rows.size(), r); // the match's own player in that place
            rows.push_back(r);
            if (!end) break;
            p = end + 1;
        }
    // the others' health and buddies only when the host's rules show them (netplay_rules; TB_HUD_PLAYERS: the
    // defaults, so only this machine's own row has them)
    if (!netplay_rules().stats)
        for (Row& r : rows)
            if (!r.me) r.health = r.buddies = -1;
    return rows;
}

// the rows' picture: false = nothing to show
static bool build_panel(const std::vector<Row>& rows) {
    const float u = hud_hd_unit(s_vh);
    std::string key = std::to_string(u);
    for (const Row& r : rows)
        key += "|" + r.name + (r.me ? "*" : "") + (r.out ? "!" : "") + r.ping + std::to_string(r.ping_rgb) + ":" +
               std::to_string(r.colour) + ":" + std::to_string(r.health) + ":" + std::to_string(r.buddies);
    if (rows.empty()) return false;
    if (key == s_panel_key) return true;
    s_panel_key = key;
    std::vector<HdRow> hd;
    for (const Row& r : rows) {
        const bool st = r.known && r.health >= 0;
        hd.push_back({r.name, r.ping, r.me ? 0xFFD84Au : 0xFFFFFFu, r.ping_rgb, r.known ? r.colour : -1, st ? r.health : -1, r.buddies, r.out});
    }
    static VecPic p;
    hd_players(p, u, hd);
    show(s_list_ov, p);
    return true;
}

int hud_modern_overlays(int ww, int wh, const FpsOverlay** out) {
    s_panel_on = false;
    buddy_pick_pods({}); // until the pods are drawn
    if (ww <= 0 || wh <= 0) return 0;
    if (const FpsOverlay* loading = loading_screen_overlay(ww, wh)) { out[0] = loading; return 1; }
    if (const FpsOverlay* waiting = waiting_screen_overlay(ww, wh)) { out[0] = waiting; return 1; }
    if (const FpsOverlay* menu = hd_front_overlay(ww, wh)) { out[0] = menu; return 1; } // the front end: no battle
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    const int px0 = (int)std::floor((ww - vw) / 2), py0 = (int)std::floor((wh - vh) / 2);
    hd_words_overlays(px0, py0, vw, vh, out + HUD_OVERLAYS - HD_WORDS);
    const bool views = hud_views_shown();
    if (!s_battle && !s_timer && !views) return 0;
    s_margin = (int)std::lround(34 * hud_hd_unit(vh));
    s_vw = vw;
    s_vh = vh;
    if (views) hud_view_overlays(px0, py0, vw, vh, s_timer ? s_time.c_str() : nullptr, out + 1);
    if (!s_battle || !build_panel(rows_now())) return 0;
    // online, in the battle: the player list, bottom right
    s_list_ov.x = px0 + (int)vw - s_margin - s_list_ov.w;
    s_list_ov.y = py0 + (int)vh - s_margin - s_list_ov.h;
    out[0] = &s_list_ov;
    s_panel_on = true;
    return 1;
}

// ---------------------------------------------------------------- the battle's MENU button (online_pause.cpp)
// Just above the counters (bottom left: health, ammo, the base). Gold while the pointer is on it.
const FpsOverlay* hud_modern_menu_button(int ww, int wh, bool hot) {
    if (ww <= 0 || wh <= 0) return nullptr;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    const int px0 = (int)std::floor((ww - vw) / 2), py0 = (int)std::floor((wh - vh) / 2);
    static FpsOverlay o;
    static VecPic p;
    static float made_u = 0;
    static int made_hot = -1;
    const float u = hud_hd_unit(vh);
    if (u != made_u || (int)hot != made_hot) {
        made_u = u;
        made_hot = hot;
        hd_menu_button(p, u, hot);
        show(o, p);
    }
    o.x = px0 + (int)std::lround(34 * u);
    o.y = py0 + (int)vh - (int)std::lround((34 + hud_view_rows() * 88 + 14) * u) - p.h;
    return &o;
}

// ---------------------------------------------------------------- the build boxes (build_hud.cpp)
// Beside the pods, where the game drew its build icon: two boxes, the globe (free build: ticked, or under a "no" sign while
// off) and the picture of what the team builds (the crate when nothing). A click on the picture opens a row of all of them
// below, the crate first, then the game's chain; the current one is lit. Gold under the pointer. An item the port has no
// drawing of is the game's own texels (build_hud.cpp).
static Canvas s_build;
static FpsOverlay s_build_ov;
static BuildBoxView s_build_drawn;
static unsigned s_build_icons = ~0u;
static int s_build_k = -1;

const FpsOverlay* hud_modern_build_box(int ww, int wh, const BuildBoxView& v, const BuildIcons& icons, const float anchor[3],
                                       BuildBoxRects& r) {
    if (ww <= 0 || wh <= 0) return nullptr;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    const int px0 = (int)std::floor((ww - vw) / 2), py0 = (int)std::floor((wh - vh) / 2);
    const float u = hud_view_boxes_unit(vh);
    const bool left = anchor[0] < 0; // right of the pods, the pods being at the left of their view
    const int k = std::max(1, (int)std::lround(4 * u)), C = (int)std::lround(68 * u); // a picture is C window pixels square
    const int pad = (int)std::lround(12 * u), cell = C + 2 * pad, gap = (int)std::lround(16 * u);
    const int boxes_w = 2 * cell + gap, row_w = BUILD_ROWS * cell + 2 * k, row_h = cell + 2 * k;
    const int W = std::max(boxes_w, row_w), H = cell + (v.list ? gap + row_h : 0);
    const int bx = left ? 0 : W - boxes_w, rx = left ? 0 : W - row_w, ry = cell + gap;
    // the boxes' right edge a gap left of the pods, their top level with the pods'
    const int ax = px0 + (int)std::lround(std::fabs(anchor[0]) * vw);
    const int ox = left ? ax + gap : ax - gap - W, oy = std::max(py0 + k, py0 + (int)std::lround(anchor[1] * vh));
    r.n = 2 + (v.list ? BUILD_ROWS : 0);
    auto set = [&](int i, int x, int y, int w, int h) { r.x[i] = ox + x; r.y[i] = oy + y; r.w[i] = w; r.h[i] = h; };
    set(0, bx + cell + gap, 0, cell, cell);
    set(1, bx, 0, cell, cell);
    for (int i = 0; v.list && i < BUILD_ROWS; i++) set(2 + i, rx + k + i * cell, ry + k, cell, cell);
    static bool drawn_left;
    if (!(k == s_build_k && left == drawn_left && v == s_build_drawn && icons.version == s_build_icons && s_build.w == W && s_build.h == H)) {
        s_build_k = k;
        drawn_left = left;
        s_build_drawn = v;
        s_build_icons = icons.version;
        s_build.w = W;
        s_build.h = H;
        static VecPic p;
        p.size(W, H);
        const float r = 18 * u;
        auto box = [&](int x, int y, bool lit) { hd_plate(p, (float)x, (float)y, (float)cell, (float)cell, r, u, lit ? PLATE_GOLD : PLATE_NIGHT, lit ? 1 : 0.86f); };
        // the picture of row i: the port's crate, else the item's, or the map's own picture
        auto item = [&](int i, int x, int y) {
            const BuildIcon& b = icons.icon[i];
            if (i == 0) hd_icon(p, HD_CRATE, (float)x + pad, (float)y + pad, (float)C);
            else if (hd_item(p, b.toy, b.name, b.crc, (float)x + pad, (float)y + pad, (float)C, v.team)) {}
            else if (b.w > 0) {
                BuildIcon cut = b;
                if (!build_icon_crop(cut)) return;
                const float z = (float)C / std::max(cut.w, cut.h), bw = cut.w * z, bh = cut.h * z;
                vec_image(p, cut.px.data(), cut.w, cut.h, x + pad + (C - bw) / 2, y + pad + (C - bh) / 2, bw, bh);
            } else {
                const std::string t = std::to_string(i); // not found: its number
                vec_text(p, t, x + (cell - vec_text_width(t, 48 * u)) / 2, y + cell * 0.68f, 48 * u, 9 * u);
            }
        };
        box(bx, 0, v.hot == 1);
        hd_icon(p, HD_GLOBE, (float)bx + pad, (float)pad, (float)C);
        hd_icon(p, v.auto_on ? HD_CHECK : HD_NO, bx + (v.auto_on ? cell * 0.55f : pad), v.auto_on ? cell * 0.55f : pad, v.auto_on ? cell * 0.45f : C);
        box(bx + cell + gap, 0, v.hot == 0);
        item(std::max(0, v.row), bx + cell + gap, 0);
        if (v.list) {
            hd_plate(p, (float)rx, (float)ry, (float)row_w, (float)row_h, r + k, u, PLATE_NIGHT, 0.86f);
            for (int i = 0; i < BUILD_ROWS; i++) {
                const int x = rx + k + i * cell, y = ry + k;
                // the chosen one on a gold plate, a gold frame around the one under the pointer
                if (v.hot == 2 + i || i == v.row) box(x, y, true);
                if (v.hot == 2 + i && i != v.row)
                    hd_plate(p, x + 8 * u, y + 8 * u, cell - 16 * u, cell - 16 * u, r - 6 * u, u, PLATE_NIGHT);
                item(i, x, y);
            }
        }
        s_build.px = p.px;
        s_build_ov.rgba = s_build.px.data();
        s_build_ov.w = W;
        s_build_ov.h = H;
        s_build_ov.version++;
    }
    s_build_ov.x = ox;
    s_build_ov.y = oy;
    return &s_build_ov;
}

// ---------------------------------------------------------------- online: the nicknames over the buddies
// Over the buddy each player steers, everyone sees that player's nickname (this machine's own in yellow, as in the
// player list). Every machine runs the whole match, so where those buddies are is in its own
// RAM: the player of view k (links, +8) steers a unit (+0) standing at s16 +8, +10, +12 (x, y down, z). This
// machine's camera (links, +4) has its eye at s16 +0, +2, +4 and looks at s16 +64, +66, +68; the game turns that into
// the GTE's rotation (right, up, ahead, the up row scaled to the screen's shape: the camera matrix it keeps in the
// scratchpad) and projects with the GTE's H and centre (OFX, OFY), as here, the widescreen hack's squeeze included.
// Drawing only: nothing of the match is written. A name is left out when its buddy is behind the camera or off the
// picture. TB_NAMETAGS (tests, offline too): "Ann,Bob" names the views' players in order.
namespace {
const int TAG_MAX = 6;
const int HEAD = 330; // world units from a buddy's feet to just over its head
const u32 SCRATCH_CAMERA = 0x1F800384u; // the camera matrix of the last view built (GTE layout)
Canvas s_tag[TAG_MAX];
FpsOverlay s_tag_ov[TAG_MAX];
std::string s_tag_key[TAG_MAX];

struct Cam { float px, py, pz, r[3][3]; bool ok; };

// this machine's camera as the GTE sees it (rows of the rotation, already scaled)
Cam camera_of(u32 cam) {
    Cam c{};
    if (!in_ram(cam)) return c;
    c.px = (s16)mem_read16(cam + 0); c.py = (s16)mem_read16(cam + 2); c.pz = (s16)mem_read16(cam + 4);
    float f[3] = {(float)(s16)mem_read16(cam + 64) - c.px, (float)(s16)mem_read16(cam + 66) - c.py, (float)(s16)mem_read16(cam + 68) - c.pz};
    const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    const float rl = std::sqrt(f[0] * f[0] + f[2] * f[2]);
    if (fl < 1 || rl < 1e-3f * fl) return c;
    for (float& v : f) v /= fl;
    const float r[3] = {f[2] * fl / rl, 0, -f[0] * fl / rl}; // level, to the right of where it looks
    const float u[3] = {f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0]};
    // the up row's scale: the second row's length in the game's own camera matrix (0.46 in every battle seen)
    float ys = 0;
    for (int i = 0; i < 3; i++) {
        const float m = (s16)mem_read16(SCRATCH_CAMERA + 6 + 2 * i) / 4096.f;
        ys += m * m;
    }
    ys = std::sqrt(ys);
    if (!(ys > 0.2f && ys < 1.5f)) ys = 0.4608f;
    for (int i = 0; i < 3; i++) { c.r[0][i] = r[i]; c.r[1][i] = u[i] * ys; c.r[2][i] = f[i]; }
    c.ok = true;
    return c;
}

// a world point on the screen (the display's pixels); false behind the camera
bool project(const Cam& c, float x, float y, float z, float& sx, float& sy) {
    const float d[3] = {x - c.px, y - c.py, z - c.pz};
    float v[3];
    for (int i = 0; i < 3; i++) v[i] = c.r[i][0] * d[0] + c.r[i][1] * d[1] + c.r[i][2] * d[2];
    if (v[2] < 64) return false;
    const float h = (float)(gte_read_ctrl(26) & 0xFFFF);
    float px = v[0] * h / v[2];
    if (g_gpu_widescreen_hack) px = px * g_gpu_widescreen_q16 / 65536.f;
    sx = px + (s32)gte_read_ctrl(24) / 65536.f;
    sy = v[1] * h / v[2] + (s32)gte_read_ctrl(25) / 65536.f;
    return true;
}
} // namespace

int nametag_overlays(int ww, int wh, const FpsOverlay** out) {
    const char* test = getenv("TB_NAMETAGS");
    const NetPlayers np = test ? NetPlayers() : netplay_players();
    std::vector<std::pair<std::string, bool>> names; // nickname, this machine's
    for (int k = 0; k < np.count && k < TAG_MAX; k++) {
        const NetPlayer& q = np.p[k];
        names.push_back({latin1(q.named ? name_shown(q.name, q.reg).c_str() : q.name), q.me});
    }
    if (test)
        for (const char* p = test; *p && names.size() < TAG_MAX;) {
            const char* end = strchr(p, ',');
            names.push_back({latin1(std::string(p, end ? end - p : strlen(p)).c_str()), names.empty()});
            if (!end) break;
            p = end + 1;
        }
    if (names.empty() || ww <= 0 || wh <= 0 || rec_loaded_overlays().find("GAME") == std::string::npos) return 0;
    if (!test && !netplay_active()) return 0;
    const DisplayInfo d = gpu_display();
    if (d.w <= 0 || d.h <= 0) return 0;
    const int me = test ? 0 : std::max(0, netplay_local_slot());
    const Cam cam = camera_of(mem_read32(links() + 12 * me + 4));
    if (!cam.ok) return 0;
    double vw, vh;
    picture_size(ww, wh, 240, vw, vh);
    const double px0 = (ww - vw) / 2, py0 = (wh - vh) / 2, lines = d.interlaced ? d.h / 2.0 : d.h;
    const float hu = hud_hd_unit(vh);
    int n = 0;
    for (int i = 0; i < (int)names.size(); i++) {
        const u32 pl = mem_read32(links() + 12 * i + 8), u = in_ram(pl) ? mem_read32(pl) : 0;
        if (!in_ram(u) || names[i].first.empty()) continue;
        float sx, sy;
        if (!project(cam, (s16)mem_read16(u + 8), (float)(s16)mem_read16(u + 10) - HEAD, (s16)mem_read16(u + 12), sx, sy)) continue;
        const double wx = px0 + sx * vw / d.w, wy = py0 + sy * vh / std::max(1.0, lines);
        const std::string key = names[i].first + (names[i].second ? "*" : "") + " " + std::to_string(hu);
        Canvas& cv = s_tag[i];
        if (key != s_tag_key[i]) {
            s_tag_key[i] = key;
            VecPic p;
            hd_name(p, hu, names[i].first, names[i].second ? 0xFFD84A : 0xFFFFFF);
            cv.w = p.w;
            cv.h = p.h;
            cv.px.swap(p.px);
            s_tag_ov[i].rgba = cv.px.data();
            s_tag_ov[i].w = cv.w;
            s_tag_ov[i].h = cv.h;
            s_tag_ov[i].version++;
        }
        s_tag_ov[i].x = (int)std::lround(wx - cv.w / 2.0);
        s_tag_ov[i].y = (int)std::lround(wy - cv.h);
        if (s_tag_ov[i].x + cv.w <= px0 || s_tag_ov[i].x >= px0 + vw || s_tag_ov[i].y + cv.h <= py0 || s_tag_ov[i].y >= py0 + vh) continue;
        out[n++] = &s_tag_ov[i];
    }
    return n;
}

