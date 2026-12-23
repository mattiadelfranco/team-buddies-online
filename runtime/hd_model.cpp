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
    void put(const Poly& p, Ink ink) {
        if (p.size() < 3) return;
        const int first = (int)s.v.size();
        for (const P2& q : p) s.v.push_back(on_pill(q.a, q.x, ink));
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
        for (int k = 0; k < 7; k++) xs.push_back(LOW - (LOW - FOOT) * std::cos(1.5707963f * k / 7));
        for (int k = 0; k < 8; k++) xs.push_back(LOW + (HIGH - LOW) * k / 8);
        for (int k = 0; k <= 9; k++) xs.push_back(HIGH + (TOP - HIGH) * std::sin(1.5707963f * k / 9));
        const int around = 32;
        const float w = 6.2831853f * R / around;
        for (size_t j = 0; j + 1 < xs.size(); j++)
            for (int i = 0; i < around; i++) cell((i - around / 2) * w, xs[j], (i + 1 - around / 2) * w, xs[j + 1], f, ink, ink == TEAM ? 0 : 3);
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
    if (s[left].v.empty()) s[left] = loft({ring8(.17f, -.38f), ring8(.33f, -.20f), ring8(.35f, .10f), ring8(.20f, .36f)}, GLOVE, {{0, 0, 1}, {-1, 0, 0}, {0, 1, 0}, {42, -4, 16 * g}, 152});
    return s[left];
}
const Shape& boot(bool left) {
    static Shape s[2];
    const float g = left ? -1.f : 1.f;
    if (s[left].v.empty()) s[left] = loft({sole(.46f, .52f, .90f, 0, .20f), sole(.46f, .52f, .90f, .16f, .20f), sole(.40f, .48f, .80f, .42f, .20f), sole(.28f, .42f, .34f, .66f, .14f)}, BOOT, {{0, 0, 1}, {0, -1, 0}, {1, 0, 0}, {42, 30, 2 * g}, 125});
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
    static const Team T[] = {{{0, 123, 255}, {56, 110, 182}, {34, 66, 130}}, {{255, 0, 0}, {222, 62, 32}, {150, 28, 34}}};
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
    const float low = s.kind == BODY ? 0.84f : s.kind == HAND || s.kind == HAND_LEFT ? 0.80f : 0.45f; // the mock-up's light
    auto shade = [&](Rgb c, V3 n, V3) { const float l = low + (1.03f - low) * smooth(-0.35f, 0.85f, dot(n, s.light)); return Rgb{c.r * l, c.g * l, c.b * l}; };
    auto put = [](HdVertex& o, Rgb c) { auto u = [](float v) { return (u8)std::clamp(v + 0.5f, 0.f, 255.f); }; o.r = u(c.r); o.g = u(c.g); o.b = u(c.b); };
    static std::vector<HdVertex> at;
    static std::vector<float> near_;
    at.resize(shape->v.size());
    for (size_t i = 0; i < at.size(); i++) if (!place(shape->v[i].p, at[i])) return out;
    if (line_w > 0) { // the black line around it: its far side, grown
        std::vector<HdVertex> big = at;
        const float k = line_w / s.h * (float)s.at[2];
        auto grown = [&](size_t i) { return shape->hull.empty() ? shape->v[i].n : shape->hull[(size_t)shape->corner[i]]; };
        for (size_t i = 0; i < big.size(); i++) { if (!place(shape->v[i].p + grown(i) * k, big[i])) return out; put(big[i], {13, 13, 14}); }
        for (const auto& t : shape->t) {
            if (shape->pill && shape->v[t[0]].ink != TEAM) break;
            if (dot(shape->v[t[0]].n + shape->v[t[1]].n + shape->v[t[2]].n, from - shape->v[t[0]].p) >= 0) continue;
            for (int c : t) out.push_back(big[(size_t)c]);
        }
    }
    for (size_t i = 0; i < at.size(); i++) put(at[i], shade(inks[shape->v[i].ink], shape->v[i].n, shape->v[i].p));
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
struct Paint { std::vector<V3> p; Rgb c; }; // a convex figure (x, y)
struct Picture { std::vector<Paint> all; std::map<std::array<int, 6>, HdPiece> pieces; };
std::map<std::array<int, 7>, int> s_which; // kind and colours -> number
std::vector<Picture> s_pictures;

struct Canvas {
    Picture& to;
    void fig(const std::vector<std::array<float, 2>>& q, Rgb c) { Paint p; p.c = c; for (auto& k : q) p.p.push_back({k[0], k[1], 0}); to.all.push_back(p); }
    void rect(float x, float y, float w, float h, Rgb c) { fig({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, c); }
    void frame(float x, float y, float w, float h, float l, Rgb c) { // a line on its sides, half in and half out
        rect(x - l / 2, y - l / 2, w + l, l, c); rect(x - l / 2, y + h - l / 2, w + l, l, c); rect(x - l / 2, y - l / 2, l, h + l, c); rect(x + w - l / 2, y - l / 2, l, h + l, c);
    }
    void soft(float x, float y, float w, float h, float r, Rgb c) { // round corners
        std::vector<std::array<float, 2>> q;
        for (int k = 0; k < 4; k++) for (int i = 0; i <= 6; i++) {
            const float a = 1.5707963f * ((float)k + i / 6.f);
            q.push_back({(k == 0 || k == 3 ? x + w - r : x + r) + r * std::cos(a), (k < 2 ? y + h - r : y + r) + r * std::sin(a)});
        }
        fig(q, c);
    }
    void disc(float x, float y, float r, Rgb c) { soft(x - r, y - r, 2 * r, 2 * r, r, c); }
    void arrow(float x, float y, float turn) { // up before it is turned
        const float P[7][2] = {{0, -86}, {82, 2}, {36, 2}, {36, 84}, {-36, 84}, {-36, 2}, {-82, 2}}, co = std::cos(turn), si = std::sin(turn);
        auto part = [&](std::vector<std::array<float, 2>> q, Rgb c) { for (auto& k : q) k = {x + (k[0] * co - k[1] * si) / 8, y + (k[0] * si + k[1] * co) / 8}; fig(q, c); };
        const Rgb ink = {13, 13, 14}, white = {224, 225, 221};
        const float l = 13; // half its line
        part({{-l * 0.4f, P[0][1] - l * 1.3f}, {l * 0.4f, P[0][1] - l * 1.3f}, {P[1][0] + l * 1.7f, P[1][1]}, {P[1][0] + l * 1.7f, P[1][1] + l}, {P[6][0] - l * 1.7f, P[1][1] + l}, {P[6][0] - l * 1.7f, P[1][1]}}, ink);
        part({{P[2][0] + l, P[2][1]}, {P[2][0] + l, P[3][1] + l}, {P[4][0] - l, P[3][1] + l}, {P[4][0] - l, P[2][1]}}, ink);
        part({{0, P[0][1]}, {P[1][0], P[1][1]}, {P[6][0], P[6][1]}}, white);
        part({{P[2][0], P[2][1] - 1}, {P[2][0], P[3][1]}, {P[4][0], P[3][1]}, {P[4][0], P[2][1] - 1}}, white);
    }
};
const Rgb K_INK = {13, 13, 14};
Rgb by(Rgb c, float k) { return {std::min(255.f, c.r * k), std::min(255.f, c.g * k), std::min(255.f, c.b * k)}; }

void paint_crate(Canvas g, Rgb frame, Rgb dark, Rgb panel) {
    g.rect(0, 0, 64, 64, frame);
    g.rect(13.5f, 13.5f, 37, 37, dark);
    g.rect(17, 17, 33.5f, 33.5f, panel);
    g.frame(13.5f, 13.5f, 37, 37, 1.75f, K_INK);
    g.frame(0, 0, 64, 64, 1.5f, K_INK);
}
void paint_pad(Canvas g, Rgb border, Rgb square, float lamp) { // a quarter: its middle is at 64, 64
    g.rect(0, 0, 64, 64, border);
    g.rect(32, 32, 32, 32, square);
    g.soft(38.6f, 38.6f, 18.8f, 18.8f, 3.9f, mix(by(square, 1.2f), {255, 255, 255}, 0.12f));
    g.soft(40, 40, 16, 16, 2.6f, square);
    g.rect(43.25f, 43.25f, 9.5f, 9.5f, K_INK);
    if (lamp > 0) { g.disc(48, 48, std::min(lamp, 4.f), {40, 176, 52}); g.disc(47.2f, 47.2f, std::min(lamp, 4.f) * 0.4f, {206, 250, 200}); }
    g.frame(32, 32, 32, 32, 0.9f, by(square, 0.42f));
    g.rect(30.9f, 30.9f, 33.1f, 2.2f, K_INK); g.rect(30.9f, 30.9f, 2.2f, 33.1f, K_INK);
    g.arrow(48, 15.5f, 3.1415927f); g.arrow(15.5f, 48, 1.5707963f); g.arrow(15.5f, 15.5f, 2.3561945f);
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
}

std::vector<V3> cut(std::vector<V3> p, const V3* t) { // to a triangle, whichever way it turns
    const float turn = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x) < 0 ? -1.f : 1.f;
    for (int k = 0; k < 3 && p.size() >= 3; k++) {
        const V3 a = t[k], b = t[(k + 1) % 3];
        auto side = [&](V3 q) { return turn * ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)); };
        std::vector<V3> o;
        for (size_t i = 0; i < p.size(); i++) {
            const V3 s = p[i], e = p[(i + 1) % p.size()];
            const float ds = side(s), de = side(e);
            if (ds >= 0) o.push_back(s);
            if ((ds > 0 && de < 0) || (ds < 0 && de > 0)) o.push_back(s + (e - s) * (ds / (ds - de)));
        }
        p.swap(o);
    }
    return p;
}
int number(int kind, Rgb a, Rgb b) {
    const std::array<int, 7> k = {kind, (int)a.r, (int)a.g, (int)a.b, (int)b.r, (int)b.g, (int)b.b};
    auto f = s_which.find(k);
    if (f != s_which.end()) return f->second;
    if (s_pictures.size() >= 200) return -1;
    s_pictures.emplace_back();
    return s_which[k] = (int)s_pictures.size() - 1;
}
} // namespace

// the picture for a face drawn with this page, palette and part of the page; -1: the game's own stays
int hd_picture_of(u32 page, u32 clut, int u0, int v0, int u1, int v1, bool pad) {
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
        const Rgb square = is(team, 0, 123, 255) ? Rgb{22, 100, 190} : by(cloth, 0.92f), border = red ? Rgb{22, 84, 166} : Rgb{176, 38, 42};
        n = number(16 + lamp, square, border);
        if (n >= 0 && s_pictures.size() > had) paint_pad({s_pictures.back()}, border, square, (float)lamp / 2);
    } else if ((page & 0x1F) == 0x0D && u0 >= 64 && v0 >= 64 && u1 <= 127 && v1 <= 127 && u1 - u0 > 48 && v1 - v0 > 48) {
        const Rgb c = texel(s, 96, 68), p = texel(s, 96, 96);
        if (p.r < 200 || p.g < 180 || p.b > 40) return -1;
        const int k = is(c, 255, 0, 0) ? 0 : is(c, 0, 0, 239) ? 1 : is(c, 58, 58, 58) ? 2 : -1;
        if (k < 0) return -1;
        static const Rgb C[3][3] = {{{206, 44, 34}, {120, 24, 24}, {238, 186, 30}}, {{36, 96, 190}, {16, 46, 110}, {120, 190, 240}}, {{74, 76, 84}, {30, 31, 36}, {238, 186, 30}}};
        n = number(1, C[k][0], C[k][2]);
        if (n >= 0 && s_pictures.size() > had) paint_crate({s_pictures.back()}, C[k][0], C[k][1], C[k][2]);
    } else if ((page & 0x1F) == 0x0F && u0 >= 192 && v1 <= 63) {
        if (!is(texel(s, 193, 45), 115, 140, 197)) return -1;
        Rgb cloth, band;
        team_of(texel(s, 197, 20), cloth, band);
        n = number(2, cloth, band);
        if (n >= 0 && s_pictures.size() > had) paint_base({s_pictures.back()}, cloth, band);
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
    for (const Paint& q : p.all) {
        const std::vector<V3> c = cut(q.p, t);
        if (c.size() < 3) continue;
        o.shapes.push_back({(u16)o.pts.size(), (u16)c.size()});
        for (V3 v : c) o.pts.push_back({v.x * 63 / 64.f, v.y * 63 / 64.f, (u8)q.c.r, (u8)q.c.g, (u8)q.c.b});
    }
    return o;
}

float hd_picture_light(int v) { return 0.60f + 0.45f * smooth(0.f, 0.75f, ((float)v / 128 - 0.35f) / 0.65f); } // from the game's light on a corner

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
