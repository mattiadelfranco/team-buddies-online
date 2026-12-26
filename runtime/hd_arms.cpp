// hd_arms.cpp - trial of the HD look (TB_HD): weapons, packs, shots and the like as the port's own drawings, in place of the
// game's few textured faces.
//
// TB_HD_ARMS names the file of the drawings (tools/hd_arms.py packs it); without it the game's own stay. Each one stands for a mesh
// of the game's, known by the hash of its data, and lies in that mesh's own axes: whatever the game does with the mesh, in a hand, on
// a back or turning on the ground, the drawing does too. The renderers have no depth buffer, so a drawing is a tree of planes: walked
// from where the camera is it gives the faces from far to near.
#include "hd_kept.h"
#include "hd_world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

namespace {

struct Look { u8 r, g, b, low, ink, team; }; // low: how light it is where it is turned away, of 255; team: 1 its cloth, 2 the darker one
struct Corner { float p[3], n[3], out[3]; }; // out: its way for the ink around the thing
struct Face { u8 look; bool turned; u16 n; u32 first; u32 seen = 0, ink = 0, halo = 0; }; // turned: against its node's plane; seen, ink, halo: where its triangles begin in Arm::order, as it is, grown, and grown more
struct Node { float n[3], d; int front, back; u32 first, faces; };
struct Arm {
    u32 hash = 0, at = 0; char tag[4] = {}; // of two things with one mesh: four letters of the name the loaded model keeps, `at` - 2 before it
    bool halo = false;                      // a white line around the black one
    bool world = false;                     // a base of one world: a team's look has how much of its colour in `r`, the others take the surroundings' tone
    HdArm when = HdArm::AMID;
    float under[4] = {}, hood[4] = {};      // LAST: the plane of its underside, looking down; that between the seat and what is in front of it
    std::vector<Look> looks; std::vector<Corner> corners; std::vector<Face> faces; std::vector<Node> nodes; std::vector<u16> index;
    HdSolid solid; std::vector<u16> order;  // for the graphics card: made when it is first drawn
};
std::vector<Arm> s_arms;
std::unordered_multimap<u32, int> s_by_hash;

struct Reader {
    const std::vector<u8>& d; size_t at = 0; bool ok = true;
    template <class T> T get() { T v{}; if (at + sizeof(T) > d.size()) ok = false; else { memcpy(&v, &d[at], sizeof(T)); at += sizeof(T); } return v; }
};

bool read(Reader& r, Arm& a) {
    a.hash = r.get<u32>(); a.at = r.get<u16>();
    for (char& c : a.tag) c = r.get<char>();
    const u16 flags = r.get<u16>();
    a.halo = flags & 1; a.world = flags & 16; a.when = flags & 2 ? HdArm::BELT : flags & 4 ? HdArm::LAST : flags & 8 ? HdArm::STUCK : HdArm::AMID;
    const int looks = r.get<u16>(), corners = r.get<u16>(), nodes = r.get<u16>();
    if (flags & 4) for (float (*p)[4] : {&a.under, &a.hood}) for (float& v : *p) v = r.get<float>();
    for (int i = 0; i < looks; i++) { Look l; l.r = r.get<u8>(); l.g = r.get<u8>(); l.b = r.get<u8>(); l.low = r.get<u8>(); l.ink = r.get<u8>(); l.team = l.ink >> 1 & 3; l.ink &= 1; a.looks.push_back(l); }
    for (int i = 0; i < corners; i++) {
        Corner c;
        for (float& v : c.p) v = r.get<s16>() / 16.f;
        for (float& v : c.n) v = r.get<s8>() / 127.f;
        for (float& v : c.out) v = r.get<s8>() / 64.f;
        a.corners.push_back(c);
    }
    for (int i = 0; i < nodes && r.ok; i++) {
        Node n;
        for (float& v : n.n) v = r.get<float>();
        n.d = r.get<float>();
        n.front = r.get<s16>(); n.back = r.get<s16>();
        n.faces = r.get<u16>(); r.get<u16>();
        n.first = (u32)a.faces.size();
        if (n.front >= nodes || n.back >= nodes || (n.front >= 0 && n.front <= i) || (n.back >= 0 && n.back <= i)) return false;
        for (u32 k = 0; k < n.faces && r.ok; k++) {
            const u8 look = r.get<u8>(), count = r.get<u8>();
            if ((look & 127) >= looks) return false;
            a.faces.push_back({(u8)(look & 127), (look & 128) != 0, count, (u32)a.index.size()});
            for (int j = 0; j < count; j++) { const u16 c = r.get<u16>(); if (c >= corners) return false; a.index.push_back(c); }
        }
        a.nodes.push_back(n);
    }
    return r.ok;
}

void load() {
    const char* named = getenv("TB_HD_ARMS"); // another file of drawings than the HD folder's own
    const std::string path = named && *named ? std::string(named) : hd_file("hd_arms.dat");
    const char* name = path.c_str();
    std::vector<u8> d;
    if (FILE* f = fopen(name, "rb")) {
        u8 b[65536];
        for (size_t n; (n = fread(b, 1, sizeof b, f)) > 0;) d.insert(d.end(), b, b + n);
        fclose(f);
    }
    Reader r{d};
    const u32 magic = r.get<u32>(), count = r.get<u32>();
    bool ok = r.ok && magic == 0x41484254u; // TBHA
    for (u32 i = 0; i < count && ok; i++) { s_arms.emplace_back(); ok = read(r, s_arms.back()); }
    if (!ok) { plog("hd arms: %s is not a file of drawings\n", name); s_arms.clear(); return; }
    const char* one = getenv("TB_HD_ONE_BASE"); // 1: the one tower in every world
    const bool one_base = one && *one == '1';
    for (Arm& a : s_arms) if (a.world) for (Look& l : a.looks) if (!l.team) hd_env_tone(l.r, l.g, l.b, 0.5f); // the scenery's share
    for (size_t i = 0; i < s_arms.size(); i++) if (!one_base || !s_arms[i].world) s_by_hash.insert({s_arms[i].hash, (int)i});
    plog("hd arms: %d drawings\n", (int)s_arms.size());
}

// Its corners in every look they are drawn in, once each, and its faces' triangles out of them
void make_solid(Arm& a) {
    std::unordered_map<u32, u16> had; // corner, look, kind
    auto corner = [&](u16 c, u8 look, int kind) {
        const auto [at, fresh] = had.insert({(u32)c | (u32)(kind == SOLID_INK || kind == SOLID_HALO ? 0 : look) << 16 | (u32)kind << 24, (u16)a.solid.points.size()});
        if (fresh) {
            const Corner& q = a.corners[c];
            const Look& l = a.looks[look];
            const u8 own[3] = {l.r, l.g, l.b}, share[3] = {l.r, l.r, l.r}, all[3] = {255, 255, 255}, black[3] = {14, 13, 13}, white[3] = {250, 250, 250};
            a.solid.points.push_back(solid_point(q.p, q.n, q.out, kind == SOLID_INK ? black : kind == SOLID_HALO ? white : kind == SOLID_OWN ? own : a.world ? share : all, l.low / 255.f, kind));
        }
        return at->second;
    };
    auto fan = [&](const Face& f, int kind) {
        const u32 from = (u32)a.order.size();
        for (u32 k = 2; k < f.n; k++) for (u32 j : {0u, k - 1, k}) a.order.push_back(corner(a.index[f.first + j], f.look, kind));
        return from;
    };
    for (Face& f : a.faces) {
        const Look& l = a.looks[f.look];
        f.seen = fan(f, l.team ? SOLID_CLOTH + std::min<int>(l.team, 2) - 1 : SOLID_OWN);
        if (l.ink) { f.ink = fan(f, SOLID_INK); if (a.halo) f.halo = fan(f, SOLID_HALO); }
    }
    a.solid.done();
}

// Convex pieces of another drawing, in this one's own axes: a tree's planes cut them.
struct Bits {
    struct Dot { double p[3]; HdVertex v; };
    struct Bit { u32 first, n; };
    const HdArmView& v;
    double back[3][3]; // from the camera's axes to the mesh's
    bool ok;
    std::vector<Dot> dots;
    explicit Bits(const HdArmView& view) : v(view) {
        const double (&m)[3][3] = v.m;
        const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        ok = std::fabs(det) > 1e-9;
        for (int r = 0; r < 3 && ok; r++) for (int c = 0; c < 3; c++) {
            const int a = (c + 1) % 3, b = (c + 2) % 3, d = (r + 1) % 3, e = (r + 2) % 3;
            back[r][c] = (m[a][d] * m[b][e] - m[a][e] * m[b][d]) / det;
        }
    }
    std::vector<Bit> take(const std::vector<HdVertex>& tris) {
        std::vector<Bit> o;
        for (size_t i = 0; i < tris.size(); i++) {
            const HdVertex& q = tris[i];
            const double z = q.w * 4096.0, c[3] = {(q.x - v.ox) * z / (v.h * v.wide) - v.at[0], (q.y - v.oy) * z / v.h - v.at[1], z - v.at[2]};
            Dot d{{}, q};
            for (int r = 0; r < 3; r++) d.p[r] = back[r][0] * c[0] + back[r][1] * c[1] + back[r][2] * c[2];
            if (i % 3 == 0) o.push_back({(u32)dots.size(), 3});
            dots.push_back(d);
        }
        return o;
    }
    void cut(const float (&n)[3], float d, const std::vector<Bit>& all, bool even, std::vector<Bit>& front, std::vector<Bit>& back_) { // even: one in the plane is in front
        for (const Bit& b : all) {
            double s[24], lo = 0, hi = 0;
            if (b.n > 24) continue;
            for (u32 i = 0; i < b.n; i++) { const double (&p)[3] = dots[b.first + i].p; s[i] = n[0] * p[0] + n[1] * p[1] + n[2] * p[2] - d; lo = std::min(lo, s[i]); hi = std::max(hi, s[i]); }
            const double E = 0.25;
            if (lo >= -E && hi <= E) { (even ? front : back_).push_back(b); continue; }
            if (lo >= -E) { front.push_back(b); continue; }
            if (hi <= E) { back_.push_back(b); continue; }
            for (int side = 0; side < 2; side++) {
                const u32 first = (u32)dots.size();
                for (u32 i = 0; i < b.n; i++) {
                    const u32 j = (i + 1) % b.n;
                    const Dot p = dots[b.first + i], q = dots[b.first + j];
                    if (side ? s[i] <= 0 : s[i] >= 0) dots.push_back(p);
                    if ((s[i] < 0 && s[j] > 0) || (s[i] > 0 && s[j] < 0)) {
                        const double t = s[i] / (s[i] - s[j]);
                        Dot o = p;
                        double c[3];
                        for (int k = 0; k < 3; k++) o.p[k] += (q.p[k] - p.p[k]) * t;
                        for (int k = 0; k < 3; k++) c[k] = v.m[k][0] * o.p[0] + v.m[k][1] * o.p[1] + v.m[k][2] * o.p[2] + v.at[k];
                        o.v.x = (float)(v.ox + c[0] * v.h / c[2] * v.wide); o.v.y = (float)(v.oy + c[1] * v.h / c[2]); o.v.w = (float)(c[2] / 4096);
                        auto mix = [&](u8 x, u8 y) { return (u8)(x + (y - x) * t + 0.5); };
                        o.v.r = mix(p.v.r, q.v.r); o.v.g = mix(p.v.g, q.v.g); o.v.b = mix(p.v.b, q.v.b);
                        dots.push_back(o);
                    }
                }
                const u32 k = (u32)dots.size() - first;
                if (k > 2) (side ? back_ : front).push_back({first, k});
            }
        }
    }
    void give(const std::vector<Bit>& bits, std::vector<HdVertex>& out) const {
        for (const Bit& b : bits) for (u32 k = 2; k < b.n; k++) for (u32 j : {0u, k - 1, k}) out.push_back(dots[b.first + j].v);
    }
};

} // namespace

int hd_arm_of(u32 hash, u32 mesh) {
    static const bool once = (load(), true);
    (void)once;
    const auto r = s_by_hash.equal_range(hash);
    int first = -1, plain = -1;
    for (auto i = r.first; i != r.second; ++i) {
        const Arm& a = s_arms[(size_t)i->second];
        if (!a.at) { plain = i->second; continue; }
        bool same = true;
        for (u32 k = 0; k < 4; k++) same = same && (char)mem_read8(mesh - a.at + 2 + k) == a.tag[k];
        if (same) return i->second;
        first = i->second;
    }
    return plain >= 0 ? plain : first;
}

bool hd_arm_world(int which) { return s_arms[(size_t)which].world; }
HdArm hd_arm_when(int which) { return s_arms[(size_t)which].when; }

void hd_arm_under(int which, const HdArmView& v, std::vector<HdVertex>& tris, std::vector<HdVertex>& under) {
    const float (&u)[4] = s_arms[(size_t)which].under;
    Bits bits(v);
    if (!bits.ok) return;
    std::vector<Bits::Bit> below, above;
    bits.cut({u[0], u[1], u[2]}, u[3], bits.take(tris), false, below, above);
    tris.clear();
    bits.give(below, under); bits.give(above, tris);
}

bool hd_arm_hood(int which, const HdArmView& v, std::vector<HdVertex>& tris) {
    const float (&u)[4] = s_arms[(size_t)which].hood;
    Bits bits(v);
    std::vector<Bits::Bit> ahead, behind;
    if (bits.ok && u[0] * v.eye[0] + u[1] * v.eye[1] + u[2] * v.eye[2] > u[3]) bits.cut({u[0], u[1], u[2]}, u[3], bits.take(tris), false, ahead, behind);
    tris.clear();
    bits.give(ahead, tris);
    return !tris.empty();
}

double hd_arm_up(int which, const double (&at)[3]) { const float (&u)[4] = s_arms[(size_t)which].under; return -(u[0] * at[0] + u[1] * at[1] + u[2] * at[2]); }

bool hd_arm_draw(int which, const HdArmView& v, HdShown& out, const std::vector<HdVertex>* stuck) {
    Arm& a = s_arms[(size_t)which];
    HdBodySeen seen = {};
    for (int r = 0; r < 3; r++) {
        const double len = std::sqrt(v.m[r][0] * v.m[r][0] + v.m[r][1] * v.m[r][1] + v.m[r][2] * v.m[r][2]);
        if (len <= 0) return false;
        for (int c = 0; c < 3; c++) seen.m[r][c] = (float)v.m[r][c];
        seen.m[r][3] = (float)v.at[r];
        seen.row[r] = (float)(1 / len);
        seen.light[r] = v.light[r];
        for (int k = 0; k < 2; k++) seen.cloth[k][r] = v.team[k][r];
    }
    const bool halo = a.halo && v.ink > 0;
    seen.row[3] = std::max(v.ink * seen.row[2], 0.f);
    seen.eye[0] = halo ? seen.row[3] * 2.3f : 0;
    seen.light[3] = v.flash;
    seen.screen[0] = v.ox; seen.screen[1] = v.oy; seen.screen[2] = v.h; seen.screen[3] = v.wide;
    if (a.solid.points.empty()) make_solid(a);
    if (!hd_solid_ahead(a.solid, seen)) return false;
    const u32 how = (u32)out.seen.size();
    out.seen.push_back(seen);
    out.begin(&a.solid, how);
    auto put = [&](const Face& f, u32 from) { out.order.insert(out.order.end(), a.order.begin() + from, a.order.begin() + from + (u32)std::max(f.n - 2, 0) * 3); };
    auto left_out = [&](const Face& f) { // of a belt, drawn in two halves: the other half
        if (v.turn == HdPacket::WHOLE) return false;
        double near_ = 0; // cut upright through the body, which stands along the mesh's x
        for (u32 k = 0; k < f.n; k++) { const float* p = a.corners[a.index[f.first + k]].p; near_ += p[1] * v.eye[1] + p[2] * v.eye[2]; }
        return (near_ < 0) != (v.turn == HdPacket::FAR_SIDE);
    };
    auto before = [&](const Node& n) { return n.n[0] * v.eye[0] + n.n[1] * v.eye[1] + n.n[2] * v.eye[2] > n.d; }; // the camera is on the side the plane looks to
    if (halo) for (const Node& n : a.nodes) {
        const bool front = before(n);
        for (u32 k = 0; k < n.faces; k++) { const Face& f = a.faces[n.first + k]; if (a.looks[f.look].ink && front == f.turned && !left_out(f)) put(f, f.halo); }
    }
    struct Step { int node; bool own; std::vector<Bits::Bit> bits; }; // own: its far side is done; bits: what is stuck in there
    static std::vector<Step> todo;
    Bits bits(v);
    if (stuck) bits.dots.reserve(stuck->size() * 2);
    todo.clear();
    todo.push_back({0, false, stuck && bits.ok ? bits.take(*stuck) : std::vector<Bits::Bit>()});
    while (!todo.empty()) {
        const Step step = std::move(todo.back());
        const int i = step.node;
        const bool own = step.own;
        todo.pop_back();
        if (i < 0) {
            out.begin(nullptr, 0);
            bits.give(step.bits, out.v);
            out.begin(&a.solid, how);
            continue;
        }
        const Node& n = a.nodes[(size_t)i];
        const bool front = before(n);
        if (!own) {
            const int near_ = front ? n.front : n.back, far_ = front ? n.back : n.front;
            std::vector<Bits::Bit> ahead, behind;
            if (!step.bits.empty()) bits.cut(n.n, n.d, step.bits, front, front ? ahead : behind, front ? behind : ahead);
            if (near_ >= 0 || !ahead.empty()) todo.push_back({near_, false, std::move(ahead)});
            todo.push_back({i, true, {}});
            if (far_ >= 0 || !behind.empty()) todo.push_back({far_, false, std::move(behind)});
            continue;
        }
        for (int pass = 0; pass < 2; pass++) for (u32 k = 0; k < n.faces; k++) { // turned away: the line around it, by its far side grown
            const Face& f = a.faces[n.first + k];
            const bool seen_ = front != f.turned;
            if (seen_ != (pass == 1) || left_out(f)) continue;
            if (seen_) put(f, f.seen); else if (a.looks[f.look].ink && v.ink > 0) put(f, f.ink);
        }
    }
    out.end();
    return true;
}
