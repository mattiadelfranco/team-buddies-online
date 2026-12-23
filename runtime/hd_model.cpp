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
enum Ink : u8 { TEAM, BAND, INK, WHITE, SHADED, YELLOW, GLOVE, BOOT, INKS };
struct Point { V3 p, n; Ink ink; };
struct Shape { std::vector<Point> v; std::vector<std::array<int, 3>> t; bool pill = false; std::vector<V3> hull; std::vector<int> corner; };

// ---------------------------------------------------------------- the pill
// along x from the feet (2) to the top of the hat (419), around it; the face looks along +y
const float R = 124, LOW = 92, HIGH = 295, FOOT = 2, TOP = 419, TALL = TOP - FOOT;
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
        for (int k = 0; k < 8; k++) xs.push_back(LOW + (HIGH - LOW) * k / 8);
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
        figure({{-68, .675f}, {0, .655f}, {68, .675f}, {72, .45f}, {0, .435f}, {-72, .45f}}, BAND, 2.6f);
        figure({{-57, .662f}, {0, .645f}, {57, .662f}, {57, .46f}, {0, .44f}, {-57, .46f}}, WHITE, 2.2f);
        figure({{-56, .658f}, {0, .641f}, {56, .658f}, {56, .632f}, {0, .614f}, {-56, .632f}}, SHADED, 0);
        for (float g : {-1.f, 1.f}) {
            const P2 e = at(g * 17, .548f);
            b.area([=](P2 p) { return oval(p, e.a, e.x, 15.5f, 35); }, INK);
            const P2 k0 = {e.a - 1, e.x - 1}, k1 = {e.a - 19, e.x + 21}, k2 = {e.a - 19, e.x - 7}; // the bite out of it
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
        figure({{-19, .275f}, {19, .275f}, {22, .24f}, {17, .175f}, {-17, .175f}, {-22, .24f}}, YELLOW, 2.4f);
        figure({{-17, .835f}, {-8, .845f}, {0, .785f}, {8, .845f}, {17, .835f}, {4, .715f}, {-4, .715f}}, YELLOW, 2.4f);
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
        for (int k : f) s.v.push_back({p[k], unit(c * 0.55f + unit(p[k] - mid) * 0.45f), ink});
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
    if (s[left].v.empty()) s[left] = loft({ring8(.17f, -.38f), ring8(.33f, -.20f), ring8(.35f, .10f), ring8(.20f, .36f)}, GLOVE, {{0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, {42, -4, 16 * g}, 176});
    return s[left];
}
const Shape& boot(bool left) {
    static Shape s[2];
    const float g = left ? -1.f : 1.f;
    if (s[left].v.empty()) s[left] = loft({sole(.46f, .52f, .90f, 0, .20f), sole(.46f, .52f, .90f, .16f, .20f), sole(.40f, .48f, .80f, .42f, .20f), sole(.28f, .42f, .34f, .66f, .14f)}, BOOT, {{0, 0, 1}, {0, -1, 0}, {1, 0, 0}, {42, 30, 2 * g}, 150});
    return s[left];
}

// ---------------------------------------------------------------- one model as it was drawn
struct Seen {
    int kind = 0, age = 0, view = 0;
    u32 lo = 0, hi = 0, model = 0, col = 0;
    u16 clut = 0, page = 0; int u = 0, v = 0;
    double m[3][3], at[3];
    V3 light;
    float ox = 0, oy = 0, h = 0, wide = 1, bright = 1;
};
std::vector<Seen> s_built, s_sent;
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
// the teams' colours, for the PlayStation's plain ones: the cloth's and the darker one of the face's band
void team_of(Rgb c, Rgb& cloth, Rgb& band) {
    struct Team { Rgb game, cloth, band; };
    static const Team T[] = {{{0, 123, 255}, {46, 111, 196}, {28, 64, 138}}, {{255, 0, 0}, {222, 62, 32}, {150, 28, 34}}};
    for (const Team& t : T) if (std::fabs(c.r - t.game.r) + std::fabs(c.g - t.game.g) + std::fabs(c.b - t.game.b) < 100) { cloth = t.cloth; band = t.band; return; }
    cloth = {c.r * 0.76f + 34, c.g * 0.76f + 26, c.b * 0.62f + 26}; // the same step from plain to painted
    band = {cloth.r * 0.64f, cloth.g * 0.52f, cloth.b * 0.72f};
}

} // namespace

void hd_model_open(u32 model, u32 clut, u32 page, u32 col, u32 pos) {
    s_on = false;
    const u32 hash = hash_of(model);
    const int kind = kind_of(hash);
    static const bool tell = getenv("TB_HD_DUMP") != nullptr;
    if (tell) { static std::map<u32, u32> told; if (told.insert({hash, model}).second) plog("model %08X hash %08X kind %d\n", model, hash, kind); }
    if (!kind) return;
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
    s_open = s;
    s_on = true;
}

void hd_model_close(u32 pos) {
    if (!s_on) return;
    s_on = false;
    s_open.hi = pos;
    if (pos > s_open.lo && s_built.size() < 2048) s_built.push_back(s_open);
}

void hd_model_list() { // a list goes out: which of the models noted are in it is asked packet by packet
    s_sent.clear();
    for (Seen& s : s_built) if (s.age < 100) s_sent.push_back(s);
    std::sort(s_sent.begin(), s_sent.end(), [](const Seen& a, const Seen& b) { return a.lo < b.lo; });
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
}

// the model as triangles on the screen, those turned away left out
const std::vector<HdVertex>& hd_model_draw(int which, float line_w) {
    static std::vector<HdVertex> out;
    out.clear();
    if (which < 0 || which >= (int)s_sent.size()) return out;
    const Seen& s = s_sent[(size_t)which];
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
            inks[INK] = {16, 17, 19}; inks[WHITE] = {255, 255, 255}; inks[SHADED] = {196, 201, 204}; inks[YELLOW] = {247, 220, 0};
        }
        shape = &pill(plain);
    } else {
        const bool is_hand = s.kind == HAND || s.kind == HAND_LEFT;
        shape = is_hand ? &hand(s.kind == HAND_LEFT) : &boot(s.kind == BOOT_LEFT);
        const Rgb c = {(float)(s.col & 255), (float)(s.col >> 8 & 255), (float)(s.col >> 16 & 255)};
        inks[GLOVE] = s.col == 0xB2B2B2 ? Rgb{255, 255, 255} : c;
        inks[BOOT] = s.col == 0x191919 ? Rgb{46, 46, 51} : c;
    }
    // where the camera is, from the model
    double inv[3][3], (&m)[3][3] = const_cast<Seen&>(s).m;
    const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return out;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
        const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
        inv[r][c] = (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det;
    }
    float eye[3];
    for (int r = 0; r < 3; r++) eye[r] = (float)-(inv[r][0] * s.at[0] + inv[r][1] * s.at[1] + inv[r][2] * s.at[2]);
    const V3 from = {eye[0], eye[1], eye[2]};
    auto place = [&](V3 p, HdVertex& o) {
        double c[3];
        for (int r = 0; r < 3; r++) c[r] = m[r][0] * p.x + m[r][1] * p.y + m[r][2] * p.z + s.at[r];
        if (c[2] < 16) return false;
        o.x = (float)(s.ox + c[0] * s.h / c[2] * s.wide); o.y = (float)(s.oy + c[1] * s.h / c[2]); o.w = (float)(c[2] / 4096);
        return true;
    };
    // One light for all units, from above on the left of the picture, so that they always look round: a lit side, a full
    // shade of the colour's own on the other, light from the ground at its rim, a soft reflection and a small bright one
    const bool hand_ = s.kind == HAND || s.kind == HAND_LEFT, boot_ = s.kind == BOOT_ || s.kind == BOOT_LEFT;
    auto seen = [&](V3 p, bool place) { V3 o; float* q[3] = {&o.x, &o.y, &o.z}; for (int r = 0; r < 3; r++) *q[r] = (float)(m[r][0] * p.x + m[r][1] * p.y + m[r][2] * p.z + (place ? s.at[r] : 0)); return o; };
    auto shade = [&](Rgb c, V3 n0, V3 p, bool white) {
        static const V3 L = unit({-0.50f, -0.68f, -0.54f});
        const V3 n = unit(seen(n0, false)), v = unit(seen(p, true) * -1), h = unit(L + v);
        const float d = dot(n, L), rim = 1 - std::clamp(dot(n, v), 0.f, 1.f);
        const float lit = smooth(-0.45f, 0.95f, d);
        const Rgb dark = white ? Rgb{c.r * 0.58f, c.g * 0.63f, c.b * 0.74f} : Rgb{c.r * 0.40f, c.g * 0.40f, c.b * 0.46f}, bright = mix(by(c, 1.16f), K_WHITE, white ? 0.f : 0.10f);
        Rgb o = lit < 0.55f ? mix(dark, c, lit / 0.55f) : mix(c, bright, (lit - 0.55f) / 0.45f);
        o = mix(o, by(c, 0.92f), 0.45f * smooth(0.55f, 0.95f, rim) * smooth(0.1f, -0.7f, d));
        const float e = std::max(0.f, dot(n, h));
        if (!hand_) o = mix(o, K_WHITE, (boot_ ? 0.10f : 0.24f) * std::pow(e, 9.f) + (boot_ ? 0.16f : 0.52f) * std::pow(e, 60.f));
        return o;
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
    for (size_t i = 0; i < at.size(); i++) { const Ink k = shape->v[i].ink; put(at[i], shade(inks[k], shape->v[i].n, shape->v[i].p, k == WHITE || k == SHADED || k == GLOVE)); }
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

// The ground's language (hd_ground.cpp): a border is a dark line in the colour's own hue, a thread of light inside it
// where it faces the light, then a soft change to the plain colour; corners are quarter circles.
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
    void glow(float x, float y, float r, Rgb in, Rgb out) {
        for (int i = 0; i < 16; i++) { const float a = i * 0.3926991f, b = a + 0.3926991f; to.all.push_back({{{x, y, 0}, in}, {{x + r * std::cos(a), y + r * std::sin(a), 0}, out}, {{x + r * std::cos(b), y + r * std::sin(b), 0}, out}}); }
    }
    // a band inside a round box's side, from `d0` to `d1` within it; the colour by how much the side faces the light, -1 .. 1
    template <class F, class G> void band(float x, float y, float w, float h, float r, float d0, float d1, F c0, G c1) {
        const Pts a = round(x + d0, y + d0, w - 2 * d0, h - 2 * d0, r - d0), b = round(x + d1, y + d1, w - 2 * d1, h - 2 * d1, r - d1);
        const int n = (int)a.size();
        auto face = [&](int i) { const float t = 1.5707963f * ((float)(i / 8) + (i % 8) / 7.f); return std::cos(t) * lx + std::sin(t) * ly; };
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n;
            const float f = face(i), e = face(j);
            to.all.push_back({{{a[i][0], a[i][1], 0}, c0(f)}, {{a[j][0], a[j][1], 0}, c0(e)}, {{b[j][0], b[j][1], 0}, c1(e)}, {{b[i][0], b[i][1], 0}, c1(f)}});
        }
    }
    static Rgb facing(Rgb c, float f) { return f > 0 ? mix(by(c, 0.95f), mix(by(c, 1.25f), K_WHITE, 0.55f), std::min(1.f, f * 1.15f)) : mix(by(c, 0.95f), by(c, 0.46f), std::min(1.f, -f * 1.15f)); }
    // a round box that stands out: its line, the thread, the soft change
    void raised(float x, float y, float w, float h, float r, Rgb c, Rgb line, float lw, float tw, float sw) {
        soft(x, y, w, h, r, line);
        const float cx = x + w / 2, cy = y + h / 2, k = 1 / std::max(w, h);
        auto plain = [=](float px, float py) { const float t = std::clamp(((px - cx) * lx + (py - cy) * ly) * k, -0.7f, 0.7f); return t > 0 ? mix(c, mix(by(c, 1.12f), K_WHITE, 0.16f), t * 1.4f) : mix(c, by(c, 0.70f), -t * 1.4f); };
        const float d = lw + tw + sw;
        fill(round(x + lw, y + lw, w - 2 * lw, h - 2 * lw, r - lw), plain);
        band(x, y, w, h, r, lw, lw + tw, [c](float f) { return facing(c, f); }, [c](float f) { return facing(c, f); });
        // the change ends in the plain colour of that place: about what it is in the middle of that side
        band(x, y, w, h, r, lw + tw, d, [c](float f) { return facing(c, f * 0.6f); }, [c](float f) { return f > 0 ? mix(c, mix(by(c, 1.12f), K_WHITE, 0.16f), f * 0.5f) : mix(c, by(c, 0.70f), -f * 0.5f); });
        fill(round(x + d, y + d, w - 2 * d, h - 2 * d, std::max(r - d, std::min(w, h) * 0.04f)), plain);
    }
    // a round hole: the lip lit where it is turned to the light, a shade falling in from the other side
    void sunk(float x, float y, float w, float h, float r, Rgb around, Rgb c, float lip, float shade) {
        band(x - lip, y - lip, w + 2 * lip, h + 2 * lip, r + lip, 0, lip, [=](float f) { return facing(around, -f * 0.5f); }, [=](float f) { return facing(around, -f); });
        soft(x, y, w, h, r, c);
        if (shade > 0) band(x, y, w, h, r, 0, shade, [=](float f) { return by(c, f > 0 ? 1 - 0.55f * f : 1.f); }, [=](float) { return c; });
    }
    void arrow(float x, float y, float turn, Rgb border) { // up before it is turned
        const float P[7][2] = {{0, -86}, {80, 0}, {34, 0}, {34, 80}, {-34, 80}, {-34, 0}, {-80, 0}}, co = std::cos(turn), si = std::sin(turn);
        auto at = [&](float px, float py) { return std::array<float, 2>{x + (px * co - py * si) / 8, y + (px * si + py * co) / 8}; };
        auto grown = [&](float l, float dx, float dy, Rgb c) {
            for (int i = 0; i < 7; i++) {
                const auto a = at(P[i][0], P[i][1]), b = at(P[(i + 1) % 7][0], P[(i + 1) % 7][1]);
                const float n = std::hypot(b[0] - a[0], b[1] - a[1]), nx = (b[1] - a[1]) / n * l, ny = -(b[0] - a[0]) / n * l;
                fig({{a[0] + nx + dx, a[1] + ny + dy}, {b[0] + nx + dx, b[1] + ny + dy}, {b[0] - nx + dx, b[1] - ny + dy}, {a[0] - nx + dx, a[1] - ny + dy}}, c);
                disc(a[0] + dx, a[1] + dy, l, c);
            }
            fig({{at(P[0][0], P[0][1])[0] + dx, at(P[0][0], P[0][1])[1] + dy}, {at(80, 0)[0] + dx, at(80, 0)[1] + dy}, {at(-80, 0)[0] + dx, at(-80, 0)[1] + dy}}, c);
            fig({{at(34, -1)[0] + dx, at(34, -1)[1] + dy}, {at(34, 80)[0] + dx, at(34, 80)[1] + dy}, {at(-34, 80)[0] + dx, at(-34, 80)[1] + dy}, {at(-34, -1)[0] + dx, at(-34, -1)[1] + dy}}, c);
        };
        grown(1.9f, -lx * 1.1f, -ly * 1.1f, by(border, 0.62f)); // its shade on the border
        grown(1.35f, 0, 0, by(border, 0.26f));
        grown(0.35f, 0, 0, {255, 255, 255});
        auto white = [=](float px, float py) { const float t = std::clamp(0.5f - ((px - x) * lx + (py - y) * ly) / 16, 0.f, 1.f); return mix({255, 255, 255}, {186, 192, 206}, t); };
        const float s = 0.93f;
        auto in = [&](float px, float py) { return at(px * s, (py - 6) * s + 6); };
        fill({in(0, -86), in(80, 0), in(-80, 0)}, white);
        fill({in(34, -2), in(34, 80), in(-34, 80), in(-34, -2)}, white);
    }
};

void paint_crate(Canvas g, Rgb frame, Rgb dark, Rgb panel) {
    g.rect(0, 0, 64, 64, by(dark, 0.42f));
    g.raised(0.2f, 0.2f, 63.6f, 63.6f, 5, frame, by(dark, 0.42f), 1.1f, 1.7f, 4.5f);
    g.sunk(13, 13, 38, 38, 4.5f, frame, by(dark, 0.55f), 1.5f, 0);
    g.raised(15.2f, 15.2f, 33.6f, 33.6f, 3.6f, panel, by(mix(panel, dark, 0.55f), 0.55f), 0.9f, 1.4f, 6);
}
void paint_pad(Canvas g, Rgb border, Rgb square, float lamp) { // a quarter: its middle is at 64, 64
    g.raised(1.5f, 1.5f, 125, 125, 14, border, by(border, 0.36f), 1.5f, 1.5f, 5);
    g.sunk(30, 30, 68, 68, 7, border, by(square, 0.20f), 1.5f, 0);
    g.raised(31.4f, 31.4f, 32.2f, 32.2f, 5.6f, square, by(square, 0.32f), 0.8f, 1.5f, 5);
    g.sunk(38.6f, 38.6f, 17.8f, 17.8f, 5, square, by(square, 0.90f), 1.3f, 2.2f);
    g.sunk(42.6f, 42.6f, 9.8f, 9.8f, 2.8f, by(square, 0.90f), mix(by(square, 0.10f), K_INK, 0.5f), 1.1f, 0);
    if (lamp > 0) {
        const float r = std::min(lamp, 4.f), x = 47.5f, y = 47.5f;
        g.glow(x, y, 4.6f, mix({14, 40, 22}, {30, 140, 50}, r / 4), mix(by(square, 0.10f), K_INK, 0.5f));
        g.glow(x, y, r * 0.85f, {96, 226, 96}, {30, 150, 46});
        g.disc(x + g.lx * r * 0.3f, y + g.ly * r * 0.3f, r * 0.26f, {222, 255, 214});
    }
    g.arrow(48, 15.8f, 3.1415927f, border); g.arrow(15.8f, 48, 1.5707963f, border); g.arrow(16.6f, 16.6f, 2.3561945f, border);
}
void paint_base(Canvas g, Rgb cloth, Rgb band) {
    const Rgb steel = {150, 170, 222}, post = {126, 146, 204}, edge = {40, 50, 88}, white = {236, 239, 243};
    auto rivet = [&](float x, float y) { g.disc(x + 0.3f, y + 0.5f, 1.9f, by(steel, 0.62f)); g.disc(x, y, 1.75f, edge); g.glow(x, y, 1.25f, {232, 236, 246}, {164, 174, 200}); g.disc(x - 0.35f, y - 0.4f, 0.5f, K_WHITE); };
    auto down = [&](float x, float y, float w, float h, Rgb a, Rgb b) { g.fill(Canvas::box(x, y, w, h), [=](float, float py) { return mix(a, b, (py - y) / h); }); };
    g.rect(0, 0, 64, 64, steel);
    // the upper room: a wall with its window
    g.raised(0, 2.4f, 32, 20.8f, 1.8f, cloth, by(band, 0.4f), 0.7f, 0.9f, 3);
    g.sunk(2.8f, 5, 26.4f, 11.6f, 2.6f, cloth, by(band, 0.25f), 0.7f, 0);
    g.fill(Canvas::round(3.6f, 5.8f, 24.8f, 10, 1.9f), [](float, float y) { return mix({92, 116, 160}, {22, 26, 40}, (y - 5.8f) / 10); });
    g.fig({{6, 15.6f}, {12, 6}, {15, 6}, {9, 15.6f}}, {118, 142, 186}); g.fig({{20, 15.6f}, {26, 6}, {27.2f, 6}, {21.2f, 15.6f}}, {118, 142, 186});
    g.rect(14.5f, 5, 3, 11.6f, by(band, 0.25f)); down(15.2f, 5.4f, 1.6f, 10.8f, K_WHITE, {188, 196, 212});
    down(0, 23.2f, 32, 8.8f, by(steel, 0.80f), by(steel, 1.04f)); down(0, 30.6f, 32, 1.4f, by(steel, 1.15f), {214, 224, 250});
    // the slope with the ladder
    down(32, 0, 32, 32, K_WHITE, {206, 214, 230});
    g.fig({{45.2f, 1.6f}, {50.8f, 1.6f}, {60.6f, 32}, {35.4f, 32}}, edge);
    g.fill({{46.2f, 3}, {49.8f, 3}, {59, 32}, {37, 32}}, [](float, float y) { return mix({24, 28, 44}, {66, 78, 112}, y / 32); });
    for (float y : {8.4f, 15.4f, 22.4f, 29.4f}) { const float w = 3.6f + y * 0.33f; g.soft(48 - w - 0.4f, y - 0.7f, 2 * w + 0.8f, 3.4f, 1.2f, edge); g.fill(Canvas::round(48 - w, y - 0.1f, 2 * w, 2, 0.9f), [=](float, float q) { return mix(K_WHITE, {168, 180, 206}, (q - y + 0.1f) / 2); }); }
    // the lower wall
    g.raised(0, 32, 64, 40, 2.4f, steel, by(edge, 0.7f), 0.8f, 1.1f, 3);
    g.raised(0.4f, 32.4f, 7, 40, 2, post, by(edge, 0.7f), 0.6f, 0.7f, 1.6f); g.raised(56.6f, 32.4f, 7, 40, 2, post, by(edge, 0.7f), 0.6f, 0.7f, 1.6f);
    g.sunk(8.2f, 39.8f, 47.6f, 32, 2.6f, steel, by(band, 0.3f), 0.8f, 0);
    g.raised(8.8f, 40.4f, 46.4f, 32, 2.2f, cloth, by(band, 0.4f), 0.5f, 0.9f, 4);
    for (float x : {15.8f, 48.2f}) { g.sunk(x - 4.4f, 46, 8.8f, 8.8f, 4.4f, cloth, by(band, 0.22f), 0.9f, 0); }
    g.raised(24, 42.4f, 16, 30, 7.9f, white, by(band, 0.25f), 0.9f, 0.9f, 2.4f);
    g.disc(32, 49.8f, 3.7f, {30, 34, 50}); g.fig({{31, 50}, {33, 50}, {35.2f, 60.6f}, {28.8f, 60.6f}}, {30, 34, 50});
    for (float x : {14.f, 23.f, 32.f, 41.f, 50.f}) rivet(x, 36.2f);
    for (float y : {38.f, 49.f, 60.f}) { rivet(3.9f, y); rivet(60.1f, y); }
    // the roof is drawn with the first texel alone
    g.raised(0, 0, 1.016f, 1.016f, 0.12f, steel, by(edge, 0.8f), 0.018f, 0.03f, 0.12f);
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
        int lamp = 0; // the light in the holes: the game has a picture for each of its sizes
        for (int u = 40; u < 56; u++) { const Rgb c = texel(s, u0 + u, v0 + 48); lamp += c.g > c.r + 40 && c.g > c.b + 40; }
        const Rgb T[9] = {{0, 123, 255}, {189, 107, 66}, {156, 197, 82}, {255, 132, 16}, {255, 82, 82}, {181, 0, 230}, {189, 16, 0}, {239, 255, 0}, {115, 115, 132}};
        Rgb team = edge, cloth, band; // the team whose colour the border has a dark shade of
        float best = -1;
        for (Rgb t : T) { const V3 a = unit({t.r, t.g, t.b}), b = unit({edge.r, edge.g, edge.b}); const float d = dot(a, b); if (d > best) { best = d; team = t; } }
        team_of(team, cloth, band);
        const bool red = cloth.r > 170 && cloth.g < 100;
        const Rgb square = is(team, 0, 123, 255) ? Rgb{26, 112, 212} : by(cloth, 0.96f), border = red ? Rgb{26, 96, 190} : Rgb{198, 38, 42};
        { const float k = 1 / std::max(0.01f, std::hypot(lx, ly)); lx *= k; ly *= k; }
        n = number(16 + lamp, (int)std::lround(lx * 10) * 100 + (int)std::lround(ly * 10), square, border);
        if (n >= 0 && s_pictures.size() > had) paint_pad({s_pictures.back(), lx, ly}, border, square, (float)lamp / 2);
    } else if ((page & 0x1F) == 0x0D && u0 >= 64 && v0 >= 64 && u1 <= 127 && v1 <= 127 && u1 - u0 > 48 && v1 - v0 > 48) {
        const Rgb c = texel(s, 96, 68), p = texel(s, 96, 96);
        if (p.r < 200 || p.g < 180 || p.b > 40) return -1;
        const int k = is(c, 255, 0, 0) ? 0 : is(c, 0, 0, 239) ? 1 : is(c, 58, 58, 58) ? 2 : -1;
        if (k < 0) return -1;
        static const Rgb C[3][3] = {{{206, 44, 34}, {120, 24, 24}, {238, 186, 30}}, {{36, 96, 190}, {16, 46, 110}, {120, 190, 240}}, {{74, 76, 84}, {30, 31, 36}, {238, 186, 30}}};
        n = number(1, 0, C[k][0], C[k][2]);
        if (n >= 0 && s_pictures.size() > had) paint_crate({s_pictures.back(), -0.35f, -0.94f}, C[k][0], C[k][1], C[k][2]);
    } else if ((page & 0x1F) == 0x0F && u0 >= 192 && v1 <= 63) {
        if (!is(texel(s, 193, 45), 115, 140, 197)) return -1;
        Rgb cloth, band;
        team_of(texel(s, 197, 20), cloth, band);
        n = number(2, 0, cloth, band);
        if (n >= 0 && s_pictures.size() > had) paint_base({s_pictures.back(), -0.35f, -0.94f}, cloth, band);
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

float hd_picture_light(int v) { return 0.56f + 0.50f * smooth(0.f, 0.75f, ((float)v / 128 - 0.35f) / 0.65f); } // from the game's light on a corner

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

// the shade under a unit or a crate, for the game's blot of 32 texels: a soft round one within the same four corners
const std::vector<HdVertex>& hd_model_shade(const HdVertex (&q)[4], u8 r, u8 g, u8 b) {
    static std::vector<HdVertex> out;
    out.clear();
    auto at = [&](float ring, int k) {
        const float a = k * 0.2617994f, u = 0.5f + 0.56f * ring * std::cos(a), v = 0.5f + 0.56f * ring * std::sin(a), f = 1 - smooth(0.05f, 1.f, ring);
        const float m[4] = {(1 - u) * (1 - v), u * (1 - v), (1 - u) * v, u * v};
        HdVertex o{};
        for (int i = 0; i < 4; i++) { o.x += m[i] * q[i].x; o.y += m[i] * q[i].y; o.w += m[i] * q[i].w; }
        o.r = (u8)(r * 1.5f * f); o.g = (u8)(g * 1.5f * f); o.b = (u8)(b * 1.5f * f);
        return o;
    };
    for (int k = 0; k < 24; k++) for (int i = 0; i < 6; i++) {
        const HdVertex a = at(i / 6.f, k), b0 = at(i / 6.f, k + 1), c = at((i + 1) / 6.f, k), d = at((i + 1) / 6.f, k + 1);
        for (const HdVertex& v : {a, c, d}) out.push_back(v);
        if (i) for (const HdVertex& v : {a, d, b0}) out.push_back(v);
    }
    return out;
}
