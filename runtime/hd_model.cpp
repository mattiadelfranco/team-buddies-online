// hd_model.cpp - trial of the HD look (TB_HD): the units drawn as round shapes of the port's own, in place of the game's
// few flat faces.
//
// The routines that write a model's faces are hooked (hd_source.cpp): which model it is (by a hash of its data), the
// matrix it is seen with, the light, the palette. A unit's body is a pill, painted by areas with exact borders; hands and
// feet are the game's own shapes made round. Colours come from the palette in use, so a team keeps its colour and a unit
// that flashes or burns still shows it.
#include "hd_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <unordered_map>

namespace {

struct V3 { float x, y, z; };
struct Rgb { float r, g, b; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 unit(V3 a) { const float l = std::sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : V3{0, 0, 1}; }
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
const Rgb K_INK = {13, 13, 14}, K_WHITE = {255, 255, 255};
Rgb by(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }
Rgb deep(Rgb c, float k = 1) { auto f = [k](float v) { v /= 255; return 255 * k * (0.52f * v * v + 0.10f * v); }; return {f(c.r), f(c.g), f(c.b)}; } // its own shade: darker and fuller

// what a point is painted with: the team's colour or one of these
enum Ink : u8 { TEAM, BAND, INK, WHITE, YELLOW, GLOVE, BOOT, INKS };
struct Point { V3 p, n; Ink ink; };
struct Shape { std::vector<Point> v; std::vector<std::array<int, 3>> t; bool pill = false; std::vector<V3> hull; std::vector<int> corner; };

// ---------------------------------------------------------------- the pill
// along x from the feet (2) to the top of the hat (419), around it; the face looks along +y
// (the mock-up's measures: 2.56 tall, 0.72 round, a half sphere on top and a shallower bowl below)
const float FOOT = 2, TOP = 419, TALL = TOP - FOOT, UNIT = TALL / 2.56f, R = 0.72f * UNIT, LOW = FOOT + 0.72f * R, HIGH = TOP - R;
float radius(float x) {
    if (x < LOW) { const float t = std::clamp((LOW - x) / (LOW - FOOT), 0.f, 1.f); return R * std::sqrt(1 - t * t); }
    if (x > HIGH) { const float t = std::clamp((x - HIGH) / (TOP - HIGH), 0.f, 1.f); return R * std::sqrt(1 - t * t); }
    return R;
}
Point on_pill(float a, float x, Ink ink) { // a: along the round, in units of the straight side
    const float th = a / R, r = radius(x), d = 0.25f;
    const float x0 = std::max(FOOT, x - d), x1 = std::min(TOP, x + d), slope = (radius(x1) - radius(x0)) / (x1 - x0);
    V3 n = unit({-slope, std::cos(th), std::sin(th)});
    if (x <= FOOT + 0.01f) n = {-1, 0, 0};
    if (x >= TOP - 0.01f) n = {1, 0, 0};
    return {{x, r * std::cos(th), r * std::sin(th)}, n, ink};
}

struct P2 { float a, x; };
using Poly = std::vector<P2>;
template <class F> void inside(Poly& p, F f) { // the part where f < 0, its border straight between the corners
    Poly o;
    for (size_t i = 0; i < p.size(); i++) {
        const P2 s = p[i], e = p[(i + 1) % p.size()];
        const float ds = f(s), de = f(e);
        if (ds <= 0) o.push_back(s);
        if ((ds < 0 && de > 0) || (ds > 0 && de < 0)) { const float t = ds / (ds - de); o.push_back({s.a + (e.a - s.a) * t, s.x + (e.x - s.x) * t}); }
    }
    p.swap(o);
}
struct Pill {
    Shape s;
    float ca[2], cx[2]; // the cell
    void put(const Poly& p, Ink ink) {
        if (p.size() < 3) return;
        const int first = (int)s.v.size();
        // on the flat face of the whole cell, so that cells cut differently leave no gaps between them
        const Point c[4] = {on_pill(ca[0], cx[0], ink), on_pill(ca[1], cx[0], ink), on_pill(ca[0], cx[1], ink), on_pill(ca[1], cx[1], ink)};
        for (const P2& q : p) {
            const float u = (q.a - ca[0]) / (ca[1] - ca[0]), v = (q.x - cx[0]) / (cx[1] - cx[0]);
            auto at = [&](V3 Point::*m) { return (c[0].*m * (1 - u) + c[1].*m * u) * (1 - v) + (c[2].*m * (1 - u) + c[3].*m * u) * v; };
            s.v.push_back({at(&Point::p), unit(at(&Point::n)), ink});
        }
        for (int k = 2; k < (int)p.size(); k++) s.t.push_back({first, first + k - 1, first + k});
    }
    template <class F> void cell(float a0, float x0, float a1, float x1, F f, Ink ink, int deeper) {
        const float d = f(P2{(a0 + a1) / 2, (x0 + x1) / 2}), r = std::hypot(a1 - a0, x1 - x0) / 2;
        if (d > r) return;
        if (d > -r && deeper > 0) {
            const float am = (a0 + a1) / 2, xm = (x0 + x1) / 2;
            cell(a0, x0, am, xm, f, ink, deeper - 1); cell(am, x0, a1, xm, f, ink, deeper - 1);
            cell(a0, xm, am, x1, f, ink, deeper - 1); cell(am, xm, a1, x1, f, ink, deeper - 1);
            return;
        }
        Poly p = {{a0, x0}, {a1, x0}, {a1, x1}, {a0, x1}};
        if (d > -r) inside(p, f);
        put(p, ink);
    }
    // an area, by the distance to its border (less than 0 inside)
    template <class F> void area(F f, Ink ink) {
        std::vector<float> xs; // rows: even on the side, by angle on the ends
        const int fine = ink == TEAM ? 2 : 1, up = 9 * fine;
        for (int k = 0; k < 7; k++) xs.push_back(LOW - (LOW - FOOT) * std::cos(1.5707963f * k / 7));
        const int side = ink == WHITE ? 24 : 8; // the face changes colour with its height
        for (int k = 0; k < side; k++) xs.push_back(LOW + (HIGH - LOW) * k / side);
        for (int k = 0; k <= up; k++) xs.push_back(HIGH + (TOP - HIGH) * std::sin(1.5707963f * k / up));
        const int around = 32 * fine;
        const float w = 6.2831853f * R / around;
        for (size_t j = 0; j + 1 < xs.size(); j++)
            for (int i = 0; i < around; i++) {
                ca[0] = (i - around / 2) * w; ca[1] = (i + 1 - around / 2) * w; cx[0] = xs[j]; cx[1] = xs[j + 1];
                cell(ca[0], cx[0], ca[1], cx[1], f, ink, ink == TEAM ? 0 : 3);
            }
    }
};
float box(P2 p, float a, float x, float wa, float wx, float r) { // with round corners
    const float qa = std::fabs(p.a - a) - wa + r, qx = std::fabs(p.x - x) - wx + r;
    return std::hypot(std::max(qa, 0.f), std::max(qx, 0.f)) + std::min(std::max(qa, qx), 0.f) - r;
}
float line(P2 p, P2 a, P2 b, float r) {
    const float da = b.a - a.a, dx = b.x - a.x, t = std::clamp(((p.a - a.a) * da + (p.x - a.x) * dx) / (da * da + dx * dx), 0.f, 1.f);
    return std::hypot(p.a - a.a - da * t, p.x - a.x - dx * t) - r;
}
float oval(P2 p, float a, float x, float wa, float wx) { const float k = std::hypot((p.a - a) / wa, (p.x - x) / wx); return (k - 1) * std::min(wa, wx); }

const Shape& pill(bool plain) {
    static Shape made[2];
    Shape& s = made[plain];
    if (!s.v.empty()) return s;
    Pill b;
    b.area([](P2) { return -1e6f; }, TEAM);
    if (!plain) { // where things are: degrees from the front, height from 0 to 1
        auto at = [](float deg, float v) { return P2{deg / 57.29578f * R, FOOT + TALL * v}; };
        auto figure = [&](std::vector<P2> q, Ink in, float w) { // a closed figure and the line around it
            for (P2& c : q) c = at(c.a, c.x);
            auto d = [q](P2 p) {
                float best = 1e9f;
                bool in_ = false;
                for (size_t i = 0, j = q.size() - 1; i < q.size(); j = i++) {
                    best = std::min(best, line(p, q[j], q[i], 0));
                    if ((q[i].x > p.x) != (q[j].x > p.x) && p.a < (q[j].a - q[i].a) * (p.x - q[i].x) / (q[j].x - q[i].x) + q[i].a) in_ = !in_;
                }
                return in_ ? -best : best;
            };
            if (w > 0) b.area([=](P2 p) { return d(p) - w; }, INK);
            b.area([=](P2 p) { return d(p) + w; }, in);
        };
        for (float g : {-1.f, 1.f}) { const P2 p0 = at(g * 72, 0.50f), p1 = at(g * 180, 0.52f); b.area([=](P2 p) { return line(p, p0, p1, 2.2f); }, INK); }
        figure({{-68, .675f}, {0, .655f}, {68, .675f}, {72, .45f}, {0, .435f}, {-72, .45f}}, BAND, 2.3f);
        figure({{-57, .662f}, {0, .645f}, {57, .662f}, {57, .46f}, {0, .44f}, {-57, .46f}}, WHITE, 1.75f);
        for (float g : {-1.f, 1.f}) {
            const P2 e = at(g * 17 + 1, .548f);
            b.area([=](P2 p) { return oval(p, e.a, e.x, 15.1f, 35.8f); }, INK);
            const P2 k0 = {e.a - 2.2f, e.x - 0.8f}, k1 = {e.a - 22.3f, e.x + 21.2f}, k2 = {e.a - 22.3f, e.x - 6.5f}; // the bite out of it
            b.area([=](P2 p) {
                auto half = [&](P2 m, P2 n) { return ((n.x - m.x) * (p.a - m.a) - (n.a - m.a) * (p.x - m.x)) / std::hypot(n.a - m.a, n.x - m.x); };
                return -std::min({half(k0, k2), half(k2, k1), half(k1, k0)});
            }, WHITE);
        }
        const P2 mouth = at(46, .50f);
        b.area([=](P2 p) { return oval(p, mouth.a, mouth.x, 9, 8); }, INK);
        for (float g : {-1.f, 1.f}) figure({{g * 46, .475f}, {g * 66, .475f}, {g * 66, .24f}, {g * 46, .24f}}, INK, 0);
        const float y0 = FOOT + TALL * .235f, y1 = FOOT + TALL * .31f;
        b.area([=](P2 p) { return std::fabs(p.x - (y0 + y1) / 2) - (y1 - y0) / 2; }, INK);
        figure({{-19, .275f}, {19, .275f}, {22, .24f}, {17, .175f}, {-17, .175f}, {-22, .24f}}, YELLOW, 1.9f);
        figure({{-17, .835f}, {-8, .845f}, {0, .785f}, {8, .845f}, {17, .835f}, {4, .715f}, {-4, .715f}}, YELLOW, 1.9f);
    }
    s = std::move(b.s);
    s.pill = true;
    return s;
}

// ---------------------------------------------------------------- hands and feet: flat faces from rings of corners
struct Turn { V3 x, y, z, at; float k; }; // a shape's own axes and place within the game's part
Shape loft(const std::vector<std::vector<V3>>& rings, Ink ink, const Turn& w) {
    std::vector<V3> p;
    std::vector<std::array<int, 3>> t;
    const int n = (int)rings[0].size(), m = (int)rings.size();
    for (const auto& r : rings) for (V3 q : r) p.push_back(w.at + (w.x * q.x + w.y * q.y + w.z * q.z) * w.k);
    for (int k = 0; k + 1 < m; k++) for (int i = 0; i < n; i++) { const int a = k * n + i, b = k * n + (i + 1) % n; t.push_back({a, b, a + n}); t.push_back({b, b + n, a + n}); }
    for (int i = 1; i + 1 < n; i++) { t.push_back({0, i, i + 1}); t.push_back({(m - 1) * n, (m - 1) * n + i, (m - 1) * n + i + 1}); }
    V3 mid{};
    for (V3 q : p) mid = mid + q * (1.f / (float)p.size());
    Shape s;
    for (const auto& f : t) {
        V3 c = unit(cross(p[f[1]] - p[f[0]], p[f[2]] - p[f[0]]));
        if (dot(c, p[f[0]] - mid) < 0) c = c * -1;
        const int first = (int)s.v.size();
        for (int k : f) s.v.push_back({p[k], c, ink});
        s.t.push_back({first, first + 1, first + 2});
    }
    s.hull = p; // the line around it: its corners pushed out from the middle
    for (V3& q : s.hull) q = unit(q - mid);
    s.corner.clear();
    for (const auto& f : t) for (int k : f) s.corner.push_back(k);
    return s;
}
std::vector<V3> ring8(float r, float y) { std::vector<V3> o; for (int i = 0; i < 8; i++) { const float a = -(i + 0.5f) * 0.7853982f; o.push_back({r * std::cos(a), y, r * std::sin(a)}); } return o; }
std::vector<V3> sole(float w, float l0, float l1, float y, float c) { return {{-w + c, y, l1}, {w - c, y, l1}, {w, y, l1 - c}, {w, y, -l0 + c}, {w - c, y, -l0}, {-w + c, y, -l0}, {-w, y, -l0 + c}, {-w, y, l1 - c}}; }
const Shape& hand(bool left) {
    static Shape s[2];
    const float g = left ? -1.f : 1.f;
    if (s[left].v.empty()) s[left] = loft({ring8(.17f, -.38f), ring8(.33f, -.20f), ring8(.35f, .10f), ring8(.20f, .36f)}, GLOVE, {{0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, {42, -4, 16 * g}, UNIT});
    return s[left];
}
const Shape& boot(bool left) {
    static Shape s[2];
    const float g = left ? -1.f : 1.f;
    if (s[left].v.empty()) s[left] = loft({sole(.46f, .52f, .90f, 0, .20f), sole(.46f, .52f, .90f, .16f, .20f), sole(.40f, .48f, .80f, .42f, .20f), sole(.28f, .42f, .34f, .66f, .14f)}, BOOT, {{0, 0, 1}, {0, -1, 0}, {1, 0, 0}, {42, 30, 2 * g}, UNIT});
    return s[left];
}

// ---------------------------------------------------------------- one model as it was drawn
struct Seen {
    int arm = -1; // hd_arms.cpp's
    int kind = 0, age = 0, drawn = 0; // where on the screen its view is, 0: not yet
    u32 lo = 0, hi = 0, model = 0, col = 0;
    u16 clut = 0, page = 0; int u = 0, v = 0;
    double m[3][3], at[3];
    V3 light;
    float ox = 0, oy = 0, h = 0, wide = 1, bright = 1;
};
std::vector<Seen> s_built, s_sent;
struct Limb { u32 lo, hi; double at[3]; bool trunk; int age; };
std::unordered_map<int, std::vector<HdVertex>> s_turrets; // those of this list, drawn
std::vector<Limb> s_limbs; // every part of every model, for who sits in a turret
Seen s_open;
bool s_on;

enum { NONE, BODY, HAND, HAND_LEFT, BOOT_, BOOT_LEFT, HIDDEN }; // HIDDEN: a part the port's shape has in another one
u32 hash_of(u32 a) {
    u32 h = 2166136261u;
    for (int guard = 0; guard < 4096; guard++) {
        const u32 w = mem_read32(a);
        const int n = !w ? 1 : !(w >> 31) ? 10 : w >> 30 & 1 ? 3 : 1;
        for (int k = 0; k < n; k++, a += 4) h = (h ^ mem_read32(a)) * 16777619u;
        if (!w) break;
    }
    return h;
}
int kind_of(u32 hash) {
    static const std::unordered_map<u32, int> K = {
#include "hd_model_kinds.inc"
    };
    auto k = K.find(hash);
    return k == K.end() ? NONE : k->second;
}

Rgb texel(const Seen& s, int u, int v) { // of the picture it is drawn with, now
    const u16* vr = gpu_vram();
    u += s.u; v += s.v;
    const int tx = (s.page & 15) * 64, ty = (s.page >> 4 & 1) * 256, cx = (s.clut & 63) * 16, cy = s.clut >> 6 & 511;
    const int i = (s.page >> 7 & 3) == 0 ? vr[((ty + v) & 511) * 1024 + ((tx + u / 4) & 1023)] >> ((u & 3) * 4) & 15
                                         : vr[((ty + v) & 511) * 1024 + ((tx + u / 2) & 1023)] >> ((u & 1) * 8) & 255;
    const u16 c = vr[cy * 1024 + ((cx + i) & 1023)];
    return {(c & 31) * 255 / 31.f, (c >> 5 & 31) * 255 / 31.f, (c >> 10 & 31) * 255 / 31.f};
}
const Rgb TEAMS[9] = {{0, 123, 255}, {189, 107, 66}, {156, 197, 82}, {255, 132, 16}, {255, 82, 82}, {181, 0, 230}, {189, 16, 0}, {239, 255, 0}, {115, 115, 132}};
// the teams' colours, for the PlayStation's plain ones: the cloth's and the darker one of the face's band
void team_of(Rgb c, Rgb& cloth, Rgb& band) {
    struct Team { Rgb game, cloth, band; };
    static const Team T[] = {{{0, 123, 255}, {56, 110, 182}, {34, 66, 130}}, {{255, 0, 0}, {222, 62, 32}, {150, 28, 34}}};
    for (const Team& t : T) if (std::fabs(c.r - t.game.r) + std::fabs(c.g - t.game.g) + std::fabs(c.b - t.game.b) < 100) { cloth = t.cloth; band = t.band; return; }
    cloth = {c.r * 0.76f + 34, c.g * 0.76f + 26, c.b * 0.62f + 26}; // the same step from plain to painted
    band = {cloth.r * 0.64f, cloth.g * 0.52f, cloth.b * 0.72f};
}

// The mock-up's light: one direction in the world, for all; from low where a face is turned away to 1.03. The view's camera
// (hd_source.cpp) says how the world lies in it: its x and z axes; up is square to both.
const V3 LIGHT = {-0.683f, 0.75f, -0.347f};
struct Eye { float ox = 0, oy = 0, x = 0, y = 1; } s_eye; // how many pixels wide and high a thing as big as its distance is
V3 s_light = unit({-0.683f, -0.75f, -0.347f}), s_x, s_up, s_z;
bool s_world = false;
float lit(V3 n, float low) { return low + (1.03f - low) * smooth(-0.35f, 0.85f, dot(n, s_light)); }
V3 seen_at(const HdVertex& v) { return {(v.x - s_eye.ox) * v.w / s_eye.x, (v.y - s_eye.oy) * v.w / s_eye.y, v.w}; } // from the screen back to the view

} // namespace

void hd_model_camera(const HdCamera& c) {
    if (!c.known || s_eye.x <= 0) return;
    auto axis = [&](int k) { const double* a[3] = {c.m[0], c.m[1], c.m[2]}; return unit({(float)((a[0][k] - s_eye.ox * a[2][k]) / s_eye.x), (float)((a[1][k] - s_eye.oy * a[2][k]) / s_eye.y), (float)a[2][k]}); };
    s_x = axis(0); s_z = axis(2); s_up = unit(cross(s_x, s_z));
    if (s_up.y > 0) s_up = s_up * -1;
    s_light = unit(s_x * LIGHT.x + s_up * LIGHT.y + s_z * LIGHT.z);
    s_world = true;
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    static int told = 0;
    if (tell && told++ % 20000 == 0) plog("axes x %.2f %.2f %.2f up %.2f %.2f %.2f z %.2f %.2f %.2f light %.2f %.2f %.2f\n", s_x.x, s_x.y, s_x.z, s_up.x, s_up.y, s_up.z, s_z.x, s_z.y, s_z.z, s_light.x, s_light.y, s_light.z);
}

void hd_model_open(u32 model, u32 clut, u32 page, u32 col, u32 pos) {
    s_on = false;
    const u32 hash = hash_of(model);
    const int kind = kind_of(hash);
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (tell) { static std::map<u32, u32> told; if (told.insert({hash, model}).second) plog("model %08X hash %08X kind %d\n", model, hash, kind); }
    // the port's buddies wait for their expressions: until then the game's own, unless TB_HD_BUDDIES is set
    static const bool buddies = getenv("TB_HD_BUDDIES") != nullptr;
    Seen s;
    s.kind = kind; s.lo = pos; s.model = model; s.col = col & 0xFFFFFF;
    s.clut = (u16)(clut >> 16); s.page = (u16)page; s.u = clut & 255; s.v = clut >> 8 & 255;
    auto half = [](u32 reg, int k) { const u32 w = gte_read_ctrl(reg + (u32)k / 2); return (double)(s16)(k & 1 ? w >> 16 : w); };
    for (int k = 0; k < 9; k++) s.m[k / 3][k % 3] = half(0, k) / 4096;
    for (int k = 0; k < 3; k++) s.at[k] = (s32)gte_read_ctrl(5 + (u32)k);
    s.light = unit({(float)half(8, 0), (float)half(8, 1), (float)half(8, 2)});
    s.ox = (float)((s32)gte_read_ctrl(24) / 65536.0); s.oy = (float)((s32)gte_read_ctrl(25) / 65536.0);
    s.h = (float)(gte_read_ctrl(26) & 0xFFFF);
    s.wide = g_gpu_widescreen_hack ? g_gpu_widescreen_q16 / 65536.f : 1.f;
    // the game squeezes the picture through the matrix, a row for each direction: the rows' lengths say how much
    auto len = [&](int r) { return (float)std::sqrt(s.m[r][0] * s.m[r][0] + s.m[r][1] * s.m[r][1] + s.m[r][2] * s.m[r][2]); };
    if (len(2) > 0) s_eye = {s.ox, s.oy, s.h * s.wide * len(0) / len(2), s.h * len(1) / len(2)};
    s.arm = hd_arm_of(hash, model);
    if (s_limbs.size() < 4096) s_limbs.push_back({pos, pos, {s.at[0], s.at[1], s.at[2]}, kind == BODY, 0});
    if (s.arm < 0 && (!kind || !buddies)) return;
    s_open = s;
    s_on = true;
}

void hd_model_close(u32 pos) {
    if (!s_limbs.empty() && s_limbs.back().hi == s_limbs.back().lo && pos > s_limbs.back().lo) s_limbs.back().hi = pos;
    if (!s_on) return;
    s_on = false;
    s_open.hi = pos;
    if (pos > s_open.lo && s_built.size() < 2048) s_built.push_back(s_open);
}

void hd_model_list() { // a list goes out: which of the models noted are in it is asked packet by packet
    s_sent.clear();
    s_turrets.clear();
    for (Seen& s : s_built) if (s.age < 100) s_sent.push_back(s);
    std::sort(s_sent.begin(), s_sent.end(), [](const Seen& a, const Seen& b) { return a.lo < b.lo; });
}
HdArm hd_model_arm(int which) {
    const int arm = s_sent[(size_t)which].arm;
    return arm < 0 ? HdArm::NO : hd_arm_when(arm);
}
int hd_model_of(u32 addr) {
    auto s = std::upper_bound(s_sent.begin(), s_sent.end(), addr, [](u32 a, const Seen& b) { return a < b.lo; });
    if (s == s_sent.begin() || addr >= (--s)->hi) return -1;
    s->age = 100;
    return (int)(s - s_sent.begin());
}
void hd_model_sent() {
    std::unordered_map<u32, bool> gone;
    for (const Seen& s : s_sent) if (s.age == 100) gone[s.lo] = true;
    s_built.erase(std::remove_if(s_built.begin(), s_built.end(), [&](Seen& s) { return gone.count(s.lo) || ++s.age > 2; }), s_built.end());
    s_limbs.erase(std::remove_if(s_limbs.begin(), s_limbs.end(), [&](Limb& l) { return l.lo == l.hi || hd_src_packet(l.lo).obj || ++l.age > 2; }), s_limbs.end());
}

namespace {
bool eye_of(const Seen& s, double (&eye)[3]) { // where the camera is, from the model
    const double (&m)[3][3] = s.m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    for (int r = 0; r < 3; r++) {
        eye[r] = 0;
        for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            eye[r] -= (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det * s.at[c];
        }
    }
    return true;
}
bool all_white(u16 clut) { // hit: every colour of the palette is white for a moment
    const u16* p = gpu_vram() + (clut >> 6 & 511) * 1024 + (clut & 63) * 16;
    for (int i = 1; i < 16; i++) if ((p[i] & 0x7FFF) != 0x7FFF) return false;
    return true;
}
// A turret: the barrel comes out of the body, and one that points down goes through the base too. Of the three parts none is before
// another as a whole, so the barrel is cut by the planes of the other two.
void draw_arm(const Seen& s, float line_w, HdPacket::Turn turn, std::vector<HdVertex>& out, const std::vector<HdVertex>* stuck = nullptr, const Seen* barrel = nullptr, const Seen* base = nullptr) {
    HdArmView v{s.m, s.at, s.ox, s.oy, s.h, s.wide, {}, {s_light.x, s_light.y, s_light.z}, 1.5f * line_w / s.h * (float)s.at[2], all_white(s.clut), turn, {}};
    const u16* p = gpu_vram() + (s.clut >> 6 & 511) * 1024 + (s.clut & 63) * 16;
    Rgb team = TEAMS[0], cloth, band; // the team with a colour of its own in the palette
    float best = 1e9f;
    for (Rgb t : TEAMS) for (int i = 1; i < 16; i++) {
        const float d = std::fabs((p[i] & 31) * 255 / 31.f - t.r) + std::fabs((p[i] >> 5 & 31) * 255 / 31.f - t.g) + std::fabs((p[i] >> 10 & 31) * 255 / 31.f - t.b);
        if (d < best) { best = d; team = t; }
    }
    team_of(team, cloth, band);
    const Rgb* two[2] = {&cloth, &band};
    for (int i = 0; i < 2; i++) { v.team[i][0] = two[i]->r; v.team[i][1] = two[i]->g; v.team[i][2] = two[i]->b; }
    if (!eye_of(s, v.eye)) return;
    std::vector<HdVertex> tris, under;
    if (barrel) {
        draw_arm(*barrel, line_w, HdPacket::WHOLE, tris);
        if (base) hd_arm_under(s.arm, v, tris, under);
        if (!under.empty()) draw_arm(*base, line_w, HdPacket::WHOLE, out, &under); // it lies under the body, and the camera is above
        stuck = &tris;
    }
    const size_t had = out.size();
    if (!hd_arm_draw(s.arm, v, out, stuck)) out.resize(had);
}
} // namespace

std::vector<HdLimb> hd_model_limbs(int turret) {
    const Seen& s = s_sent[(size_t)turret];
    std::vector<HdLimb> o;
    double here[3], eye[3];
    if (!eye_of(s, eye)) return o;
    for (const Limb& l : s_limbs) {
        Seen moved = s;
        for (int k = 0; k < 3; k++) moved.at[k] = s.at[k] - l.at[k];
        if (std::fabs(moved.at[2]) > 700 || !eye_of(moved, here)) continue; // the limb's place in the turret's body
        const double up = hd_arm_up(s.arm, here), away = here[0] * here[0] + here[1] * here[1] + here[2] * here[2] - up * up;
        o.push_back({l.lo, l.hi, up, l.trunk && up > 0 && up < 300 && away < 150 * 150});
    }
    return o;
}
bool hd_model_joined(int which) { return which > 0 && hd_model_arm(which) == HdArm::STUCK && hd_model_arm(which - 1) == HdArm::LAST; }

// the model as triangles on the screen, those turned away left out
const std::vector<HdVertex>& hd_model_draw(int which, float line_w, int view, HdPacket::Turn turn) {
    static std::vector<HdVertex> out;
    out.clear();
    if (which < 0 || which >= (int)s_sent.size()) return out;
    s_sent[(size_t)which].drawn = view;
    const Seen& s = s_sent[(size_t)which];
    if (s.arm >= 0) {
        const bool turret = which + 1 < (int)s_sent.size() && hd_model_joined(which + 1);
        if (turret) s_sent[(size_t)which + 1].drawn = view;
        const bool hood = turn == HdPacket::NEAR_SIDE && hd_model_arm(which) == HdArm::LAST;
        std::vector<HdVertex>* kept = turret && !hood ? &s_turrets[which] : nullptr; // the shades around it draw it again
        if (kept && !kept->empty()) return *kept;
        draw_arm(s, line_w, hood ? HdPacket::WHOLE : turn, out, nullptr, turret ? &s_sent[(size_t)which + 1] : nullptr, turret && which > 0 && hd_model_arm(which - 1) == HdArm::AMID ? &s_sent[(size_t)which - 1] : nullptr);
        if (hood) { HdArmView v{s.m, s.at, s.ox, s.oy, s.h, s.wide, {}, {}, 0, false, HdPacket::WHOLE, {}}; if (!eye_of(s, v.eye) || !hd_arm_hood(s.arm, v, out)) out.clear(); }
        if (kept) *kept = out;
        return out;
    }
    Rgb inks[INKS];
    bool plain = false;
    const Shape* shape;
    if (s.kind == HIDDEN) return out;
    if (s.kind == BODY) {
        const Rgb base = texel(s, 30, 12), dark = texel(s, 30, 50); // its cloth, its belt: when it flashes all is one colour
        plain = std::max({dark.r, dark.g, dark.b}) > 90;
        for (Rgb& i : inks) i = base;
        if (!plain) {
            team_of(base, inks[TEAM], inks[BAND]);
            inks[INK] = {16, 17, 19}; inks[WHITE] = {255, 255, 255}; inks[YELLOW] = {247, 220, 0};
        }
        shape = &pill(plain);
    } else {
        const bool is_hand = s.kind == HAND || s.kind == HAND_LEFT;
        shape = is_hand ? &hand(s.kind == HAND_LEFT) : &boot(s.kind == BOOT_LEFT);
        const Rgb c = {(float)(s.col & 255), (float)(s.col >> 8 & 255), (float)(s.col >> 16 & 255)};
        inks[GLOVE] = s.col == 0xB2B2B2 ? Rgb{255, 255, 255} : c;
        inks[BOOT] = s.col == 0x191919 ? Rgb{38, 38, 42} : c;
    }
    double (&m)[3][3] = const_cast<Seen&>(s).m, eye[3];
    if (!eye_of(s, eye)) return out;
    const V3 from = {(float)eye[0], (float)eye[1], (float)eye[2]};
    auto place = [&](V3 p, HdVertex& o) {
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = m[r][0] * p.x + m[r][1] * p.y + m[r][2] * p.z + s.at[r];
        if (c[2] < 16) return false;
        o.x = (float)(s.ox + c[0] * s.h / c[2] * s.wide); o.y = (float)(s.oy + c[1] * s.h / c[2]); o.w = (float)(c[2] / 4096);
        return true;
    };
    const float low = s.kind == BODY ? 0.84f : s.kind == HAND || s.kind == HAND_LEFT ? 0.80f : 0.45f;
    auto shade = [&](Rgb c, V3 n) {
        V3 o;
        float* q[3] = {&o.x, &o.y, &o.z};
        for (int r = 0; r < 3; r++) *q[r] = (float)((m[r][0] * n.x + m[r][1] * n.y + m[r][2] * n.z) / std::sqrt(m[r][0] * m[r][0] + m[r][1] * m[r][1] + m[r][2] * m[r][2]));
        return by(c, lit(unit(o), low));
    };
    auto put = [](HdVertex& o, Rgb c) { auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); }; o.r = u(c.r); o.g = u(c.g); o.b = u(c.b); };
    static std::vector<HdVertex> at;
    static std::vector<float> near_;
    at.resize(shape->v.size());
    for (size_t i = 0; i < at.size(); i++) if (!place(shape->v[i].p, at[i])) return out;
    if (line_w > 0) { // the black line around it: its far side, grown
        std::vector<HdVertex> big = at;
        const float k = 1.5f * line_w / s.h * (float)s.at[2]; // thicker than on the ground, as in the mock-up
        auto grown = [&](size_t i) { return shape->hull.empty() ? shape->v[i].n : shape->hull[(size_t)shape->corner[i]]; };
        for (size_t i = 0; i < big.size(); i++) { if (!place(shape->v[i].p + grown(i) * k, big[i])) return out; put(big[i], {13, 13, 14}); }
        for (const auto& t : shape->t) {
            if (shape->pill && shape->v[t[0]].ink != TEAM) break;
            if (dot(shape->v[t[0]].n + shape->v[t[1]].n + shape->v[t[2]].n, from - shape->v[t[0]].p) >= 0) continue;
            for (int c : t) out.push_back(big[(size_t)c]);
        }
    }
    for (size_t i = 0; i < at.size(); i++) {
        const Ink k = shape->v[i].ink;
        Rgb c = inks[k];
        if (k == WHITE && !plain) { // the helmet's shade on the top of the face
            const float t = (0.665f - (shape->v[i].p.x - FOOT) / TALL) / 0.225f;
            c = t < 0.22f ? mix({141, 146, 150}, {226, 229, 230}, std::max(0.f, t / 0.22f)) : mix({226, 229, 230}, K_WHITE, std::min(1.f, (t - 0.22f) / 0.18f));
        }
        put(at[i], shade(c, shape->v[i].n));
    }
    struct Face { float d; int t; };
    static std::vector<Face> faces;
    faces.clear();
    for (size_t i = 0; i < shape->t.size(); i++) {
        const auto& t = shape->t[i];
        const V3 a = shape->v[t[0]].p, b = shape->v[t[1]].p, c = shape->v[t[2]].p;
        V3 n = cross(b - a, c - a);
        if (dot(n, shape->v[t[0]].n + shape->v[t[1]].n + shape->v[t[2]].n) < 0) n = n * -1;
        if (dot(n, from - a) <= 0) continue;
        faces.push_back({at[t[0]].w + at[t[1]].w + at[t[2]].w, (int)i});
    }
    if (!shape->pill) std::stable_sort(faces.begin(), faces.end(), [](const Face& a, const Face& b) { return a.d > b.d; });
    for (const Face& f : faces) for (int k : shape->t[f.t]) out.push_back(at[(size_t)k]);
    return out;
}
// ---------------------------------------------------------------- pictures: flat faces painted with exact shapes
// A face keeps the game's corners; instead of the texels between its corners of the picture it shows the port's shapes
// that lie there. Units: the texels of the game's picture.
namespace {
struct Dot { V3 p; Rgb c; };
struct Picture { std::vector<std::vector<Dot>> all; std::map<std::array<int, 6>, HdPiece> pieces; }; // convex figures (x, y), a colour at each point
std::map<std::array<int, 8>, int> s_which; // kind, light and colours -> number
std::vector<Picture> s_pictures;

// plain colours and black lines, as in the mock-up; borders as on the ground for what lies on it
struct Canvas {
    Picture& to;
    float lx, ly; // towards the light
    using Pts = std::vector<std::array<float, 2>>;
    template <class F> void fill(const Pts& q, F c) { std::vector<Dot> p; for (auto& k : q) p.push_back({{k[0], k[1], 0}, c(k[0], k[1])}); to.all.push_back(p); }
    void fig(const Pts& q, Rgb c) { fill(q, [c](float, float) { return c; }); }
    static Pts box(float x, float y, float w, float h) { return {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}; }
    void rect(float x, float y, float w, float h, Rgb c) { fig(box(x, y, w, h), c); }
    static Pts round(float x, float y, float w, float h, float r) {
        Pts q;
        r = std::max(r, 0.001f);
        for (int k = 0; k < 4; k++) for (int i = 0; i <= 7; i++) {
            const float a = 1.5707963f * ((float)k + i / 7.f);
            q.push_back({(k == 0 || k == 3 ? x + w - r : x + r) + r * std::cos(a), (k < 2 ? y + h - r : y + r) + r * std::sin(a)});
        }
        return q;
    }
    void soft(float x, float y, float w, float h, float r, Rgb c) { fig(round(x, y, w, h, r), c); }
    void disc(float x, float y, float r, Rgb c) { soft(x - r, y - r, 2 * r, 2 * r, r, c); }
    void frame(float x, float y, float w, float h, float l, Rgb c) { // a line on its sides, half in and half out
        rect(x - l / 2, y - l / 2, w + l, l, c); rect(x - l / 2, y + h - l / 2, w + l, l, c); rect(x - l / 2, y - l / 2, l, h + l, c); rect(x + w - l / 2, y - l / 2, l, h + l, c);
    }
    // The ground's border (icing() in hd_ground.cpp, 64 to a square): a line in the colour's own deep shade, a thread of light
    // where the side faces the light, a soft change to the plain colour. `k`: its width, 1 as on the ground.
    static Rgb line_of(Rgb c) { return by(c, 0.42f); }
    static Rgb light_of(Rgb c) { return mix(by(c, 1.15f), K_WHITE, 0.5f); }
    template <class F> void band(float x, float y, float w, float h, float r, float d0, float d1, F c) { // within a round box's side, from d0 to d1; c(which end, how much it faces the light)
        const Pts a = round(x + d0, y + d0, w - 2 * d0, h - 2 * d0, r - d0), b = round(x + d1, y + d1, w - 2 * d1, h - 2 * d1, r - d1);
        const int n = (int)a.size();
        auto face = [&](int i) { const float t = 1.5707963f * ((float)(i / 8) + (i % 8) / 7.f); return std::cos(t) * lx + std::sin(t) * ly; };
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n;
            const float f = face(i), e = face(j);
            to.all.push_back({{{a[i][0], a[i][1], 0}, c(0, f)}, {{a[j][0], a[j][1], 0}, c(0, e)}, {{b[j][0], b[j][1], 0}, c(1, e)}, {{b[i][0], b[i][1], 0}, c(1, f)}});
        }
    }
    void iced(float x, float y, float w, float h, float r, Rgb c, float k) {
        const float at[5] = {3.7f * k, 4.9f * k, 7.3f * k, 9.4f * k, 23.8f * k};
        soft(x, y, w, h, r, line_of(c));
        const float d = at[4];
        soft(x + d, y + d, w - 2 * d, h - 2 * d, std::max(r - d, 0.5f), c);
        auto stop = [=](int i, float f) {
            const float g = std::clamp(f, 0.f, 1.f);
            return i == 0 ? line_of(c) : i < 3 ? mix(by(c, 0.9f), light_of(c), g) : i == 3 ? mix(by(c, 0.93f), mix(c, light_of(c), 0.3f), g) : c;
        };
        for (int i = 0; i < 4; i++) band(x, y, w, h, r, at[i], at[i + 1], [=](int end, float f) { return stop(i + end, f); });
    }
    void arrow(float x, float y, float turn, Rgb border) { // up before it is turned, its corners a little round
        const float P[7][2] = {{0, -78}, {72, -4}, {31, -4}, {31, 70}, {-31, 70}, {-31, -4}, {-72, -4}}, co = std::cos(turn), si = std::sin(turn);
        auto at = [&](float px, float py) { return std::array<float, 2>{x + (px * co - py * si) / 8, y + (px * si + py * co) / 8}; };
        auto grown = [&](float l, Rgb c) {
            for (int i = 0; i < 7; i++) {
                const auto a = at(P[i][0], P[i][1]), b = at(P[(i + 1) % 7][0], P[(i + 1) % 7][1]);
                const float n = std::hypot(b[0] - a[0], b[1] - a[1]), nx = (b[1] - a[1]) / n * l, ny = -(b[0] - a[0]) / n * l;
                fig({{a[0] + nx, a[1] + ny}, {b[0] + nx, b[1] + ny}, {b[0] - nx, b[1] - ny}, {a[0] - nx, a[1] - ny}}, c);
                disc(a[0], a[1], l, c);
            }
            fig({at(P[0][0], P[0][1]), at(P[1][0], P[1][1]), at(P[6][0], P[6][1])}, c);
            fig({at(P[2][0], P[2][1] - 1), at(P[3][0], P[3][1]), at(P[4][0], P[4][1]), at(P[5][0], P[5][1] - 1)}, c);
        };
        grown(2.7f, line_of(border)); grown(1.2f, {240, 238, 230});
    }
};

void paint_crate(Canvas g, Rgb frame, Rgb dark, Rgb panel) {
    g.rect(0, 0, 64, 64, frame);
    g.rect(13.5f, 13.5f, 37, 37, dark);
    g.rect(17, 17, 33.5f, 33.5f, panel);
    g.frame(13.5f, 13.5f, 37, 37, 1.75f, K_INK);
    g.frame(0, 0, 64, 64, 1.5f, K_INK);
}
void paint_pad(Canvas g, Rgb border, Rgb square, float lamp) { // a quarter: its middle is at 64, 64
    const Rgb deep = mix(by(square, 0.16f), K_INK, 0.3f), line = Canvas::line_of(square);
    g.iced(0.5f, 0.5f, 127, 127, 22, border, 1);
    g.soft(30.5f, 30.5f, 67, 67, 9, line);
    g.iced(31, 31, 33, 33, 8, square, 0.5f);
    // the hole: the lip on the side away from the light is lit
    g.band(40, 40, 15, 15, 4.5f, 0, 1.6f, [&](int, float f) { return mix(square, Canvas::light_of(square), 0.8f * std::clamp(-f, 0.f, 1.f)); });
    g.soft(41.2f, 41.2f, 12.6f, 12.6f, 3.5f, line);
    g.soft(42.6f, 42.6f, 9.8f, 9.8f, 2.4f, deep);
    if (lamp > 0) { const float r = std::min(lamp, 4.f); g.disc(47.5f, 47.5f, r, {24, 96, 6}); g.disc(47.5f, 47.5f, r * 0.72f, {122, 214, 100}); }
    g.arrow(48, 17, 3.1415927f, border); g.arrow(17, 48, 1.5707963f, border); g.arrow(19, 19, 2.3561945f, border);
}
void paint_base(Canvas g, Rgb cloth, Rgb band) {
    const Rgb steel = {150, 170, 222}, post = {112, 131, 188}, edge = {40, 50, 88}, white = {232, 235, 238};
    auto rivet = [&](float x, float y) { g.disc(x, y, 1.75f, edge); g.disc(x, y, 1.15f, {206, 211, 222}); g.disc(x - 0.3f, y - 0.35f, 0.5f, {255, 255, 255}); };
    g.rect(0, 0, 64, 64, steel);
    // the upper room: a wall with its window
    g.rect(0, 3, 32, 19, cloth); g.rect(0, 2.6f, 32, 1, K_INK);
    g.soft(2.6f, 4.8f, 26.8f, 12, 1.6f, K_INK); g.soft(3.6f, 5.8f, 24.8f, 10, 0.9f, {30, 34, 46});
    g.fig({{6, 15.8f}, {12, 5.8f}, {15, 5.8f}, {9, 15.8f}}, {62, 70, 92}); g.fig({{20, 15.8f}, {26, 5.8f}, {27.6f, 5.8f}, {21.6f, 15.8f}}, {62, 70, 92});
    g.rect(14.5f, 5, 3, 11.6f, K_INK); g.rect(15.2f, 5.6f, 1.6f, 10.4f, white);
    g.rect(2.5f, 18.2f, 27, 1.1f, mix(cloth, {255, 255, 255}, 0.45f));
    g.rect(0, 20.4f, 32, 2, band); g.rect(0, 22.2f, 32, 0.9f, K_INK);
    g.rect(0, 23.1f, 32, 8.9f, steel);
    // the slope with the ladder
    g.rect(32, 0, 32, 32, white);
    g.fig({{45.2f, 1.6f}, {50.8f, 1.6f}, {60.6f, 32}, {35.4f, 32}}, K_INK);
    g.fig({{46.2f, 3}, {49.8f, 3}, {59, 32}, {37, 32}}, {34, 37, 48});
    for (float y : {8.4f, 15.4f, 22.4f, 29.4f}) { const float w = 3.6f + y * 0.33f; g.rect(48 - w, y - 0.7f, 2 * w, 3.2f, K_INK); g.rect(48 - w, y, 2 * w, 1.8f, white); }
    g.fig({{47, 3}, {49, 3}, {49.4f, 32}, {46.6f, 32}}, K_INK); g.fig({{47.5f, 3}, {48.5f, 3}, {48.8f, 32}, {47.2f, 32}}, {190, 196, 208});
    // the lower wall
    g.rect(0, 32, 64, 32, steel);
    g.rect(0, 32, 7.4f, 32, post); g.rect(56.6f, 32, 7.4f, 32, post);
    g.rect(7.4f, 39.8f, 49.2f, 24.2f, cloth);
    g.rect(7.4f, 49.2f, 49.2f, 0.9f, K_INK);
    g.rect(7, 39.2f, 50, 1, K_INK); g.rect(7, 32, 0.9f, 32, K_INK); g.rect(56.1f, 32, 0.9f, 32, K_INK);
    for (float x : {15.6f, 48.4f}) { g.disc(x, 50.4f, 5, mix(cloth, {255, 255, 255}, 0.5f)); g.disc(x, 49.5f, 4.9f, K_INK); }
    g.soft(24, 42, 16, 30, 7.9f, K_INK); g.soft(25, 43, 14, 28, 6.9f, white);
    g.disc(32, 49.6f, 3.7f, K_INK); g.fig({{31, 50}, {33, 50}, {35.2f, 60.6f}, {28.8f, 60.6f}}, K_INK);
    for (float x : {14.f, 23.f, 32.f, 41.f, 50.f}) rivet(x, 35.8f);
    for (float y : {38.f, 49.f, 60.f}) { rivet(3.5f, y); rivet(60.5f, y); }
    g.rect(0, 32, 64, 0.6f, K_INK);
    // the roof shows the picture's first texel only: plain, with a line around it
    g.rect(0, 0, 1.02f, 1.02f, K_INK); g.rect(0.014f, 0.014f, 0.99f, 0.99f, steel);
}

// Most vehicles share four pictures of 64 x 64: what they roll on, the hull, the guns, lights and grilles; some have one more. Painted like the
// crates: plain colours, black lines, the shapes where the game has them.
enum Sheet { NO_SHEET, ROLL, HULL, GUN, LAMPS, FLIER, STEALTH, MECH, DOZER, GOLF };
struct Paints { Rgb hull, panel; }; // panel: the second colour
const Rgb K_STEEL = {118, 124, 138}, K_STEEL_LIGHT = {178, 184, 198}, K_RUBBER = {54, 55, 62}, K_CREAM = {238, 236, 228};
void arrow_down(Canvas g, float x, float y) { // its tip at x, y
    auto shape = [&](float l, Rgb c) {
        g.fig({{x - 4 - l, y - 17 - l}, {x + 4 + l, y - 17 - l}, {x + 4 + l, y - 9}, {x - 4 - l, y - 9}}, c);
        g.fig({{x - 8.6f - l * 2.1f, y - 9.6f - l}, {x + 8.6f + l * 2.1f, y - 9.6f - l}, {x, y - 0.6f + l * 1.5f}}, c);
    };
    shape(1.1f, K_INK); shape(0, K_CREAM);
}
void hole(Canvas g, float x, float y, float r) { g.disc(x, y, r, K_INK); g.disc(x, y, r - 1.5f, {30, 31, 37}); }
void paint_roll(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, K_RUBBER);
    static const float FIRST[4] = {0, 6, 4, 2}; // the tread moves by showing the next row
    for (int row = 0; row < 4; row++) for (float x = FIRST[row] - 8; x < 64; x += 8) {
        const float a = std::max(0.f, x), b = std::min(64.f, x + 2), c = std::min(64.f, x + 3.1f);
        if (c > a) g.rect(a, row * 4.f, c - a, 4, {88, 90, 100});
        if (b > a) g.rect(a, row * 4.f, b - a, 4, K_INK);
    }
    g.rect(0, 16, 17, 22, {42, 43, 49}); hole(g, 8.2f, 25, 7.2f);
    // the wheels: quarters around 40, 40
    auto quarter = [&](float r, int from, Rgb c) { Canvas::Pts q = {{40, 40}}; for (int i = 0; i <= 10; i++) { const float a = 1.5707963f * ((float)from + i / 10.f); q.push_back({40 + r * std::cos(a), 40 + r * std::sin(a)}); } g.fig(q, c); };
    g.rect(17, 16, 23, 24, K_STEEL); quarter(7.2f, 2, K_INK); quarter(4.8f, 2, K_CREAM);
    g.rect(40, 16, 24, 24, K_STEEL_LIGHT); quarter(16.4f, 3, K_INK); quarter(14.4f, 3, K_RUBBER); quarter(9, 3, K_INK); quarter(7, 3, K_STEEL_LIGHT);
    g.rect(40, 40, 24, 24, K_CREAM); quarter(7.2f, 0, K_INK); quarter(4.8f, 0, K_CREAM);
    g.disc(34.6f, 45.2f, 3.9f, K_INK); g.disc(34.6f, 45.2f, 2.3f, K_CREAM);
    g.rect(0, 38, 17, 11, {250, 192, 24});
    g.rect(0, 49, 17, 15, p.hull);
}
void paint_hull(Canvas g, const Paints& p) { g.rect(0, 0, 64, 64, p.hull); arrow_down(g, 15.5f, 58); arrow_down(g, 47.5f, 58); }
void paint_gun(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    g.rect(0, 0, 11, 37, K_STEEL); g.rect(6.5f, 0, 3, 37, K_STEEL_LIGHT);
    g.rect(11, 14, 11, 23, K_STEEL); hole(g, 16.2f, 19, 4.6f); hole(g, 16.2f, 31, 4.6f);
    g.rect(0, 37, 22, 27, K_STEEL); g.rect(3.5f, 37, 3, 27, K_STEEL_LIGHT); g.rect(14.5f, 37, 3, 27, K_STEEL_LIGHT);
    g.fig({{34, 0}, {59, 0}, {59, 5}, {58, 7}, {56, 8}, {37, 8}, {35, 7}, {34, 5}}, K_INK);
    g.fig({{36, 0}, {57, 0}, {57, 4.6f}, {56, 6}, {37, 6}, {36, 4.6f}}, p.panel);
    hole(g, 46, 24, 12.2f);
}
void paint_lamps(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    arrow_down(g, 14.6f, 24.6f); hole(g, 49.2f, 14, 12.2f);
    g.fig({{0, 29}, {34, 29}, {37, 30}, {39, 32}, {40, 35}, {40, 61}, {45, 61}, {45, 64}, {0, 64}}, K_INK);
    g.fig({{0, 31}, {33.5f, 31}, {36, 32}, {37.4f, 34}, {38, 36}, {38, 64}, {0, 64}}, p.panel);
    for (const auto& c : {std::array<float, 2>{7, 45}, {19, 45}, {7, 57}, {19, 57}, {31, 57}}) g.disc(c[0], c[1], 4.9f, K_INK);
    for (float y : {31.f, 45.f}) { g.soft(46, y, 14, 10, 4.4f, K_INK); g.soft(47.9f, y + 1.9f, 10.2f, 6.2f, 2.8f, K_CREAM); }
    g.rect(58, 61, 2, 3, K_INK); g.rect(60, 61, 4, 3, p.panel);
}
void pills(Canvas g, float x, float y, float w, float h, int across, int down) { // white, side by side, w x h each with the line
    for (int j = 0; j < down; j++) for (int i = 0; i < across; i++) {
        const float a = x + (float)i * (w - 1), b = y + (float)j * (h - 1);
        g.soft(a, b, w, h, 2.4f, K_INK); g.soft(a + 1.2f, b + 1.2f, w - 2.4f, h - 2.4f, 1.4f, K_CREAM);
    }
}
void paint_flier(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull);
    auto dome = [&](float l, Rgb c) { Canvas::Pts q; for (int i = 0; i <= 12; i++) { const float a = 3.1415927f * (1 + i / 12.f); q.push_back({13 + (10 - l) * std::cos(a), 12 + (10 - l) * std::sin(a)}); } q.push_back({23 - l, 24 - l}); q.push_back({3 + l, 24 - l}); g.fig(q, c); };
    dome(0, K_INK); dome(1.9f, K_CREAM);
    hole(g, 34, 6, 4.6f); g.rect(29, 14, 11, 9, K_STEEL); g.rect(33, 14, 3, 9, K_STEEL_LIGHT);
    g.rect(41, 0, 23, 23, p.panel);
    auto quarter = [&](float r, Rgb c) { Canvas::Pts q = {{64, 23}}; for (int i = 0; i <= 12; i++) { const float a = 1.5707963f * (2 + i / 12.f); q.push_back({64 + r * std::cos(a), 23 + r * std::sin(a)}); } g.fig(q, c); };
    quarter(21, K_INK); quarter(19.4f, p.hull); quarter(11, K_INK);
    g.disc(53, 12, 4.4f, K_INK); g.disc(53, 12, 3, K_CREAM);
    hole(g, 15.2f, 44, 10.4f);
    for (float x : {9.f, 17.f}) { g.soft(x, 30.6f, 4.8f, 26.8f, 2, K_INK); g.soft(x + 1, 31.8f, 2.8f, 24.4f, 1.2f, K_CREAM); }
    pills(g, 36, 27, 7, 11, 3, 1); pills(g, 36, 57, 7, 11, 3, 1);
    g.soft(46, 40, 22, 15, 2.6f, K_INK); g.soft(47.6f, 41.6f, 20, 11.8f, 1.6f, p.panel);
}
void paint_stealth(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 12, 12, 9.4f);
    g.fig({{24.6f, 2.8f}, {44.4f, 2.8f}, {39.6f, 17.2f}, {29.6f, 17.2f}}, K_INK);
    g.fig({{27.2f, 4.8f}, {41.8f, 4.8f}, {38, 15.4f}, {31.2f, 15.4f}}, p.panel);
    g.rect(3.4f, 36, 14, 12, K_INK); g.fig({{15.4f, 28.6f}, {17.4f, 28.6f}, {31, 42}, {17.4f, 55.4f}, {15.4f, 55.4f}}, K_INK);
    g.rect(5, 37.6f, 13, 8.8f, K_CREAM); g.fig({{17.2f, 32}, {28, 42}, {17.2f, 52}}, K_CREAM);
    g.rect(48.4f, 0, 2.8f, 64, K_INK); g.rect(51.2f, 0, 12.8f, 64, p.panel);
}
void paint_mech(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 19, 13, 9.4f);
    auto dome = [&](float l, Rgb c) { Canvas::Pts q; for (int i = 0; i <= 14; i++) { const float a = 3.1415927f * (1 + i / 14.f); q.push_back({17.5f + (15.5f - l) * std::cos(a), 42.6f + (15.5f - l) * std::sin(a)}); } q.push_back({33 - l, 45 - l}); q.push_back({2 + l, 45 - l}); g.fig(q, c); };
    dome(0, K_INK); dome(2.2f, p.panel);
    g.rect(49, 0, 2.2f, 45, K_INK); g.rect(51.2f, 0, 12.8f, 45, p.panel);
    g.fig({{39, 22}, {58.4f, 12.8f}, {58.4f, 31.4f}}, K_INK); g.fig({{43.2f, 22}, {56, 16}, {56, 28}}, p.panel);
    g.rect(7, 51, 49, 13, K_INK); g.rect(9, 52.6f, 2.6f, 12, p.hull); g.rect(53, 52.6f, 2, 12, p.hull);
    g.disc(26.6f, 58.4f, 3.6f, p.panel); g.disc(41, 58.4f, 3.6f, p.panel);
}
void paint_dozer(Canvas g, const Paints& p) {
    g.rect(0, 0, 64, 64, p.hull); hole(g, 17.2f, 13, 9.3f);
    pills(g, 26.6f, 36, 36, 8.3f, 1, 3); pills(g, -28.6f, 36, 36, 8.3f, 1, 3);
    g.soft(9.2f, 45.6f, 16, 24, 3.4f, K_INK); g.soft(11, 47.4f, 12.4f, 24, 2.2f, p.panel);
}
void paint_golf(Canvas g, const Paints& p) { // a quarter of the size
    g.rect(0, 0, 32, 32, K_CREAM); g.rect(0, 0, 32, 3, p.panel); g.rect(0, 3, 32, 2, K_INK); hole(g, 16, 19, 10.4f);
}
Sheet sheet_of(const Seen& s, int u, int v, int size = 64) { // by some points of the picture, whatever its palette
    const u16* vr = gpu_vram();
    const int tx = (s.page & 15) * 64, ty = (s.page >> 4 & 1) * 256;
    u32 h = 2166136261u;
    for (int k = 0; k < 64; k++) {
        const int x = u + (k * 37 & 63 & (size - 1)), y = v + (k * 13 + (k >> 2) & 63 & (size - 1));
        h = (h ^ (vr[((ty + y) & 511) * 1024 + ((tx + x / 4) & 1023)] >> ((x & 3) * 4) & 15)) * 16777619u;
    }
    if (size == 32) return h == 0x9E8BC921u ? GOLF : NO_SHEET;
    if (h == 0x01747E37u) return FLIER;
    if (h == 0xA7726E9Du) return STEALTH;
    if (h == 0xB47B3679u) return MECH;
    if (h == 0xFD3ACB35u) return DOZER;
    return h == 0xFFA45EA9u ? ROLL : h == 0x684F947Eu ? HULL : h == 0x46BDD059u ? GUN : h == 0xD2527A9Cu ? LAMPS : NO_SHEET;
}

std::vector<Dot> cut(std::vector<Dot> p, const V3* t) { // to a triangle, whichever way it turns
    const float turn = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x) < 0 ? -1.f : 1.f;
    for (int k = 0; k < 3 && p.size() >= 3; k++) {
        const V3 a = t[k], b = t[(k + 1) % 3];
        auto side = [&](V3 q) { return turn * ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)); };
        std::vector<Dot> o;
        for (size_t i = 0; i < p.size(); i++) {
            const Dot s = p[i], e = p[(i + 1) % p.size()];
            const float ds = side(s.p), de = side(e.p);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) { const float k = ds / (ds - de); o.push_back({s.p + (e.p - s.p) * k, mix(s.c, e.c, k)}); }
        }
        p.swap(o);
    }
    return p;
}
int number(int kind, int light, Rgb a, Rgb b) {
    const std::array<int, 8> k = {kind, light, (int)a.r, (int)a.g, (int)a.b, (int)b.r, (int)b.g, (int)b.b};
    auto f = s_which.find(k);
    if (f != s_which.end()) return f->second;
    if (s_pictures.size() >= 1200) return -1;
    s_pictures.emplace_back();
    return s_which[k] = (int)s_pictures.size() - 1;
}
} // namespace

// the picture for a face drawn with this page, palette and part of the page; -1: the game's own stays
int hd_picture_of(u32 page, u32 clut, int u0, int v0, int u1, int v1, bool pad, float lx, float ly) {
    Seen s;
    s.page = (u16)page; s.clut = (u16)clut;
    auto is = [](Rgb c, int r, int g, int b) { return std::fabs(c.r - r) + std::fabs(c.g - g) + std::fabs(c.b - b) < 24; };
    int n = -1;
    const size_t had = s_pictures.size();
    if (pad) {
        if (u1 - u0 != 63 || v1 - v0 != 63) return -1;
        const Rgb edge = texel(s, u0 + 1, v0 + 1);
        Rgb team = edge, cloth, band; // the team whose colour the border has a dark shade of
        float best = -1;
        for (Rgb t : TEAMS) { const V3 a = unit({t.r, t.g, t.b}), b = unit({edge.r, edge.g, edge.b}); const float d = dot(a, b); if (d > best) { best = d; team = t; } }
        team_of(team, cloth, band);
        const bool red = cloth.r > 170 && cloth.g < 100;
        const Rgb square = is(team, 0, 123, 255) ? Rgb{30, 110, 206} : by(cloth, 0.96f), border = red ? Rgb{30, 104, 196} : Rgb{204, 42, 40};
        int lamp = 0; // the light in the holes: the game has a picture for each of its sizes
        for (int u = 40; u < 56; u++) { const Rgb c = texel(s, u0 + u, v0 + 48); lamp += c.g > c.r + 40 && c.g > c.b + 40; }
        { const float k = 1 / std::max(0.01f, std::hypot(lx, ly)); lx *= k; ly *= k; }
        n = number(16 + lamp, (int)std::lround(lx * 10) * 100 + (int)std::lround(ly * 10), square, border);
        if (n >= 0 && s_pictures.size() > had) paint_pad({s_pictures.back(), lx, ly}, border, square, (float)lamp / 2);
    } else if ((page & 0x1F) == 0x0D && u0 >= 64 && v0 >= 64 && u1 <= 127 && v1 <= 127 && u1 - u0 > 24 && v1 - v0 > 24) { // a big crate's face comes in quarters
        const Rgb c = texel(s, 96, 68), p = texel(s, 96, 96);
        if (p.r < 200 || p.g < 180 || p.b > 40) return -1;
        const int k = is(c, 255, 0, 0) ? 0 : is(c, 0, 0, 239) ? 1 : is(c, 58, 58, 58) ? 2 : -1;
        if (k < 0) return -1;
        static const Rgb C[3][3] = {{{206, 44, 34}, {120, 24, 24}, {238, 186, 30}}, {{36, 96, 190}, {16, 46, 110}, {120, 190, 240}}, {{74, 76, 84}, {30, 31, 36}, {238, 186, 30}}};
        n = number(1, 0, C[k][0], C[k][2]);
        if (n >= 0 && s_pictures.size() > had) paint_crate({s_pictures.back(), 0, 0}, C[k][0], C[k][1], C[k][2]);
    } else if ((page & 0x1F) == 0x0F && u0 >= 192 && v1 <= 63) {
        if (!is(texel(s, 193, 45), 115, 140, 197)) return -1;
        Rgb cloth, band;
        team_of(texel(s, 197, 20), cloth, band);
        n = number(2, 0, cloth, band);
        if (n >= 0 && s_pictures.size() > had) paint_base({s_pictures.back(), 0, 0}, cloth, band);
    } else if ((page >> 7 & 3) == 0 && (u0 ^ u1) < 64 && (v0 ^ v1) < 64) {
        Sheet sheet = sheet_of(s, u0 & 192, v0 & 192);
        const bool small = !sheet && (u0 ^ u1) < 32 && (v0 ^ v1) < 32;
        if (small) sheet = sheet_of(s, u0 & 224, v0 & 224, 32);
        if (!sheet) return -1;
        s.u = u0 & 192; s.v = v0 & 192;
        const int cx = small ? u0 & 32 : 0, cy = small ? v0 & 32 : 0; // its corner
        static const int WHERE[][4] = {{}, {4, 62, 4, 62}, {62, 62, 62, 62}, {62, 62, 62, 62}, {62, 2, 3, 34}, {1, 1, 60, 47}, {1, 1, 60, 60}, {1, 1, 60, 4}, {1, 1, 17, 58}, {1, 1, 1, 1}}; // the two colours, by sheet
        const Rgb game = texel(s, cx + WHERE[sheet][0], cy + WHERE[sheet][1]), other = texel(s, cx + WHERE[sheet][2], cy + WHERE[sheet][3]);
        const bool flash = small ? game.b > 200 : std::min({texel(s, 1, 1).r, texel(s, 40, 22).r, texel(s, 48, 14).r, game.b, other.b}) > 200; // hit: all white for a moment
        Paints p;
        const bool olive = is(game, 148, 189, 0); // drawn warmer than the grass
        auto softer = [](Rgb c) { return Rgb{c.r * 0.80f + 28, c.g * 0.80f + 28, c.b * 0.76f + 28}; };
        p.hull = olive ? Rgb{170, 174, 38} : softer(game);
        if (flash) p.hull = K_WHITE;
        p.panel = olive || flash || sheet < LAMPS ? Rgb{p.hull.r * 0.56f, p.hull.g * 0.62f, p.hull.b * 0.86f + 12} : softer(other);
        n = number(8 + sheet + (cx ? 40 : 0) + (cy ? 80 : 0), flash, p.hull, p.panel);
        if (n >= 0 && s_pictures.size() > had) {
            Canvas g{s_pictures.back(), 0, 0};
            if (flash) g.rect(0, 0, small ? 32 : 64, small ? 32 : 64, K_WHITE);
            else if (sheet == ROLL) paint_roll(g, p);
            else if (sheet == HULL) paint_hull(g, p);
            else if (sheet == GUN) paint_gun(g, p);
            else if (sheet == LAMPS) paint_lamps(g, p);
            else if (sheet == FLIER) paint_flier(g, p);
            else if (sheet == STEALTH) paint_stealth(g, p);
            else if (sheet == MECH) paint_mech(g, p);
            else if (sheet == DOZER) paint_dozer(g, p);
            else paint_golf(g, p);
            if (cx || cy) for (auto& figure : s_pictures.back().all) for (Dot& d : figure) { d.p.x += (float)cx; d.p.y += (float)cy; }
        }
    }
    return n;
}

// the shapes within three points of the picture (texels, from its own corner)
const HdPiece& hd_picture_piece(int n, const int (&uv)[3][2]) {
    static const HdPiece none;
    if (n < 0 || (size_t)n >= s_pictures.size()) return none;
    Picture& p = s_pictures[(size_t)n];
    HdPiece& o = p.pieces[{uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]}];
    if (o.made) return o;
    o.made = true;
    V3 t[3];
    for (int k = 0; k < 3; k++) t[k] = {uv[k][0] * 64 / 63.f, uv[k][1] * 64 / 63.f, 0};
    for (const auto& q : p.all) {
        const std::vector<Dot> c = cut(q, t);
        if (c.size() < 3) continue;
        o.shapes.push_back({(u16)o.pts.size(), (u16)c.size()});
        for (const Dot& v : c) o.pts.push_back({v.p.x * 63 / 64.f, v.p.y * 63 / 64.f, (u8)std::clamp(v.c.r, 0.f, 255.f), (u8)std::clamp(v.c.g, 0.f, 255.f), (u8)std::clamp(v.c.b, 0.f, 255.f)});
    }
    return o;
}

float hd_picture_light(const HdVertex (&q)[3], int game) {
    if (!s_world || q[0].w <= 0 || q[1].w <= 0 || q[2].w <= 0) return 0.62f + 0.41f * smooth(0.f, 0.75f, ((float)game / 128 - 0.35f) / 0.65f);
    const V3 a = seen_at(q[0]);
    V3 n = unit(cross(seen_at(q[1]) - a, seen_at(q[2]) - a));
    if (dot(n, a) > 0) n = n * -1; // it is seen, so it is turned here
    return lit(n, 0.62f);
}

// the glow the game draws on a hat: the bodies drawn here have none
bool hd_model_glow(float x, float y, float size) {
    for (const Seen& s : s_sent) {
        if (s.kind != BODY) continue;
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = s.m[r][0] * 290 + s.at[r];
        if (c[2] < 16) continue;
        const float k = (float)(s.h / c[2]);
        if (std::hypot((x - (s.ox + (float)c[0] * k * s.wide)) / s.wide, y - (s.oy + (float)c[1] * k)) < 200 * k && size < 200 * k) return true;
    }
    return false;
}

// the parts of a unit already drawn when its shade comes: they go over it again
std::vector<int> hd_model_over(const HdVertex (&q)[4], int view) {
    std::vector<int> o;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const HdVertex& v : q) { x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); }
    const float w = x1 - x0, h = y1 - y0;
    for (size_t i = 0; i < s_sent.size(); i++) {
        const Seen& s = s_sent[i];
        if (s.drawn != view || s.at[2] < 16) continue;
        const float x = (float)(s.ox + s.at[0] * s.h / s.at[2] * s.wide), y = (float)(s.oy + s.at[1] * s.h / s.at[2]);
        if (!(x > x0 - w * 0.3f && x < x1 + w * 0.3f && y > y0 - h && y < y1 + h * 0.3f)) continue;
        const int one = (int)i - hd_model_joined((int)i);
        if (o.empty() || o.back() != one) o.push_back(one);
    }
    std::stable_sort(o.begin(), o.end(), [](int a, int b) { return s_sent[(size_t)a].at[2] > s_sent[(size_t)b].at[2]; });
    return o;
}

// the shade under a unit or a crate, for the game's blot of 32 texels: the mock-up's soft round one, a little away from the light
const std::vector<HdVertex>& hd_model_shade(const HdVertex (&q)[4]) {
    static std::vector<HdVertex> out;
    out.clear();
    const float SIZE = 0.60f; // from its middle, in sides of the game's blot
    HdVertex c[4] = {q[0], q[1], q[2], q[3]};
    if (s_world) {
        const V3 side = seen_at(q[1]) - seen_at(q[0]), off = unit(s_x * -LIGHT.x + s_z * -LIGHT.z) * (0.14f * SIZE * std::sqrt(dot(side, side)));
        for (HdVertex& v : c) {
            const V3 p = seen_at(v) + off;
            if (p.z <= 0) return out;
            v.x = s_eye.ox + p.x / p.z * s_eye.x; v.y = s_eye.oy + p.y / p.z * s_eye.y; v.w = p.z;
        }
    }
    auto at = [&](int ring, int k) {
        static const float FAR_[4] = {0, 0.16f, 0.62f, 1}, DARK[4] = {1, 1, 0.655f, 0};
        const float a = k * 0.2617994f, r = SIZE * FAR_[ring], u = 0.5f + r * std::cos(a), v = 0.5f + r * std::sin(a), f = DARK[ring];
        const float m[4] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
        HdVertex o{};
        float x = 0, y = 0;
        for (int i = 0; i < 4; i++) { x += m[i] * c[i].x * c[i].w; y += m[i] * c[i].y * c[i].w; o.w += m[i] * c[i].w; }
        o.x = x / o.w; o.y = y / o.w;
        o.r = (u8)(52 * f); o.g = (u8)(58 * f); o.b = (u8)(40 * f); // taken away
        return o;
    };
    for (int k = 0; k < 24; k++) for (int i = 0; i < 3; i++) {
        const HdVertex a = at(i, k), b = at(i, k + 1), d = at(i + 1, k), e = at(i + 1, k + 1);
        for (const HdVertex& v : {a, d, e}) out.push_back(v);
        if (i) for (const HdVertex& v : {a, e, b}) out.push_back(v);
    }
    return out;
}
