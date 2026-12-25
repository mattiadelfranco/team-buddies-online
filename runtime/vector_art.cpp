// vector_art.cpp - the HD HUD's drawings (hud_hd.cpp) at the window's own resolution, whatever it is: shapes written as
// SVG paths, flattened to short lines at the size they are drawn at. A pixel's colour comes from its distance to the
// nearest line and from being inside or not (even-odd), so fills and outlines have edges one pixel soft and joints are
// round. Drawing on the CPU: callers keep what they made until it changes. Nothing emulated is read or written.
#include "vector_art.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <tuple>

namespace {

struct Pt { float x, y; };
struct Seg { Pt a, b; bool edge; }; // edge: drawn (false: only closes an open shape for its fill)

// std::lround of a value that is not negative, without the call: these are made for every pixel of a window
inline int nearest(float v) {
    const int k = (int)v;
    return v - (float)k >= 0.5f ? k + 1 : k;
}

inline u32 solid(u32 rgb) { return 0xFF000000u | (rgb & 255) << 16 | (rgb & 0xFF00) | (rgb >> 16 & 255); } // what blend() leaves where a is 1

inline void blend(VecPic& p, int x, int y, u32 rgb, float a) {
    if (a <= 0 || x < 0 || y < 0 || x >= p.w || y >= p.h) return;
    u32& o = p.px[(size_t)y * p.w + x];
    if (a >= 1) { o = solid(rgb); return; } // most of a shape: nothing of what was there is left
    const float c[4] = {(float)(rgb >> 16 & 255) * a, (float)(rgb >> 8 & 255) * a, (float)(rgb & 255) * a, 255 * a};
    u32 r = 0;
    for (int i = 0; i < 4; i++) r |= (u32)std::clamp(nearest(c[i] + (o >> (8 * i) & 255) * (1 - a)), 0, 255) << (8 * i);
    o = r;
}

// the path as line segments in pixels
struct Flat {
    std::vector<Seg> seg;
    Pt cur{}, start{};
    float ca, sa;
    VecAt at;
    bool open = false;
    explicit Flat(const VecAt& t) : ca(std::cos(t.turn * 0.01745329f)), sa(std::sin(t.turn * 0.01745329f)), at(t) {}
    Pt out(Pt q) const { return {at.x + at.k * (q.x * ca - q.y * sa), at.y + at.k * (q.x * sa + q.y * ca)}; }
    void line(Pt q) { seg.push_back({out(cur), out(q), true}); cur = q; }
    int steps(float len) const { return std::clamp((int)std::ceil(std::sqrt(len * at.k) * 1.6f), 2, 96); }
    void cubic(Pt b, Pt c, Pt d) {
        const Pt a = cur;
        const int n = steps(std::hypot(b.x - a.x, b.y - a.y) + std::hypot(c.x - b.x, c.y - b.y) + std::hypot(d.x - c.x, d.y - c.y));
        for (int i = 1; i <= n; i++) {
            const float t = (float)i / n, s = 1 - t, w0 = s * s * s, w1 = 3 * s * s * t, w2 = 3 * s * t * t, w3 = t * t * t;
            line({w0 * a.x + w1 * b.x + w2 * c.x + w3 * d.x, w0 * a.y + w1 * b.y + w2 * c.y + w3 * d.y});
        }
    }
    void quad(Pt b, Pt c) {
        const Pt a = cur;
        cubic({a.x + (b.x - a.x) * 2 / 3, a.y + (b.y - a.y) * 2 / 3}, {c.x + (b.x - c.x) * 2 / 3, c.y + (b.y - c.y) * 2 / 3}, c);
    }
    // an arc of an unturned ellipse, as SVG has it
    void arc(float rx, float ry, bool large, bool sweep, Pt e) {
        const Pt s = cur;
        rx = std::fabs(rx); ry = std::fabs(ry);
        if (rx < 1e-4f || ry < 1e-4f) { line(e); return; }
        const float hx = (s.x - e.x) / 2, hy = (s.y - e.y) / 2, over = hx * hx / (rx * rx) + hy * hy / (ry * ry);
        if (over > 1) { rx *= std::sqrt(over); ry *= std::sqrt(over); }
        const float den = rx * rx * hy * hy + ry * ry * hx * hx;
        float q = den > 0 ? std::sqrt(std::max(0.f, (rx * rx * ry * ry - den) / den)) : 0;
        if (large == sweep) q = -q;
        const float ux = q * rx * hy / ry, uy = -q * ry * hx / rx, cx = ux + (s.x + e.x) / 2, cy = uy + (s.y + e.y) / 2;
        const float t0 = std::atan2((s.y - cy) / ry, (s.x - cx) / rx);
        float dt = std::atan2((e.y - cy) / ry, (e.x - cx) / rx) - t0;
        if (sweep && dt < 0) dt += 6.2831853f;
        if (!sweep && dt > 0) dt -= 6.2831853f;
        const int n = steps(std::max(rx, ry) * std::fabs(dt));
        for (int i = 1; i < n; i++) line({cx + rx * std::cos(t0 + dt * i / n), cy + ry * std::sin(t0 + dt * i / n)});
        line(e);
    }
    void close(bool drawn) {
        if (open && (cur.x != start.x || cur.y != start.y)) seg.push_back({out(cur), out(start), drawn});
        cur = start;
    }
    void parse(const char* d) {
        char cmd = 0;
        auto skip = [&] { while (*d == ' ' || *d == ',' || *d == '\n') d++; };
        auto num = [&] { skip(); char* e; const float v = std::strtof(d, &e); d = e == d ? d + (*d != 0) : e; return v; };
        auto flag = [&] { skip(); return *d ? *d++ == '1' : false; };
        for (;;) {
            skip();
            if (!*d) break;
            if (isalpha((unsigned char)*d)) cmd = *d++;
            else if (!cmd) break;
            const bool rel = islower((unsigned char)cmd) != 0;
            const Pt o = rel ? cur : Pt{0, 0};
            auto pt = [&] { const float x = num(), y = num(); return Pt{o.x + x, o.y + y}; };
            switch (toupper((unsigned char)cmd)) {
            case 'M': close(false); cur = start = pt(); open = true; cmd = rel ? 'l' : 'L'; break;
            case 'L': line(pt()); break;
            case 'H': line({o.x + num(), cur.y}); break;
            case 'V': line({cur.x, o.y + num()}); break;
            case 'Q': { const Pt b = pt(), c = pt(); quad(b, c); break; }
            case 'C': { const Pt b = pt(), c = pt(), e = pt(); cubic(b, c, e); break; }
            case 'A': { const float rx = num(), ry = num(); num(); const bool l = flag(), s = flag(); arc(rx, ry, l, s, pt()); break; }
            case 'Z': close(true); break; // the subpath's end; another command goes on from its start
            default: return;
            }
        }
        close(false);
    }
};

struct Area { int x0, y0, w, h; std::vector<float> dist, line; std::vector<u8> in; }; // dist to any segment, line to a drawn one

// distances up to `reach` pixels from the segments, and what is inside
bool measure(const VecPic& p, const std::vector<Seg>& seg, float reach, const VecClip& clip, Area& m) {
    if (seg.empty()) return false;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (const Seg& s : seg)
        for (const Pt& q : {s.a, s.b}) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
    y0 = std::max(y0 - reach, clip.y0); y1 = std::min(y1 + reach, clip.y1);
    m.x0 = (int)std::floor(std::max(0.f, x0 - reach)); m.y0 = (int)std::floor(std::max(0.f, y0));
    m.w = (int)std::ceil(std::min((float)p.w, x1 + reach)) - m.x0; m.h = (int)std::ceil(std::min((float)p.h, y1)) - m.y0;
    if (m.w <= 0 || m.h <= 0) return false;
    m.dist.assign((size_t)m.w * m.h, reach);
    m.line.assign((size_t)m.w * m.h, reach);
    m.in.assign((size_t)m.w * m.h, 0);
    for (const Seg& s : seg) {
        // near it: the distance
        const float dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, len2 = dx * dx + dy * dy;
        const int ax = std::max(0, (int)std::floor(std::min(s.a.x, s.b.x) - reach) - m.x0), bx = std::min(m.w, (int)std::ceil(std::max(s.a.x, s.b.x) + reach) - m.x0);
        const int ay = std::max(0, (int)std::floor(std::min(s.a.y, s.b.y) - reach) - m.y0), by = std::min(m.h, (int)std::ceil(std::max(s.a.y, s.b.y) + reach) - m.y0);
        for (int y = ay; y < by; y++)
            for (int x = ax; x < bx; x++) {
                const float qx = m.x0 + x + 0.5f - s.a.x, qy = m.y0 + y + 0.5f - s.a.y;
                const float t = len2 > 0 ? std::clamp((qx * dx + qy * dy) / len2, 0.f, 1.f) : 0;
                const float ex = qx - t * dx, ey = qy - t * dy, d = std::sqrt(ex * ex + ey * ey);
                const size_t i = (size_t)y * m.w + x;
                if (d < m.dist[i]) m.dist[i] = d;
                if (s.edge && d < m.line[i]) m.line[i] = d;
            }
        // to its right: in and out change places
        if (s.a.y == s.b.y) continue;
        const float lo = std::min(s.a.y, s.b.y), hi = std::max(s.a.y, s.b.y);
        for (int y = std::max(0, (int)std::ceil(lo - 0.5f) - m.y0); y < m.h && m.y0 + y + 0.5f < hi; y++) {
            const float cx = s.a.x + (m.y0 + y + 0.5f - s.a.y) * dx / dy;
            for (int x = std::max(0, (int)std::ceil(cx - 0.5f) - m.x0); x < m.w; x++) m.in[(size_t)y * m.w + x] ^= 1;
        }
    }
    return true;
}

// how much of row y the clip leaves (its ends fall inside a pixel)
float row_of(const VecClip& c, int y) { return std::clamp(std::min(c.y1, y + 1.f) - std::max(c.y0, (float)y), 0.f, 1.f); }

void draw(VecPic& p, const std::vector<Seg>& seg, u32 fill, u32 line, float half, float alpha, const VecClip& clip) {
    Area m;
    if (!measure(p, seg, half + 1.5f, clip, m)) return;
    for (int y = 0; y < m.h; y++) {
        const float row = alpha * row_of(clip, m.y0 + y);
        for (int x = 0; x < m.w; x++) {
            const size_t i = (size_t)y * m.w + x;
            if (fill != VEC_NONE) blend(p, m.x0 + x, m.y0 + y, fill, row * std::clamp(0.5f + (m.in[i] ? m.dist[i] : -m.dist[i]), 0.f, 1.f));
            if (line != VEC_NONE) blend(p, m.x0 + x, m.y0 + y, line, row * std::clamp(half + 0.5f - m.line[i], 0.f, 1.f));
        }
    }
}

struct Letter { u16 code, adv; const char* d; };
const Letter k_letters[] = {
#include "hd_font.inc"
};
const Letter* letter(u8 c) {
    struct Table { const Letter* by[256] = {}; Table() { for (const Letter& l : k_letters) by[l.code & 255] = &l; } };
    static const Table t;
    return t.by[c] ? t.by[c] : t.by[(u8)'?'];
}

} // namespace

void vec_path(VecPic& p, const char* d, const VecAt& at, u32 fill, u32 line, float width, float alpha, const VecClip& clip) {
    Flat f(at);
    f.parse(d);
    draw(p, f.seg, fill, line, width * at.k / 2, alpha, clip);
}

void vec_rect(VecPic& p, float x, float y, float w, float h, float r, u32 fill, float alpha) {
    if (w <= 0 || h <= 0) return;
    r = std::clamp(r, 0.f, std::min(w, h) / 2);
    const float cx = x + w / 2, cy = y + h / 2, ix = w / 2 - r, iy = h / 2 - r;
    const int i0 = std::max(0, (int)std::floor(x)), i1 = std::min(p.w, (int)std::ceil(x + w));
    for (int j = std::max(0, (int)std::floor(y)); j < std::min(p.h, (int)std::ceil(y + h)); j++) {
        const float dy = std::fabs(j + 0.5f - cy) - iy;
        // how far a pixel is from the edge; beside a straight side the corner's circle is not asked (hypot of a nought is the other)
        const auto away = [&](int i) {
            const float dx = std::fabs(i + 0.5f - cx) - ix;
            const float far = dx <= 0 ? std::max(dy, 0.f) : dy <= 0 ? dx : std::hypot(dx, dy);
            return far + std::min(std::max(dx, dy), 0.f) - r;
        };
        int a = i0, b = i1; // a .. b - 1: the row's whole pixels, one colour when nothing shows through
        if (alpha >= 1) {
            while (a < b && !(0.5f - away(a) >= 1)) a++;
            while (b > a && !(0.5f - away(b - 1) >= 1)) b--;
            if (b > a) std::fill(p.px.begin() + ((size_t)j * p.w + a), p.px.begin() + ((size_t)j * p.w + b), solid(fill));
        } else b = a;
        for (int i = i0; i < a; i++) blend(p, i, j, fill, alpha * std::clamp(0.5f - away(i), 0.f, 1.f));
        for (int i = b; i < i1; i++) blend(p, i, j, fill, alpha * std::clamp(0.5f - away(i), 0.f, 1.f));
    }
}

void vec_circle(VecPic& p, float x, float y, float r, u32 fill, u32 line, float width, float alpha) {
    const float R = r + width / 2 + 1;
    for (int j = std::max(0, (int)(y - R)); j < std::min(p.h, (int)std::ceil(y + R)); j++)
        for (int i = std::max(0, (int)(x - R)); i < std::min(p.w, (int)std::ceil(x + R)); i++) {
            const float d = std::hypot(i + 0.5f - x, j + 0.5f - y) - r;
            if (fill != VEC_NONE) blend(p, i, j, fill, alpha * std::clamp(0.5f - d, 0.f, 1.f));
            if (line != VEC_NONE) blend(p, i, j, line, alpha * std::clamp(width / 2 + 0.5f - std::fabs(d), 0.f, 1.f));
        }
}

float vec_text_width(const std::string& s, float size) {
    float w = 0;
    for (char c : s) if (const Letter* l = letter((u8)c)) w += l->adv * size / 1000;
    return w;
}

// a letter once drawn is kept (its outline and its fill apart): numbers change many times a second
struct Stamp { VecPic rim, fill; int left, top; }; // from the pen's position to the pictures' corner
static const Stamp& stamp(u8 c, const Letter& l, float size, float rim, u32 colour, u32 rim_colour) {
    thread_local std::map<std::tuple<u8, int, int, u32, u32>, Stamp> kept; // the menus are painted by a thread of their own
    if (kept.size() > 1500) kept.clear(); // window sizes come and go
    Stamp& s = kept[{c, (int)std::lround(size * 16), (int)std::lround(rim * 16), colour, rim_colour}];
    if (s.fill.w) return s;
    const int room = (int)std::ceil(rim / 2) + 2;
    s.left = room + (int)std::ceil(size * 0.1f);
    s.top = room + (int)std::ceil(size);
    const int w = 2 * s.left + (int)std::ceil(l.adv * size / 1000), h = s.top + room + (int)std::ceil(size * 0.35f);
    s.rim.size(w, h);
    s.fill.size(w, h);
    const VecAt to{(float)s.left, (float)s.top, size / 1000};
    if (rim > 0) vec_path(s.rim, l.d, to, rim_colour, rim_colour, rim * 1000 / size);
    vec_path(s.fill, l.d, to, colour);
    return s;
}

void vec_text(VecPic& p, const std::string& s, float x, float y, float size, float rim, u32 colour, u32 rim_colour) {
    // the whole line's outline first, so that no letter's covers its neighbour
    for (int pass = rim > 0 ? 0 : 1; pass < 2; pass++) {
        float at = x;
        for (char c : s) {
            const Letter* l = letter((u8)c);
            if (!l) continue;
            const Stamp& m = stamp((u8)c, *l, size, rim, colour, rim_colour);
            vec_paste(p, pass ? m.fill : m.rim, (int)std::lround(at) - m.left, (int)std::lround(y) - m.top);
            at += l->adv * size / 1000;
        }
    }
}

void vec_letter(VecPic& p, char c, const VecAt& at, u32 fill, u32 line, float width) {
    const Letter* l = letter((u8)c);
    if (!l || at.k <= 0) return;
    const float back = l->adv * at.k / 2000, a = at.turn * 0.01745329f;
    vec_path(p, l->d, {at.x - back * std::cos(a), at.y - back * std::sin(a), at.k / 1000, at.turn}, fill, line, width * 1000 / at.k);
}

void vec_image(VecPic& p, const u32* src, int sw, int sh, float x, float y, float w, float h, bool dim) {
    if (sw <= 0 || sh <= 0 || w <= 0 || h <= 0) return;
    const float kx = sw / w, ky = sh / h;
    for (int j = std::max(0, (int)std::floor(y)); j < std::min(p.h, (int)std::ceil(y + h)); j++)
        for (int i = std::max(0, (int)std::floor(x)); i < std::min(p.w, (int)std::ceil(x + w)); i++) {
            // the texels under the pixel, each by the area it covers (made larger: at least a texel wide)
            const float cx = (i + 0.5f - x) * kx, cy = (j + 0.5f - y) * ky, rx = std::max(kx, 1.f) / 2, ry = std::max(ky, 1.f) / 2;
            float acc[4] = {}, sum = 0;
            for (int v = (int)std::floor(cy - ry); v < cy + ry; v++)
                for (int u = (int)std::floor(cx - rx); u < cx + rx; u++) {
                    const float a = (std::min(cx + rx, u + 1.f) - std::max(cx - rx, (float)u)) * (std::min(cy + ry, v + 1.f) - std::max(cy - ry, (float)v));
                    if (a <= 0) continue;
                    sum += a;
                    if (u < 0 || v < 0 || u >= sw || v >= sh) continue;
                    const u32 t = src[(size_t)v * sw + u];
                    for (int b = 0; b < 4; b++) acc[b] += a * (t >> (8 * b) & 255);
                }
            if (sum <= 0 || acc[3] <= 0) continue;
            for (float& v : acc) v /= sum;
            if (dim) { const float l = (acc[0] * 3 + acc[1] * 6 + acc[2]) * 0.06f; acc[0] = acc[1] = acc[2] = l; acc[3] *= 0.75f; }
            u32& o = p.px[(size_t)j * p.w + i];
            u32 r = 0;
            for (int b = 0; b < 4; b++) r |= (u32)std::clamp((int)std::lround(acc[b] + (o >> (8 * b) & 255) * (1 - acc[3] / 255)), 0, 255) << (8 * b);
            o = r;
        }
}

void vec_paste(VecPic& p, const VecPic& s, int x, int y) {
    for (int j = std::max(0, -y); j < s.h && y + j < p.h; j++)
        for (int i = std::max(0, -x); i < s.w && x + i < p.w; i++) {
            const u32 c = s.px[(size_t)j * s.w + i], a = c >> 24;
            if (!a) continue;
            u32& o = p.px[(size_t)(y + j) * p.w + x + i];
            if (a == 255) { o = c; continue; } // nothing of what was there is left
            u32 r = 0;
            for (int b = 0; b < 32; b += 8) r |= std::min<u32>(255, (c >> b & 255) + (o >> b & 255) * (255 - a) / 255) << b;
            o = r;
        }
}
