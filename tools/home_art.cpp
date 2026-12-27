// home_art.cpp - makes the pictures of the home screen's buttons (hd/menu-*.png): three small scenes modelled here as distance
// fields and rendered with soft light, after the look of the game's own renders. No picture or model of the game goes into them.
//   c++ -O3 -std=c++17 -o home_art tools/home_art.cpp -lz && ./home_art hd [width [samples]]
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <thread>
#include <tuple>
#include <atomic>
#include <vector>
#include <zlib.h>

namespace {
struct V { float x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
V operator*(V a, V b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float len(V a) { return std::sqrt(dot(a, a)); }
V unit(V a) { return a * (1 / std::max(len(a), 1e-9f)); }
V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V mix(V a, V b, float t) { return a * (1 - t) + b * t; }
float mix(float a, float b, float t) { return a + (b - a) * t; }
float step(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
V rgb(uint32_t c) { // to linear light
    auto f = [](uint32_t q) { return std::pow((float)(q & 255) / 255, 2.2f); };
    return {f(c >> 16), f(c >> 8), f(c)};
}
V turn_x(V p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x, p.y * c - p.z * s, p.y * s + p.z * c}; }
V turn_y(V p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x * c + p.z * s, p.y, p.z * c - p.x * s}; }
V turn_z(V p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x * c - p.y * s, p.x * s + p.y * c, p.z}; }

// ---- shapes
float ball(V p, float r) { return len(p) - r; }
float egg(V p, V r) { const float a = len({p.x / r.x, p.y / r.y, p.z / r.z}), b = len({p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)}); return b < 1e-6f ? -std::min({r.x, r.y, r.z}) : a * (a - 1) / b; }
float rod(V p, V a, V b, float ra, float rb) { const V q = p - a, d = b - a; const float t = std::clamp(dot(q, d) / dot(d, d), 0.f, 1.f); return len(q - d * t) - mix(ra, rb, t); }
float box(V p, V h, float r) { const V q{std::fabs(p.x) - h.x + r, std::fabs(p.y) - h.y + r, std::fabs(p.z) - h.z + r}; return len({std::max(q.x, 0.f), std::max(q.y, 0.f), std::max(q.z, 0.f)}) + std::min(std::max({q.x, q.y, q.z}), 0.f) - r; }
float drum(V p, float r, float h, float e) { const float x = std::hypot(p.x, p.z) - r + e, y = std::fabs(p.y) - h + e; return std::min(std::max(x, y), 0.f) + std::hypot(std::max(x, 0.f), std::max(y, 0.f)) - e; } // axis y
float join(float a, float b, float k) { const float h = std::max(k - std::fabs(a - b), 0.f) / k; return std::min(a, b) - h * h * k / 4; }
float cut(float a, float b, float k) { return -join(-a, b, k); } // a without b

float hash(int x, int y) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return (float)((h ^ h >> 16) & 0xFFFF) / 65535; }
float noise(float x, float y) {
    const int i = (int)std::floor(x), j = (int)std::floor(y); float a = x - i, b = y - j; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
    return mix(mix(hash(i, j), hash(i + 1, j), a), mix(hash(i, j + 1), hash(i + 1, j + 1), a), b);
}
float rough(float x, float y) { return noise(x, y) * .55f + noise(x * 2.1f + 7, y * 2.1f) * .3f + noise(x * 4.3f, y * 4.3f + 9) * .15f - .5f; }

struct Skin { V c; float gloss = .25f, hard = 30, glow = 0, rim = .25f; };
struct Thing { V at; float r; std::function<float(V)> d; std::function<Skin(V, V)> skin; }; // at, r: a ball round it
std::vector<Thing> s_things;
void put(V at, float r, std::function<float(V)> d, std::function<Skin(V, V)> skin) { s_things.push_back({at, r, std::move(d), std::move(skin)}); }
std::function<Skin(V, V)> plain(uint32_t c, float gloss = .25f, float hard = 30) { const Skin s{rgb(c), gloss, hard}; return [s](V, V) { return s; }; }

struct View { V eye, to; float wide; V key, key_c, fill, fill_c, sky, floor_c; std::function<V(float, float)> back; float shadow = .035f, ao = .5f; };

struct Hit { float t = -1; const Thing* what = nullptr; };
struct Near { const Thing* t; float in, out; };
void near_ray(V o, V d, float far_, std::vector<Near>& l) {
    l.clear();
    for (const Thing& t : s_things) {
        const V q = t.at - o; const float b = dot(q, d), h = t.r * t.r - dot(q, q) + b * b;
        if (h < 0) continue;
        const float s = std::sqrt(h);
        if (b + s < 0 || b - s > far_) continue;
        l.push_back({&t, std::max(b - s, 0.f), b + s});
    }
}
Hit march(V o, V d, float far_, std::vector<Near>& l) {
    near_ray(o, d, far_, l);
    float t = 1e9f;
    for (const Near& n : l) t = std::min(t, n.in);
    for (int i = 0; i < 260 && t < far_; i++) {
        float m = 1e9f; const Thing* w = nullptr;
        const V p = o + d * t;
        for (const Near& n : l) {
            if (t > n.out) continue;
            const float q = t < n.in ? n.in - t + .002f : n.t->d(p);
            if (q < m) m = q, w = t < n.in ? nullptr : n.t;
        }
        if (m > 1e8f) return {};
        if (w && m < .0006f * t * .12f + .0004f) return {t, w};
        t += std::max(m * .8f, .0005f);
    }
    return {};
}
float scene(V p) { float m = 1e9f; for (const Thing& t : s_things) { const float b = len(p - t.at) - t.r; if (b < m) m = std::min(m, b > .4f ? b : t.d(p)); } return m; }
float shade(V p, V d, float soft, std::vector<Near>& l) { // how much of the light arrives
    near_ray(p, d, 40, l);
    float s = 1, t = .02f;
    for (int i = 0; i < 90 && t < 30; i++) {
        float m = 1e9f, to = 1e9f; // to: the nearest ball round a thing, which throws no shadow itself
        for (const Near& n : l) if (t < n.in) to = std::min(to, n.in - t + .01f); else if (t <= n.out) m = std::min(m, n.t->d(p + d * t));
        if (std::min(m, to) > 1e8f) break;
        s = std::min(s, .5f + .5f * m / (soft * t));
        m = std::min(m, to);
        if (s < 0) break;
        t += std::clamp(m, .015f, 1.f);
    }
    s = std::clamp(s, 0.f, 1.f);
    return s * s * (3 - 2 * s);
}
V light(const View& v, V p, V d, const Thing& w, std::vector<Near>& l) {
    const float e = .0012f;
    auto f = [&](float x, float y, float z) { return w.d(p + V{x, y, z}); };
    const V n = unit({f(e, 0, 0) - f(-e, 0, 0), f(0, e, 0) - f(0, -e, 0), f(0, 0, e) - f(0, 0, -e)});
    const Skin s = w.skin(p, n);
    float ao = 0, k = 1;
    for (int i = 1; i <= 5; i++) { const float h = v.ao * .13f * (float)i; ao += (h - std::max(scene(p + n * h), 0.f)) * k; k *= .72f; }
    ao = std::clamp(1 - 1.5f * ao / v.ao, 0.f, 1.f);
    const V key = unit(v.key), fill = unit(v.fill);
    const float a = std::max(dot(n, key), 0.f), sh = a > 0 ? shade(p + n * .01f, key, v.shadow, l) : 0;
    const float up = n.y * .5f + .5f, edge = std::pow(1 - std::max(-dot(n, d), 0.f), 3.f);
    V o = s.c * (v.key_c * (a * sh) + v.fill_c * (std::max(dot(n, fill), 0.f) * (.4f + .6f * ao)) + mix(v.floor_c, v.sky, up) * ao);
    const V half = unit(key - d);
    o = o + v.key_c * (s.gloss * std::pow(std::max(dot(n, half), 0.f), s.hard) * sh);
    const V hf = unit(fill - d);
    o = o + v.fill_c * (s.gloss * .5f * std::pow(std::max(dot(n, hf), 0.f), s.hard) * ao);
    o = o + mix(s.c, V{1, 1, 1}, .3f) * v.sky * (edge * s.rim * 2 * ao);
    return mix(o, s.c, s.glow);
}

void save(const std::string& name, int w, int h, const std::vector<uint8_t>& px) {
    std::vector<uint8_t> raw((size_t)h * (size_t)(w * 3 + 1));
    for (int y = 0; y < h; y++) { // the "average" filter: small files for soft pictures
        uint8_t* r = &raw[(size_t)y * (size_t)(w * 3 + 1)]; *r++ = 3;
        for (int i = 0; i < w * 3; i++) { const int a = i < 3 ? 0 : px[(size_t)(y * w * 3 + i - 3)], b = y ? px[(size_t)((y - 1) * w * 3 + i)] : 0; r[i] = (uint8_t)(px[(size_t)(y * w * 3 + i)] - (a + b) / 2); }
    }
    uLongf n = compressBound((uLong)raw.size());
    std::vector<uint8_t> z(n);
    compress2(z.data(), &n, raw.data(), (uLong)raw.size(), 9);
    FILE* f = fopen(name.c_str(), "wb");
    if (!f) { perror(name.c_str()); exit(1); }
    auto be = [](uint8_t* p, uint32_t q) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(q >> (24 - i * 8)); };
    auto chunk = [&](const char* t, const uint8_t* d, uint32_t k) {
        uint8_t q[8]; be(q, k); std::copy(t, t + 4, q + 4); fwrite(q, 1, 8, f); if (k) fwrite(d, 1, k, f);
        uLong c = crc32(0, q + 4, 4); if (k) c = crc32(c, d, k); be(q, (uint32_t)c); fwrite(q, 1, 4, f);
    };
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ih[13]; be(ih, (uint32_t)w); be(ih + 4, (uint32_t)h); ih[8] = 8; ih[9] = 2; ih[10] = ih[11] = ih[12] = 0;
    chunk("IHDR", ih, 13); chunk("IDAT", z.data(), (uint32_t)n); chunk("IEND", nullptr, 0);
    fclose(f);
    printf("%s %dx%d %lu\n", name.c_str(), w, h, (unsigned long)n);
}

void render(const View& v, const std::string& name, int w, int aa) {
    const int h = w * 350 / 448;
    std::vector<uint8_t> px((size_t)(w * h * 3));
    const V f = unit(v.to - v.eye), r = unit(cross(f, {0, 1, 0})), u = cross(r, f);
    std::atomic<int> next{0};
    auto work = [&] {
        std::vector<Near> l;
        for (int y; (y = next++) < h;)
            for (int x = 0; x < w; x++) {
                V sum;
                for (int i = 0; i < aa * aa; i++) {
                    const float X = ((float)x + ((float)(i % aa) + .5f) / (float)aa) / (float)w * 2 - 1, Y = 1 - ((float)y + ((float)(i / aa) + .5f) / (float)aa) / (float)h * 2;
                    const V d = unit(f + r * (X * v.wide) + u * (Y * v.wide * (float)h / (float)w));
                    const Hit q = march(v.eye, d, 80, l);
                    V c = q.what ? light(v, v.eye + d * q.t, d, *q.what, l) : v.back(X, Y);
                    for (float* k : {&c.x, &c.y, &c.z}) *k = *k <= .6f ? *k : .6f + .4f * (1 - std::exp(-(*k - .6f) / .4f)); // bright parts roll off
                    sum = sum + c;
                }
                sum = sum * (1.f / (float)(aa * aa));
                const float g = (hash(x, y) - .5f) / 255; // no bands in the dark
                const float q[3] = {sum.x, sum.y, sum.z};
                for (int k = 0; k < 3; k++) px[(size_t)((y * w + x) * 3 + k)] = (uint8_t)std::clamp((std::pow(std::max(q[k], 0.f), 1 / 2.2f) + g) * 255 + .5f, 0.f, 255.f);
            }
    };
    std::vector<std::thread> t;
    for (unsigned i = 0; i < std::max(2u, std::thread::hardware_concurrency() * 2 / 3); i++) t.emplace_back(work);
    for (auto& q : t) q.join();
    save(name, w, h, px);
    s_things.clear();
}

// ---------------------------------------------------------------- the story's world: a crowded round land, laid out like the game's own
// Places are given on a plan 1580 x 975 of the picture itself, x right and y down, and found on the ground through the camera.
constexpr float R = 10, WIDE = .345f, PITCH = .66f, AWAY = 26;
const V LOOK{.9f, .75f, 0}, EYE = LOOK + V{0, std::sin(PITCH), std::cos(PITCH)} * AWAY;
float round_(float x, float z) { return std::hypot(x, z < 0 ? z * .6f : z); } // the land is longer to the back
float land_y(float x, float z) { const float r = round_(x, z); return -.005f * r * r - .12f * std::pow(std::max(r - 7.2f, 0.f), 2.f) + rough(x * .5f + 3, z * .5f) * .2f; }
struct P2 { float x, y; };
P2 plan(V p) { // where a point is in the picture
    const V q = p - EYE; const float s = std::sin(PITCH), c = std::cos(PITCH), deep = -q.y * s - q.z * c;
    return {790 + q.x / (deep * WIDE) * 790, 487.5f - (q.y * c - q.z * s) / (deep * WIDE) * 487.5f * 448 / 350};
}
V ray(P2 a) {
    const float X = (a.x - 790) / 790 * WIDE, Y = (487.5f - a.y) / 487.5f * WIDE * 350 / 448, s = std::sin(PITCH), c = std::cos(PITCH);
    return unit({X, Y * c - s, -Y * s - c});
}
V spot(P2 a) { const V d = ray(a); float y = 0; V p; for (int i = 0; i < 60; i++) { p = EYE + d * ((y - EYE.y) / d.y); y = mix(y, std::max(land_y(p.x, p.z), -2.f), .5f); } return p; }
float unit_at(V p) { return dot(p - EYE, unit(LOOK - EYE)) * WIDE / 790; } // how long a step of the plan is there
float high_at(V p, float dy) { return dy * unit_at(p) * (790 / 487.5f * 350 / 448) / std::cos(PITCH); }

float along(P2 p, const std::vector<P2>& l, float tall = 1.5f) { // how far from a line
    float m = 1e9f;
    for (size_t i = 0; i + 1 < l.size(); i++) {
        const float ax = p.x - l[i].x, ay = (p.y - l[i].y) * tall, bx = l[i + 1].x - l[i].x, by = (l[i + 1].y - l[i].y) * tall, t = std::clamp((ax * bx + ay * by) / (bx * bx + by * by), 0.f, 1.f);
        m = std::min(m, std::hypot(ax - bx * t, ay - by * t));
    }
    return m;
}
bool within(P2 p, const std::vector<P2>& l) {
    bool in = false;
    for (size_t i = 0, j = l.size() - 1; i < l.size(); j = i++) if ((l[i].y > p.y) != (l[j].y > p.y) && p.x < (l[j].x - l[i].x) * (p.y - l[i].y) / (l[j].y - l[i].y) + l[i].x) in = !in;
    return in;
}
float spotted(P2 p, float x, float y, float w, float h) { return std::hypot((p.x - x) / w, (p.y - y) / h); } // under 1 inside
std::vector<P2> bent(const std::vector<P2>& l) { // through the same places, without corners
    std::vector<P2> o;
    for (size_t i = 0; i + 1 < l.size(); i++) for (int k = 0; k < 6; k++) {
        const P2 a = l[i ? i - 1 : 0], b = l[i], c = l[i + 1], d = l[std::min(i + 2, l.size() - 1)]; const float t = (float)k / 6;
        auto f = [t](float p, float q, float r, float s) { return q + .5f * t * (r - p + t * (2 * p - 5 * q + 4 * r - s + t * (3 * (q - r) + s - p))); };
        o.push_back({f(a.x, b.x, c.x, d.x), f(a.y, b.y, c.y, d.y)});
    }
    o.push_back(l.back());
    return o;
}
const std::vector<P2> RIVER = bent({{745, 560}, {775, 605}, {850, 640}, {925, 672}, {1010, 690}, {1080, 715}, {1092, 765}, {1140, 800}, {1210, 822}, {1262, 860}, {1275, 960}, {1280, 1150}});
const std::vector<P2> LEFT_RIVER = {{60, 610}, {190, 590}, {260, 570}, {330, 560}, {380, 400}};
float river(P2 a) { return std::min(along(a, RIVER) - (a.y > 640 ? 27.f : 22.f), along(a, LEFT_RIVER) - 20); } // the plan's steps from its bank
V land_colour(V p) {
    P2 a = plan(p); const float q = rough(p.x * .9f, p.z * .9f), f = rough(p.x * 2.3f + 5, p.z * 2.3f);
    const P2 b = a; a.x += q * 46; a.y += q * 30;
    static const std::vector<P2> DESERT = {{-300, 618}, {180, 618}, {600, 612}, {520, 672}, {540, 780}, {470, 860}, {415, 960}, {380, 1500}, {-300, 1500}},
        PARK = {{520, 668}, {610, 612}, {760, 625}, {930, 690}, {1070, 730}, {1110, 820}, {1180, 880}, {1210, 1500}, {380, 1500}, {415, 960}, {470, 860}, {540, 780}};
    if (within(a, DESERT)) {
        if (along(b, {{520, 668}, {540, 780}, {470, 860}, {415, 960}, {395, 1200}}) < 9) return rgb(0x4E9A1E);
        if (a.y > 915) return a.x > 80 ? rgb(0xC23A5C) : rgb(0xEE7E1A);
        if (spotted(a, 150, 690, 80, 62) < 1 || spotted(a, 75, 830, 42, 90) < 1) return rgb(0xEC8C92);
        if (spotted(a, 290, 760, 110, 80) < 1 || spotted(a, 240, 870, 160, 60) < 1) return f > .1f ? rgb(0xFFC04A) : rgb(0xF8A650);
        return f > .14f ? rgb(0xFFE23A) : rgb(0xFFC41C);
    }
    if (within(a, PARK)) {
        static const std::vector<P2> PATHS[] = {{{480, 990}, {505, 925}, {555, 822}, {705, 768}}, {{800, 752}, {905, 812}, {815, 912}}, {{530, 692}, {590, 650}}, {{560, 730}, {600, 775}}, {{840, 742}, {915, 735}}, {{450, 950}, {520, 985}}};
        for (const auto& l : PATHS) if (along(b, l) < 6.5f) return rgb(0x4F8414);
        const float s = spotted(b, 795, 690, 108, 27);
        if (s < 1) return rgb(0xFFF010);
        if (spotted(b, 798, 699, 114, 32) < 1) return rgb(0xE89A10);
        if (spotted(b, 665, 895, 90, 42) < 1) return rgb(0xB88A1C);
        return a.y > 935 && a.x > 880 ? rgb(0x5A8418) : f > .2f ? rgb(0x9CE234) : rgb(0x82CC26);
    }
    if (a.x > 780 && a.y < 455 - std::max(0.f, 900 - a.x)) { // the savanna
        if (spotted(a, 1115, 285, 75, 34) < 1) return rgb(0xF8BC74);
        return a.y > 318 || f > .12f ? rgb(0xDCDC1E) : rgb(0xCC9812);
    }
    if (a.x > 790 && a.y > 400) { // the jungle
        if (round_(p.x, p.z) > 9.f + q * .8f && p.z > -1) return rgb(0x0E3A2A);
        if (spotted(a, 1230, 540, 75, 34) < 1 || spotted(a, 1060, 625, 130, 32) < 1 || spotted(a, 1360, 625, 120, 38) < 1 || spotted(a, 1130, 750, 90, 40) < 1 || spotted(a, 1240, 480, 90, 26) < 1) return rgb(0x4CC41E);
        return f > .16f ? rgb(0x2E9A34) : rgb(0x1F8430);
    }
    if (a.x < 170 && a.y < 390) return rgb(0xF6F8FF);
    if (a.x < 240) return f > 0 ? rgb(0x3A8A22) : rgb(0x2C6A1C);
    return a.y < 560 ? rgb(0x4A4CA8) : rgb(0xF0A08C);
}
void tree(P2 a, float w = 44, uint32_t leaf = 0x46BE2C) { // a heap of glossy balls with red fruit round its foot; w: its width on the plan
    const V o = spot(a); const float k = w * 1.3f * unit_at(o), s = hash((int)a.x, (int)a.y) * 6;
    put(o + V{0, .45f * k, 0}, .98f * k, [=](V p) {
        const V q = turn_y(p - o, s) * (1 / k);
        float d = ball(q - V{0, .62f, 0}, .36f);
        for (int i = 0; i < 5; i++) d = join(d, ball(q - V{.36f * std::cos(i * 1.257f), .34f + .06f * (float)(i % 2), .36f * std::sin(i * 1.257f)}, .28f), .05f);
        return d * k * .95f;
    }, [=](V p, V n) { const float h = (p.y - o.y) / k; return Skin{mix(rgb(leaf) * .3f, rgb(leaf) * 1.25f, step(-.1f, .9f, h * .7f + n.y * .3f)), .9f, 34}; });
    for (int i = 0; i < 4; i++) {
        const float t = s + (float)i * 1.3f; V c{o.x + .56f * k * std::cos(t), 0, o.z + .4f * k + .2f * k * std::sin(t)}; c.y = land_y(c.x, c.z) + .02f * k;
        if (round_(c.x, c.z) < R - .1f) put(c, .2f * k, [=](V p) { return ball(p - c, .11f * k); }, plain(i % 3 ? 0xF04A14 : 0xFF9A1A, .6f, 30));
    }
}
void wood(P2 from, P2 to, int n, float w) { for (int i = 0; i < n; i++) { const float t = n > 1 ? (float)i / (float)(n - 1) : 0; tree({mix(from.x, to.x, t), mix(from.y, to.y, t) + (i % 2 ? 10.f : -4.f)}, w * (.9f + .25f * hash(i, (int)from.x))); } }
void heart(P2 a, float w) { // the desert's trees: two round heads on a pointed foot
    const V o = spot(a); const float k = w * unit_at(o);
    put(o + V{0, .55f * k, 0}, 1.1f * k, [=](V p) {
        const V q = (p - o) * (1 / k); float d = 9;
        for (float m : {-1.f, 1.f}) { d = join(d, rod(q, {0, .05f, 0}, {m * .3f, .72f, 0}, .13f, .3f), .05f); d = join(d, ball(q - V{m * .46f, .86f, .08f}, .22f), .05f); d = join(d, ball(q - V{m * .2f, .98f, .05f}, .2f), .05f); }
        return d * k * .9f;
    }, [=](V p, V) { return Skin{mix(rgb(0x0E3A16), rgb(0x3CBA38), step(.1f, 1.05f, (p.y - o.y) / k)), .9f, 34}; });
}
float knobs(V p) { // 0 between round knobs, 1 on top of one
    const int X = (int)std::floor(p.x), Y = (int)std::floor(p.y), Z = (int)std::floor(p.z); float m = 9;
    for (int i = -1; i < 2; i++) for (int j = -1; j < 2; j++) for (int k = -1; k < 2; k++) {
        const int x = X + i, y = Y + j, z = Z + k, h = z * 57 + y * 131;
        const V c{(float)x + .15f + .7f * hash(x, h), (float)y + .15f + .7f * hash(x + 91, h), (float)z + .15f + .7f * hash(x + 37, h + 5)}, q = p - c;
        m = std::min(m, dot(q, q));
    }
    return std::sqrt(std::max(1 - m, 0.f));
}
void crag(P2 a, float w, float dy) { // a cliff grown over with autumn leaves, flat on top
    w *= 1.02f; dy *= .72f;
    const V o = spot(a); const float k = w * unit_at(o), tall = high_at(o, dy), s = hash((int)a.x, (int)a.y) * 6, fine = 5.6f;
    put(o + V{0, tall * .5f, 0}, std::hypot(k * 1.2f, tall * .5f) + .2f, [=](V p) {
        const V q = turn_y(p - o, s); const float h = std::clamp(q.y / tall, 0.f, 1.f);
        const float d = box(q - V{0, tall * .5f, 0}, {k * (.9f - .22f * h), tall * .5f, k * (.76f - .18f * h)}, std::min(k, tall) * .35f);
        return d > .3f ? d - .2f : (d - .2f * knobs(q * fine) + .06f) * .6f;
    }, [=](V p, V n) { const V q = turn_y(p - o, s); const float t = knobs(q * fine); return Skin{mix(rgb(0x9C1804), mix(rgb(0xF03404), rgb(0xFF7410), std::clamp(.3f + .5f * n.y + rough(p.x * 2 + 9, p.z * 2 + p.y * 2) * 1.2f, 0.f, 1.f)), step(.45f, .9f, t)), .35f, 22}; });
}
struct Rock { uint32_t lit, mid, dark, cap; float line; };
constexpr Rock GREEN{0x4CC8A0, 0x1C7468, 0x1E2C80, 0x34C022, .56f}, SNOW{0x8C86D8, 0x3444B4, 0x1C2A90, 0xE6DEFC, .42f}, PINK{0xD884C8, 0xA850A8, 0x5A3498, 0xDC90CC, .8f};
void peak(P2 a, float w, float dy, const Rock& c) { // a tall dome: its cap runs down it in tongues; turning from the light it goes from pale to deep blue
    const V o = spot(a) - V{0, .15f, 0}; const float k = w * unit_at(o), tall = high_at(o, dy) + .15f, s = hash((int)a.x, (int)a.y) * 6;
    put(o + V{0, tall * .5f, 0}, std::hypot(tall * .5f, k) + .2f, [=](V p) {
        const V q = p - o; const float h = std::clamp(q.y / tall, 0.f, 1.f), t = std::atan2(q.z, q.x);
        const float r = k * std::pow(std::max(1 - std::pow(h, 2.6f), 0.f), .5f) * (1 - .12f * h) * (1 + .02f * std::sin(t * 5 + s));
        return std::max((std::hypot(q.x, q.z) - r) * .5f, q.y - tall);
    }, [=](V p, V n) {
        const V q = p - o; const float h = q.y / tall, t = std::atan2(q.z, q.x), side = n.x * .85f - n.z * .1f;
        const float edge = c.line + .13f * std::sin(t * 5 + s) + .06f * std::sin(t * 9 + s * 2);
        const V b = side < 0 ? mix(rgb(c.mid), rgb(c.lit), step(0, -.75f, side)) : mix(rgb(c.mid), rgb(c.dark), step(0, .65f, side));
        return Skin{mix(b, rgb(c.cap), step(-.015f, .015f, h - edge)), .55f, 26};
    });
}
void volcano(P2 a, float w, float dy) {
    const V o = spot(a) - V{0, .15f, 0}; const float k = w * unit_at(o), T = high_at(o, dy) + .15f;
    put(o + V{0, T * .5f, 0}, std::hypot(T * .5f, k) + .3f, [=](V p) {
        const V q = p - o; const float h = std::clamp(q.y / T, 0.f, 1.f), t = std::atan2(q.z, q.x);
        const float r = k * (1 - .58f * std::pow(h, 1.25f)) * (1 + .05f * std::sin(t * 6 + 1) + .025f * std::sin(t * 11));
        return cut(std::max((std::hypot(q.x, q.z) - r) * .5f, q.y - T), egg(q - V{0, T, 0}, {k * .3f, k * .34f, k * .3f}), .1f);
    }, [=](V p, V n) {
        const V q = p - o; const float h = q.y / T, t = std::atan2(q.z, q.x), e = std::hypot(q.x, q.z);
        if ((e < k * .33f && h > .7f) || (std::cos((t - 1.6f) * 2 + .5f * std::sin(q.y * 3)) > .9f && h > .62f)) return Skin{mix(rgb(0xF0501A), rgb(0xFFB050), step(.6f, 1, h)), .4f, 24, .45f};
        return Skin{mix(mix(rgb(0x6A3AA0), rgb(0xC060B4), step(.05f, .6f, h)), rgb(0xEAA0DC), step(.1f, .9f, -n.x) * h), .4f, 24};
    });
    const V m = o + V{0, T, 0}; const float u = unit_at(m), g = high_at(m, 1);
    const V way[] = {m - V{0, .15f, 0}, m + V{u * 4, g * 22, 0}, m + V{u * -52, g * 42, 0}, m + V{u * -30, g * 66, 0}, m + V{u * 62, g * 118, 0}, m + V{u * 100, g * 134, 0}};
    put(m + V{u * 20, g * 65, 0}, g * 110, [=](V p) { float d = 9; for (int i = 0; i < 5; i++) d = join(d, rod(p, way[i], way[i + 1], u * (12 - (float)i * .6f), u * (11.4f - (float)i * .6f)), u * 12); return d * .9f; },
        [=](V p, V) { return Skin{mix(rgb(0xFF9A78), rgb(0xE8D0D4), step(m.y + g * 15, m.y + g * 120, p.y)), .1f, 8, .25f}; });
}
void tower(P2 a, float w, float dy, uint32_t c, uint32_t foot = 0xC8205A) { // a round house: ribbed walls, a yellow roof
    const V o = spot(a); const float k = w * unit_at(o), tall = high_at(o, dy);
    put(o + V{0, tall * .5f, 0}, std::hypot(tall * .5f, k * 1.7f) + .1f, [=](V p) {
        const V q = p - o; const float t = std::atan2(q.z, q.x);
        return std::min({(drum(q - V{0, tall * .5f, 0}, k * (1 + .035f * std::cos(t * 12)), tall * .5f, .03f)) * .85f, drum(q - V{0, tall * .97f, 0}, k * 1.1f, k * .12f, .03f), drum(q - V{0, .03f, 0}, k * 1.6f, k * .16f, .03f)});
    }, [=](V p, V) {
        const V q = p - o; const float t = std::atan2(q.z, q.x);
        if (q.y > tall * .97f - k * .14f) return Skin{rgb(0xFFEA10), .4f, 30};
        if (q.y < k * .2f) return Skin{rgb(foot), .3f, 30};
        const float rib = std::cos(t * 12), u = std::fmod(q.y / k * 1.5f + 10, 1.f);
        if (rib > .45f && u > .35f && u < .78f) return Skin{rgb(0xFFF2C0), .8f, 40, .25f};
        return Skin{rgb(c) * (rib > .1f ? 1.f : .6f), .6f, 36};
    });
}
View world() {
    put({0, -1.6f, -3.4f}, 14.5f, [](V p) { // the land, rounded in below
        const float r = round_(p.x, p.z), top = land_y(p.x, p.z);
        const float up = p.y - top < .3f ? p.y - top + .15f * step(4, -8, river(plan({p.x, top, p.z}))) : p.y - top;
        const float under = std::hypot(std::max(r - 4.5f, 0.f) / 5.6f, std::max(-p.y - 2.4f, 0.f) / 2.2f) - 1;
        return std::max({up * .7f, (r - R) * .9f, under * 1.6f, -p.y - 4.2f});
    }, [](V p, V n) {
        if (n.y > .4f && round_(p.x, p.z) < R - .02f) {
            const P2 a = plan(p); const float w = river(a);
            if (w < -3) return Skin{mix(rgb(0x2C58CC), rgb(0x9AC4FF), step(.0f, .35f, rough(p.x * 3, p.z * 3))), .9f, 50};
            if (w < 5) return Skin{rgb(0xDCE4FF), .3f, 20};
            return Skin{land_colour(p), .22f, 18};
        }
        return Skin{mix(rgb(0x0C3426), rgb(0x4C8C4A), step(-2.6f, -1, p.y)), .3f, 20};
    });
    // the snow, the far mountains and the volcano
    for (const auto& [a, w, h] : std::vector<std::tuple<P2, float, float>>{{{125, 262}, 50, 110}, {{235, 265}, 54, 108}, {{330, 262}, 46, 112}, {{410, 262}, 46, 107}, {{640, 262}, 46, 101}, {{742, 262}, 58, 126}, {{895, 258}, 48, 107}, {{205, 335}, 46, 84}, {{350, 330}, 52, 115}, {{690, 330}, 50, 122}, {{808, 320}, 56, 126}}) peak(a, w, h, SNOW);
    for (const auto& [a, w, h] : std::vector<std::tuple<P2, float, float>>{{{70, 215}, 44, 90}, {{180, 205}, 46, 92}, {{285, 205}, 46, 90}, {{375, 205}, 44, 88}, {{455, 200}, 46, 86}, {{600, 195}, 48, 90}, {{690, 190}, 48, 86}, {{805, 195}, 52, 92}, {{860, 205}, 44, 84}}) peak(a, w, h, SNOW);
    volcano({530, 330}, 118, 138); peak({372, 385}, 84, 132, PINK);
    for (const auto& [a, w, h] : std::vector<std::tuple<P2, float, float>>{{{20, 330}, 78, 120}, {{-30, 360}, 80, 120}, {{85, 350}, 56, 80}}) peak(a, w, h, {0xFFFFFF, 0xF0F2FF, 0xB8C0F0, 0xFFFFFF, .3f});
    // the green hills, back to front
    for (const auto& [a, w, h] : std::vector<std::tuple<P2, float, float>>{{{535, 440}, 74, 165}, {{782, 400}, 88, 160}, {{605, 440}, 76, 125}, {{120, 440}, 52, 105}, {{270, 470}, 92, 142}, {{845, 455}, 76, 115}, {{745, 490}, 100, 152}, {{170, 520}, 58, 150}, {{478, 625}, 132, 250}}) peak(a, w, h, GREEN);
    // orange crags, with the falls between them
    crag({258, 340}, 34, 92); crag({625, 345}, 36, 98);
    crag({215, 575}, 48, 155); crag({308, 612}, 54, 170); crag({655, 585}, 58, 118); crag({712, 625}, 54, 105); crag({806, 600}, 44, 158);
    crag({228, 665}, 62, 34); crag({330, 655}, 58, 24); crag({425, 668}, 60, 34); crag({432, 850}, 34, 40);
    crag({1335, 800}, 58, 62); crag({1160, 940}, 62, 110); crag({1358, 925}, 46, 110); crag({1125, 985}, 40, 50);
    auto fall = [](P2 a, float w, float dy) { // water coming down
        const V o = spot(a); const float k = w * unit_at(o), tall = high_at(o, dy);
        put(o + V{0, tall * .5f, 0}, std::hypot(tall * .5f, k * 1.3f) + .1f, [=](V p) { const V q = p - o; return (box(q - V{0, tall * .5f, 0}, {k, tall * .5f, k * .8f}, k * .6f) - .02f * std::sin(q.x / k * 7)) * .8f; },
            [=](V p, V) { const V q = p - o; return Skin{mix(mix(rgb(0x2E62CC), rgb(0x9CC0F8), step(-.5f, .8f, std::sin(q.x / k * 7))), rgb(0xF4F8FF), step(.72f, .9f, q.y / tall)), .8f, 40, .1f}; });
    };
    fall({762, 632}, 25, 104); fall({260, 606}, 18, 104);
    // woods
    wood({955, 178}, {1060, 158}, 4, 62); wood({1090, 180}, {1180, 212}, 3, 58); wood({880, 268}, {960, 272}, 3, 58); wood({1215, 246}, {1320, 262}, 3, 62); wood({1285, 306}, {1340, 318}, 2, 54);
    wood({1040, 385}, {1360, 400}, 8, 56); wood({960, 418}, {1010, 440}, 2, 54); wood({870, 482}, {950, 470}, 3, 52); wood({1375, 362}, {1500, 384}, 4, 56);
    wood({1420, 580}, {1530, 520}, 4, 54); wood({1280, 620}, {1370, 645}, 3, 50); tree({938, 612}, 54); wood({955, 700}, {1035, 728}, 3, 50); tree({1238, 758}, 56); wood({985, 905}, {1070, 885}, 3, 54);
    tree({615, 638}, 62); wood({590, 868}, {770, 842}, 5, 56); wood({635, 892}, {720, 886}, 3, 52);
    wood({15, 470}, {95, 490}, 3, 62); wood({10, 560}, {40, 570}, 2, 58); tree({38, 648}, 66); tree({105, 415}, 50); tree({30, 400}, 56, 0x1E6E28); tree({20, 735}, 60);
    heart({135, 890}, 92); heart({318, 945}, 92);
    // the towns
    tower({1070, 630}, 40, 118, 0xD8568E); tower({1352, 525}, 32, 100, 0x5A3CA8, 0x8A2A70); tower({1425, 548}, 38, 92, 0xE0709C); tower({1462, 450}, 42, 85, 0xF0461E, 0xD04A90);
    { const V o = spot({1118, 808}); const float k = 52 * unit_at(o); // the bridge
      put(o, 1.7f * k, [=](V p) { const V q = turn_y(p - o, -.75f) * (1 / k); const float arc = std::fabs(std::hypot(q.x, q.y + .7f) - 1.05f) - .12f; return std::max({arc, std::fabs(q.z) - .42f, -q.y - .3f}) * k * .8f; }, [=](V p, V) { return Skin{mix(rgb(0xE88AB0), rgb(0xFFFFFF), step(.1f, .3f, (p.y - o.y) / k)), .4f, 30}; }); }
    { const V o = spot({955, 812}); const float k = 44 * unit_at(o); // a tent of the park, white and orange
      put(o + V{0, .4f * k, 0}, 1.1f * k, [=](V p) { return egg(p - o - V{0, .25f * k, 0}, {.8f * k, .75f * k, .8f * k}) * .9f; }, [=](V p, V) { const V q = p - o; return Skin{std::sin(std::atan2(q.z, q.x) * 4 + .6f) > 0 ? rgb(0xFFFFFF) : rgb(0xFF9A14), .6f, 34}; }); }
    { const V o = spot({770, 890}); const float k = 26 * unit_at(o); put(o, 1.5f * k, [=](V p) { return box(turn_y(p - o, .5f) - V{0, .4f * k, 0}, {k, .5f * k, .6f * k}, .2f * k); }, [=](V p, V n) { return Skin{n.y > .6f ? rgb(0xE83A1C) : p.y > o.y ? rgb(0x3A48C0) : rgb(0x202860), .5f, 30}; }); }
    { const V o = spot({1222, 505}); const float k = 34 * unit_at(o); put(o, 1.7f * k, [=](V p) { const V q = p - o; return std::max(q.y * .6f + std::max(std::fabs(q.x), std::fabs(q.z)) * .8f - .85f * k, -q.y) * .9f; }, plain(0xF0C020, .3f, 24)); }
    View v;
    v.eye = EYE; v.to = LOOK; v.wide = WIDE;
    v.key = {-.75f, 1.0f, .55f}; v.key_c = V{1, .97f, .9f} * 1.2f; v.fill = {.7f, .3f, .7f}; v.fill_c = V{.5f, .6f, 1} * .3f;
    v.sky = V{.75f, .85f, 1} * .42f; v.floor_c = V{.45f, .4f, .5f} * .3f; v.shadow = .09f; v.ao = .55f;
    v.back = [](float, float) { return V{0, 0, 0}; };
    return v;
}

// ---------------------------------------------------------------- the buddies
struct Buddy { V at; float turn, lean, nod; uint32_t coat, visor; bool angry; float look; }; // turn: to its left or right; lean: sideways; nod: forwards
V own(const Buddy& b, V p) { return turn_y(turn_x(turn_z(p - b.at, b.lean), b.nod), b.turn); }
void buddy(const Buddy& b) { // 1 wide each way, from -1.3 to 1.35; it looks along z
    auto round_ = [](V q, float r, float lo, float hi) { return std::max(std::hypot(q.x, q.z) - r, std::max(q.y - hi, lo - q.y)); };
    put(b.at, 2.0f, [=](V p) { // the helmet: a dome, open before the face
        const V q = own(b, p);
        const float dome = q.y > .25f ? egg(q - V{0, .25f, 0}, {1.06f, 1.1f, 1.06f}) : std::max(std::hypot(q.x, q.z) - 1.06f, -.62f - q.y);
        const float a = std::atan2(q.x, q.z), hole = std::max({std::fabs(q.y + .13f) - .37f, (std::fabs(a) - 1.02f) * .9f, -q.z});
        return cut(dome, hole - .03f, .05f) * .9f;
    }, [=](V p, V) { const V q = own(b, p); (void)q; return Skin{rgb(b.coat), .55f, 38, 0, .5f}; });
    put(b.at, 1.6f, [=](V p) { return round_(own(b, p), .97f, -1.0f, .6f) * .95f; }, [=](V p, V) { // the face under it
        const V q = own(b, p); const float a = std::atan2(q.x, q.z);
        for (float m : {-1.f, 1.f}) { // the eyes of the game's HD buddies, in their drawing's units: an upright oval with a wedge out of its left side
            const float x = (a - b.look - m * .3f) * 290, y = (-.13f - q.y) * 300, X = 45, Y = 80; // y goes down
            const float lid = -Y + 2 * Y * .30f - .52f * m * x; // an angry one is cut by its brow
            const bool oval = std::hypot(x, std::max(std::fabs(y) - (Y - X), 0.f)) < X;
            const float ax = x - X * .14f, ay = y - Y * .10f;
            const bool wedge = ax < 0 && ay < 0 && ay > ax * (1.56f * Y) / (2.34f * X);
            const bool brow = b.angry && std::fabs(x) < X * 1.22f && std::fabs(y - lid) < 8.5f;
            if (brow || (oval && !wedge && (!b.angry || y > lid))) return Skin{rgb(0x101214), .25f, 40, 0, .1f};
        }
        return Skin{rgb(b.visor), .35f, 30};
    });
    put(b.at, 1.8f, [=](V p) { const V q = own(b, p); return drum(q - V{0, -.92f, 0}, 1.0f, .36f, .09f); }, [=](V p, V) { const V q = own(b, p); return Skin{q.y < -1.02f ? rgb(0x202024) : rgb(b.coat) * .62f, .35f, 28, 0, .4f}; });
    put(b.at, 2.0f, [=](V p) { // the strap down one side, and a pouch
        const V q = turn_y(own(b, p), -.62f); return box(q - V{0, -.94f, .97f}, {.15f, .33f, .1f}, .05f);
    }, plain(0x18181C, .5f, 40));
    put(b.at, 2.0f, [=](V p) { const V q = turn_y(own(b, p), .42f); return box(q - V{0, -1.03f, 1.0f}, {.23f, .15f, .12f}, .06f); }, plain(0xE8BC2A, .45f, 34));
}
// a glove: a palm, the fingers together, bent, and a thumb. In its own axes the fingers go up and bend to z, the thumb is at +x
void glove(V at, float k, float ax, float ay, float az, float m) {
    put(at, 1.35f * k, [=](V p) {
        V q = turn_y(turn_x(turn_z(p - at, az), ax), ay) * (1 / k); q.x *= m;
        float d = join(egg(q - V{0, -.05f, 0}, {.48f, .5f, .37f}), ball(q - V{.04f, -.42f, -.02f}, .26f), .3f);
        d = join(d, rod(q, {-.08f, .2f, .02f}, {-.1f, .62f, .14f}, .37f, .34f), .2f);
        d = join(d, rod(q, {-.1f, .62f, .14f}, {-.02f, .82f, .42f}, .34f, .27f), .16f);
        d = join(d, rod(q, {.3f, -.12f, .08f}, {.68f, .16f, .26f}, .22f, .19f), .14f);
        return d * k * .9f;
    }, [](V, V) { return Skin{rgb(0xF4F4F8), .45f, 26, 0, .5f}; });
}
View options() {
    buddy({{-1.0f, .02f, .55f}, -.46f, .05f, .03f, 0xC0642E, 0xF2F2F4, false, -.12f});
    glove({-2.36f, -.24f, 1.0f}, .6f, .5f, .3f, 1.0f, -1);
    glove({.4f, -.32f, 1.5f}, .78f, .3f, -.55f, .1f, 1);
    buddy({{1.86f, .42f, -1.15f}, -.16f, -.2f, .16f, 0x2E72D4, 0xDCE2EE, true, 0});
    glove({1.02f, 1.38f, -.55f}, .88f, .35f, 0, 1.0f, 1);
    glove({2.82f, 1.6f, -.55f}, .84f, .35f, 0, -1.12f, -1);
    View v;
    v.eye = {.05f, 1.05f, 10.5f}; v.to = {.16f, -.22f, 0}; v.wide = .318f;
    v.key = {-.5f, .95f, .85f}; v.key_c = V{1, .95f, .9f} * 1.05f; v.fill = {.9f, .1f, .35f}; v.fill_c = V{1, .5f, .85f} * .28f;
    v.sky = V{.95f, .78f, .95f} * .4f; v.floor_c = V{.5f, .2f, .5f} * .3f; v.shadow = .12f; v.ao = .55f;
    v.back = [](float x, float y) { const float d = std::hypot(x + .1f, (y - .35f) * .9f); return mix(mix(rgb(0xE0509C), rgb(0x7A2A7E), step(0, 1.1f, d)), rgb(0x160A22), step(.1f, -.95f, y)); };
    return v;
}
View control() {
    buddy({{0, .62f, -1.6f}, 0, 0, .06f, 0xC42A1C, 0xE8EBF2, true, 0});
    const float tilt = -.42f; // the pad's face looks up a little
    auto pad = [=](V p) { return turn_x(p - V{0, -.62f, 1.1f}, -tilt); }; // its own axes: x across, y up the face, z out of it
    auto face = [](V q) { // the body and its two round ends
        float d = box(q - V{0, .02f, 0}, {1.15f, .52f, .24f}, .16f);
        for (float m : {-1.f, 1.f}) {
            const V e = turn_x(q - V{m * 1.3f, .04f, .02f}, 1.5708f);
            d = join(d, drum(e, .74f, .28f, .17f), .12f);
            d = join(d, rod(q, {m * 1.62f, -.2f, -.04f}, {m * 1.86f, -1.12f, -.1f}, .4f, .32f), .3f); // the grip
        }
        return d;
    };
    static const V KEYS[4] = {{0, .27f, 0}, {.27f, 0, 0}, {0, -.27f, 0}, {-.27f, 0, 0}};
    put({0, -.62f, 1.1f}, 2.9f, [=](V p) {
        const V q = pad(p);
        float d = face(q);
        for (float m : {-1.f, 1.f}) { d = cut(d, drum(turn_x(q - V{m * 1.3f, .04f, .36f}, 1.5708f), .56f, .1f, .03f), .05f); d = join(d, drum(turn_x(q - V{m * .56f, -.52f, .04f}, 1.5708f), .4f, .26f, .1f), .1f); }
        return d * .85f;
    }, plain(0xA9ADB8, .5f, 36));
    for (float m : {-1.f, 1.f}) {
        put({0, -.62f, 1.1f}, 2.9f, [=](V p) { const V q = pad(p); return box(q - V{m * 1.3f, .8f, -.08f}, {.46f, .18f, .2f}, .12f); }, plain(0x6C707C, .5f, 40)); // shoulder keys
        put({0, -.62f, 1.1f}, 2.9f, [=](V p) { // a stick
            const V q = pad(p) - V{m * .56f, -.52f, .3f}; const V e = turn_x(q, 1.5708f);
            return std::min(cut(drum(e - V{0, -.22f, 0}, .27f, .085f, .06f), egg(q - V{0, 0, .37f}, {.2f, .2f, .1f}), .04f), drum(e - V{0, -.06f, 0}, .13f, .14f, .03f));
        }, plain(0x34363E, .4f, 30));
    }
    for (int i = 0; i < 4; i++) {
        const V k = KEYS[i];
        put({0, -.62f, 1.1f}, 2.9f, [=](V p) { const V q = pad(p) - V{-1.3f, .04f, .27f} - k * .92f; return k.x ? box(q, {.15f, .095f, .09f}, .04f) : box(q, {.095f, .15f, .09f}, .04f); }, plain(0x3A3C46, .5f, 40));
        static const uint32_t C[4] = {0x2FA84C, 0xD8362C, 0x3A78D8, 0xE070A8};
        put({0, -.62f, 1.1f}, 2.9f, [=](V p) { return drum(turn_x(pad(p) - V{1.3f, .04f, .29f} - k, 1.5708f), .135f, .09f, .05f); }, plain(C[i], .8f, 60));
    }
    for (float m : {-1.f, 1.f}) put({0, -.62f, 1.1f}, 2.9f, [=](V p) { return box(pad(p) - V{m * .2f, .1f, .25f}, {.1f, .05f, .04f}, .02f); }, plain(0x3A3C46, .4f, 30));
    View v;
    v.eye = {0, 1.0f, 11}; v.to = {0, -.3f, 0}; v.wide = .29f;
    v.key = {-.45f, 1, .7f}; v.key_c = V{1, .95f, .9f} * 1.0f; v.fill = {.9f, .15f, .2f}; v.fill_c = V{1, .42f, .3f} * .4f;
    v.sky = V{.8f, .85f, 1} * .3f; v.floor_c = V{.5f, .3f, .3f} * .2f; v.shadow = .12f; v.ao = .5f;
    v.back = [](float x, float y) { const float d = std::hypot(x, (y - .25f) * .9f); return mix(rgb(0x6A1A14), rgb(0x08060A), step(.1f, 1.1f, d)); };
    return v;
}
} // namespace

int main(int n, char** a) {
    const std::string to = n > 1 ? a[1] : "hd";
    const int w = n > 2 ? atoi(a[2]) : 1152, aa = n > 3 ? atoi(a[3]) : 3;
    const std::string only = n > 4 ? a[4] : "012";
    if (only.find('0') != only.npos) { const View v = world(); render(v, to + "/menu-single.png", w, aa); }
    if (only.find('1') != only.npos) { const View v = options(); render(v, to + "/menu-options.png", w, aa); }
    if (only.find('2') != only.npos) { const View v = control(); render(v, to + "/menu-control.png", w, aa); }
}
