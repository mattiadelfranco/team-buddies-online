// hd_kept.cpp - things of flat faces that keep their shape (hd_kept.h), on the processor: what vs_solid (gpu.hlsl) does on the card.
#include "hd_kept.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace {
u8 whole(float k) { return (u8)std::clamp(k, 0.f, 255.f); }

struct Point { float c[3], grown[3]; };
float line_of(const HdBodySeen& s, int kind) { return kind == SOLID_INK ? s.row[3] : kind == SOLID_HALO ? s.eye[0] : 0; }
void lift(const HdBodySeen& s, const HdBodyPoint& p, float (&c)[3]) {
    float at[3];
    const float grown = line_of(s, p.slot & 7) * 2 / 32767;
    for (int k = 0; k < 3; k++) at[k] = p.at[k] + (float)p.face[k] * grown;
    for (int r = 0; r < 3; r++) c[r] = s.m[r][0] * at[0] + s.m[r][1] * at[1] + s.m[r][2] * at[2] + s.m[r][3];
}
HdVertex turned(const HdBodySeen& s, const HdBodyPoint& p) {
    float c[3];
    lift(s, p, c);
    if (std::fabs(c[2]) < 1e-3f) c[2] = c[2] < 0 ? -1e-3f : 1e-3f;
    HdVertex o{s.screen[0] + c[0] * s.screen[2] / c[2] * s.screen[3], s.screen[1] + c[1] * s.screen[2] / c[2], c[2] / 4096, p.rgb[0], p.rgb[1], p.rgb[2]};
    const int kind = p.slot & 7;
    if (kind == SOLID_INK || kind == SOLID_HALO) return o;
    const float low = (float)p.face[3] / 32767;
    float light = low, n[3], l = 0, d = 0;
    if (!(p.slot & SOLID_DARK)) {
        for (int r = 0; r < 3; r++) { n[r] = (s.m[r][0] * p.out[0] + s.m[r][1] * p.out[1] + s.m[r][2] * p.out[2]) / 32767 * s.row[r]; l += n[r] * n[r]; d += n[r] * s.light[r]; }
        const float t = std::clamp((d / std::sqrt(std::max(l, 1e-9f)) + 0.35f) / 1.2f, 0.f, 1.f);
        light = low + (1.03f - low) * t * t * (3 - 2 * t);
    }
    static const float ICE[3] = {191, 230, 250};
    u8* to[3] = {&o.r, &o.g, &o.b};
    for (int k = 0; k < 3; k++) {
        float q = p.rgb[k];
        if (kind >= SOLID_CLOTH && kind < SOLID_INK) q *= s.cloth[kind - SOLID_CLOTH][k] / 255;
        if (s.light[3] > 0) q = 255;
        q += (ICE[k] - q) * s.eye[3];
        *to[k] = whole(q * light + 0.5f);
    }
    return o;
}
bool turned_back(const HdBodySeen& s, double (&o)[3][3]) {
    const float (&m)[3][4] = s.m;
    const double det = (double)m[0][0] * ((double)m[1][1] * m[2][2] - (double)m[1][2] * m[2][1]) - (double)m[0][1] * ((double)m[1][0] * m[2][2] - (double)m[1][2] * m[2][0]) + (double)m[0][2] * ((double)m[1][0] * m[2][1] - (double)m[1][1] * m[2][0]);
    if (std::fabs(det) < 1e-9) return false;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) {
        const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
        o[r][c] = ((double)m[a][d] * m[b][e] - (double)m[a][e] * m[b][d]) / det;
    }
    return true;
}
} // namespace

HdBodyPoint solid_point(const float (&at)[3], const float (&n)[3], const float (&out)[3], const u8 (&rgb)[3], float low, int kind) {
    auto s = [](float k) { return (s16)std::lround(std::clamp(k, -1.f, 1.f) * 32767); };
    return {{at[0], at[1], at[2]}, {s(n[0]), s(n[1]), s(n[2]), 0}, {s(out[0] / 2), s(out[1] / 2), s(out[2] / 2), s(low)}, {rgb[0], rgb[1], rgb[2]}, (u8)kind};
}

HdBodyPoint solid_textured_point(const float (&at)[3], const float (&n)[3], const s16 (&texture)[2], u8 dimmest, u8 repeats) {
    const float no_way[3] = {};
    const u8 instead_of_colour[3] = {dimmest, repeats, 0};
    HdBodyPoint point = solid_point(at, n, no_way, instead_of_colour, 0, SOLID_TEXTURED);
    point.out[3] = texture[0];
    point.face[3] = texture[1];
    return point;
}

void HdSolid::done() {
    static std::atomic<u32> ids{0}; // a pack's models are read on a thread of their own (buddy_share.cpp)
    if (!id) id = ++ids;
    made++;
    changed.clear();
    float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f}, far_ = 0;
    for (const HdBodyPoint& p : points) {
        float l = 0;
        for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p.at[k]); hi[k] = std::max(hi[k], p.at[k]); l += (float)p.face[k] * (float)p.face[k]; }
        if ((p.slot & 7) == SOLID_INK || (p.slot & 7) == SOLID_HALO) far_ = std::max(far_, l);
    }
    for (int k = 0; k < 3; k++) { mid[k] = (lo[k] + hi[k]) / 2; half[k] = (hi[k] - lo[k]) / 2; }
    out = std::sqrt(far_) * 2 / 32767;
}

static void extent(const HdSolid& s, const HdBodySeen& how, int r, float& c, float& e) { // where it is along that axis of the view, and how far to both sides
    const float (&m)[4] = how.m[r], grown = s.out * std::max(how.row[3], how.eye[0]);
    c = m[0] * s.mid[0] + m[1] * s.mid[1] + m[2] * s.mid[2] + m[3];
    e = std::fabs(m[0]) * (s.half[0] + grown) + std::fabs(m[1]) * (s.half[1] + grown) + std::fabs(m[2]) * (s.half[2] + grown);
}

bool hd_solid_ahead(const HdSolid& s, const HdBodySeen& how) {
    float z, e, c[3];
    extent(s, how, 2, z, e);
    if (z - e >= 16) return true;
    if (z + e < 16) return false;
    for (const HdBodyPoint& p : s.points) { lift(how, p, c); if (c[2] < 16) return false; }
    return true;
}

bool hd_solid_box(const HdSolid& s, const HdBodySeen& how, float (&box)[4]) {
    float z, ez;
    extent(s, how, 2, z, ez);
    const float near_ = z - ez, far_ = z + ez;
    if (near_ < 16) return false;
    for (int r = 0; r < 2; r++) {
        float c, e;
        extent(s, how, r, c, e);
        const float k = how.screen[2] * (r ? 1 : how.screen[3]), a = c - e, b = c + e;
        box[r] = how.screen[r] + k * std::min(a / near_, a / far_);
        box[r + 2] = how.screen[r] + k * std::max(b / near_, b / far_);
    }
    return true;
}

void hd_solid_run(const HdShown& s, const HdShown::Run& r, std::vector<HdVertex>& out) {
    if (!r.solid) { out.insert(out.end(), s.v.begin() + r.first, s.v.begin() + r.first + r.n); return; }
    static std::vector<HdVertex> at; // the corners worked out for this run, each once
    static std::vector<u32> when;
    static u32 run = 0;
    if (r.solid->points.size() > at.size()) { at.resize(r.solid->points.size()); when.resize(at.size(), 0); }
    run++;
    for (u32 k = r.first; k < r.first + r.n; k++) {
        const u32 i = r.fixed ? r.solid->order[k] : s.order[k];
        if (when[i] != run) { when[i] = run; at[i] = turned(s.seen[r.seen], r.solid->points[i]); }
        out.push_back(at[i]);
    }
}
void hd_solid_all(const HdShown& s, std::vector<HdVertex>& out) { for (const HdShown::Run& r : s.runs) hd_solid_run(s, r, out); }

HdFlash hd_flash_of(u32 light) {
    const auto channel = [light](u32 shift) { return (u8)std::min((light >> shift & 255) * 255 / 128, 255u); };
    return {channel(0), channel(8), channel(16)};
}

void hd_flash_in(HdShown& s, HdFlash colour) {
    if (colour.is_white()) return;
    // a thing with a picture is the card's alone (HdSolid::picture): it stays white
    for (const HdShown::Run& r : s.runs) if (r.solid && r.solid->picture) return;
    std::vector<HdVertex> all;
    hd_solid_all(s, all);
    for (HdVertex& q : all) { q.r = (u8)(q.r * colour.r / 255); q.g = (u8)(q.g * colour.g / 255); q.b = (u8)(q.b * colour.b / 255); }
    s.runs.clear();
    s.order.clear();
    s.v.clear();
    s.begin(nullptr, 0);
    s.v = std::move(all);
    s.end();
    if (s.rides < 0 && !s.seen.empty()) s.rides = (int)s.seen.size() - 1;
}

void hd_line_in(HdShown& s, HdFlash colour) {
    static std::vector<HdVertex> all;            // kept for its memory only
    all.clear();
    for (HdShown::Run& r : s.runs) {
        if (r.solid && r.solid->picture) continue; // the card's alone: its line stays as it is
        const u32 first = (u32)all.size();
        hd_solid_run(s, r, all);
        if (r.solid) for (u32 k = 0; k < r.n; k++) {
            const HdBodyPoint& p = r.solid->points[r.fixed ? r.solid->order[r.first + k] : s.order[r.first + k]];
            if ((p.slot & 7) == SOLID_INK) { HdVertex& q = all[first + k]; q.r = colour.r; q.g = colour.g; q.b = colour.b; }
        }
        r = {nullptr, 0, first, (u32)all.size() - first, false};
    }
    s.v = all;
}

HdBodySeen hd_seen_between(const HdBodySeen& a, const HdBodySeen& b, float t) {
    HdBodySeen o = b;
    auto to = [t](float& v, float p) { v = p + (v - p) * t; };
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) to(o.m[r][c], a.m[r][c]);
    for (int k = 0; k < 3; k++) to(o.light[k], a.light[k]);
    for (int k = 0; k < 4; k++) to(o.row[k], a.row[k]);
    to(o.eye[0], a.eye[0]);
    for (int k = 0; k < 2; k++) to(o.screen[k], a.screen[k]);
    return o;
}

void hd_seen_ride(const HdBodySeen& from, const HdBodySeen& to, HdVertex* v, size_t n) {
    double back[3][3];
    if (!turned_back(from, back)) return;
    for (size_t i = 0; i < n; i++) {
        HdVertex& q = v[i];
        const double z = q.w * 4096.0, c[3] = {(q.x - from.screen[0]) * z / (from.screen[2] * from.screen[3]) - from.m[0][3], (q.y - from.screen[1]) * z / from.screen[2] - from.m[1][3], z - from.m[2][3]};
        double p[3], o[3];
        for (int r = 0; r < 3; r++) p[r] = back[r][0] * c[0] + back[r][1] * c[1] + back[r][2] * c[2];
        for (int r = 0; r < 3; r++) o[r] = to.m[r][0] * p[0] + to.m[r][1] * p[1] + to.m[r][2] * p[2] + to.m[r][3];
        if (o[2] < 16) continue;
        q.x = (float)(to.screen[0] + o[0] * to.screen[2] / o[2] * to.screen[3]); q.y = (float)(to.screen[1] + o[1] * to.screen[2] / o[2]); q.w = (float)(o[2] / 4096);
    }
}
